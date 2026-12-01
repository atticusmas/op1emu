/* open-field emulator: a model of wrong-path (speculative) data fetches and the hang they can cause (--spec-hang,
 * --spec-count). Off unless asked for: with neither option nothing here runs and a run is byte for byte as before.
 *
 * Why: the OP-1 Field froze with the core alive (it took an NMI and ran L1 code) while no access to DDR or L2 ever
 * completed again. ADI documents that family on the SC58x (anomaly 20000018, "Speculative Read Accesses May Lead to
 * System Hang": an aborted read's data pre-fetch still goes out after a change of flow, and one that targets memory
 * that never answers hangs the core) and a stale-register variant (20000083: a flushed instruction's pre-modify read
 * uses a stale register value). The functional emulator had no wrong path at all, so it could never show either.
 * This is a MODEL of that, not the silicon: ADI lists neither anomaly for the BF70x.
 *
 * What is modelled (ADSP-BF7xx Blackfin+ Programming Reference, "Instruction Pipeline", Table 4-2 and "Branches";
 * the L1 data chapter, loads present their address in DF1):
 *  - The 10-stage pipeline: IF1 IF2 IF3 DEC AC DF1 DF2 EX1 EX2 WB. A load issues its address in DF1.
 *  - A conditional branch is resolved in EX2. When it was mispredicted (the cycle model's predictor, src/timing_cpu.c:
 *    the dynamic table where it has the branch, else the static (BP) rule) the instructions behind it on the
 *    predicted path stand in EX1, DF2 and DF1: up to three (--spec-depth N) whose loads have gone out.
 *  - A hardware loop's last pass: the instructions at the loop's top (LT) stand behind its bottom (LB) and are
 *    flushed when the loop ends (the brief's assumption: the anomaly lists "a loop" as a change of flow; lanes 105's
 *    data CPLB miss came at a loop end).
 *  - An interrupt, NMI or exception taken: the instructions from the return address on were in the pipeline and are
 *    flushed.
 *  - A jump or return whose predicted target was wrong is resolved by AC/DF1 (its penalty is 4 cycles, not 8), so no
 *    wrong-path load has issued: not modelled (counted as zero).
 *  Each wrong-path load's address is computed from the registers as they are at the flush (the CURRENT values, so a
 *  pointer register that still holds data, as lanes' P2 = 5, gives that data as an address). Moves into pointer, index
 *  and modify registers and the post-modify of a pointer earlier in the same wrong path are forwarded to the later
 *  wrong-path loads (20000083's stale forwarding); compute results are not.
 *
 * What a wrong-path fetch does, by the data CPLB in force and the target:
 *  - MMR space or a CPLB of I/O device space (CPROPS 4): never issued (PRM: such reads are never speculative).
 *  - No CPLB (a miss) or a protection fault: nothing (it was cancelled), unless --spec-fault, which raises the data
 *    CPLB miss at the instruction that resolved (branch or loop end; an interrupt's flush is only counted).
 *  - L1, DDR, L2, the boot ROM: answers.
 *  - The dead regions (--spec-dead, default spi2,smc0,otp): SPI2's memory-mapped window 0x40000000..0x47ffffff while
 *    SPI2_CTL.MMSE (0x20057004 bit 31) is 0; SMC bank 0 0x70000000..0x73ffffff; OTP 0x38000000..0x3fffffff. With
 *    --spec-hang the first such fetch hangs the core's memory port: from then on the first transfer that needs DDR or
 *    L2 (a cache miss, an uncached access, a write-back, a FLUSH of a dirty line, a fetch miss) or an SSYNC never
 *    completes; L1 and cache hits still work. The run then stops ("spec-hang: FROZE"), with the time from the bad
 *    fetch. With --spec-count nothing hangs: every fetch is counted, and the risky ones logged.
 *
 * Needs the cycle model (--timing unit or cpu): its predictor decides the mispredictions and its caches the hits.
 */
#include <stdlib.h>
#include <string.h>
#include "emu.h"

extern int tm_cpu;
typedef int32_t s32;
int spec_on;                     /* 0 off, 1 count, 2 hang */
int spec_fault;                  /* --spec-fault */
int spec_hung;                   /* the port is dead (hang mode) */
static int spec_depth = 3;
static int spec_tdepth = 0;      /* --spec-target N: a jump or return to a wrong predicted target (0: none, the model's default) */
static int spec_froze;

enum { R_L1, R_MMR, R_IO, R_MISS, R_PROT, R_DDR, R_L2, R_ROM, R_SPI2, R_SMC0, R_OTP, R_OTHER, R_N };
static const char *rname[R_N] = { "l1", "mmr (never issued)", "io-device (never issued)", "unmapped (cancelled)",
  "protection (cancelled)", "ddr", "l2", "rom", "spi2-window", "smc0", "otp", "other-valid" };
enum { C_BRANCH, C_LOOP, C_IRQ, C_EXC, C_TARGET, C_N };
static const char *cname[C_N] = { "branch mispredicted", "loop end", "interrupt", "exception", "wrong target" };
static u32 dead_mask = (1u << R_SPI2) | (1u << R_SMC0) | (1u << R_OTP);

static u64 n_events[C_N], n_fetch[C_N][R_N], n_insns_walked;
static u64 n_dead_cnt, n_miss_cnt;
static u64 first_t[R_N];
static u32 first_pc[R_N], first_a[R_N];
/* the risky fetches by the instruction that made them (dead regions and unmapped) */
#define RPC 512
struct rp { u32 pc, at, a, cause, reg; u64 n, t0, t1; };
static struct rp rpc[RPC], mpc[RPC];   /* rpc: the device regions; mpc: the cancelled (unmapped) loads */
static int nrpc, nmpc;
static u64 n_null;                     /* of the cancelled: in the first 64 KiB (a null pointer and a small offset) */
/* every dead fetch's time (count mode), for the intervals */
#define DT 100000
static u64 *dtimes; static u32 ndt;
static int logged;
static struct { u64 t; u32 pc, at, a; int region, cause; } hang;

int spec_option (int argc, char **argv, int *i)
{
  const char *o = argv[*i];
  if (!strcmp (o, "--spec-hang")) { spec_on = 2; return 1; }
  if (!strcmp (o, "--spec-count")) { if (spec_on < 1) spec_on = 1; return 1; }
  if (!strcmp (o, "--spec-fault")) { spec_fault = 1; return 1; }
  if (!strcmp (o, "--spec-depth") && *i + 1 < argc) { spec_depth = atoi (argv[++*i]); if (spec_depth < 1) spec_depth = 1; if (spec_depth > 8) spec_depth = 8; return 1; }
  if (!strcmp (o, "--spec-target") && *i + 1 < argc) { spec_tdepth = atoi (argv[++*i]); if (spec_tdepth < 0) spec_tdepth = 0; if (spec_tdepth > 8) spec_tdepth = 8; return 1; }
  if (!strcmp (o, "--spec-dead") && *i + 1 < argc) {
    const char *s = argv[++*i];
    dead_mask = 0;
    if (strstr (s, "spi2")) dead_mask |= 1u << R_SPI2;
    if (strstr (s, "smc0")) dead_mask |= 1u << R_SMC0;
    if (strstr (s, "otp")) dead_mask |= 1u << R_OTP;
    return 1;
  }
  return 0;
}

/* src/emu.c: the data CPLB for a (0 the CPLBs off, 1 an entry (*props), 2 the default lets it through, 3 a miss,
   4 a multiple hit) */
int emu_spec_cplb (u32 a, u32 *props);
void emu_spec_cplb_miss (u32 a, u32 pc);

static int region (u32 a, int *dead)
{
  *dead = 0;
  if (a >= 0x11800000 && a < 0x11c00000) return R_L1;
  if (a >= 0x1fc00000 && a < 0x30000000) return R_MMR;
  u32 props = 0;
  int c = emu_spec_cplb (a, &props);
  if (c == 3 || c == 4) return R_MISS;
  if (c == 1) {
    if (((props >> 12) & 7) == 4) return R_IO;
    if (!(props & 4) && cec_is_user_mode (cpu)) return R_PROT;   /* user mode without UREAD */
  }
  int r;
  if (a >= 0x80000000 && a < 0x90000000) r = R_DDR;
  else if (a >= 0x08000000 && a < 0x08100000) r = R_L2;
  else if (a >= 0x04000000 && a < 0x04100000) r = R_ROM;
  else if (a >= 0x40000000 && a < 0x48000000) { r = R_SPI2; if (mmr_store_get (0x20057004) & 0x80000000u) return R_OTHER; }
  else if (a >= 0x70000000 && a < 0x74000000) r = R_SMC0;
  else if (a >= 0x38000000 && a < 0x40000000) r = R_OTP;
  else r = R_OTHER;
  *dead = (dead_mask >> r) & 1;
  return r;
}

static void note (struct rp *t, int *nt, u32 pc, u32 at, u32 a, int cause, int r)
{
  int k;
  for (k = 0; k < *nt; k++) if (t[k].pc == pc && t[k].cause == (u32) cause && t[k].reg == (u32) r) break;
  if (k == *nt) { if (*nt == RPC) return; (*nt)++; t[k].pc = pc; t[k].at = at; t[k].a = a; t[k].cause = cause; t[k].reg = r; t[k].t0 = emu_time; t[k].n = 0; }
  t[k].n++; t[k].t1 = emu_time;
}
#define note_risky(pc, at, a, cause, r) note (rpc, &nrpc, pc, at, a, cause, r)

/* one wrong-path load at a, made by the instruction at pc, flushed by the instruction at `at` */
static void issue (u32 a, u32 pc, u32 at, int cause, int depth)
{
  int dead, r = region (a, &dead);
  n_fetch[cause][r]++;
  if (!first_t[r]) { first_t[r] = emu_time ? emu_time : 1; first_pc[r] = pc; first_a[r] = a; }
  if (r == R_MISS || r == R_PROT) {
    n_miss_cnt++;
    if (a < 0x10000) n_null++;
    note (mpc, &nmpc, pc, at, a, cause, r);
    if (n_miss_cnt <= 20) { LOG ("spec: wrong-path load of %08x (%s) by %08x %s, flushed at %08x %s (%s, depth %d) t=%.6f s\n", a, rname[r], pc, emu_sym (pc), at, emu_sym (at), cname[cause], depth, (double) emu_time / CCLK_HZ); }
    if (spec_fault && (cause == C_BRANCH || cause == C_LOOP)) {
      LOG ("spec: --spec-fault: the cancelled load raises the data CPLB miss at %08x\n", at);
      emu_spec_cplb_miss (a, at);
    }
    return;
  }
  if (!dead) {
    if (r == R_SPI2 || r == R_SMC0 || r == R_OTP || r == R_OTHER) note_risky (pc, at, a, cause, r);
    return;
  }
  n_dead_cnt++;
  note_risky (pc, at, a, cause, r);
  if (dtimes && ndt < DT) dtimes[ndt++] = emu_time;
  if (logged < 1000) { logged++; LOG ("spec: wrong-path load of %08x (%s: nothing answers) by %08x %s, flushed at %08x %s (%s, depth %d) t=%.6f s\n", a, rname[r], pc, emu_sym (pc), at, emu_sym (at), cname[cause], depth, (double) emu_time / CCLK_HZ); }
  if (spec_on == 2 && !spec_hung) {
    spec_hung = 1;
    hang.t = emu_time; hang.pc = pc; hang.at = at; hang.a = a; hang.region = r; hang.cause = cause;
    LOG ("spec-hang: the core's memory port is left waiting: a wrong-path load of %08x (%s) by %08x %s, flushed at %08x %s (%s) t=%.6f s; SPI2_CTL %08x SMC0_B0CTL %08x\n",
         a, rname[r], pc, emu_sym (pc), at, emu_sym (at), cname[cause], (double) emu_time / CCLK_HZ, mmr_store_get (0x20057004), mmr_store_get (0x2005d00c));
  }
}

/* the cycle model asks this before any transfer to DDR or L2 (and at an SSYNC): after the hang the first one never
   completes, and the run stops there */
void spec_port (const char *what, u32 a)
{
  if (!spec_hung || spec_froze) return;
  spec_froze = 1;
  LOG ("spec-hang: FROZE at %08x %s: %s %08x never completes; %.6f s (%llu cycles) after the wrong-path load of %08x; t=%.6f s\n",
       PCREG, emu_sym (PCREG), what, a, (double) (emu_time - hang.t) / CCLK_HZ, (unsigned long long) (emu_time - hang.t), hang.a,
       (double) emu_time / CCLK_HZ);
  emu_stop ("spec-hang: the core froze at %08x (%.3f s of the unit's time), %s at %08x", PCREG, (double) emu_time / CCLK_HZ, what, a);
}

/* ---------------------------------------------------------------- the wrong path, decoded */
static inline s32 sx (u32 v, int bits) { return (s32) (v << (32 - bits)) >> (32 - bits); }
struct sh { u32 p[8], i[4], m[4]; };
static u32 rd (struct sh *s, int grp, int reg)
{
  switch (grp) {
  case 0: return DREG (reg);
  case 1: return s->p[reg];
  case 2: return reg < 4 ? s->i[reg] : s->m[reg - 4];
  default: return 0;
  }
}
/* the loads of one 16-bit slot (a multi-issue instruction's second or third, or a 16-bit instruction) */
static void slot16 (struct sh *s, u16 w, u32 pc, u32 at, int cause, int depth, int *br, u32 *tgt)
{
  if ((w & 0xF000) == 0x8000) {                       /* LDSTpmod: [P ++ P], W[P] */
    int ptr = w & 7, idx = (w >> 3) & 7, aop = (w >> 9) & 3, W = (w >> 11) & 1;
    if (!W || aop == 3) {                             /* a load (W[P ++ P] (X) is W 1, aop 3) */
      issue (s->p[ptr], pc, at, cause, depth);
      if (ptr != idx) s->p[ptr] += s->p[idx];         /* idx == ptr: W[P] with no modify */
    }
  } else if ((w & 0xFF60) == 0x9E60 || (w & 0xFFF0) == 0x9F60) {
  } else if ((w & 0xFC00) == 0x9C00) {                /* dspLDST: [I], [I++], [I--], [I ++ M] */
    int reg = w & 7, i = (w >> 3) & 3, m = (w >> 5) & 3, aop = (w >> 7) & 3, W = (w >> 9) & 1;
    (void) reg;
    if (!W) {
      issue (s->i[i], pc, at, cause, depth);
      int sz = m == 0 ? 4 : 2;
      if (aop == 0) s->i[i] += sz; else if (aop == 1) s->i[i] -= sz; else if (aop == 3) s->i[i] += s->m[m];
    }
  } else if ((w & 0xF000) == 0x9000) {                /* LDST: [P], [P++], [P--] */
    int ptr = (w >> 3) & 7, aop = (w >> 7) & 3, W = (w >> 9) & 1, sz = (w >> 10) & 3;
    if (!W && aop != 3) {
      issue (s->p[ptr], pc, at, cause, depth);
      int n = sz == 0 ? 4 : sz == 1 ? 2 : 1;
      if (aop == 0) s->p[ptr] += n; else if (aop == 1) s->p[ptr] -= n;
    }
  } else if ((w & 0xFC00) == 0xB800) {                /* LDSTiiFP: [FP - n] */
    if (!((w >> 9) & 1)) issue (s->p[7] + (sx ((w >> 4) & 0x1f, 5) << 2), pc, at, cause, depth);
  } else if ((w & 0xE000) == 0xA000) {                /* LDSTii: [P + n] */
    int ptr = (w >> 3) & 7, off = (w >> 6) & 0xf, op = (w >> 10) & 3, W = (w >> 12) & 1;
    if (!W) issue (s->p[ptr] + (op == 0 || op == 3 ? off * 4 : off * 2), pc, at, cause, depth);
  } else if ((w & 0xF000) == 0x3000) {                /* REGMV: forwarded into the shadow */
    int src = w & 7, dst = (w >> 3) & 7, gs = (w >> 6) & 7, gd = (w >> 9) & 7;
    if (gs <= 2 && (gd == 1 || gd == 2)) {
      u32 v = rd (s, gs, src);
      if (gd == 1) s->p[dst] = v; else if (dst < 4) s->i[dst] = v; else s->m[dst - 4] = v;
    }
  } else if ((w & 0xF800) == 0x6800) {                /* COMPI2opP: P = imm7, P += imm7 */
    int dst = w & 7, op = (w >> 10) & 1; s32 imm = sx ((w >> 3) & 0x7f, 7);
    if (op) s->p[dst] += imm; else s->p[dst] = imm;
  } else if ((w & 0xF000) == 0x2000) {                /* JUMP.S: followed */
    *br = 1; *tgt = pc + (sx (w & 0xfff, 12) << 1);
  } else if ((w & 0xF000) == 0x1000 || (w & 0xFF00) == 0x0000) {
    if (w != 0) *br = 2;                              /* a conditional branch, a return, an indirect jump: the end */
  }
}

static void walk (u32 start, u32 at, int cause)
{
  int depth = cause == C_TARGET ? spec_tdepth : spec_depth;
  struct sh s;
  for (int k = 0; k < 8; k++) s.p[k] = PREG (k);
  s.p[6] = SPREG; s.p[7] = FPREG;
  for (int k = 0; k < 4; k++) { s.i[k] = IREG (k); s.m[k] = MREG (k); }
  n_events[cause]++;
  u32 pc = start & ~1u;
  for (int d = 1; d <= depth; d++) {
    if (!mem_ptr (pc) || !mem_ptr (pc + 6)) return;
    n_insns_walked++;
    u16 w0 = mem_read16 (pc), w1, w2, w3;
    int br = 0, len;
    u32 tgt = 0;
    if ((w0 & 0xc000) != 0xc000) { len = 2; slot16 (&s, w0, pc, at, cause, d, &br, &tgt); }
    else if ((w0 & 0xf800) == 0xd800) {               /* Blackfin+ 8-byte forms */
      w1 = mem_read16 (pc + 2); w2 = mem_read16 (pc + 4); w3 = mem_read16 (pc + 6);
      u32 imm = (u32) w1 << 16 | w2;
      len = 8;
      if ((w0 & 0xff00) == 0xda00 && w3 == 0) { int grp = (w0 >> 3) & 0x1f, reg = w0 & 7;
        if (grp == 1) s.p[reg] = imm; else if (grp == 2) { if (reg < 4) s.i[reg] = imm; else s.m[reg - 4] = imm; } }
      else if (w0 == 0xd800 && (w3 & ~0x0e47) == 0 && !((w3 >> 9) & 1)) issue (imm, pc, at, cause, d);
    } else {
      w1 = mem_read16 (pc + 2);
      int multi = (w0 & 0x0800) && (w0 & 0xe800) != 0xe800;
      len = multi ? 8 : 4;
      if ((w0 & 0xFC00) == 0xE400) {                  /* LDSTidxI: [P + imm16] */
        int ptr = (w0 >> 3) & 7, sz = (w0 >> 6) & 3, W = (w0 >> 9) & 1;
        if (!W && sz != 3) issue (s.p[ptr] + (sx (w1, 16) << (sz == 0 ? 2 : sz == 1 ? 1 : 0)), pc, at, cause, d);
      } else if ((w0 & 0xFE00) == 0xE200) { br = 1; tgt = pc + (sx ((u32) (w0 & 0xff) << 16 | w1, 24) << 1); }   /* JUMP.L / CALL */
      if (multi) {
        int b2 = 0; u32 t2;
        w2 = mem_read16 (pc + 4); w3 = mem_read16 (pc + 6);
        if (w2) slot16 (&s, w2, pc + 4, at, cause, d, &b2, &t2);
        if (w3) slot16 (&s, w3, pc + 6, at, cause, d, &b2, &t2);
      }
    }
    if (br == 2) return;
    u32 next = br == 1 ? tgt : pc + len;
    if (!br) for (int i = 1; i >= 0; i--) if (LCREG (i) > 1 && pc == LBREG (i)) { next = LTREG (i); break; }
    pc = next;
  }
}

/* the hooks: src/timing_cpu.c (a branch mispredicted, a loop's last pass) and src/emu.c (an interrupt taken) */
void spec_branch (u32 at, u32 wrong) { walk (wrong, at, C_BRANCH); }
void spec_target (u32 at, u32 wrong) { if (spec_tdepth) walk (wrong, at, C_TARGET); }
void spec_step (u32 pc)
{
  for (int i = 1; i >= 0; i--)
    if (LCREG (i) == 1 && pc == LBREG (i)) { walk (LTREG (i), pc, C_LOOP); return; }
}
void spec_irq (int ivg, u32 oldpc) { walk (oldpc, oldpc, ivg == 3 ? C_EXC : C_IRQ); }

void spec_init (void)
{
  if (!spec_on) return;
  if (!tm_cpu) { fprintf (stderr, "--spec-hang / --spec-count need the cycle model: add --timing unit\n"); exit (2); }
  if (spec_on == 1) dtimes = malloc (sizeof (u64) * DT);
  LOG ("spec: the wrong-path model is on (%s; depth %d, after a wrong target %d; dead regions:%s%s%s; --spec-fault %s): a model of ADI's SC58x anomalies 20000018 and 20000083, not the silicon\n",
       spec_on == 2 ? "hang" : "count only", spec_depth, spec_tdepth, dead_mask >> R_SPI2 & 1 ? " spi2" : "", dead_mask >> R_SMC0 & 1 ? " smc0" : "",
       dead_mask >> R_OTP & 1 ? " otp" : "", spec_fault ? "on" : "off");
}

static int rpc_cmp (const void *x, const void *y)
{
  const struct rp *a = x, *b = y;
  return a->n < b->n ? 1 : a->n > b->n ? -1 : 0;
}
void spec_report (void)
{
  if (!spec_on) return;
  double t = (double) emu_time / CCLK_HZ;
  LOG ("spec: report over %.3f s of the unit's time: %llu instructions walked on wrong paths\n", t, (unsigned long long) n_insns_walked);
  for (int c = 0; c < C_N; c++) {
    LOG ("spec: %-20s %12llu flushes;", cname[c], (unsigned long long) n_events[c]);
    for (int r = 0; r < R_N; r++) if (n_fetch[c][r]) LOG (" %s %llu;", rname[r], (unsigned long long) n_fetch[c][r]);
    LOG ("\n");
  }
  for (int r = 0; r < R_N; r++) {
    u64 n = 0;
    for (int c = 0; c < C_N; c++) n += n_fetch[c][r];
    if (n) LOG ("spec: region %-26s %12llu wrong-path loads%s, first at %.6f s by %08x %s (address %08x)\n", rname[r], (unsigned long long) n,
                (dead_mask >> r & 1) ? " (NOTHING ANSWERS)" : "", (double) first_t[r] / CCLK_HZ, first_pc[r], emu_sym (first_pc[r]), first_a[r]);
  }
  LOG ("spec: dead-region loads %llu (%.3f a minute), cancelled unmapped loads %llu (%llu of them in the first 64 KiB)\n", (unsigned long long) n_dead_cnt,
       t > 0 ? n_dead_cnt / t * 60 : 0, (unsigned long long) n_miss_cnt, (unsigned long long) n_null);
  if (ndt > 1) {
    double gmax = 0;
    for (u32 k = 1; k < ndt; k++) { double g = (double) (dtimes[k] - dtimes[k - 1]) / CCLK_HZ; if (g > gmax) gmax = g; }
    LOG ("spec: dead-region loads: first %.3f s, last %.3f s, mean interval %.3f s, longest gap %.3f s\n", (double) dtimes[0] / CCLK_HZ,
         (double) dtimes[ndt - 1] / CCLK_HZ, (double) (dtimes[ndt - 1] - dtimes[0]) / CCLK_HZ / (ndt - 1), gmax);
  }
  qsort (rpc, nrpc, sizeof rpc[0], rpc_cmp);
  for (int k = 0; k < nrpc && k < 80; k++)
    LOG ("spec: risky %08x %-40s %10llu loads, %-26s %-20s flushed at %08x, e.g. %08x, %.3f..%.3f s\n", rpc[k].pc, emu_sym (rpc[k].pc),
         (unsigned long long) rpc[k].n, rname[rpc[k].reg], cname[rpc[k].cause], rpc[k].at, rpc[k].a, (double) rpc[k].t0 / CCLK_HZ, (double) rpc[k].t1 / CCLK_HZ);
  qsort (mpc, nmpc, sizeof mpc[0], rpc_cmp);
  for (int k = 0; k < nmpc && k < 40; k++)
    LOG ("spec: cancelled %08x %-40s %10llu loads, %-26s %-20s flushed at %08x, e.g. %08x, %.3f..%.3f s\n", mpc[k].pc, emu_sym (mpc[k].pc),
         (unsigned long long) mpc[k].n, rname[mpc[k].reg], cname[mpc[k].cause], mpc[k].at, mpc[k].a, (double) mpc[k].t0 / CCLK_HZ, (double) mpc[k].t1 / CCLK_HZ);
  if (spec_on == 2) LOG ("spec-hang: %s\n", spec_froze ? "the core FROZE (above)" : spec_hung ? "the port hung but no transfer was asked before the end" : "no hang");
}
