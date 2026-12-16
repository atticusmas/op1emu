/* open-field emulator: self-tests of the core and of the boot ROM's library.
 *
 *   op1emu --self-test mult            the 32 x 32 multiplies (dsp32mult, op1 = 1) against a model written from the
 *                                      ADSP-BF70x Blackfin+ Programming Reference (rev 1.0), apart from the core's code
 *   op1emu --self-test slots [N]       a slot's half-register load beside another write of the same register, and
 *                                      the firmware's pipelined loop built on it, through every engine
 *   op1emu --self-test isa [N]         some forms of the instruction set (results and ASTAT) against models written
 *                                      from the same reference, apart from the core's code, through the plain
 *                                      decoder, the decoded cache and the block engine
 *   op1emu --rom-compare ROM [N]       each function of src/rom.c against the boot ROM's own code (the owner's capture
 *                                      of it, unit/capture/<date>/memory/rom.bin), N random inputs a function plus the
 *                                      edge cases; prints each function's mismatches
 *
 * Nothing of the ROM is in this file: the ROM's code is run from the user's own file, and only its results are
 * compared.
 */
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "emu.h"

int emu_call (u32 fn, u32 ret, u64 max);
int rom_hle_call (u32 addr);
const char *rom_hle_name (u32 addr);
int rom_map_file (const char *path);

typedef __int128 i128;

/* ------------------------------------------------------------------ random numbers (xorshift, fixed seed) */

static u64 rng = 0x9e3779b97f4a7c15ull;
static u32 rnd32 (void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return (u32) (rng >> 16); }

/* ------------------------------------------------------------------ the 32 x 32 multiplies */

/* The model. Modes (the reference's M32MMOD tables): bit 3 M (mixed: the first operand signed, the second
   unsigned); 0 default (signed fraction), 1 T, 2 IS, 3 IS,NS, 4 FU, 5 TFU, 6 IU, 7 IU,NS.
   - a signed fraction that is not mixed is shifted left by one ("MAC Operation"); 0x80000000 * 0x80000000 is then
     2^63, which only a register result saturates (to 2^63 - 1; the firmware's own DSP self-test, fract_test.cpp:628,
     wants 2^63 in A1:0);
   - a 32-bit result of a fraction is the high word, rounded at bit 31 (RND_MOD 0: to even, 1: up) or truncated
     (T, TFU), saturated to the format; of an integer, saturated to 32 bits, or the low word with NS;
   - A1:0 is 72 bits, saturated to the format (signed or mixed: -2^71 .. 2^71 - 1, unsigned: 0 .. 2^72 - 1), but in
     the NS modes (IS,NS, IU,NS) it wraps at 72 bits: a unit's answer (2026-12-01, a known-answer pack: one case,
     A1:0 += in IS,NS; IU,NS and A1:0 =, -= take the same rule, not run there), where this model saturated it
     before;
   - a pair takes the 64 bits (from a multiply: the product; from A1:0: saturated to 64 bits, the low 64 with NS:
     inferred, the reference does not spell out the 64-bit case). */
static int m_signed (int mode) { return mode < 4; }
static int m_frac (int mode) { return mode == 0 || mode == 1 || mode == 4 || mode == 5; }
static i128 m_prod (int mmod, u32 x, u32 y, int reg_result)
{
  int m = mmod >> 3, mode = mmod & 7;
  i128 a = m_signed (mode) ? (i128) (int32_t) x : (i128) x;
  i128 b = m_signed (mode) && !m ? (i128) (int32_t) y : (i128) y;
  i128 p = a * b;
  if (m_frac (mode) && m_signed (mode) && !m) {
    p *= 2;
    if (reg_result && p == ((i128) 1 << 63)) p = ((i128) 1 << 63) - 1;
  }
  return p;
}
static i128 m_clamp (i128 v, i128 lo, i128 hi) { return v < lo ? lo : v > hi ? hi : v; }
static u32 m_to32 (int mmod, i128 v, int rnd_mod)
{
  int m = mmod >> 3, mode = mmod & 7, sgn = m_signed (mode) || m;
  if (m_frac (mode)) {
    i128 q = v >> 32, r = v - (q << 32);
    if (!(mode == 1 || mode == 5)) {
      if (r > 0x80000000ll || (r == 0x80000000ll && (rnd_mod || (q & 1)))) q++;
    }
    return (u32) (sgn ? m_clamp (q, -((i128) 1 << 31), ((i128) 1 << 31) - 1) : m_clamp (q, 0, 0xffffffffll));
  }
  if (mode == 3 || mode == 7) return (u32) v;
  return (u32) (sgn ? m_clamp (v, -((i128) 1 << 31), ((i128) 1 << 31) - 1) : m_clamp (v, 0, 0xffffffffll));
}
static u64 m_to64 (int mmod, i128 v)
{
  int m = mmod >> 3, mode = mmod & 7, sgn = m_signed (mode) || m;
  if (mode == 3 || mode == 7) return (u64) v;
  return (u64) (sgn ? m_clamp (v, -((i128) 1 << 63), ((i128) 1 << 63) - 1) : m_clamp (v, 0, ((i128) 1 << 64) - 1));
}

static int selftest_mult (void)
{
  static const u32 edge[] = { 0, 1, 2, 3, 0x7fffffff, 0x80000000, 0x80000001, 0xffffffff, 0xfffffffe, 0x40000000,
                              0xc0000000, 0x00010000, 0x0000ffff, 0x92492493, 0x55555555, 0xaaaaaaaa, 0x12345678,
                              0x7ffffffe, 0x3fffffff, 0xbfffffff };
  enum { NE = sizeof edge / sizeof edge[0], NV = NE + 12 };
  u32 val[NV];
  for (int i = 0; i < NE; i++) val[i] = edge[i];
  for (int i = NE; i < NV; i++) val[i] = rnd32 ();
  /* A1:0 before (A1.X, A1.W, A0.W) */
  static const u32 accs[][3] = { { 0, 0, 0 }, { 0, 0x12345678, 0x9abcdef0 }, { 0xff, 0xedcba987, 0x65432110 },
                                 { 0x7f, 0xffffffff, 0xfffffff0 }, { 0x80, 0, 0x10 }, { 0xff, 0xffffffff, 0xfffffff0 },
                                 { 0x00, 0x80000000, 0 } };
  static const int modes[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };
  u64 cases = 0, bad = 0;
  int shown = 0;
  u32 pc = 0x80000000;
  for (unsigned mi = 0; mi < sizeof modes / sizeof modes[0]; mi++)
  for (int MM = 0; MM < 2; MM++)
  for (int P = 0; P < 2; P++)
  for (int op0 = 0; op0 < 4; op0++)
  for (int w0 = 0; w0 < 2; w0++) {
    int mmod = modes[mi];
    if (MM && (op0 || !w0)) continue;                  /* Mult32: OP0 00, W0 1 */
    if (!MM && op0 == 3 && !w0) continue;              /* nothing to do */
    for (int dst = 0; dst < 8; dst += 3)
    for (int i = 0; i < NV; i++)
    for (int j = 0; j < NV; j++)
    for (unsigned k = 0; k < (MM ? 1 : sizeof accs / sizeof accs[0]); k++)
    for (int rm = 0; rm < 2; rm++) {
      int src0 = 1, src1 = 6;
      u32 x = val[i], y = val[j];
      memset (&cpu->state, 0, sizeof cpu->state);
      for (int r = 0; r < 8; r++) DREG (r) = 0x11110000u * (r + 1) + r;
      DREG (src0) = x; DREG (src1) = y;
      AXREG (1) = accs[k][0]; AWREG (1) = accs[k][1]; AWREG (0) = accs[k][2]; AXREG (0) = 0x5a;
      ASTATREG (rnd_mod) = rm;
      cec.ipend = IVG15_B;
      u16 w[2] = { (u16) (0xc200 | mmod << 5 | MM << 4 | P << 3 | 1), (u16) (w0 << 13 | op0 << 11 | dst << 6 | src0 << 3 | src1) };
      mem_write16 (pc, w[0]); mem_write16 (pc + 2, w[1]); mem_write16 (pc + 4, 0); mem_write16 (pc + 6, 0);
      PCREG = pc;
      interp_insn_bfin (cpu, pc);
      /* the model */
      u32 er[8]; for (int r = 0; r < 8; r++) er[r] = 0x11110000u * (r + 1) + r;
      er[src0] = x; er[src1] = y;
      int sgn = m_signed (mmod & 7) || (mmod >> 3);
      i128 acc = ((i128) (sgn ? (i128) (int8_t) accs[k][0] : (i128) (u8) accs[k][0]) << 64) | ((i128) accs[k][1] << 32) | accs[k][2];
      u32 eax0 = 0x5a;
      if (MM) {
        i128 p = m_prod (mmod, x, y, 1);
        if (P) { er[dst & ~1] = (u32) (u64) p; er[dst | 1] = (u32) ((u64) p >> 32); }
        else er[dst] = m_to32 (mmod, p, rm);
      } else {
        if (op0 != 3) {
          i128 p = m_prod (mmod, x, y, 0);
          acc = op0 == 0 ? p : op0 == 1 ? acc + p : acc - p;
          if ((mmod & 7) == 3 || (mmod & 7) == 7)       /* NS: wraps at 72 bits */
            acc = sgn ? (i128) ((unsigned __int128) acc << 56) >> 56 : acc & (((i128) 1 << 72) - 1);
          else
            acc = sgn ? m_clamp (acc, -((i128) 1 << 71), ((i128) 1 << 71) - 1) : m_clamp (acc, 0, ((i128) 1 << 72) - 1);
          eax0 = 0;
        }
        if (w0 && P) { u64 v = m_to64 (mmod, acc); er[dst & ~1] = (u32) v; er[dst | 1] = (u32) (v >> 32); }
        else if (w0) er[dst] = m_to32 (mmod, acc, rm);
      }
      u32 eaw0 = (u32) acc, eaw1 = (u32) (acc >> 32), eax1 = (u32) (acc >> 64) & 0xff;
      if (MM) { eaw0 = accs[k][2]; eaw1 = accs[k][1]; eax1 = accs[k][0]; }
      int ok = 1;
      for (int r = 0; r < 8; r++) if (DREG (r) != er[r]) ok = 0;
      if (AWREG (0) != eaw0 || AWREG (1) != eaw1 || (AXREG (1) & 0xff) != eax1 || (AXREG (0) & 0xff) != eax0) ok = 0;
      cases++;
      if (!ok) {
        bad++;
        static int seen_form[16][2][2][4][2];
        if (!seen_form[mmod][MM][P][op0][w0]++ && shown++ < 40) {
          printf ("mult32 mismatch: %04x %04x mmod %d MM %d P %d op0 %d w0 %d dst %d x %08x y %08x acc %02x:%08x:%08x rnd %d\n",
                  w[0], w[1], mmod, MM, P, op0, w0, dst, x, y, accs[k][0], accs[k][1], accs[k][2], rm);
          for (int r = 0; r < 8; r++) if (DREG (r) != er[r]) printf ("   R%d core %08x model %08x\n", r, DREG (r), er[r]);
          printf ("   A1:0 core %02x:%08x:%08x model %02x:%08x:%08x  A0.X core %02x model %02x\n", AXREG (1) & 0xff,
                  AWREG (1), AWREG (0), eax1, eaw1, eaw0, AXREG (0) & 0xff, eax0);
        }
      }
    }
  }
  printf ("mult32: %llu cases, %llu mismatches\n", (unsigned long long) cases, (unsigned long long) bad);
  return bad != 0;
}

/* ------------------------------------------------------------------ the boot ROM's library against rom.c */

enum kind { K_F1, K_F2, K_FCMP, K_I2F, K_U2F, K_F2I, K_F2FR, K_FR16, K_F2D, K_U64F, K_DIV, K_DIVMOD, K_DIV64, K_MUL64,
            K_SHR64, K_FPTR, K_MEMCPY, K_MEMSET, K_MEMCHR, K_MEMCMP, K_STRCMP, K_STRNCMP, K_STRCPY, K_STRNCPY,
            K_STRCHR, K_STRCAT, K_STRSTR, K_STRPBRK, K_SWITCH, K_FDTEST, K_FDSCALE, K_FDNORM, K_ATOMIC8, K_TANFR,
            K_SKIP };
/* the domain random float inputs are drawn from */
enum dom { D_ANY, D_POS, D_UNIT, D_TRIG, D_EXP, D_SMALLINT };
struct fspec { u32 addr; enum kind kind; enum dom dom; };
static const struct fspec specs[] = {
  { 0x040218e2, K_F2, D_ANY }, { 0x040218e0, K_F2, D_ANY }, { 0x04021ac0, K_F2, D_ANY }, { 0x040219e4, K_F2, D_ANY },
  { 0x04021854, K_I2F }, { 0x040218a0, K_U2F }, { 0x04020fd8, K_F2I }, { 0x0402101c, K_F2I },
  { 0x04021310, K_F2FR }, { 0x040212cc, K_F2FR }, { 0x04021bdc, K_FR16 },
  { 0x040217d0, K_FCMP, D_ANY }, { 0x040217fc, K_FCMP, D_ANY },
  { 0x0401a450, K_F1, D_POS }, { 0x0401a76c, K_F1, D_POS }, { 0x04016a40, K_F1, D_EXP }, { 0x04015188, K_F1, D_TRIG },
  { 0x0401cfb8, K_F1, D_TRIG }, { 0x0401d7e0, K_F1, D_POS }, { 0x04017760, K_F2, D_ANY }, { 0x0401adec, K_FPTR, D_ANY },
  { 0x04010d54, K_F1, D_UNIT }, { 0x040175a4, K_F1, D_ANY }, { 0x04011354, K_F2, D_ANY }, { 0x04017868, K_FPTR, D_ANY },
  { 0x04020f84, K_F2D }, { 0x0402173c, K_U64F },
  { 0x0402058c, K_DIV }, { 0x04020610, K_DIV }, { 0x0402279c, K_DIV }, { 0x0402287c, K_DIV },
  { 0x04020b84, K_DIVMOD }, { 0x04020a70, K_DIVMOD }, { 0x04020b22, K_DIV64 }, { 0x04020c02, K_DIV64 },
  { 0x04022340, K_SHR64 }, { 0x040224a2, K_MUL64 },
  { 0x04020218, K_MEMCPY }, { 0x04022ea8, K_MEMSET }, { 0x04023048, K_MEMCHR }, { 0x04023068, K_MEMCMP },
  { 0x040231b4, K_STRCMP }, { 0x040232b4, K_STRNCMP }, { 0x04023238, K_STRCPY }, { 0x040232e4, K_STRNCPY },
  { 0x0402319c, K_STRCHR }, { 0x04023384, K_STRCHR }, { 0x04023174, K_STRCAT }, { 0x040233c4, K_STRSTR },
  { 0x04023364, K_STRPBRK }, { 0x040201c4, K_MEMCPY }, { 0x04022a84, K_SWITCH },
  { 0x04000054, K_SKIP }, { 0x04000048, K_SKIP },
  { 0x0401d8e4, K_TANFR }, { 0x04022e6c, K_FDTEST }, { 0x04023434, K_FDSCALE }, { 0x04023564, K_FDNORM },
  { 0x040230c4, K_MEMCPY },
};

#define T_BUF 0x8fe00000u     /* the test's memory: 64 KiB of buffers */
#define T_STACK 0x8ff00000u   /* its stack, growing down */
#define T_RET 0x8ff80000u     /* the return address a call is given */
#define T_SW 0x8ff90000u      /* switch targets */
static u8 buf0[0x10000];

static const u32 fedge[] = { 0x00000000, 0x80000000, 0x00000001, 0x80000001, 0x007fffff, 0x807fffff, 0x00800000,
  0x80800000, 0x3f800000, 0xbf800000, 0x3f000000, 0x40000000, 0x40400000, 0x3fc00000, 0x40490fdb, 0xc0490fdb,
  0x3fc90fdb, 0x7f7fffff, 0xff7fffff, 0x7f800000, 0xff800000, 0x7fc00000, 0x7f800001, 0xffc00000, 0x7fffffff,
  0x4b000000, 0x4b7fffff, 0x4f000000, 0x4f800000, 0xcf000000, 0xcf000001, 0x3effffff, 0x3f000001, 0x0dabcdef,
  0x7e000000, 0x00400000, 0x3f7fffff, 0x3f800001, 0x46fffe00, 0x47000000, 0xc7000000, 0x42c80000, 0x461c4000,
  0x5f000000, 0xdf000000, 0x5f800000, 0x3e800000, 0xbe800000 };
#define NFE (sizeof fedge / sizeof fedge[0])
static const u32 iedge[] = { 0, 1, 2, 3, 7, 10, 28, 0x7fffffff, 0x80000000, 0x80000001, 0xffffffff, 0xfffffffe,
  0xfffffff6, 0x00010000, 0x0000ffff, 0x00ffffff, 0x01000000, 0x01000001, 0x12345678, 0xedcba988, 0x3b9aca00,
  0x00800001, 0x7fffff80, 0x55555555 };
#define NIE (sizeof iedge / sizeof iedge[0])

static float f_rand (enum dom d)
{
  u32 r = rnd32 ();
  float u = (float) (r >> 8) / 16777216.0f;     /* [0, 1) */
  switch (d) {
  case D_POS: return ldexpf (0.5f + u / 2, (int) (rnd32 () % 80) - 40);
  case D_UNIT: return 2 * u - 1;
  case D_TRIG: { int s = rnd32 () % 4; float k = s == 0 ? 4 : s == 1 ? 40 : s == 2 ? 4000 : 400000; return (2 * u - 1) * k; }
  case D_EXP: return (2 * u - 1) * 100;
  case D_SMALLINT: return (float) (int) ((2 * u - 1) * 100000);
  default: {
    int s = rnd32 () % 3;
    if (s == 0) { u32 w = rnd32 (); float f; memcpy (&f, &w, 4); return f; }            /* any bits */
    float m = (rnd32 () & 1 ? -1 : 1) * (0.5f + u / 2);
    return ldexpf (m, s == 1 ? (int) (rnd32 () % 60) - 30 : (int) (rnd32 () % 250) - 125);
  }
  }
}
static u32 fw (float f) { u32 w; memcpy (&w, &f, 4); return w; }
static float wf (u32 w) { float f; memcpy (&f, &w, 4); return f; }

/* the state a call starts from: the same for both sides */
struct call { u32 r[8], p[6]; u8 mem[0x10000]; };
struct result { u32 r0, r1, cc, pc; int status; u32 memhash; u32 out[4]; };
static struct call cs;

static void state_load (void)
{
  memset (&cpu->state, 0, sizeof cpu->state);
  for (int i = 0; i < 8; i++) DREG (i) = cs.r[i];
  for (int i = 0; i < 6; i++) PREG (i) = cs.p[i];
  SPREG = T_STACK; FPREG = T_STACK;
  cec.ipend = IVG15_B; cec.imask = 0;
  mem_write_buf (T_BUF, cs.mem, sizeof cs.mem);
}
static u32 mem_hash (void)
{
  u32 h = 2166136261u;
  mem_read_buf (T_BUF, buf0, sizeof buf0);
  for (u32 i = 0; i < sizeof buf0; i++) h = (h ^ buf0[i]) * 16777619u;
  return h;
}
static void result_take (struct result *r, int status)
{
  r->r0 = DREG (0); r->r1 = DREG (1); r->cc = CCREG; r->pc = PCREG; r->status = status;
  r->memhash = mem_hash ();
  for (int i = 0; i < 4; i++) r->out[i] = mem_read32 (T_BUF + 4 * i);
}
static void run_hle (u32 addr, struct result *r)
{
  state_load ();
  RETSREG = T_RET; PCREG = addr;
  rom_hle_call (addr);
  result_take (r, 0);
}
static void run_rom (u32 addr, struct result *r)
{
  state_load ();
  int st = emu_call (addr, T_RET, 2000000);
  result_take (r, st);
}

/* the inputs of one call, by kind: n = the case number (the edge cases first) */
static int setup (const struct fspec *s, int n, int nrand)
{
  memset (&cs, 0, sizeof cs);
  for (int i = 0; i < 8; i++) cs.r[i] = 0xdead0000 + i;
  for (int i = 0; i < 6; i++) cs.p[i] = 0xbeef0000 + i;
  for (u32 i = 0; i < sizeof cs.mem; i++) cs.mem[i] = (u8) (i * 7 + 3);
  int edge2 = NFE * NFE, edge1 = NFE, iedge2 = NIE * NIE;
  switch (s->kind) {
  case K_F1:
    if (n < edge1) cs.r[0] = fedge[n]; else if (n < edge1 + nrand) cs.r[0] = fw (f_rand (s->dom)); else return 0;
    return 1;
  case K_F2: case K_FCMP:
    if (n < edge2) { cs.r[0] = fedge[n / NFE]; cs.r[1] = fedge[n % NFE]; }
    else if (n < edge2 + nrand) { cs.r[0] = fw (f_rand (s->dom)); cs.r[1] = fw (n & 1 ? f_rand (s->dom) : f_rand (D_ANY)); }
    else return 0;
    return 1;
  case K_I2F: case K_U2F:
    if (n < (int) NIE) cs.r[0] = iedge[n];
    else if (n < (int) NIE + nrand) { u32 x = rnd32 (); cs.r[0] = n & 1 ? x : x >> (rnd32 () % 32); }
    else return 0;
    return 1;
  case K_F2I: case K_F2FR: case K_F2D:
    if (n < edge1) cs.r[0] = fedge[n];
    else if (n < edge1 + nrand) cs.r[0] = fw (n & 1 ? f_rand (D_ANY) : f_rand (D_SMALLINT) / (n & 2 ? 1 : 65536.0f));
    else return 0;
    return 1;
  case K_FR16: case K_TANFR:
    if (n < (int) NIE) cs.r[0] = iedge[n];
    else if (n < (int) NIE + nrand) cs.r[0] = rnd32 ();
    else return 0;
    if (s->kind == K_FR16 && (n & 1)) cs.r[0] = (u32) (int) (short) cs.r[0];
    return 1;
  case K_U64F:
    if (n < iedge2) { cs.r[0] = iedge[n / NIE]; cs.r[1] = iedge[n % NIE]; }
    else if (n < iedge2 + nrand) { cs.r[0] = rnd32 (); cs.r[1] = rnd32 () >> (rnd32 () % 33 & 31); }
    else return 0;
    return 1;
  case K_DIV: case K_DIVMOD:
    if (n < iedge2) { cs.r[0] = iedge[n / NIE]; cs.r[1] = iedge[n % NIE]; }
    else if (n < iedge2 + nrand) { cs.r[0] = rnd32 () >> (rnd32 () % 32); cs.r[1] = rnd32 () >> (rnd32 () % 32); if (n & 1) cs.r[0] = -cs.r[0]; if (n & 2) cs.r[1] = -cs.r[1]; }
    else return 0;
    return 1;
  case K_DIV64: case K_MUL64:
    if (n < iedge2) { cs.r[0] = iedge[n / NIE]; cs.r[1] = iedge[(n / NIE + 3) % NIE]; cs.r[2] = iedge[n % NIE]; cs.r[3] = n & 1 ? 0 : iedge[(n + 5) % NIE]; }
    else if (n < iedge2 + nrand) { for (int i = 0; i < 4; i++) cs.r[i] = rnd32 (); if (n & 1) cs.r[3] = 0; if (n & 2) cs.r[1] = 0; if (n & 4) cs.r[2] >>= rnd32 () % 32; }
    else return 0;
    return 1;
  case K_SHR64:
    if (n < 64 * 3) { cs.r[0] = 0x89abcdef; cs.r[1] = n < 64 ? 0x01234567 : n < 128 ? 0xfedcba98 : 0x80000000; cs.r[2] = n % 64; }
    else if (n < 64 * 3 + nrand) { cs.r[0] = rnd32 (); cs.r[1] = rnd32 (); cs.r[2] = rnd32 () % 70; }
    else return 0;
    return 1;
  case K_FPTR:
    if (n < edge1) cs.r[0] = fedge[n]; else if (n < edge1 + nrand) cs.r[0] = fw (f_rand (s->dom)); else return 0;
    cs.r[1] = T_BUF;
    return 1;
  case K_MEMCPY: case K_MEMSET: case K_MEMCHR: case K_MEMCMP: {
    if (n >= 200 + nrand / 10) return 0;
    u32 len = n < 200 ? n % 70 : rnd32 () % 600;
    u32 a = T_BUF + 0x100 + rnd32 () % 64, b = T_BUF + 0x2000 + rnd32 () % 64;
    if (s->kind == K_MEMCPY && (n % 5) == 4) b = a + (rnd32 () % 40) - 20;         /* overlapping */
    for (u32 i = 0; i < 0x1000; i++) cs.mem[0x2000 + i] = cs.mem[0x100 + i] = (u8) (rnd32 () % 4 ? rnd32 () : 0);
    if (s->kind == K_MEMCMP && len && (n & 1)) cs.mem[b - T_BUF + rnd32 () % len] ^= 1 + rnd32 () % 255;
    if (s->kind == K_MEMCMP && len && (n & 3) == 2) cs.mem[b - T_BUF + len - 1] = 0x80;
    cs.r[0] = a; cs.r[1] = s->kind == K_MEMCPY || s->kind == K_MEMCMP ? b : (n & 1 ? rnd32 () : rnd32 () & 0xff); cs.r[2] = len;
    if (s->kind == K_MEMCHR && len) cs.r[1] = cs.mem[a - T_BUF + rnd32 () % len] | (n & 2 ? 0x100 : 0);
    return 1;
  }
  case K_STRCMP: case K_STRNCMP: case K_STRCPY: case K_STRNCPY: case K_STRCHR: case K_STRCAT: case K_STRSTR: case K_STRPBRK: {
    if (n >= 300 + nrand / 10) return 0;
    u32 la = rnd32 () % 40, lb = rnd32 () % 40;
    u32 a = T_BUF + 0x100 + rnd32 () % 16, b = T_BUF + 0x2000 + rnd32 () % 16;
    for (u32 i = 0; i < la; i++) cs.mem[a - T_BUF + i] = (u8) (1 + rnd32 () % (n & 1 ? 255 : 4));
    cs.mem[a - T_BUF + la] = 0;
    if (n & 2) { lb = la; memcpy (&cs.mem[b - T_BUF], &cs.mem[a - T_BUF], la + 1); if (la && (n & 4)) cs.mem[b - T_BUF + rnd32 () % la] ^= 0x81; }
    else { for (u32 i = 0; i < lb; i++) cs.mem[b - T_BUF + i] = (u8) (1 + rnd32 () % (n & 1 ? 255 : 4)); cs.mem[b - T_BUF + lb] = 0; }
    if (s->kind == K_STRSTR && la > 4 && (n & 8)) { u32 o = rnd32 () % (la - 3), l = 1 + rnd32 () % 3; memcpy (&cs.mem[b - T_BUF], &cs.mem[a - T_BUF + o], l); cs.mem[b - T_BUF + l] = 0; }
    if (s->kind == K_STRPBRK && (n & 8)) { lb = 1 + rnd32 () % 4; cs.mem[b - T_BUF + lb] = 0; }
    cs.r[0] = a; cs.r[1] = b; cs.r[2] = rnd32 () % 50;
    if (s->kind == K_STRCPY || s->kind == K_STRNCPY) { cs.r[0] = b; cs.r[1] = a; }
    if (s->kind == K_STRCHR) cs.r[1] = la && (n & 1) ? cs.mem[a - T_BUF + rnd32 () % la] : (n & 2 ? 0 : rnd32 ());
    return 1;
  }
  case K_SWITCH: {
    if (n >= 200) return 0;
    u32 t = T_BUF + 0x400, cnt = 1 + n % 12;
    cs.mem[0x400] = cnt; cs.mem[0x401] = cs.mem[0x402] = cs.mem[0x403] = 0;
    u32 vs[12]; for (u32 i = 0; i < cnt; i++) vs[i] = i * 3 + n % 3 - (n & 4 ? 20 : 0);
    for (u32 i = 0; i < cnt; i++) for (u32 j = i + 1; j < cnt; j++) if (vs[j] < vs[i]) { u32 t = vs[i]; vs[i] = vs[j]; vs[j] = t; }
    for (u32 i = 0; i < cnt; i++) memcpy (&cs.mem[0x404 + 4 * i], &vs[i], 4);   /* ascending as unsigned numbers: the ROM's search expects it */
    u32 def = T_SW; memcpy (&cs.mem[0x404 + 4 * cnt], &def, 4);
    for (u32 i = 0; i < cnt; i++) { u32 v = T_SW + 0x10 * (i + 1); memcpy (&cs.mem[0x408 + 4 * cnt + 4 * i], &v, 4); }
    cs.p[0] = t; cs.r[0] = (u32) ((int) (n % 41) - 20);
    return 1;
  }
  case K_FDTEST: case K_FDSCALE: case K_FDNORM:
    if (n < edge1) { u32 w = fedge[n]; memcpy (&cs.mem[0], &w, 4); }
    else if (n < edge1 + nrand) { u32 w = n & 1 ? rnd32 () : fw (f_rand (D_ANY)); if (s->kind == K_FDNORM) w &= 0x807fffff; memcpy (&cs.mem[0], &w, 4); }
    else return 0;
    cs.r[0] = T_BUF; cs.r[1] = (u32) ((int) (rnd32 () % 80) - 40);
    if (n % 7 == 0) cs.r[1] = (u32) ((int) (rnd32 () % 600) - 300);
    return 1;
  case K_ATOMIC8:
    if (n >= 50) return 0;
    cs.r[0] = T_BUF + 0x40; cs.r[1] = T_BUF + 0x80; cs.r[2] = 5;
    return 1;
  default: return 0;
  }
}

/* what a function gives back, by kind, as text for the report */
static int outputs_differ (const struct fspec *s, struct result *h, struct result *r, int *nan_only)
{
  *nan_only = 0;
  if (r->status) return 1;
  switch (s->kind) {
  case K_FCMP: return h->cc != r->cc;
  case K_F2D: case K_U64F: case K_DIVMOD: case K_DIV64: case K_MUL64: case K_SHR64:
    if (s->kind == K_U64F) goto f32;
    return h->r0 != r->r0 || h->r1 != r->r1;
  case K_MEMCPY: case K_MEMSET: case K_MEMCHR: case K_MEMCMP: case K_STRCMP: case K_STRNCMP: case K_STRCPY:
  case K_STRNCPY: case K_STRCHR: case K_STRCAT: case K_STRSTR: case K_STRPBRK: case K_FDSCALE: case K_FDNORM:
  case K_ATOMIC8: case K_FPTR:
    if (s->kind == K_MEMCMP || s->kind == K_STRCMP || s->kind == K_STRNCMP)
      return ((int) h->r0 < 0) != ((int) r->r0 < 0) || (h->r0 == 0) != (r->r0 == 0) || h->memhash != r->memhash ? 1 : h->r0 != r->r0 ? 2 : 0;
    return h->r0 != r->r0 || h->memhash != r->memhash;
  case K_SWITCH: return h->pc != r->pc;
  case K_FDTEST: return h->r0 != r->r0;
  default:
  f32:
    if (h->r0 == r->r0) return 0;
    if (s->kind == K_F1 || s->kind == K_F2 || s->kind == K_I2F || s->kind == K_U2F || s->kind == K_FR16 || s->kind == K_U64F) {
      if (isnan (wf (h->r0)) && isnan (wf (r->r0))) { *nan_only = 1; return 1; }
    }
    return 1;
  }
}
static int fspecial (u32 w) { u32 e = (w >> 23) & 0xff; return e == 0 || e == 0xff; }   /* zero, denormal, Inf, NaN */
static int input_special (const struct fspec *s)
{
  switch (s->kind) {
  case K_F1: case K_F2I: case K_F2FR: case K_F2D: case K_FPTR: return fspecial (cs.r[0]);
  case K_F2: case K_FCMP: return fspecial (cs.r[0]) || fspecial (cs.r[1]);
  case K_DIV: case K_DIVMOD: return cs.r[1] == 0 || (cs.r[0] == 0x80000000 && cs.r[1] == 0xffffffff);
  case K_DIV64: return (cs.r[2] | cs.r[3]) == 0;
  case K_FDTEST: case K_FDSCALE: case K_FDNORM: { u32 w; memcpy (&w, cs.mem, 4); return fspecial (w); }
  default: return 0;
  }
}
static double ulps (u32 a, u32 b)
{
  float fa = wf (a), fb = wf (b);
  if (isnan (fa) || isnan (fb) || isinf (fa) || isinf (fb)) return 1e9;
  int32_t ia = (int32_t) a < 0 ? (int32_t) (0x80000000u - a) : (int32_t) a;
  int32_t ib = (int32_t) b < 0 ? (int32_t) (0x80000000u - b) : (int32_t) b;
  return fabs ((double) ia - (double) ib);
}

static int rom_compare (const char *rom, int nrand, const char *only)
{
  if (rom_map_file (rom)) return 2;
  int all_ok = 1;
  printf ("%-10s %-34s %7s %7s %7s  %s\n", "address", "rom.c's name", "cases", "differ", "NaNs", "worst / first differences");
  for (unsigned si = 0; si < sizeof specs / sizeof specs[0]; si++) {
    const struct fspec *s = &specs[si];
    if (only && strtoul (only, 0, 16) != s->addr) continue;
    if (s->kind == K_SKIP) { printf ("%08x %-34s  not compared (the ROM's OTP: the hardware, not modelled)\n", s->addr, rom_hle_name (s->addr)); continue; }
    int cases = 0, differ = 0, nans = 0, sign_only = 0, shown = 0, dspecial = 0, u1 = 0, u2 = 0, u3 = 0;
    double worst = 0;
    char ex[3][200] = { "", "", "" };
    for (int n = 0;; n++) {
      if (!setup (s, n, nrand)) break;
      struct result h, r;
      run_hle (s->addr, &h);
      run_rom (s->addr, &r);
      cases++;
      int nan_only;
      int d = outputs_differ (s, &h, &r, &nan_only);
      if (!d) continue;
      if (d == 2) { sign_only++; continue; }
      if (nan_only) {
        if (nans++ < 4 && getenv ("NANSHOW"))
          printf ("      NaN: in %08x %08x: rom.c %08x, ROM %08x\n", cs.r[0], cs.r[1], h.r0, r.r0);
        continue;
      }
      differ++;
      int sp = input_special (s);
      if (sp) dspecial++;
      if (!sp && (s->kind == K_F1 || s->kind == K_F2 || s->kind == K_FR16 || s->kind == K_I2F || s->kind == K_U2F || s->kind == K_FPTR)) {
        double u = ulps (h.r0, r.r0);
        if (u > worst) worst = u;
        if (u <= 1) u1++; else if (u <= 3) u2++; else u3++;
      }
      if (sp && shown >= 3) continue;
      if (shown < 3 && (!sp || shown < 1)) {
        snprintf (ex[shown], sizeof ex[0], "in %08x %08x %08x %08x: rom.c %08x %08x cc%d pc %08x, ROM %08x %08x cc%d pc %08x%s",
                  cs.r[0], cs.r[1], cs.r[2], cs.r[3], h.r0, h.r1, h.cc, h.pc, r.r0, r.r1, r.cc, r.pc,
                  r.status ? (r.status == 2 ? " (ROM ran on)" : " (ROM stopped)") : h.memhash != r.memhash ? " (memory differs)" : "");
        shown++;
      }
    }
    if (differ) all_ok = 0;
    printf ("%08x %-34s %7d %7d %7d", s->addr, rom_hle_name (s->addr), cases, differ, nans);
    if (sign_only) printf ("  (%d same sign, other value)", sign_only);
    if (dspecial) printf ("  special inputs %d", dspecial);
    if (u1 + u2 + u3) printf ("  ordinary: 1 ulp %d, 2-3 ulp %d, more %d (worst %.0f)", u1, u2, u3, worst);
    printf ("\n");
    for (int i = 0; i < shown; i++) printf ("      %s\n", ex[i]);
    fflush (stdout);
  }
  return !all_ok;
}

/* ------------------------------------------------------------------ CPLBs: a miss, a protection fault and a multiple
   hit raise what the hardware raises (src/emu.c, "CPLBs"), in user and supervisor mode, for loads, stores, fetches */
int emu_step_one (void);
void cplb_mode_sync (void);
static int selftest_cplb (void)
{
  int fails = 0;
  const u32 vec = 0x80001000, code = 0x80000000;
  cec.evt[3] = vec;
  /* data: D0 DDR 0x80000000 64 MiB all access; D1 0x84000000 64 MiB user read, supervisor write, no user write;
     D2 0x88000000 64 MiB all but DIRTY; instructions: I0 0x80000000 64 MiB; defaults: L1 open, system memory a miss */
  mmr_write (0x1fc00100, 4, 0x80000000); mmr_write (0x1fc00200, 4, 0x0008109d);
  mmr_write (0x1fc00104, 4, 0x84000000); mmr_write (0x1fc00204, 4, 0x00081095);
  mmr_write (0x1fc00108, 4, 0x88000000); mmr_write (0x1fc00208, 4, 0x0008101d);
  mmr_write (0x1fc01100, 4, 0x80000000); mmr_write (0x1fc01200, 4, 0x00081005);
  mmr_write (0x1fc00010, 4, 0xf00); mmr_write (0x1fc01010, 4, 0x300);
  mmr_write (0x1fc00004, 4, 0x207); mmr_write (0x1fc01004, 4, 0x207);
  struct { const char *what; int user, store; u32 addr; int cause; u32 entries; } t[] = {
    { "supervisor load, DDR covered", 0, 0, 0x80000100, 0, 0 },
    { "user load, read-only page", 1, 0, 0x84000100, 0, 0 },
    { "user store, read-only page: protection", 1, 1, 0x84000100, 0x23, 2 },
    { "supervisor store, read-only page for users", 0, 1, 0x84000100, 0, 0 },
    { "supervisor store, page not dirty: protection", 0, 1, 0x88000100, 0x23, 4 },
    { "load from L2, no entry: miss", 0, 0, 0x08000100, 0x26, 0 },
    { "user load from L1, the default", 1, 0, 0x11800010, 0, 0 },
    { "store to an MMR: not checked", 0, 1, 0x20001000, 0, 0 },
  };
  for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++) {
    memset (&cpu->state, 0, sizeof cpu->state);
    cec.ipend = t[i].user ? 0 : IVG15_B;
    cplb_mode_sync ();
    mem_write16 (code, t[i].store ? 0x9300 : 0x9100);   /* [P0] = R0 or R0 = [P0] */
    mem_write16 (code + 2, 0);
    PREG (0) = t[i].addr; DREG (0) = 0x12345678; PCREG = code;
    mmr_store_set (0x1fc0000c, 0);
    int ex = emu_step_one ();
    int cause = EXCAUSE;
    u32 fa = mmr_store_get (0x1fc0000c), st = mmr_store_get (0x1fc00008);
    int ok = t[i].cause ? ex && cause == t[i].cause && PCREG == vec && RETXREG == code && fa == t[i].addr
                          && (st & 0xffff) == t[i].entries && ((st >> 16) & 1) == t[i].store && ((st >> 17) & 1) == !t[i].user
                        : !ex && PCREG == code + 2;
    printf ("%s %-48s exception %d cause %02x pc %08x fault address %08x status %08x\n", ok ? "PASS" : "FAIL", t[i].what, ex,
            cause, PCREG, fa, st);
    fails += !ok;
  }
  /* a multiple hit: D3 a 1 MiB page inside D0 */
  mmr_write (0x1fc0010c, 4, 0x80000000); mmr_write (0x1fc0020c, 4, 0x0005109d);
  memset (&cpu->state, 0, sizeof cpu->state); cec.ipend = IVG15_B; cplb_mode_sync ();
  mem_write16 (code, 0x9100);       /* R0 = [P0] */
  PREG (0) = 0x80000100; PCREG = code;
  int ex = emu_step_one (), ok = ex && (EXCAUSE) == 0x27 && (mmr_store_get (0x1fc00008) & 0xffff) == 9;
  printf ("%s %-48s exception %d cause %02x status %08x\n", ok ? "PASS" : "FAIL", "load in two entries: multiple hit", ex,
          EXCAUSE, mmr_store_get (0x1fc00008));
  fails += !ok;
  mmr_write (0x1fc0020c, 4, 0);
  /* a fetch from L2: no instruction entry, a miss; in user mode from DDR: allowed (I0 has UREAD) */
  memset (&cpu->state, 0, sizeof cpu->state); cec.ipend = IVG15_B; cplb_mode_sync ();
  PCREG = 0x08000100;
  ex = emu_step_one ();
  ok = ex && (EXCAUSE) == 0x2c && mmr_store_get (0x1fc0100c) == 0x08000100 && PCREG == vec;
  printf ("%s %-48s exception %d cause %02x fault address %08x\n", ok ? "PASS" : "FAIL", "fetch from L2, no entry: miss", ex,
          EXCAUSE, mmr_store_get (0x1fc0100c));
  fails += !ok;
  printf ("cplb: %d failure(s)\n", fails);
  return fails != 0;
}

/* ------------------------------------------------------------------ multi-issue: a slot's half-register load
   op1emu --self-test slots [ROUNDS]

   The rule tested: in a multi-issue instruction every part reads the registers as they were before the instruction,
   and each part writes the bits it names. A slot that loads Rn.L or Rn.H leaves the register's other half to whoever
   else writes it in the same instruction: slot 0's 32-bit operation, or the other slot's load of the other half.
   (Until 2026-11-28 the load wrote the whole register, its other half as before the instruction, after slot 0's
   result: slot 0's half was lost. The firmware's compiler pipelines loops on it: "Rn.H = Rn.L + Rm.L (NS) ||
   W[Pa ++ Pk] = Rn.H || Rn.L = W[Pb ++ Pk]" computes one element, stores the last and loads the next.)

   Part 1: each of the ten half-load forms (LDSTpmod: W[P], W[P ++ P]; dspLDST: W[I++], W[I--], W[I]; .L and .H),
   alone and in a multi-issue instruction, slot 0 MNOP or an add into the register's other half, the load in slot 1
   or slot 2, the other slot NOP, a store of the half slot 0 writes (it stores the old one) or a load of the other
   half; through the plain decoder and the decoded cache, against a model written from the rule.
   Part 2: such a loop (subtract one from a field of each of n records, one multi-issue instruction a record, a
   zero-trip loop setup) through the plain decoder, the decoded cache, the block engine and the JIT, against C. */
extern int emu_dcache, emu_jit;
int emu_guard (void (*fn) (void *), void *arg);
int bfin_fast_run (SIM_CPU *cpu);
void bfin_fast_flush (void);
static int sl_ret;
static void sl_go (void *a) { sl_ret = bfin_fast_run (cpu); }
#define SL_CODE 0x80100000u
#define SL_MEM 0x80200000u
static void sl_state (u32 *r)
{
  memset (&cpu->state, 0, sizeof cpu->state);
  cec.ipend = IVG15_B;
  for (int i = 0; i < 8; i++) DREG (i) = r[i] = rnd32 ();
}
static int selftest_slots (int rounds)
{
  long cases = 0, bad = 0;
  int shown = 0;
  enum { REG = 3, SRC = 6 };
  /* part 1 */
  for (int dc = 0; dc < 2; dc++)
  for (int form = 0; form < 5; form++)
  for (int h = 1; h <= 2; h++)
  for (int shape = 0; shape < 9; shape++)
  for (int round = 0; round < rounds; round++) {
    /* shape 0: alone; 1-3 slot 0 MNOP, 4-6 slot 0 the add into the other half: the load in slot 1 (slot 2 NOP), in
       slot 2 (slot 1 NOP), in slot 2 (slot 1 the store); 7 MNOP, the load in slot 1, the other half's load in slot 2;
       8 the same, the two slots exchanged */
    int o = 3 - h;                                     /* the other half */
    u16 load = form == 0 ? 0x8000 | h << 9 | REG << 6 | 1 << 3 | 1          /* Rn.h = W[P1] */
             : form == 1 ? 0x8000 | h << 9 | REG << 6 | 5 << 3 | 1          /* Rn.h = W[P1 ++ P5] */
             : 0x9c00 | (form - 2) << 7 | h << 5 | 1 << 3 | REG;            /* Rn.h = W[I1++], W[I1--], W[I1] */
    u16 store = 0x8800 | o << 9 | REG << 6 | 5 << 3 | 0;                    /* W[P0 ++ P5] = Rn.o */
    u16 load2 = 0x9c00 | 2 << 7 | o << 5 | 3 << 3 | REG;                    /* Rn.o = W[I3] */
    int add = shape >= 4 && shape <= 6;
    u16 w[4] = { 0xc803, 0x1800, 0, 0 };
    if (add) { w[0] = 0xcc02 | (o == 2) << 5; w[1] = REG << 9 | REG << 3 | SRC; }   /* Rn.o = Rn.L + Rm.L (NS) */
    int k = shape == 0 ? 0 : (shape - 1) % 3;
    if (shape == 0) { w[0] = load; w[1] = 0; }
    else if (shape == 7) { w[2] = load; w[3] = load2; }
    else if (shape == 8) { w[2] = load2; w[3] = load; }
    else if (k == 0) w[2] = load;
    else { w[3] = load; if (k == 2) w[2] = store; }
    u32 r[8], p0 = SL_MEM + 0x100, p1 = SL_MEM + 0x200, i1 = SL_MEM + 0x300, i3 = SL_MEM + 0x400;
    sl_state (r);
    PREG (0) = p0; PREG (1) = p1; PREG (5) = 6; IREG (1) = i1; IREG (3) = i3;
    u16 m1 = rnd32 (), mi1 = rnd32 (), mi3 = rnd32 (), m0 = rnd32 ();
    mem_write16 (p0, m0); mem_write16 (p1, m1); mem_write16 (i1, mi1); mem_write16 (i3, mi3);
    for (int i = 0; i < 4; i++) mem_write16 (SL_CODE + 2 * i, w[i]);
    mem_write16 (SL_CODE + 8, 0);
    PCREG = SL_CODE;
    emu_dcache = dc;
    int ex = emu_step_one ();
    /* the model */
    u32 e = r[REG], old = r[REG];
    u16 half[3] = { 0, (u16) old, (u16) (old >> 16) };
    if (add) half[o] = (u16) ((u16) old + (u16) r[SRC]);
    half[h] = form < 2 ? m1 : mi1;
    if (shape >= 7) half[o] = mi3;
    e = (u32) half[2] << 16 | half[1];
    u32 ep0 = p0, ep1 = p1 + (form == 1 ? 6 : 0), ei1 = i1 + (form == 2 ? 2 : form == 3 ? -2 : 0);
    u16 em0 = m0;
    if (shape != 0 && shape < 7 && k == 2) { em0 = o == 2 ? (u16) (old >> 16) : (u16) old; ep0 += 6; }
    int ok = !ex && DREG (REG) == e && PREG (0) == ep0 && PREG (1) == ep1 && IREG (1) == ei1 && IREG (3) == i3
             && mem_read16 (p0) == em0 && PCREG == SL_CODE + (shape ? 8 : 2);
    for (int i = 0; i < 8; i++) if (i != REG && DREG (i) != r[i]) ok = 0;
    cases++;
    if (!ok) {
      bad++;
      if (shown++ < 12)
        printf ("FAIL %s form %d .%c shape %d: %04x %04x %04x %04x  R%d %08x -> %08x, the rule gives %08x; stored %04x (%04x)%s\n",
                dc ? "cached" : "plain", form, h == 1 ? 'L' : 'H', shape, w[0], w[1], w[2], w[3], REG, old, DREG (REG), e,
                mem_read16 (p0), em0, ex ? "; an exception" : "");
    }
  }
  printf ("slots, part 1: %ld cases (5 forms x 2 halves x 9 shapes x 2 decoders x %d states), %ld wrong\n", cases, rounds, bad);
  /* part 2: the loop. P1 reads and P0 writes the records' first field (records of 6 bytes), P2 = n - 2 */
  static const u16 prog[] = {
    0x8000 | 1 << 9 | REG << 6 | 5 << 3 | 1,                     /* Rn.L = W[P1 ++ P5]: the first field */
    0xc422, REG << 9 | REG << 3 | SRC,                           /* Rn.H = Rn.L + Rm.L (NS) */
    0x8000 | 1 << 9 | REG << 6 | 5 << 3 | 1,                     /* the second */
    0xe0a2, 2 << 12 | 1 << 10 | 2,                               /* a loop of P2 trips, none when P2 is 0: one instruction */
    0xcc22, REG << 9 | REG << 3 | SRC, 0x8800 | 2 << 9 | REG << 6 | 5 << 3 | 0, 0x8000 | 1 << 9 | REG << 6 | 5 << 3 | 1,
    0xcc22, REG << 9 | REG << 3 | SRC, 0x8800 | 2 << 9 | REG << 6 | 5 << 3 | 0, 0x0000,
    0x8800 | 2 << 9 | REG << 6 | 0 << 3 | 0,                     /* W[P0] = Rn.H: the last */
    0x2000 };                                                    /* a jump to itself */
  enum { NP = sizeof prog / sizeof prog[0], MAXN = 40 };
  static const char *const eng[4] = { "plain", "cached", "block engine", "JIT" };
  long cases2 = 0, bad2 = 0;
  for (int i = 0; i < NP; i++) mem_write16 (SL_CODE + 0x1000 + 2 * i, prog[i]);
  for (int i = NP; i < NP + 8; i++) mem_write16 (SL_CODE + 0x1000 + 2 * i, 0);
  bfin_fast_flush ();
  for (int e = 0; e < 4; e++)
  for (int round = 0; round < 4 * rounds + 40; round++) {
    int n = 2 + rnd32 () % (MAXN - 1);
    if (round < 4) n = 2 + round;
    u16 rec[3 * (MAXN + 2)], want[3 * (MAXN + 2)];
    for (int i = 0; i < 3 * (MAXN + 2); i++) want[i] = rec[i] = rnd32 ();
    if (round & 1) for (int i = 0; i < MAXN + 2; i++) want[3 * i] = rec[3 * i] = rnd32 () % 4;   /* small counts, 0 too */
    for (int i = 1; i <= n; i++) want[3 * i] = (u16) (rec[3 * i] - 1);
    for (int i = 0; i < 3 * (MAXN + 2); i++) mem_write16 (SL_MEM + 0x1000 + 2 * i, rec[i]);
    u32 r[8];
    sl_state (r);
    DREG (SRC) = (r[SRC] & 0xffff0000) | 0xffff;
    PREG (0) = PREG (1) = SL_MEM + 0x1000 + 6; PREG (2) = n - 2; PREG (5) = 6;
    PCREG = SL_CODE + 0x1000;
    const u32 end = SL_CODE + 0x1000 + 2 * (NP - 1);
    int ex = 0;
    emu_dcache = e != 0; emu_jit = e == 3;
    if (e < 2) { for (int g = 0; g < 4000 && PCREG != end && !ex; g++) ex = emu_step_one (); }
    else {
      emu_insns = 1;
      for (int g = 0; g < 100000 && !ex; g++) {
        int q = emu_guard (sl_go, 0);
        if (q) { ex = 1; break; }
        if (sl_ret == 0) break;
        if (sl_ret == 2) { ex = 1; break; }
        ex = emu_step_one (); emu_insns++;
      }
    }
    int ok = !ex && PCREG == end;
    for (int i = 0; i < 3 * (MAXN + 2); i++) if (mem_read16 (SL_MEM + 0x1000 + 2 * i) != want[i]) ok = 0;
    cases2++;
    if (!ok) {
      bad2++;
      if (shown++ < 20) {
        printf ("FAIL the loop, %s, %d records%s: first fields", eng[e], n, ex ? " (an exception or a stop)" : "");
        for (int i = 1; i <= n && i <= 8; i++) printf (" %04x->%04x(%04x)", rec[3 * i], mem_read16 (SL_MEM + 0x1000 + 6 * i), want[3 * i]);
        printf ("\n");
      }
    }
  }
  printf ("slots, part 2: the loop, %ld runs (2 to %d records; plain, cached, block engine, JIT), %ld wrong\n", cases2, MAXN, bad2);
  printf ("slots: %s\n", bad + bad2 ? "FAILED" : "all right");
  return bad + bad2 != 0;
}

/* --self-test rnd: the five rounding forms of dsp32alu (Rn.L/H = Ra +/- Rb (RND12), (RND20); Rn.L/H = Ra (RND)) at
   the edges of their overflow tests (Rb 0x80000000, Ra near 0x7fffffff and the like), alone and as the first of a
   multi-issue instruction, through each engine: plain (--no-fast --no-dcache), cached (--no-fast), the block engine
   (--no-jit) and the JIT. Each answer (R0, the other registers, AZ AN V VS) is checked against a model written here
   in unsigned arithmetic, so it holds whatever the compiler does with a signed overflow: GDB's RND12 code tests a
   sum's sign after an add that can overflow, which gcc without -fwrapv folds away (docs/PORTING.md). The model
   follows GDB's code (core/bfin-sim.c) for RND; for RND12 and RND20 it follows a unit's answer (2026-12-01, a
   known-answer pack): the exact sum or difference, rounded (and for RND12 saturated to 16 bits). GDB's code, which
   this model followed before, negated Rb in 32 bits (and for RND12 took -0x80000000 as 0x7fffffff): with Rb
   0x80000000, Ra - Rb came out wrong (0x80000800 - 0x80000000 (RND12): 0, the unit 1; 0 - 0x80000000 (RND20):
   0xf800, the unit 0x0800). */
static u32 rn_asr (u32 v, int n) { return v & 0x80000000u ? ~(~v >> n) : v >> n; }
static int64_t rn_asr64 (int64_t v, int n) { return v < 0 ? ~(~v >> n) : v >> n; }
static void rn_model (int form, u32 a, u32 b, u32 *res16, int *ov)
{
  u32 res;
  if (form < 4) {                                        /* RND12 + (0), - (1); RND20 + (2), - (3) */
    int64_t t = form & 1 ? (int64_t) (int32_t) a - (int32_t) b : (int64_t) (int32_t) a + (int32_t) b;
    if (form < 2) {
      t = rn_asr64 (t + 0x800, 12);
      *ov = t > 0x7fff || t < -0x8000;
      if (t > 0x7fff) t = 0x7fff;
      else if (t < -0x8000) t = -0x8000;
    } else {
      t = rn_asr64 (t + 0x80000, 20);
      *ov = 0;
    }
    res = (u32) t & 0xffff;
  } else {                                               /* RND */
    int sb = a >> 31;
    res = a + 0x8000;
    int sa = res >> 31;
    if ((rn_asr (res, 16)) && sb != sa) { *ov = 1; res = sb ? 0x8000 : 0x7fff; }
    else { *ov = 0; res = rn_asr (res, 16); }
  }
  *res16 = res;
}
static int selftest_rnd (void)
{
  /* the JIT compiles a block the first time it runs, and a block of one instruction */
  setenv ("OP1EMU_JIT_THRESH", "1", 1); setenv ("OP1EMU_JIT_MINRUN", "1", 1); setenv ("OP1EMU_JIT_MINNAT", "1", 1);
  static const char *const name[5] = { "RND12 +", "RND12 -", "RND20 +", "RND20 -", "RND" };
  static const char *const eng[4] = { "plain", "cached", "block engine", "JIT" };
  u32 ra[512], rb[64];
  int na = 0, nb = 0;
  static const u32 bases[] = { 0x7fffffff, 0x80000000, 0x00000000, 0xffffffff, 0x77fff800, 0x7ffff800, 0x88000800,
                               0x80000800, 0x07fff800, 0xf8000800, 0x00007fff, 0xffff8000 };
  for (unsigned i = 0; i < sizeof bases / sizeof bases[0]; i++)
    for (int d = -12; d <= 12; d++) ra[na++] = bases[i] + d;
  for (int k = 0; k < 160; k++) ra[na++] = 0x7fffffffu - (rnd32 () & 0x0fffffff);
  for (int k = 0; k < 40; k++) ra[na++] = rnd32 () << 16 | rnd32 ();
  static const u32 bb[] = { 0x80000000, 0x80000001, 0x7fffffff, 0x7ffffffe, 0, 1, 0xffffffff, 0x800, 0x7ff, 0xfffff800,
                            0xfffff7ff, 0x8000, 0x7fff, 0xffff8000, 0x08000000, 0xf8000000, 0x80000800, 0x7ffff800 };
  for (unsigned i = 0; i < sizeof bb / sizeof bb[0]; i++) rb[nb++] = bb[i];
  long cases = 0, bad = 0, plainpath = 0, cov = 0;
  long bad_e[4] = { 0 };
  int shown = 0, prog = 0;
  for (int form = 0; form < 5; form++)
  for (int hl = 0; hl < 2; hl++)
  for (int multi = 0; multi < 2; multi++) {
    int aopcde = form == 4 ? 12 : 5, aop = form == 4 ? 3 : form, x = form == 2 || form == 3;
    u16 w[4] = { (u16) (0xc400 | multi << 11 | hl << 5 | aopcde), (u16) (aop << 14 | x << 12 | 0 << 9 | 1 << 3 | 2), 0, 0 };
    /* each program at its own address: the instruction, then a jump to itself */
    u32 code = SL_CODE + 0x2000 + 0x40 * prog++, len = multi ? 8 : 4, end = code + len;
    for (int i = 0; i < 4; i++) mem_write16 (code + 2 * i, w[i]);
    mem_write16 (code + (multi ? 8 : 4), 0x2000);
    for (int e = 0; e < 4; e++)
    for (int ia = 0; ia < na; ia++)
    for (int ib = 0; ib < (form == 4 ? 1 : nb); ib++) {
      u32 a = ra[ia], b = rb[ib], want16;
      int ov;
      rn_model (form, a, b, &want16, &ov);
      u32 r[8];
      memset (&cpu->state, 0, sizeof cpu->state);
      cec.ipend = IVG15_B;
      for (int i = 0; i < 8; i++) DREG (i) = r[i] = 0x01010101u * (i + 1);
      DREG (0) = r[0] = 0xdeadbeef; DREG (1) = r[1] = a; DREG (2) = r[2] = b;
      PCREG = code;
      int ex = 0;
      emu_dcache = e != 0; emu_jit = e == 3;
      if (ia == 0 && ib == 0) bfin_fast_flush ();   /* each engine builds its own blocks (the JIT counts them then) */
      if (e < 2) ex = emu_step_one ();
      else {
        for (int g = 0; g < 8 && !ex; g++) {
          emu_insns = 0x10000 - 3;           /* back after a few instructions: the 65536th */
          int q = emu_guard (sl_go, 0);
          if (q || sl_ret == 2) { ex = 1; break; }
          if (sl_ret == 0) break;
          plainpath++; ex = emu_step_one ();
        }
      }
      u32 e0 = hl ? (want16 << 16 | (r[0] & 0xffff)) : ((r[0] & 0xffff0000u) | (want16 & 0xffff));
      /* the flags as GDB's code sets them: AZ from the whole result; AN from bit 15, but for RND from the sign of
         the 32-bit result (its saturated 0x8000 a positive int: AN clear) */
      int az = want16 == 0;
      int an = form == 4 ? (!ov && (want16 >> 31)) : (want16 & 0x8000) != 0;
      int ok = !ex && DREG (0) == e0 && PCREG == end
               && ASTATREG (az) == (u32) az && ASTATREG (an) == (u32) an && ASTATREG (v) == (u32) ov && ASTATREG (vs) == (u32) ov;
      for (int i = 1; i < 8; i++) if (DREG (i) != r[i]) ok = 0;
      cases++; cov += ov;
      if (!ok) {
        bad++; bad_e[e]++;
        if (shown++ < 16)
          printf ("FAIL %s, %s, %s%s: %04x %04x  Ra %08x Rb %08x: R0 %08x (the model %08x) AZ %d AN %d V %d VS %d (%d %d %d %d)%s\n",
                  name[form], eng[e], hl ? "H" : "L", multi ? ", multi-issue" : "", w[0], w[1], a, b, DREG (0), e0,
                  (int) ASTATREG (az), (int) ASTATREG (an), (int) ASTATREG (v), (int) ASTATREG (vs), az, an, ov, ov,
                  ex ? "; an exception or a stop" : "");
      }
    }
  }
  extern void bfin_jit_stats (void);
  bfin_jit_stats ();                         /* (OP1EMU_FAST_STATS=1: what the JIT compiled, on stderr) */
  printf ("rnd: %ld cases (5 forms x 2 halves x alone and multi-issue x 4 engines; %ld overflow), %ld wrong "
          "(plain %ld, cached %ld, block engine %ld, JIT %ld); %ld handed to the plain path\n",
          cases, cov, bad, bad_e[0], bad_e[1], bad_e[2], bad_e[3], plainpath);
  return bad != 0;
}

/* ------------------------------------------------------------------ the instruction set against the reference
   op1emu --self-test isa [N]

   Some forms of the instruction set, each against a model written here from the ADSP-BF70x Blackfin+ Programming
   Reference (rev 1.0), not from the core's code: the registers, A0 and A1, and ASTAT, from edge values and N random
   inputs a form (default 3000), through the plain decoder, the decoded cache and the block engine (the JIT is
   compared with the interpreter by --self-test jit). The pages each model follows. Where the reference is silent or
   was read wrong, a rule rests on a unit's answer instead (one unit, one run of a known-answer pack, 2026-12-01):
   those rules are marked [unit] below.
     mult32   Rd = Rs * Rt, Rd+1:Rd = Rs * Rt, A1:0 = / += / -= Rs * Rt, and with a move to Rd or Rd+1:Rd: "Mult32"
              (pp. 8-85, 8-86), "Mac32" and "Mac32WithMv" (pp. 8-72 .. 8-75), Table 2-10 (p. 2-30): V for a
              register result, AV0 for A1:0; Table 2-18 (p. 2-47): V and AV0 report an overflow (the result's true
              value outside the destination's range, saturated; on a unit an (IS,NS) pair read and A1:0 += that
              wrap set no V or AV0), VS and AV0S stay set. Only the results (the registers, A0 and A1) are compared
              for now, not these flags (V, V_COPY, VS, AV0, AV0S): the core's 32 x 32 multiplies do not write them
              yet (docs/GAPS.md, A10). Setting them in the core alone would make the JIT's own code for
              Rd = Rs * Rt (T) and (IS,NS) disagree with the interpreter, so a follow-up changes both and compares
              the flags here again.
              [unit] A1:0 in the NS modes (IS,NS, IU,NS) wraps at 72 bits, not saturated (the unit ran A1:0 += in
              IS,NS; IU,NS and A1:0 =, -= take the same rule, not run there); an A1:0 form leaves A0.X 0;
              0x80000000 * 0x80000000 (signed fraction) into A1:0 is 2^63, not saturated.
     mult16   Rd.L = Rs.x * Rt.x and Rd.L = (A0 = / += Rs.x * Rt.x) in the modes default, FU, IS, IU, T, TFU, S2RND,
              ISS2, IH: "MAC Instruction Options" (pp. 2-31, 2-32), Tables 2-4 and 2-5 (p. 2-11), "Rounding MAC
              Results", "Biased Rounding", Table 2-7 (pp. 2-12 .. 2-14), "Mult16" (p. 8-84), "Mac16WithMv" (p.
              8-71): RND_MOD 0 rounds a tie to even, 1 up, but not in IS, IU, ISS2, T, TFU; (IH) saturates A0 at 32
              bits (AV0), then rounds; Table 2-10 for the flags (V: the true value's overflow, as for mult32)
     macpair  Rd+1 = (A1 = ...), Rd = (A0 = ...) with P: the pair must be R1:0, R3:2, R5:4 or R7:6 ("Dual 16-bit MAC
              Operations", p. 2-29); an odd Rd is refused
     neg/abs  Rd = -Rs (S) and (NS): "Neg32" (pp. 8-42, 8-43); the 16-bit Rd = -Rs: Table 2-9 (p. 2-21), its AC0 the
              carry of 0 - Rs; Rd = ABS Rs: "Abs32" (p. 8-38). [unit] The 32-bit Rd = -Rs sets AC0 the same way (set
              when Rs is 0, cleared otherwise; Table 2-9 marks it, the Neg32 page does not; the unit ran (NS))
     addc     Rd = Rs + Rt + AC0 and Rd = Rs - Rt + AC0 - 1, (S) and (NS): "AddSubAC0" (pp. 8-10, 8-11)
     add/sub, logic   Rd = Rs + Rt, Rs - Rt (32-bit, (S) and (NS); 16-bit), &, |, ^, ~: Table 2-9 (pp. 2-19 .. 2-21)
     shifts   Rd >>= Rs, <<= Rs, >>>= Rs and by an immediate: Table 2-11 (pp. 2-38 .. 2-40), "Register Shifts" (p.
              2-34), Tables 8-12 (p. 8-111) and 8-16 (p. 8-120): the whole register is the count, unsigned; above
              0x1F the result is 0, or the sign for >>>= (a unit agrees, counts 0x20 .. 0xFFFFFFFF)
     ptr2op   P = P << 1 and the other Ptr2op forms but BREV: "LShiftPtr" (p. 8-101), the Ptr2op opcode table
     deposit  DEPOSIT (Rb, Rf) and (X), L 0 .. 16: "Shift_Deposit" (pp. 8-24, 8-25) with its boundary cases (L 0 and p
              above 0 sign-extends Rb's bits below p); L 17 .. 31, outside the reference's range: as L 16 (the core's
              choice, so that no shift count is negative)
     circ     I += M, I -= M with L 0 and not 0: "Automatic Circular Addressing" (p. 1-12), "Addressing Circular
              Buffers" (pp. 6-8, 6-9), inside the reference's criteria (L < 2^31, |M| < L, I in the buffer), for
              a buffer that ends at or below 2^32 (B + L <= 2^32)
     accdual  Rd = A1 + A0, Re = A1 - A0 and A0 + A1, A0 - A1, (S) and (NS): Table 2-9 (V, VS) and the results
     acc32    A0 += A1 (W32), A0 -= A1 (W32): "AddSubAcc" (p. 8-13): "signed saturate the result at 32 bits, sign
              extended"; AV0 when it saturates, AV0S with it (Table 2-18); AZ, AN from A0 (a unit agrees)
     rnd12/20 Rd.L/H = Rs +/- Rt (RND12), (RND20): "AddSubRnd12", "AddSubRnd20" (pp. 8-207, 8-208): the exact sum
              or difference, rounded up at a tie (biased), RND12 saturated to 16 bits (V, VS), RND20 V cleared;
              AZ, AN from the 16-bit result. [unit] Rt 0x80000000 with - (the reference does not single it out)
   Not compared yet (the core does not follow the reference there; see mult32 above): the 32 x 32 multiplies' V,
   V_COPY, VS, AV0 and AV0S.
   Left out (the reference is unclear: docs/GAPS.md, A10): 0x8000 * 0x8000 (signed fraction) into A0 in mult16 (a
   unit gives A0 00:80000000 with no flag, as the core; the extract to a register half after it was not run there),
   AV1 beside a MAC0 form, AC0 after the add with carry and after A0 += A1 (W32) and A0 -= A1 (W32), AZ AN AC0 AC1 of
   the dual accumulator form; a circular buffer across 2^32 (B + L above 2^32: GDB's formula is kept).  */
enum { I_AZ = 1 << 0, I_AN = 1 << 1, I_AC0C = 1 << 2, I_VC = 1 << 3, I_CC = 1 << 5, I_AQ = 1 << 6, I_RND = 1 << 8,
       I_AC0 = 1 << 12, I_AC1 = 1 << 13, I_AV0 = 1 << 16, I_AV0S = 1 << 17, I_AV1 = 1 << 18, I_AV1S = 1 << 19,
       I_V = 1 << 24, I_VS = 1 << 25 };
struct is_st { u32 r[8], p[6], i[4], m[4], b[4], l[4], a0x, a0w, a1x, a1w, astat; int ex; };
static void is_v (struct is_st *s, int v) { s->astat &= ~(I_V | I_VC); if (v) s->astat |= I_V | I_VC | I_VS; }
static void is_av0 (struct is_st *s, int v) { s->astat &= ~I_AV0; if (v) s->astat |= I_AV0 | I_AV0S; }
static void is_av1 (struct is_st *s, int v) { s->astat &= ~I_AV1; if (v) s->astat |= I_AV1 | I_AV1S; }
static void is_nz (struct is_st *s, u32 x) { s->astat &= ~(I_AZ | I_AN); s->astat |= (x == 0 ? I_AZ : 0) | (x >> 31 ? I_AN : 0); }
static void is_ac0 (struct is_st *s, int c) { s->astat &= ~(I_AC0 | I_AC0C); if (c) s->astat |= I_AC0 | I_AC0C; }
static int is_in (i128 v, int sgn, int bits) { return sgn ? v >= -((i128) 1 << (bits - 1)) && v <= ((i128) 1 << (bits - 1)) - 1 : v >= 0 && v <= ((i128) 1 << bits) - 1; }
static i128 is_clamp (i128 v, int sgn, int bits)
{
  i128 lo = sgn ? -((i128) 1 << (bits - 1)) : 0, hi = sgn ? ((i128) 1 << (bits - 1)) - 1 : ((i128) 1 << bits) - 1;
  return v < lo ? lo : v > hi ? hi : v;
}
/* v rounded to a multiple of 2^n, divided by 2^n: a tie to even (RND_MOD 0) or up (RND_MOD 1); or truncated */
static i128 is_rnd (i128 v, int n, int trunc, int rnd_mod)
{
  i128 q = v >> n, r = v - (q << n), half = (i128) 1 << (n - 1);
  if (!trunc && (r > half || (r == half && (rnd_mod || (q & 1)))))
    q++;
  return q;
}

static const u32 is_edge[] = { 0, 1, 2, 3, 0x7fffffff, 0x80000000, 0x80000001, 0xffffffff, 0xfffffffe, 0x40000000,
                               0xc0000000, 0x00008000, 0x00007fff, 0x0000ffff, 0x00010000, 0xffff8000, 0x7fff8000,
                               0x80008000, 0x7ffe8000, 0x00018000, 0x12345678, 0x3fffffff };
enum { IS_NE = sizeof is_edge / sizeof is_edge[0] };
/* (one call of rnd32 an expression, or sequenced: the same cases from every compiler) */
static u32 is_r32 (void) { u32 h = rnd32 () << 16; return h ^ rnd32 (); }
static u32 is_val (int k)
{
  if (k < IS_NE) return is_edge[k];
  u32 a, b;
  switch (rnd32 () % 5) {
    case 0: a = is_edge[rnd32 () % IS_NE]; b = rnd32 () % 9; return a + b - 4;
    case 1: return rnd32 () & 0xffff;
    case 2: a = (u32) (int32_t) (int16_t) rnd32 (); b = rnd32 () % 17; return a << b;
    default: return is_r32 ();
  }
}
static void is_rand (struct is_st *s)
{
  memset (s, 0, sizeof *s);
  for (int k = 0; k < 8; k++) s->r[k] = is_r32 ();
  for (int k = 0; k < 6; k++) s->p[k] = is_r32 ();
  for (int k = 0; k < 4; k++) { s->i[k] = rnd32 (); s->m[k] = rnd32 (); s->b[k] = rnd32 (); s->l[k] = 0; }
  s->a0x = rnd32 () & 0xff; s->a0w = is_r32 (); s->a1x = rnd32 () & 0xff; s->a1w = is_r32 ();
  u32 a = is_r32 () & (I_AZ | I_AN | I_CC | I_AQ | I_RND | I_AC0 | I_AC1 | I_AV0 | I_AV0S | I_AV1 | I_AV1S | I_V | I_VS);
  if (a & I_AC0) a |= I_AC0C;
  if (a & I_V) a |= I_VC;
  s->astat = a;
}

#define IS_CODE 0x80108000u
static const char *const is_eng[3] = { "plain", "cached", "block engine" };
static long is_plainpath;
static void is_exec (int e, const u16 *w, int nw, const struct is_st *in, struct is_st *out)
{
  for (int k = 0; k < nw; k++) mem_write16 (IS_CODE + 2 * k, w[k]);
  mem_write16 (IS_CODE + 2 * nw, 0x2000);              /* JUMP.S 0: to itself */
  memset (&cpu->state, 0, sizeof cpu->state);
  cec.ipend = IVG15_B;
  for (int k = 0; k < 8; k++) DREG (k) = in->r[k];
  for (int k = 0; k < 6; k++) PREG (k) = in->p[k];
  for (int k = 0; k < 4; k++) { IREG (k) = in->i[k]; MREG (k) = in->m[k]; BREG (k) = in->b[k]; LREG (k) = in->l[k]; }
  AXREG (0) = in->a0x; AWREG (0) = in->a0w; AXREG (1) = in->a1x; AWREG (1) = in->a1w;
  SET_ASTAT (in->astat);
  PCREG = IS_CODE;
  int ex = 0;
  emu_dcache = e != 0; emu_jit = 0;
  if (e < 2) ex = emu_step_one ();
  else {
    bfin_fast_flush ();
    for (int g = 0; g < 8 && !ex; g++) {
      emu_insns = 0x10000 - 3;                          /* back after a few instructions: the 65536th */
      int q = emu_guard (sl_go, 0);
      if (q || sl_ret == 2) { ex = 1; break; }
      if (sl_ret == 0) break;
      is_plainpath++; ex = emu_step_one ();
    }
  }
  for (int k = 0; k < 8; k++) out->r[k] = DREG (k);
  for (int k = 0; k < 6; k++) out->p[k] = PREG (k);
  for (int k = 0; k < 4; k++) { out->i[k] = IREG (k); out->m[k] = MREG (k); out->b[k] = BREG (k); out->l[k] = LREG (k); }
  out->a0x = AXREG (0) & 0xff; out->a0w = AWREG (0); out->a1x = AXREG (1) & 0xff; out->a1w = AWREG (1);
  out->astat = ASTAT;
  out->ex = ex || PCREG != IS_CODE + 2 * nw;
}

/* the forms' counts */
#define IS_NF 24
static struct { const char *name; long n, bad[3]; } is_form[IS_NF];
static int is_nf, is_cur, is_shown;
static void is_begin (const char *name) { is_cur = is_nf++; is_form[is_cur].name = name; }
/* runs one case in each engine and compares it with the model's state: all of it, but the ASTAT bits in amask and,
   with no_a0x, A0.X; an exception expected (want->ex): only that */
static void is_check (const u16 *w, int nw, const struct is_st *in, const struct is_st *want, u32 amask, int no_a0x)
{
  for (int e = 0; e < 3; e++) {
    struct is_st out;
    is_exec (e, w, nw, in, &out);
    int ok = out.ex == want->ex;
    if (ok && !want->ex) {
      ok = !memcmp (out.r, want->r, sizeof out.r) && !memcmp (out.p, want->p, sizeof out.p) && !memcmp (out.i, want->i, sizeof out.i)
           && !memcmp (out.m, want->m, sizeof out.m) && !memcmp (out.b, want->b, sizeof out.b) && !memcmp (out.l, want->l, sizeof out.l)
           && out.a0w == want->a0w && out.a1w == want->a1w && out.a1x == (want->a1x & 0xff) && (no_a0x || out.a0x == (want->a0x & 0xff))
           && (out.astat & ~amask) == (want->astat & ~amask);
    }
    is_form[is_cur].n++;
    if (ok) continue;
    is_form[is_cur].bad[e]++;
    if (is_form[is_cur].bad[0] + is_form[is_cur].bad[1] + is_form[is_cur].bad[2] > 2 || is_shown >= 60) continue;
    is_shown++;
    printf ("FAIL %s, %s: %04x %04x", is_form[is_cur].name, is_eng[e], w[0], nw > 1 ? w[1] : 0);
    printf ("  in R0-R7 %08x %08x %08x %08x %08x %08x %08x %08x A0 %02x:%08x A1 %02x:%08x ASTAT %08x\n", in->r[0], in->r[1],
            in->r[2], in->r[3], in->r[4], in->r[5], in->r[6], in->r[7], in->a0x, in->a0w, in->a1x, in->a1w, in->astat);
    if (out.ex != want->ex) { printf ("   exception: core %d, model %d\n", out.ex, want->ex); continue; }
    for (int k = 0; k < 8; k++) if (out.r[k] != want->r[k]) printf ("   R%d core %08x model %08x\n", k, out.r[k], want->r[k]);
    for (int k = 0; k < 6; k++) if (out.p[k] != want->p[k]) printf ("   P%d core %08x model %08x\n", k, out.p[k], want->p[k]);
    for (int k = 0; k < 4; k++) if (out.i[k] != want->i[k]) printf ("   I%d core %08x model %08x (B %08x L %08x M %08x)\n", k, out.i[k], want->i[k], in->b[k], in->l[k], in->m[(k + 1) & 3]);
    if (out.a0w != want->a0w || out.a1w != want->a1w || out.a1x != (want->a1x & 0xff) || (!no_a0x && out.a0x != (want->a0x & 0xff)))
      printf ("   A0 core %02x:%08x model %02x:%08x  A1 core %02x:%08x model %02x:%08x\n", out.a0x, out.a0w, want->a0x & 0xff,
              want->a0w, out.a1x, out.a1w, want->a1x & 0xff, want->a1w);
    if ((out.astat & ~amask) != (want->astat & ~amask))
      printf ("   ASTAT core %08x model %08x (differ %08x; AZ 0, AN 1, AC0 12, AV0 16, AV0S 17, V 24, VS 25)\n", out.astat & ~amask,
              want->astat & ~amask, (out.astat ^ want->astat) & ~amask);
  }
}

/* mult32: the 32 x 32 multiplies (the encoding as --self-test mult's) */
static void is_mult32 (int n)
{
  is_begin ("mult32");
  const u32 amask = I_V | I_VC | I_VS | I_AV0 | I_AV0S;   /* the flags: not compared yet (the core does not write them) */
  static const u32 accs[][3] = { { 0, 0, 0 }, { 0, 0x12345678, 0x9abcdef0 }, { 0xff, 0xedcba987, 0x65432110 },
                                 { 0x7f, 0xffffffff, 0xfffffff0 }, { 0x80, 0, 0x10 }, { 0xff, 0xffffffff, 0xfffffff0 },
                                 { 0x00, 0x80000000, 0 }, { 0x7f, 0xffffffff, 0x7fffffff } };
  for (int mmod = 0; mmod < 12; mmod++)
  for (int MM = 0; MM < 2; MM++)
  for (int P = 0; P < 2; P++)
  for (int op0 = 0; op0 < 4; op0++)
  for (int w0 = 0; w0 < 2; w0++) {
    if (MM && (op0 || !w0)) continue;
    if (!MM && op0 == 3 && !w0) continue;
    int m = mmod >> 3, mode = mmod & 7;
    int sgn = mode < 4 || m, frac = mode == 0 || mode == 1 || mode == 4 || mode == 5;
    int trunc = mode == 1 || mode == 5, ns = mode == 3 || mode == 7;
    for (int k = 0; k < 12 * 12 + n / 16; k++) {
      struct is_st in, want;
      is_rand (&in);
      u32 x = k < 144 ? is_edge[k / 12] : is_val (IS_NE + k), y = k < 144 ? is_edge[k % 12] : is_val (IS_NE + k);
      int sh = frac && mode < 4 && !m;                    /* a signed fraction: 2.62 shifted to 1.63 (Table 2-4) */
      int dst = P ? 2 * (rnd32 () % 4) : rnd32 () % 8, src0 = 1, src1 = 6;
      const u32 *ac = accs[rnd32 () % (sizeof accs / sizeof accs[0])];
      in.r[src0] = x; in.r[src1] = y; in.a1x = ac[0]; in.a1w = ac[1]; in.a0w = ac[2];
      u16 w[2] = { (u16) (0xc201 | mmod << 5 | MM << 4 | P << 3), (u16) (w0 << 13 | op0 << 11 | dst << 6 | src0 << 3 | src1) };
      want = in;
      int rm = !!(in.astat & I_RND);
      i128 a = mode < 4 ? (i128) (int32_t) x : (i128) x, b = mode < 4 && !m ? (i128) (int32_t) y : (i128) y;
      i128 p = a * b * (sh ? 2 : 1);
      i128 v = p;                                         /* what a register takes */
      if (!MM) {
        i128 acc = ((i128) (sgn ? (i128) (int8_t) in.a1x : (i128) (u8) in.a1x) << 64) | ((i128) in.a1w << 32) | in.a0w;
        if (op0 != 3) {
          acc = op0 == 0 ? p : op0 == 1 ? acc + p : acc - p;
          is_av0 (&want, !is_in (acc, sgn, 72));
          acc = ns ? (sgn ? (i128) ((unsigned __int128) acc << 56) >> 56 : acc & (((i128) 1 << 72) - 1))   /* NS: wraps */
                   : is_clamp (acc, sgn, 72);
          want.a0w = (u32) acc; want.a1w = (u32) (acc >> 32); want.a1x = (u32) (acc >> 64) & 0xff; want.a0x = 0;
        }
        v = acc;
      }
      if (MM || w0) {
        if (P) {
          is_v (&want, !is_in (v, sgn, 64));
          u64 r = ns ? (u64) v : (u64) is_clamp (v, sgn, 64);
          want.r[dst] = (u32) r; want.r[dst + 1] = (u32) (r >> 32);
        } else {
          i128 q = frac ? is_rnd (v, 32, trunc, rm) : v;
          is_v (&want, !is_in (q, sgn, 32));
          want.r[dst] = ns ? (u32) q : (u32) is_clamp (q, sgn, 32);
        }
      }
      is_check (w, 2, &in, &want, amask, 0);
    }
  }
}

/* mult16: Rd.L = Rs.x * Rt.x (dsp32mult) and Rd.L = (A0 = / += Rs.x * Rt.x) (dsp32mac), MAC0 */
static void is_mult16 (int n)
{
  static const int modes[] = { 0, 1, 2, 4, 6, 8, 9, 11, 12 };   /* default, S2RND, T, FU, TFU, IS, ISS2, IH, IU */
  is_begin ("mult16");
  for (int form = 0; form < 3; form++)                         /* 0 the multiply, 1 A0 =, 2 A0 += */
  for (unsigned mi = 0; mi < sizeof modes / sizeof modes[0]; mi++)
  for (int k = 0; k < 400 + n / 4; k++) {
    int mmod = modes[mi];
    int uns = mmod == 4 || mmod == 6 || mmod == 12, sh = mmod == 0 || mmod == 1 || mmod == 2;
    struct is_st in, want;
    is_rand (&in);
    int h0 = rnd32 () & 1, h1 = rnd32 () & 1, dst = rnd32 () % 8, src0 = 2, src1 = 5;
    u32 x = is_val (k < IS_NE ? k : IS_NE + k), y = is_val (k < IS_NE ? (k * 7) % IS_NE : IS_NE + k);
    if (k % 4 == 1) { u32 t = (rnd32 () & 0x7fff) | 0x4000; x = t << 16 | t; y = 0x00020002 | (rnd32 () % 2) << 31; }   /* ties */
    in.r[src0] = x; in.r[src1] = y;
    int32_t a = (int32_t) ((h0 ? x >> 16 : x) & 0xffff), b = (int32_t) ((h1 ? y >> 16 : y) & 0xffff);
    if (!uns) { a = (int16_t) a; b = (int16_t) b; }
    if (form && sh && a == -32768 && b == -32768) continue;   /* 0x8000 * 0x8000 into A0: not modelled */
    int64_t p = (int64_t) a * b * (sh ? 2 : 1);
    if (form && in.a0w == 0x80000000) in.a0w = 0;
    in.a0x = uns ? 0 : in.a0w >> 31 ? 0xff : 0;              /* A0 within 32 bits (no 40-bit saturation here) */
    want = in;
    int64_t v = p, vs = p;                                   /* the true value, and what is extracted */
    if (form) {
      int64_t acc = uns ? (int64_t) in.a0w : (int64_t) (int32_t) in.a0w;
      v = vs = form == 1 ? p : acc + p;
      int aov = 0;
      if (mmod == 11) { aov = !is_in (v, 1, 32); vs = (int64_t) is_clamp (v, 1, 32); }   /* IH: A0 saturated at 32 bits */
      want.a0w = (u32) vs; want.a0x = (u32) (vs >> 32) & 0xff;
      is_av0 (&want, aov);
    }
    int rm = !!(in.astat & I_RND);
    i128 q, qt;
    switch (mmod) {
      case 0: case 4: case 11: q = is_rnd (vs, 16, 0, rm); qt = is_rnd (v, 16, 0, rm); break;   /* default, FU, IH */
      case 1: q = qt = is_rnd ((i128) v * 2, 16, 0, rm); break;                 /* S2RND */
      case 2: case 6: q = qt = is_rnd (v, 16, 1, rm); break;                    /* T, TFU */
      case 9: q = qt = (i128) v * 2; break;                                     /* ISS2 */
      default: q = qt = v;                                                      /* IS, IU */
    }
    is_v (&want, !is_in (qt, !uns, 16));
    want.r[dst] = (in.r[dst] & 0xffff0000u) | ((u32) is_clamp (q, !uns, 16) & 0xffff);
    u16 w[2];
    if (!form) { w[0] = 0xc200 | mmod << 5; w[1] = 1 << 13 | h0 << 10 | h1 << 9 | dst << 6 | src0 << 3 | src1; }
    else { w[0] = 0xc003 | mmod << 5; w[1] = 1 << 13 | (form - 1) << 11 | h0 << 10 | h1 << 9 | dst << 6 | src0 << 3 | src1; }
    is_check (w, 2, &in, &want, form ? I_AV1 | I_AV1S : 0, 0);
  }
}

/* macpair: Rd+1 = (A1 = Rs.L * Rt.L), Rd = (A0 = Rs.L * Rt.L) with P (default and IS): even Rd runs, odd is refused */
static void is_macpair (int n)
{
  is_begin ("macpair");
  for (int mmod = 0; mmod <= 8; mmod += 8)
  for (int ws = 1; ws < 4; ws++)                          /* bit 0: w0 (MAC0 writes), bit 1: w1 */
  for (int dst = 0; dst < 8; dst++)
  for (int k = 0; k < 20 + n / 100; k++) {
    int w0 = ws & 1, w1 = ws >> 1, op0 = w0 ? 0 : 3, op1 = w1 ? 0 : 3, src0 = 3, src1 = 4;
    struct is_st in, want;
    is_rand (&in);
    u32 x = is_val (IS_NE + k), y = is_val (IS_NE + k + 1);
    if ((int16_t) x == -32768 && (int16_t) y == -32768) y ^= 1;
    in.r[src0] = x; in.r[src1] = y;
    want = in;
    int64_t pr = (int64_t) (int16_t) x * (int16_t) y * (mmod ? 1 : 2);
    if (dst & 1) want.ex = 1;
    else {
      if (w1) { want.r[dst + 1] = (u32) pr; want.a1w = (u32) pr; want.a1x = pr < 0 ? 0xff : 0; is_av1 (&want, 0); }
      if (w0) { want.r[dst] = (u32) pr; want.a0w = (u32) pr; want.a0x = pr < 0 ? 0xff : 0; is_av0 (&want, 0); }
      is_v (&want, 0);
    }
    u16 w[2] = { (u16) (0xc000 | mmod << 5 | 1 << 3 | w1 << 2 | op1), (u16) (w0 << 13 | op0 << 11 | dst << 6 | src0 << 3 | src1) };
    is_check (w, 2, &in, &want, 0, 0);
  }
}

/* neg/abs: Rd = -Rs (S), (NS) (dsp32alu), Rd = -Rs (ALU2op), Rd = ABS Rs */
static void is_negabs (int n)
{
  is_begin ("neg/abs");
  for (int form = 0; form < 4; form++)                    /* 0 -Rs (NS), 1 -Rs (S), 2 the 16-bit -Rs, 3 ABS */
  for (int k = 0; k < IS_NE + n; k++) {
    struct is_st in, want;
    is_rand (&in);
    int src = rnd32 () % 8, dst = rnd32 () % 8;
    u32 x = is_val (k);
    in.r[src] = x;
    want = in;
    u32 r;
    if (form < 2) { r = x == 0x80000000 ? (form ? 0x7fffffff : 0x80000000) : 0u - x; is_v (&want, x == 0x80000000); is_ac0 (&want, x == 0); }
    else if (form == 2) { r = 0u - x; is_v (&want, x == 0x80000000); is_ac0 (&want, x == 0); }
    else { r = x == 0x80000000 ? 0x7fffffff : x >> 31 ? 0u - x : x; is_v (&want, x == 0x80000000); }
    is_nz (&want, r);
    want.r[dst] = r;
    u16 w[2];
    int nw = 2;
    if (form < 2) { w[0] = 0xc407; w[1] = 3 << 14 | form << 13 | dst << 9 | src << 3; }
    else if (form == 2) { w[0] = 0x4000 | 14 << 6 | src << 3 | dst; nw = 1; }
    else { w[0] = 0xc407; w[1] = 2 << 14 | dst << 9 | src << 3; }
    is_check (w, nw, &in, &want, 0, 0);
  }
}

/* addc: Rd = Rs + Rt + AC0, Rd = Rs - Rt + AC0 - 1, (S) and (NS) */
static void is_addc (int n)
{
  is_begin ("addc");
  for (int aop = 0; aop < 2; aop++)
  for (int s = 0; s < 2; s++)
  for (int k = 0; k < IS_NE * IS_NE + n; k++) {
    struct is_st in, want;
    is_rand (&in);
    int src0 = rnd32 () % 8, src1 = rnd32 () % 8, dst = rnd32 () % 8;
    u32 x = k < IS_NE * IS_NE ? is_edge[k / IS_NE] : is_val (IS_NE + k), y = k < IS_NE * IS_NE ? is_edge[k % IS_NE] : is_val (IS_NE + k);
    in.r[src0] = x; in.r[src1] = y;
    x = in.r[src0]; y = in.r[src1];
    want = in;
    int c = !!(in.astat & I_AC0);
    int64_t t = aop == 0 ? (int64_t) (int32_t) x + (int32_t) y + c : (int64_t) (int32_t) x - (int32_t) y + c - 1;
    int ovf = !is_in (t, 1, 32);
    u32 r = s && ovf ? (t < 0 ? 0x80000000 : 0x7fffffff) : (u32) t;
    is_v (&want, ovf); is_nz (&want, r);
    want.r[dst] = r;
    u16 w[2] = { 0xc419, (u16) (aop << 14 | s << 13 | dst << 9 | src0 << 3 | src1) };
    is_check (w, 2, &in, &want, I_AC0 | I_AC0C, 0);
  }
}

/* add/sub, logic: Rd = Rs + Rt, Rs - Rt (dsp32alu (S), (NS); COMP3op), Rs & | ^ Rt, ~Rs */
static void is_alu (int n)
{
  is_begin ("add/sub");
  for (int form = 0; form < 6; form++)                    /* 0 + (NS), 1 + (S), 2 - (NS), 3 - (S), 4 16-bit +, 5 16-bit - */
  for (int k = 0; k < IS_NE * IS_NE + n; k++) {
    struct is_st in, want;
    is_rand (&in);
    int src0 = rnd32 () % 8, src1 = rnd32 () % 8, dst = rnd32 () % 8;
    in.r[src0] = k < IS_NE * IS_NE ? is_edge[k / IS_NE] : is_val (IS_NE + k);
    in.r[src1] = k < IS_NE * IS_NE ? is_edge[k % IS_NE] : is_val (IS_NE + k);
    u32 x = in.r[src0], y = in.r[src1];
    want = in;
    int sub = form == 2 || form == 3 || form == 5, sat = form == 1 || form == 3;
    int64_t t = sub ? (int64_t) (int32_t) x - (int32_t) y : (int64_t) (int32_t) x + (int32_t) y;
    int ovf = !is_in (t, 1, 32);
    u32 r = sat && ovf ? (t < 0 ? 0x80000000 : 0x7fffffff) : (u32) t;
    is_v (&want, ovf); is_nz (&want, r);
    is_ac0 (&want, sub ? x >= y : (u64) x + y > 0xffffffffu);
    want.r[dst] = r;
    u16 w[2];
    int nw = 2;
    if (form < 4) { w[0] = 0xc404; w[1] = sub << 14 | sat << 13 | dst << 9 | src0 << 3 | src1; }
    else { w[0] = 0x5000 | (form - 4) << 9 | dst << 6 | src1 << 3 | src0; nw = 1; }
    is_check (w, nw, &in, &want, 0, 0);
  }
  is_begin ("logic");
  for (int opc = 2; opc < 6; opc++)                       /* &, |, ^ (COMP3op), ~ (ALU2op) */
  for (int k = 0; k < IS_NE + n; k++) {
    struct is_st in, want;
    is_rand (&in);
    int src0 = rnd32 () % 8, src1 = rnd32 () % 8, dst = rnd32 () % 8;
    in.r[src0] = is_val (k); in.r[src1] = is_val (IS_NE + k);
    u32 x = in.r[src0], y = in.r[src1];
    want = in;
    u32 r = opc == 2 ? x & y : opc == 3 ? x | y : opc == 4 ? x ^ y : ~x;
    is_nz (&want, r); is_ac0 (&want, 0); want.astat &= ~(I_V | I_VC);
    want.r[dst] = r;
    u16 w[1] = { (u16) (opc < 5 ? 0x5000 | opc << 9 | dst << 6 | src1 << 3 | src0 : 0x4000 | 15 << 6 | src0 << 3 | dst) };
    is_check (w, 1, &in, &want, 0, 0);
  }
}

/* shifts: Rd >>>= Rs, >>= Rs, <<= Rs (ALU2op) and by uimm5 (LOGI2op) */
static void is_shifts (int n)
{
  static const u32 big[] = { 32, 33, 63, 64, 0x100, 0x10000, 0x7fffffff, 0x80000000, 0x80000001, 0xffffffe0, 0xffffffff };
  is_begin ("shifts");
  for (int form = 0; form < 6; form++)                    /* 0 >>>= R, 1 >>= R, 2 <<= R, 3 >>>= imm, 4 >>= imm, 5 <<= imm */
  for (int k = 0; k < 400 + n; k++) {
    struct is_st in, want;
    is_rand (&in);
    int src = rnd32 () % 8, dst = (src + 1 + rnd32 () % 7) % 8;
    u32 c = k % 3 == 0 ? big[rnd32 () % (sizeof big / sizeof big[0])] : rnd32 () % 32;
    if (form >= 3) c &= 31;
    u32 x = is_val (k);
    if (form < 3) in.r[src] = c;
    in.r[dst] = x;
    want = in;
    int op = form % 3;
    u32 r = op == 0 ? (c > 31 ? (x >> 31 ? 0xffffffff : 0) : (u32) ((int32_t) x >> c))
          : op == 1 ? (c > 31 ? 0 : x >> c) : (c > 31 ? 0 : x << c);
    is_nz (&want, r); want.astat &= ~(I_V | I_VC);
    want.r[dst] = r;
    u16 w[1] = { (u16) (form < 3 ? 0x4000 | op << 6 | src << 3 | dst : 0x4800 | (5 + op) << 8 | c << 3 | dst) };
    is_check (w, 1, &in, &want, 0, 0);
  }
}

/* ptr2op: Pd -= Ps, Pd = Ps << 2, << 1, >> 2, >> 1, (Pd + Ps) << 1, << 2 */
static void is_ptr2op (int n)
{
  is_begin ("ptr2op");
  for (int opc = 0; opc < 8; opc++)
  for (int k = 0; k < IS_NE + n / 4; k++) {
    if (opc == 5) continue;                               /* (BREV: not here) */
    struct is_st in, want;
    is_rand (&in);
    int src = rnd32 () % 6, dst = rnd32 () % 6;
    in.p[src] = is_val (k);
    u32 s = in.p[src], d = in.p[dst];
    want = in;
    want.p[dst] = opc == 0 ? d - s : opc == 1 ? s << 2 : opc == 2 ? s << 1 : opc == 3 ? s >> 2 : opc == 4 ? s >> 1
                : opc == 6 ? (d + s) << 1 : (d + s) << 2;
    u16 w[1] = { (u16) (0x4400 | opc << 6 | src << 3 | dst) };
    is_check (w, 1, &in, &want, 0, 0);
  }
}

/* deposit: DEPOSIT (Rb, Rf), (X) */
static void is_deposit (int n)
{
  is_begin ("deposit");
  for (int x = 0; x < 2; x++)
  for (int k = 0; k < 2000 + n; k++) {
    struct is_st in, want;
    is_rand (&in);
    int src0 = rnd32 () % 8, src1 = rnd32 () % 8, dst = rnd32 () % 8;
    if (src0 == src1) src1 = (src1 + 1) % 8;
    u32 L = k < 17 * 32 ? k % 17 : rnd32 () % 17, p = k < 17 * 32 ? k / 17 : rnd32 () % 32;
    if (k % 50 == 49) L = 17 + rnd32 () % 15;             /* outside the reference's 0 .. 16: as 16 */
    u32 fg = is_val (IS_NE + k) << 16 | p << 8 | L | (rnd32 () & 0xe0e0);   /* (bits 5-7, 13-15: unused) */
    u32 bg = k == 16 * 17 ? 0x00008123 : is_val (IS_NE + k + 1);   /* (k 272: the reference's example, L 0, p 16) */
    in.r[src0] = fg; in.r[src1] = bg;
    if (L > 16) L = 16;
    want = in;
    u64 field = (fg >> 16) & ((1u << L) - 1);
    u32 r;
    if (!x) {
      u64 mask = (((u64) 1 << L) - 1) << p;
      r = (u32) ((bg & ~mask) | field << p);
    } else {
      u32 nb = p + L;
      u64 v = (bg & (((u64) 1 << p) - 1)) | field << p;
      if (nb == 0) r = 0;
      else if (nb >= 32) r = (u32) v;
      else { v &= ((u64) 1 << nb) - 1; if ((v >> (nb - 1)) & 1) v |= ~(((u64) 1 << nb) - 1); r = (u32) v; }
    }
    is_nz (&want, r); is_ac0 (&want, 0); want.astat &= ~(I_V | I_VC);
    want.r[dst] = r;
    u16 w[2] = { 0xc60a, (u16) ((2 + x) << 14 | dst << 9 | src0 << 3 | src1) };
    is_check (w, 2, &in, &want, 0, 0);
  }
}

/* circ: I1 += M2, I1 -= M2 with B1, L1 */
static void is_circ (int n)
{
  is_begin ("circ");
  for (int op = 0; op < 2; op++)
  for (int k = 0; k < 3000 + 4 * n; k++) {
    struct is_st in, want;
    is_rand (&in);
    u32 L = k % 8 == 0 ? 0 : k % 3 ? (rnd32 () % 0x400) + 1 : (is_r32 () & 0x7fffffff) | 1;
    u32 B;
    /* (B + L at most 2^32: a buffer across 2^32 is left out, GAPS A10; k % 4 == 1: one that ends at or near 2^32) */
    if (k % 4 == 1) { u32 back = rnd32 () % (L ? L : 1); B = (u32) (0x100000000ull - L - back); }
    else B = L ? (u32) ((u64) is_r32 () % (0x100000001ull - L)) : is_r32 ();
    u32 off = L ? is_r32 () % L : 0;
    int64_t M = L ? (int64_t) (is_r32 () % L) : (int32_t) is_r32 ();
    if (L && (rnd32 () & 1)) M = -M;
    in.b[1] = B; in.l[1] = L; in.i[1] = B + off; in.m[2] = (u32) M;
    want = in;
    int64_t d = op ? -M : M, o = (int64_t) off + d;
    if (L) { if (d >= 0 && o >= L) o -= L; if (d < 0 && o < 0) o += L; }
    want.i[1] = B + (u32) o;
    u16 w[1] = { (u16) (0x9e60 | op << 4 | 2 << 2 | 1) };
    is_check (w, 1, &in, &want, 0, 0);
  }
}

/* accdual: Rd1 = A1 + A0, Rd0 = A1 - A0 (aop 0), A0 + A1, A0 - A1 (aop 1), (S) and (NS) */
static void is_accdual (int n)
{
  is_begin ("accdual");
  for (int aop = 0; aop < 2; aop++)
  for (int s = 0; s < 2; s++)
  for (int k = 0; k < 500 + n; k++) {
    struct is_st in, want;
    is_rand (&in);
    int dst0 = rnd32 () % 8, dst1 = rnd32 () % 8;
    if (dst0 == dst1) dst1 = (dst1 + 1) % 8;
    if (k % 2) { in.a0w = rnd32 () % 1000; in.a0x = 0; in.a1w = rnd32 () % 1000; in.a1x = 0; }   /* small: no overflow */
    else if (k % 4 == 2) { in.a0x = in.a0w >> 31 ? 0xff : 0; in.a1x = in.a1w >> 31 ? 0xff : 0; }
    want = in;
    int64_t a0 = (int64_t) ((u64) in.a0x << 56 | (u64) in.a0w << 24) >> 24, a1 = (int64_t) ((u64) in.a1x << 56 | (u64) in.a1w << 24) >> 24;
    int64_t v1 = a0 + a1, v0 = aop ? a0 - a1 : a1 - a0;
    is_v (&want, !is_in (v0, 1, 32) || !is_in (v1, 1, 32));
    want.r[dst0] = s ? (u32) is_clamp (v0, 1, 32) : (u32) v0;
    want.r[dst1] = s ? (u32) is_clamp (v1, 1, 32) : (u32) v1;
    u16 w[2] = { 0xc411, (u16) (aop << 14 | s << 13 | dst0 << 9 | dst1 << 6) };
    is_check (w, 2, &in, &want, I_AZ | I_AN | I_AC0 | I_AC0C | I_AC1, 0);
  }
}

/* acc32: A0 += A1 (W32), A0 -= A1 (W32) */
static void is_acc32 (int n)
{
  is_begin ("acc32");
  for (int sub = 0; sub < 2; sub++)
  for (int k = 0; k < 500 + n; k++) {
    struct is_st in, want;
    is_rand (&in);
    if (k % 3 == 0) {                                     /* A0 near the 32-bit edges, A1 small */
      in.a0w = is_edge[rnd32 () % IS_NE] + rnd32 () % 9 - 4; in.a0x = in.a0w >> 31 ? 0xff : 0;
      in.a1w = rnd32 () % 9 - 4; in.a1x = in.a1w >> 31 ? 0xff : 0;
    } else if (k % 3 == 1) { in.a0x = in.a0w >> 31 ? 0xff : 0; in.a1x = in.a1w >> 31 ? 0xff : 0; }
    want = in;
    int64_t a0 = (int64_t) ((u64) in.a0x << 56 | (u64) in.a0w << 24) >> 24, a1 = (int64_t) ((u64) in.a1x << 56 | (u64) in.a1w << 24) >> 24;
    int64_t t = sub ? a0 - a1 : a0 + a1;
    int sat = !is_in (t, 1, 32);
    int64_t r = (int64_t) is_clamp (t, 1, 32);
    want.a0w = (u32) r; want.a0x = r < 0 ? 0xff : 0;
    is_av0 (&want, sat);
    want.astat &= ~(I_AZ | I_AN); want.astat |= (r == 0 ? I_AZ : 0) | (r < 0 ? I_AN : 0);
    u16 w[2] = { 0xc40b, (u16) (sub ? 0xe03f : 0xa03f) };
    is_check (w, 2, &in, &want, I_AC0 | I_AC0C, 0);
  }
}

/* rnd12/20: Rd.L/H = Rs +/- Rt (RND12), (RND20) */
static void is_addrnd (int n)
{
  is_begin ("rnd12/20");
  for (int form = 0; form < 4; form++)                    /* 0 + (RND12), 1 - (RND12), 2 + (RND20), 3 - (RND20) */
  for (int k = 0; k < IS_NE * IS_NE + n; k++) {
    struct is_st in, want;
    is_rand (&in);
    int src0 = rnd32 () % 8, src1 = rnd32 () % 8, dst = rnd32 () % 8, hl = rnd32 () & 1;
    in.r[src0] = k < IS_NE * IS_NE ? is_edge[k / IS_NE] : is_val (IS_NE + k);
    in.r[src1] = k < IS_NE * IS_NE ? is_edge[k % IS_NE] : is_val (IS_NE + k);
    u32 x = in.r[src0], y = in.r[src1];
    want = in;
    int64_t t = form & 1 ? (int64_t) (int32_t) x - (int32_t) y : (int64_t) (int32_t) x + (int32_t) y;
    int n0 = form < 2 ? 12 : 20;
    t = (int64_t) is_rnd (t, n0, 0, 1);                   /* biased: a tie rounds up */
    int ov = form < 2 && !is_in (t, 1, 16);
    u32 r = (u32) is_clamp (t, 1, 16) & 0xffff;
    is_v (&want, ov);
    want.astat &= ~(I_AZ | I_AN); want.astat |= (r == 0 ? I_AZ : 0) | (r >> 15 ? I_AN : 0);
    want.r[dst] = hl ? (r << 16 | (want.r[dst] & 0xffff)) : ((want.r[dst] & 0xffff0000u) | r);
    u16 w[2] = { (u16) (0xc405 | hl << 5), (u16) ((form & 1 ? 1 : 0) << 14 | (form >= 2 ? 2 << 14 | 1 << 12 : 0) | dst << 9 | src0 << 3 | src1) };
    is_check (w, 2, &in, &want, 0, 0);
  }
}

static int selftest_isa (int n)
{
  extern int emu_stop_on_undef;
  emu_stop_on_undef = 0;                                  /* a refused form raises its exception (not a stop) */
  emu_log = 0;
  is_mult32 (n); is_mult16 (n); is_macpair (n); is_negabs (n); is_addc (n); is_alu (n); is_shifts (n);
  is_ptr2op (n); is_deposit (n); is_circ (n); is_accdual (n); is_acc32 (n); is_addrnd (n);
  long cases = 0, bad = 0;
  for (int f = 0; f < is_nf; f++) {
    long b = is_form[f].bad[0] + is_form[f].bad[1] + is_form[f].bad[2];
    printf ("isa: %-8s %8ld runs, %6ld wrong (plain %ld, cached %ld, block engine %ld)\n", is_form[f].name, is_form[f].n, b,
            is_form[f].bad[0], is_form[f].bad[1], is_form[f].bad[2]);
    cases += is_form[f].n; bad += b;
  }
  printf ("isa: %ld runs (3 engines; %ld handed by the block engine to the plain path), %ld wrong: %s\n", cases, is_plainpath, bad,
          bad ? "FAILED" : "all right");
  return bad != 0;
}

int selftest_main (int argc, char **argv)
{
  emu_log = stderr;
  mem_init ();
  if (argc >= 3 && !strcmp (argv[2], "mult")) return selftest_mult ();
  if (argc >= 3 && !strcmp (argv[2], "cplb")) return selftest_cplb ();
  if (argc >= 3 && !strcmp (argv[2], "slots")) return selftest_slots (argc >= 4 ? atoi (argv[3]) : 64);
  if (argc >= 3 && !strcmp (argv[2], "rnd")) return selftest_rnd ();
  if (argc >= 3 && !strcmp (argv[2], "isa")) return selftest_isa (argc >= 4 ? atoi (argv[3]) : 3000);
  if (argc >= 3 && !strcmp (argv[2], "jitdump")) { extern int bfin_jit_dump (int, char **); emu_log = 0; return bfin_jit_dump (argc - 3, argv + 3); }
  if (argc >= 3 && !strcmp (argv[2], "jit")) { extern int bfin_jit_selftest (int); emu_log = 0; return bfin_jit_selftest (argc >= 4 ? atoi (argv[3]) : 100000); }
  if (argc >= 3 && !strcmp (argv[2], "fast")) { extern int bfin_fast_selftest (int); emu_log = 0; return bfin_fast_selftest (argc >= 4 ? atoi (argv[3]) : 8); }
  if (argc >= 3 && !strcmp (argv[1], "--rom-compare"))
    return rom_compare (argv[2], argc >= 4 ? atoi (argv[3]) : 20000, argc >= 5 ? argv[4] : 0);
  if (argc >= 4 && !strcmp (argv[1], "--rom-call")) {
    /* --rom-call ROM ADDR [R0 [R1 [R2 [R3]]]]: one call of the ROM's code and of rom.c's, from the same registers
       (memory: the test's buffers at 0x8fe00000, R0..R3 may point there) */
    if (rom_map_file (argv[2])) return 2;
    u32 addr = strtoul (argv[3], 0, 16);
    memset (&cs, 0, sizeof cs);
    for (int i = 0; i < 8; i++) cs.r[i] = 0xdead0000 + i;
    for (int i = 0; i < 6; i++) cs.p[i] = 0xbeef0000 + i;
    for (int i = 4; i < argc && i < 8; i++) cs.r[i - 4] = strtoul (argv[i], 0, 16);
    if (getenv ("P0")) cs.p[0] = strtoul (getenv ("P0"), 0, 16);
    if (getenv ("MEM")) { const char *m = getenv ("MEM"); for (int i = 0; m[2 * i] && m[2 * i + 1] && i < 4096; i++) { char b[3] = { m[2 * i], m[2 * i + 1], 0 }; cs.mem[i] = strtoul (b, 0, 16); } }
    struct result h, r;
    run_hle (addr, &h);
    u32 hm[8]; for (int i = 0; i < 8; i++) hm[i] = mem_read32 (T_BUF + 4 * i);
    u32 hr[4]; for (int i = 0; i < 4; i++) hr[i] = DREG (i);
    run_rom (addr, &r);
    printf ("ROM   R0 %08x R1 %08x R2 %08x R3 %08x CC %d PC %08x status %d  mem", DREG (0), DREG (1), DREG (2), DREG (3), CCREG, PCREG, r.status);
    for (int i = 0; i < 8; i++) printf (" %08x", mem_read32 (T_BUF + 4 * i));
    printf ("\nrom.c R0 %08x R1 %08x R2 %08x R3 %08x CC %d PC %08x            mem", hr[0], hr[1], hr[2], hr[3], h.cc, h.pc);
    for (int i = 0; i < 8; i++) printf (" %08x", hm[i]);
    printf ("\n");
    return 0;
  }
  fprintf (stderr, "usage: op1emu --self-test mult | isa [N] | --rom-compare ROM [N [ADDR]] | --rom-call ROM ADDR [R0..R3]\n");
  return 2;
}
