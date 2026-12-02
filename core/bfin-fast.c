#include <stddef.h>
/* emulator-perf (speed), tier 2: the block engine. Included at the end of core/bfin-sim.c (it runs the decoders
   there through dce_exec, the decoded-instruction cache's own steps).

   A block is the decoded forms (dce_x, as the decoded-instruction cache keeps them) of a straight run of
   instructions in one 4 KiB page: from its first instruction to the first of
     - an instruction whose decoder can jump or wait (ProgCtrl but NOP, BRCC, UJUMP, CALLa, LoopSetup, the
       debug forms), included as the block's last;
     - an instruction the cache does not take (the 8-byte forms, a 32-bit word in a slot, an illegal word, one
       that starts past 0xff8 in its page, a page the core may not fetch from at once), left out;
     - an address with a hook (src/emu.c), left out: the plain path runs the hook;
     - the page's end, or FB_MAXN instructions.
   bfin_fast_run () runs blocks one after another. For every instruction it does what the run loop and step_once
   do (src/emu.c), in their order: the ring of PCs; did_jump; dce_exec (the cached path's steps); the next PC, the
   long way at either loop's last instruction; emu_time and emu_insns; the events; a latched interrupt. A block
   is left when the PC is not the next instruction's (a jump, a loop's turn, an interrupt, an exception's longjmp
   out of it), when its page was written (the page's count of writes, emu_code_gen, checked before each
   instruction, as each cache entry checks it), and at every 65536th instruction (the run loop's periodic work and
   its instruction limit happen there, at the same instruction as before). What the plain loop checks once an
   instruction and a block cannot hold (a hook at the address, the boot ROM's range) is checked at the block's
   first instruction, and nothing in a block can meet them later. With a debugging option (--break, --trap,
   --trace-from, --ckpt-trace) or --no-fast the plain loop runs. */

extern bu32 ring[4096];
extern int stop_flag;
extern unsigned char *hook_page;
extern int emu_rom_real;
extern uint64_t emu_insns, event_next, fb_due, fb_due_all;
extern volatile int cec_pending;
void cec_check (void);
void events_run (void);
int hook_at (bu32 pc);

/* an instruction of a block: its decoded form, the handler that runs it and the decoders of its slots. Handlers
   (core/bfin-fast-gen.c, made by tools/gen_fast.py) come in two kinds:
     - fh_fn, plain: one instruction, returning its length (dce_exec's steps for one length and one decoder, with
       the decoder's switch bits fixed; or fh_generic, dce_exec itself). The self-test runs these.
     - th_fn, threaded: the same body, then the instruction's epilogue (TH_MID, TH_LAST below) and, by a tail call,
       the next instruction's handler; the chain returns to bfin_fast_run only to leave (0, 1, 2 as it returns).
   gen and epoch are the block's: its page's count of writes and the arena's generation when it was made. */
/* a guaranteed tail call (each handler calls the next as its last act, so the chain never grows the stack); the
   profile's instrumented build (make pgo) cannot keep that guarantee and is built with TH_NO_MUSTTAIL: its calls are
   ordinary (most still tail calls), and the chain returns to bfin_fast_run at least every 65536 instructions */
#ifdef TH_NO_MUSTTAIL
#define TH_TAIL
#else
#define TH_TAIL __attribute__((musttail))
#endif
struct fins;
typedef bu32 (*fh_fn) (SIM_CPU *cpu, const struct fins *f, bu32 pc);
typedef int (*th_fn) (SIM_CPU *cpu, const struct fins *x, bu32 pc);
typedef void (*fs_fn) (SIM_CPU *cpu, bu16 w, bu32 pc);       /* the decoder of a slot of a multi-issue instruction */
struct fins
{
  th_fn h;
  union
  {
    struct { fs_fn s1, s2; };                                   /* a multi-issue instruction's slots */
    struct { const struct fins *succ; bu32 succ_pc, succ_epoch; };   /* any other's: the block it went on to last */
  };
  bu32 gen, epoch;
  struct dce_x x;
  bu16 off, idx;        /* its place in its block, in bytes from the block's first instruction and in entries */
};

#define FB_TAB_BITS 15
#define FB_MAXN 48
#define FB_ARENA (1u << 20)
struct fblock { bu32 pc, gen, epoch, span; bu16 n, pad; bu32 first; };   /* span: the block's bytes */
static struct fblock fb_tab[1 << FB_TAB_BITS];
static struct fins fb_arena[FB_ARENA];

/* emulator-timing (--timing unit / cpu, src/timing_cpu.c): every instruction of a block made while the cycle model is
   on gets th_tm as its handler; th_tm hands the model the instruction's description (made with the block) before
   the instruction's own handler runs, from tm_real. Without the model blocks are made as before. */
extern int tm_cpu;
void tm_classify (void *dsc, bu32 pc, const bu16 *words, int len);
size_t tm_dsc_size (void);
void tm_step_dsc (const void *dsc, bu32 pc, int len);
static th_fn *tm_real;
static unsigned char *tm_dscs;
static size_t tm_dsz;
extern bu32 tm_iline, tm_next_pc;
extern bu64 tm_ready[12], tm_stall_reg;
extern int spec_on;
static int
th_tm (SIM_CPU *cpu, const struct fins *x, bu32 pc)
{
  size_t i = x - fb_arena;
  const unsigned char *d = tm_dscs + i * tm_dsz;
  bu32 len = x->x.len;
  /* (speed) the next instruction in line, in the fetch line the core is in: with nothing for the model to do (the
     description's first byte 0), only where the core goes next; with only address registers to wait for (2), that
     wait here; anything else, the model's whole step */
  if (__builtin_expect (pc == tm_next_pc && (pc >> 5) == tm_iline && ((pc + len - 1) >> 5) == tm_iline && d[0] != 1
			&& !(spec_on && (pc == LBREG (0) || pc == LBREG (1))), 1))   /* spec (src/spec.c): a loop's bottom through the step */
    {
      if (d[0])
	{
	  bu32 use = *(const bu16 *) (d + 8);
	  bu64 r = 0;
	  while (use)
	    {
	      int k = __builtin_ctz (use);
	      use &= use - 1;
	      if (tm_ready[k] > r)
		r = tm_ready[k];
	    }
	  if (r > emu_time)
	    {
	      tm_stall_reg += r - emu_time;
	      emu_time = r;
	    }
	}
      tm_next_pc = pc + len;
    }
  else
    tm_step_dsc (d, pc, len);
  TH_TAIL return tm_real[i] (cpu, x, pc);
}
static bu32 fb_used, fb_epoch = 1;
/* emulator-jit (core/bfin-jit.c, included at the end of this file): hot blocks' runs of instructions compiled */
static int jit_on (void);
static void jit_flush (void);
static void jit_count_block (struct fins *f);
unsigned long long fb_builds, fb_flushes, fb_entries, fb_plain, fb_gen_rebuilds, fb_build_insns;
/* OP1EMU_FAST_STATS=1: the block engine's counts on stderr at the stop (never otherwise: stderr is compared) */
void
bfin_fast_stats (void)
{
  if (!getenv ("OP1EMU_FAST_STATS"))
    return;
  fprintf (stderr, "fast: %llu blocks made (%llu instructions, %llu of them again after a write to their page), %llu flushes, %llu block entries, %llu instructions for the plain path\n",
	   fb_builds, fb_build_insns, fb_gen_rebuilds, fb_flushes, fb_entries, fb_plain);
}

/* every block made again (a hook added, the arena full) */
void
bfin_fast_flush (void)
{
  fb_epoch++;
  fb_used = 0;
  fb_flushes++;
  jit_flush ();
}

static int th_dispatch (SIM_CPU *cpu, const struct fins *x, bu32 pc);
static int th_again (SIM_CPU *cpu, const struct fins *x, bu32 pc);
static int th_slow (SIM_CPU *cpu, const struct fins *x, bu32 pc);
static int th_mid_lb (SIM_CPU *cpu, const struct fins *x, bu32 pc);
static int th_due (SIM_CPU *cpu, const struct fins *x, bu32 pc);
static int th_due_pure (SIM_CPU *cpu, const struct fins *x, bu32 pc);
static int th_due_last (SIM_CPU *cpu, const struct fins *x, bu32 pc);

/* emulator-perf (speed): one test of the clock in an epilogue, for the run loop's four (an event due, an interrupt
   latched, the 65536th instruction, a stop). fb_due and fb_due_all (src/emu.c) are set here from the state as it is
   and lowered by whatever makes a test due earlier (an event scheduled; fb_due_all to 0 when cec_pending or stop_flag
   is set). The clock goes up by at least one an instruction (every CYCLE_DELAY and bfin_dly at least 1, checked at
   bfin_fast_run's start: fb_due_ok; stalls and idle only add) while the count goes up by one, so by the 65536th
   instruction the clock has reached fb_due. Hence: when any of the four is due after an instruction, emu_time >=
   fb_due_all (and emu_time >= fb_due for the two a PURE handler tests); the converse need not hold, and the epilogue's
   slow side (th_due, th_due_pure, th_due_last) makes the old tests themselves first and, when none is due, goes on
   exactly as the old epilogue did, with the deadlines set again. */
static int fb_due_ok;
static inline void
fb_due_set (void)
{
  uint64_t t = emu_time + (0x10000 - (emu_insns & 0xffff));
  if (event_next < t)
    t = event_next;
  if (__builtin_expect (!fb_due_ok, 0))
    t = 0;
  fb_due = t;
  fb_due_all = (cec_pending != 0) | (stop_flag != 0) ? 0 : t;
}

/* The epilogue of an instruction in a block's middle: one that cannot end a block (fb_ends), so did_jump is not set
   by it (only an instruction that ends a block sets it; an exception leaves by longjmp) and its length is its
   decoded length. step_once's and the run loop's steps, in their order: the next PC (the long way at either
   loop's last instruction: th_mid_lb), emu_time, emu_insns; when an event is due, an interrupt latched, the
   65536th instruction done or the emulator stopping, th_slow does the rest as the run loop would; else, when the
   page was not written, the ring and the next instruction of the block (after the last, the sentinel entry:
   th_dispatch). */
#define TH_MID(len_expr) \
  do { \
    const bu32 len_ = (len_expr); \
    if (__builtin_expect (pc == LBREG (0) || pc == LBREG (1), 0)) \
      TH_TAIL return th_mid_lb (cpu, x, pc); \
    PCREG = pc + len_; \
    emu_time += CYCLE_DELAY; \
    emu_insns++; \
    if (__builtin_expect (emu_time >= fb_due_all, 0)) \
      TH_TAIL return th_due (cpu, x, pc); \
    if (__builtin_expect (emu_code_gen[pc >> 12] != x->gen, 0)) \
      TH_TAIL return th_dispatch (cpu, x, pc); \
    x++; \
    pc += len_; \
    ring[emu_insns & 4095] = pc; \
    TH_TAIL return x->h (cpu, x, pc); \
  } while (0)

/* TH_MID for a decoder that touches neither memory nor a device (PURE16, PURE32 in tools/gen_fast.py): it cannot
   have written a page, latched an interrupt or stopped the emulator (but by longjmp), so the page's count, cec_pending
   and stop_flag are as the instruction before left them, which its own epilogue looked at; th_slow, when events or
   the 65536th instruction send it there, looks at all of them again */
#define TH_MID_PURE(len_expr) \
  do { \
    const bu32 len_ = (len_expr); \
    if (__builtin_expect (pc == LBREG (0) || pc == LBREG (1), 0)) \
      TH_TAIL return th_mid_lb (cpu, x, pc); \
    PCREG = pc + len_; \
    emu_time += CYCLE_DELAY; \
    emu_insns++; \
    if (__builtin_expect (emu_time >= fb_due, 0)) \
      TH_TAIL return th_due_pure (cpu, x, pc); \
    x++; \
    pc += len_; \
    ring[emu_insns & 4095] = pc; \
    TH_TAIL return x->h (cpu, x, pc); \
  } while (0)

/* The epilogue of a block's last instruction when it can jump (did_jump was cleared before it): all of step_once's
   and the run loop's steps, then the next block */
#define TH_LAST(len_expr) \
  do { \
    bu32 len_ = (len_expr); \
    if (pc != LBREG (0) && pc != LBREG (1)) \
      { \
	if (!BFIN_CPU_STATE.did_jump && len_) \
	  PCREG = pc + len_; \
      } \
    else \
      { \
	if (!BFIN_CPU_STATE.did_jump) \
	  PCREG = hwloop_get_next_pc (cpu, pc, len_); \
	for (int l_ = 1; l_ >= 0; --l_) \
	  if (LCREG (l_) && pc == LBREG (l_)) \
	    { \
	      LCREG (l_)--; \
	      if (LCREG (l_)) \
		break; \
	    } \
      } \
    emu_time += CYCLE_DELAY; \
    emu_insns++; \
    if (__builtin_expect (emu_time >= fb_due_all, 0)) \
      TH_TAIL return th_due_last (cpu, x, pc); \
    TH_TAIL return th_again (cpu, x, pc); \
  } while (0)

static bu32 fh_generic (SIM_CPU *cpu, const struct fins *f, bu32 pc) { return dce_exec (cpu, &f->x, pc); }
static int th_generic_mid (SIM_CPU *cpu, const struct fins *x, bu32 pc) { dce_exec (cpu, &x->x, pc); TH_MID (x->x.len); }
static int th_generic_last (SIM_CPU *cpu, const struct fins *x, bu32 pc)
{
  BFIN_CPU_STATE.did_jump = false;
  bu32 len = dce_exec (cpu, &x->x, pc);
  TH_LAST (len);
}
#include "bfin-fast-gen.c"

/* An instruction the decoded cache does not take, in a block: interp_insn_bfin, which is what the plain path runs
   for it (step_once -> interp_insn_bfin_cached -> dce_fill fails -> interp_insn_bfin), fetching its words itself.
   Taken only where the page may be fetched from at once and the instruction cannot reach past the page's end
   (the 8-byte Blackfin+ forms: a register = imm32 into groups 0 to 5 and the absolute loads and stores go on; a
   jump, a call, any other uncached word ends the block) */
static int th_uncached_mid (SIM_CPU *cpu, const struct fins *x, bu32 pc) { bu32 len = interp_insn_bfin (cpu, pc); TH_MID (len); }
static int th_uncached_last (SIM_CPU *cpu, const struct fins *x, bu32 pc)
{
  BFIN_CPU_STATE.did_jump = false;
  bu32 len = interp_insn_bfin (cpu, pc);
  TH_LAST (len);
}

/* the rest of TH_MID's epilogue, after emu_time and emu_insns: events, an interrupt, the 65536th instruction (back
   to the run loop, 0), a stop (2); then, as before, the next instruction or the next block */
static int
th_slow (SIM_CPU *cpu, const struct fins *x, bu32 pc)
{
  bu32 len = x->x.len;
  if (emu_time >= event_next)
    events_run ();
  if (cec_pending)
    cec_check ();
  if ((emu_insns & 0xffff) == 0)
    return 0;
  if (stop_flag)
    return 2;
  fb_due_set ();
  if (PCREG != pc + len || fb_epoch != x->epoch || emu_code_gen[pc >> 12] != x->gen)
    TH_TAIL return th_again (cpu, x, pc);
  x++;
  pc += len;
  ring[emu_insns & 4095] = pc;
  TH_TAIL return x->h (cpu, x, pc);
}

/* (speed) TH_MID's slow side: its old tests; none due, what it did then (the deadlines set again) */
static int
th_due (SIM_CPU *cpu, const struct fins *x, bu32 pc)
{
  if ((emu_time >= event_next) | (cec_pending != 0) | ((emu_insns & 0xffff) == 0) | (stop_flag != 0))
    TH_TAIL return th_slow (cpu, x, pc);
  fb_due_set ();
  if (__builtin_expect (emu_code_gen[pc >> 12] != x->gen, 0))
    TH_TAIL return th_dispatch (cpu, x, pc);
  bu32 len = PCREG - pc;              /* TH_MID's len_: it set PCREG to pc + len_ */
  x++;
  pc += len;
  ring[emu_insns & 4095] = pc;
  TH_TAIL return x->h (cpu, x, pc);
}
/* TH_MID_PURE's */
static int
th_due_pure (SIM_CPU *cpu, const struct fins *x, bu32 pc)
{
  if ((emu_time >= event_next) | ((emu_insns & 0xffff) == 0))
    TH_TAIL return th_slow (cpu, x, pc);
  fb_due_set ();
  bu32 len = PCREG - pc;
  x++;
  pc += len;
  ring[emu_insns & 4095] = pc;
  TH_TAIL return x->h (cpu, x, pc);
}
/* TH_LAST's: its old steps */
static int
th_due_last (SIM_CPU *cpu, const struct fins *x, bu32 pc)
{
  if (__builtin_expect (emu_time >= event_next, 0))
    events_run ();
  if (__builtin_expect (cec_pending, 0))
    cec_check ();
  if (__builtin_expect ((emu_insns & 0xffff) == 0, 0))
    return 0;
  if (__builtin_expect (stop_flag, 0))
    return 2;
  fb_due_set ();
  TH_TAIL return th_again (cpu, x, pc);
}

/* the next block, after an instruction x at pc of a block: when the PC is that block's own first instruction (a
   hardware loop's turn, a branch back to the block's start) and the block still holds (no flush since it was made:
   no hook added; its page not written), its first instruction's handler at once: what th_dispatch would find there
   (a block starts only where th_dispatch found no hook; a block of the same generation and the same count of writes
   was decoded from the same words), without the lookup; else th_dispatch */
static int
th_again (SIM_CPU *cpu, const struct fins *x, bu32 pc)
{
  if (PCREG == pc - x->off && fb_epoch == x->epoch && emu_code_gen[pc >> 12] == x->gen)
    {
      const struct fins *first = x - x->idx;
      ring[emu_insns & 4095] = PCREG;
      TH_TAIL return first->h (cpu, first, PCREG);
    }
  /* (speed) the block this instruction went on to last time, when the PC is its start again and it still holds (no
     flush since: the same generation; its page not written): what th_dispatch would find there, for the same
     reasons as above */
  if (x->x.len != 8)
    {
      const struct fins *t = x->succ;
      if (t && PCREG == x->succ_pc && x->succ_epoch == fb_epoch && emu_code_gen[PCREG >> 12] == t->gen)
	{
	  ring[emu_insns & 4095] = PCREG;
	  TH_TAIL return t->h (cpu, t, PCREG);
	}
    }
  TH_TAIL return th_dispatch (cpu, x, pc);
}

/* an instruction in a block's middle at LB0 or LB1: step_once's long way (did_jump is clear: TH_MID), then on */
static int
th_mid_lb (SIM_CPU *cpu, const struct fins *x, bu32 pc)
{
  bu32 len = x->x.len;
  PCREG = hwloop_get_next_pc (cpu, pc, len);
  for (int l = 1; l >= 0; --l)
    if (LCREG (l) && pc == LBREG (l))
      {
	LCREG (l)--;
	if (LCREG (l))
	  break;
      }
  emu_time += CYCLE_DELAY;
  emu_insns++;
  TH_TAIL return th_slow (cpu, x, pc);
}

/* the decoders whose instructions end a block: they can set the PC (did_jump), wait (IDLE), raise or return from
   an event, or change what an interrupt finds (CLI, STI, RAISE); NOP (0x0000) is ProgCtrl and goes on. Also the
   two forms that can write LB0 or LB1 (a register move into LB0/LB1, a pop into them) */
static inline int
fb_ends (int d, bu16 w)
{
  switch (d)
    {
    case D_ProgCtrl: return w != 0x0000;
    case D_UJUMP: case D_CALLa: case D_LoopSetup:
    case D_psedoDEBUG: case D_psedoOChar: case D_dbg_assert:
      return 1;
    case D_BRCC:           /* its handler goes on when not taken, leaves the block when taken (tools/gen_fast.py) */
      return 0;
    case D_REGMV:          /* gd 6 (LC0 LT0 LB0 LC1 LT1 LB1), dst 2 or 5 */
      return ((w >> 9) & 7) == 6 && (((w >> 3) & 7) == 2 || ((w >> 3) & 7) == 5);
    case D_PushPopReg:     /* W 0 (a pop), grp 6, reg 2 or 5 */
      return !((w >> 6) & 1) && ((w >> 3) & 7) == 6 && ((w & 7) == 2 || (w & 7) == 5);
    }
  return 0;
}

static int
fb_build (struct fblock *b, bu32 pc)
{
  bu32 page = pc >> 12, at = pc;
  int n = 0;
  if (fb_used + FB_MAXN + 1 > FB_ARENA)
    bfin_fast_flush ();
  struct fins *f = &fb_arena[fb_used];
  const bu32 gen = emu_code_gen[page];
  while (n < FB_MAXN)
    {
      if (n && __builtin_expect (hook_page[page], 0) && hook_at (at))
	break;
      if (!dce_decode (&f[n].x, at))
	{
	  /* an 8-byte Blackfin+ form (0xD800..0xDFFF), whole in a page the core may fetch from at once */
	  if (!emu_page_x[page] || (at & 0xfff) > 0xff8)
	    break;
	  bu16 w0 = IFETCH (at);
	  if ((w0 & 0xf800) != 0xd800)
	    break;
	  bu16 w3 = IFETCH (at + 6);
	  memset (&f[n].x, 0, sizeof f[n].x);
	  f[n].x.w[0] = w0;
	  f[n].x.len = 8;
	  f[n].x.d0 = D_ILL;
	  f[n].s1 = f[n].s2 = 0;
	  /* the forms that go on, as decode_bfplus64 reads them: DAxx with grp 0..5 (iw3 0), D800 (iw3's free bits 0);
	     their length is 8 */
	  int go_on = ((w0 & 0xff00) == 0xda00 && w3 == 0 && ((w0 >> 3) & 0x1f) <= 5) || (w0 == 0xd800 && (w3 & ~0x0e47) == 0);
	  f[n].h = go_on ? th_uncached_mid : th_uncached_last;
	  emu_code_page[page] = 1;
	  at += 8;
	  n++;
	  if (!go_on || (at >> 12) != page)
	    break;
	  continue;
	}
      emu_code_page[page] = 1;
      const struct dce_x *e = &f[n].x;
      /* (a slot that holds a conditional branch, which a multi-issue instruction's handler does not follow, ends the
	 block too) */
      int last = fb_ends (e->d0, e->w[0])
	|| (e->len == 8 && ((e->w[2] && (fb_ends (e->d1, e->w[2]) || e->d1 == D_BRCC))
			    || (e->w[3] && (fb_ends (e->d2, e->w[3]) || e->d2 == D_BRCC))));
      if (!last)
	f[n].h = th_pick (e);
      else if ((e->len == 2 && e->d0 == D_UJUMP) || (e->len == 4 && e->d0 == D_CALLa))
	f[n].h = th_pick (e);                  /* their handlers end with TH_LAST */
      else
	f[n].h = th_generic_last;
      f[n].s1 = e->len == 8 && e->w[2] ? fs_pick (e->d1, e->w[2]) : 0;
      f[n].s2 = e->len == 8 && e->w[3] ? fs_pick (e->d2, e->w[3]) : 0;
      at += e->len;
      n++;
      if (last || (at >> 12) != page)
	break;
    }
  if (!n)
    return 0;
  if (tm_cpu)
    {
      if (!tm_real)
	{
	  tm_dsz = tm_dsc_size ();
	  tm_real = calloc (FB_ARENA, sizeof *tm_real);
	  tm_dscs = calloc (FB_ARENA, tm_dsz);
	}
      for (int i = 0, a = 0; i < n; a += f[i].x.len, i++)
	{
	  size_t k = &f[i] - fb_arena;
	  tm_real[k] = f[i].h;
	  tm_classify (tm_dscs + k * tm_dsz, pc + a, f[i].x.w, f[i].x.len);
	  f[i].h = th_tm;
	}
    }
  for (int i = 0, off = 0; i <= n; i++)
    {
      f[i].gen = gen;
      f[i].epoch = fb_epoch;
      f[i].off = off;
      f[i].idx = i;
      off += f[i].x.len;
    }
  f[n].h = th_again;                 /* the sentinel: after a last instruction that cannot jump, the next block */
  memset (&f[n].x, 0, sizeof f[n].x);
  f[n].succ = 0;
  if (b->pc == pc && b->epoch == fb_epoch)
    fb_gen_rebuilds++;
  fb_build_insns += n;
  b->pc = pc;
  b->span = at - pc;
  b->gen = gen;
  b->epoch = fb_epoch;
  b->n = n;
  b->first = fb_used;
  if (jit_on ())
    jit_count_block (f);               /* emulator-jit: counted, compiled when hot */
  fb_used += n + 1;
  fb_builds++;
  return 1;
}

/* the block at PCREG, and its first instruction's handler; 1 when the instruction at PCREG is for the plain path
   (a hook there, the boot ROM's range, not cacheable) */
static int
th_dispatch (SIM_CPU *cpu, const struct fins *from, bu32 unused_pc)
{
  bu32 pc = PCREG, page = pc >> 12;
  if (__builtin_expect (hook_page[page], 0) && hook_at (pc))
    return fb_plain++, 1;
  if (__builtin_expect ((pc >> 20) == 0x040, 0) && !emu_rom_real)
    return fb_plain++, 1;
  struct fblock *b = &fb_tab[(pc >> 1) & ((1 << FB_TAB_BITS) - 1)];
  if (__builtin_expect (b->pc != pc || b->epoch != fb_epoch || b->gen != emu_code_gen[page], 0))
    if (!fb_build (b, pc))
      return fb_plain++, 1;
  fb_entries++;
  const struct fins *x = &fb_arena[b->first];
  /* (speed) kept in the entry that came here (not a multi-issue instruction's: its slots are there), while that
     entry's block is of this generation (so no flush has given its place to another block) */
  if (from && from->x.len != 8 && from->epoch == fb_epoch)
    {
      struct fins *w = (struct fins *) from;
      w->succ = x;
      w->succ_pc = pc;
      w->succ_epoch = fb_epoch;
    }
  ring[emu_insns & 4095] = pc;
  TH_TAIL return x->h (cpu, x, pc);
}

/* runs blocks from PCREG: 0 after an instruction that is the 65536th (the run loop's periodic work is due), 1 when
   the instruction at PCREG is for the plain path, 2 when the emulator stops */
int
bfin_fast_run (SIM_CPU *cpu)
{
  /* (speed) the deadlines from the state as it is: the clock, the count, the events, cec_pending and stop_flag may
     have been set anyhow since the engine last ran; and whether every cycle count is at least one (fb_due_set) */
  int ok = 1;
  for (int i = 0; i < DLY_N; i++)
    ok &= bfin_dly[i] >= 1;
  fb_due_ok = ok;
  fb_due_set ();
  return th_dispatch (cpu, 0, 0);
}

/* --self-test fast [ROUNDS]: every 16-bit word that has a specialized handler, and 200000 random words of each
   32-bit decoder that has one, run through that handler and through fh_generic (dce_exec) from the same random
   state: the whole bfin_cpu_state (the per-instruction scratch included), the CEC, the clock and a 1 MiB window of
   memory the pointers aim into must come out the same, and the same exception, if any. */
int emu_guard (void (*fn) (void *), void *arg);
extern int emu_stop_on_undef;
extern SIM_CPU *cpu;
void mem_write_buf (bu32 a, const void *buf, bu32 n);
void mem_read_buf (bu32 a, void *buf, bu32 n);
struct fst_call { fh_fn h; const struct fins *x; bu32 pc, len; };
static void fst_run (void *a) { struct fst_call *c = a; c->len = c->h (cpu, c->x, c->pc); }
static bu64 fst_seed = 0x9e3779b97f4a7c15ull;
static bu32 fst_rand (void) { fst_seed ^= fst_seed << 13; fst_seed ^= fst_seed >> 7; fst_seed ^= fst_seed << 17; return (bu32) (fst_seed >> 16); }
#define FST_MEM 0x80200000u
#define FST_SIZE 0x100000u
static void
fst_state (void)
{
  struct bfin_cpu_state *st = &cpu->state;
  bu32 *w = (bu32 *) st;
  for (size_t i = 0; i < sizeof *st / 4; i++) w[i] = fst_rand ();
  for (int i = 0; i < 8; i++) if (fst_rand () & 1) DREG (i) = FST_MEM + 0x40000 + (fst_rand () & 0x7fffc);
  for (int i = 0; i < 8; i++) PREG (i) = FST_MEM + 0x40000 + (fst_rand () & 0x7fffc) + (fst_rand () % 4 == 0 ? fst_rand () & 3 : 0);
  for (int i = 0; i < 4; i++)
    {
      IREG (i) = FST_MEM + 0x40000 + (fst_rand () & 0x7fffc);
      BREG (i) = IREG (i) - (fst_rand () & 0xfc);
      LREG (i) = fst_rand () & 1 ? 0 : 0x100 + (fst_rand () & 0x3fc);
      MREG (i) = (bu32) (bs32) (bs16) fst_rand () & ~3u;
    }
  /* the ASTAT flags are bits; the per-instruction scratch as dce_exec leaves it between instructions */
  ASTATREG (ac0) &= 1; ASTATREG (ac0_copy) &= 1; ASTATREG (ac1) &= 1; ASTATREG (an) &= 1; ASTATREG (aq) &= 1;
  ASTATREG (av0) &= 1; ASTATREG (av1) &= 1; ASTATREG (av0s) &= 1; ASTATREG (av1s) &= 1; ASTATREG (az) &= 1;
  ASTATREG (cc) &= 1; ASTATREG (v) &= 1; ASTATREG (v_copy) &= 1; ASTATREG (vs) &= 1; ASTATREG (rnd_mod) &= 1;
  ASTATREG (v_internal) &= 1; ASTATREG (astat_reserved) = 0;
  AXREG (0) &= 0xff; AXREG (1) &= 0xff;
  LCREG (0) &= 7; LCREG (1) &= 7;
  LBREG (0) = LBREG (1) = 0x80000000;
  SYSCFGREG = 0x30 | (fst_rand () & 0x42);
  st->did_jump = false; st->insn_len = 0; st->cycle_delay = 1; st->n_stores = 0; st->group = BFIN_PARALLEL_NONE;
  st->dis_algn_expt = 0; st->multi_pc = 0;
  memset (st->stores, 0, sizeof st->stores);
  /* half the time, leftovers of an earlier instruction in the scratch the lean steps leave as they are (queued
     writes not to be made again, DISALGNEXCPT's bit, INSN_LEN): a decoder that read them would differ */
  if (fst_rand () & 1)
    {
      static bu32 junk[20];
      st->n_stores = fst_rand () % 20;
      for (int i = 0; i < 20; i++) { st->stores[i].addr = &junk[i]; st->stores[i].val = fst_rand (); }
      st->dis_algn_expt = fst_rand () & 1;
      st->insn_len = (fst_rand () & 1) ? 0 : 2 << (fst_rand () % 3);
    }
}
/* what an instruction's handler is compared on: the architectural state, and of the scratch what is read after it
   (did_jump, cycle_delay) or at the next instruction's start (the group) */
static int
fst_same (const struct bfin_cpu_state *a, const struct bfin_cpu_state *b)
{
  return !memcmp (a, b, offsetof (struct bfin_cpu_state, did_jump)) && a->did_jump == b->did_jump
    && a->cycle_delay == b->cycle_delay && a->group == b->group;
}
int
bfin_fast_selftest (int rounds)
{
  extern struct cec_state { bu32 evt[16]; bu32 evt_override, imask, ipend, ilat, iprio; bu32 sid; } cec;
  static unsigned char mem0[FST_SIZE], mema[FST_SIZE];
  struct bfin_cpu_state s0, sa;
  struct cec_state c0, ca;
  emu_stop_on_undef = 0;
  extern unsigned char *mem_ptr (bu32);
  unsigned char *sbx = mem_ptr (FST_MEM);
  if (!sbx || mem_ptr (FST_MEM + FST_SIZE - 1) != sbx + FST_SIZE - 1) { printf ("fast: no sandbox\n"); return 2; }
  for (bu32 i = 0; i < FST_SIZE; i += 4) { bu32 v = fst_rand (); memcpy (mem0 + i, &v, 4); }
  long tested = 0, forms = 0, fails = 0, excepts = 0;
  for (int pass = 0; pass < 4; pass++)
    for (bu32 k = 0; k < (pass == 3 ? 2000u * C8_N : pass ? 20000u * 10 : 0x10000u); k++)
      {
	struct fins fx;
	struct dce_x x;
	memset (&x, 0, sizeof x);
	memset (&fx, 0, sizeof fx);
	if (!pass)
	  {
	    if ((k & 0xc000) == 0xc000 || dis16[k] == D_ILL)
	      continue;
	    x.w[0] = k; x.len = 2; x.d0 = dis16[k];
	  }
	else
	  {
	    static const int cls[10] = { D_LDIMMhalf, D_CALLa, D_LDSTidxI, D_linkage, D_dsp32mac, D_mult32, D_dsp32mult, D_addc, D_dsp32alu, D_dsp32shiftimm };
	    int want = cls[k % 10];
	    bu16 w0;
	    if (want == D_linkage)
	      w0 = 0xe800 | (fst_rand () & 1);              /* bit 11 is the form's own here, not multi-issue */
	    else
	      do w0 = 0xc000 | (fst_rand () & 0x37ff); while (dis32[w0 & 0x3fff] != want);   /* not multi-issue */
	    x.w[0] = w0; x.w[1] = fst_rand (); x.len = 4; x.d0 = want;
	  }
	if (pass == 2)
	  {
	    /* multi-issue: slot 0 one of the decoders with a handler of their own, the multi-issue bit set; each slot
	       a word of a decoder a slot holds, or NOP; the forms dce_decode would refuse are left out */
	    static const int cls[6] = { D_MNOP_OR_MAC, D_dsp32mac, D_dsp32alu, D_mult32, D_dsp32mult, D_dsp32shiftimm };
	    static const int scls[8] = { D_LDST, D_LDSTii, D_dspLDST, D_dagMODik, D_dagMODim, D_LDSTpmod, D_LDSTiiFP, D_ILL };
	    int want = cls[k % 6];
	    bu16 w0, w1 = fst_rand (), sw[2];
	    if (k % 12 == 0) w1 = (w1 & 0x01ff) | 0x1800;      /* MNOP */
	    do w0 = 0xc800 | (fst_rand () & 0x37ff); while (dis32[w0 & 0x3fff] != want || (w0 & 0xe800) == 0xe800);
	    for (int j = 0; j < 2; j++)
	      {
		int sc = scls[fst_rand () % 8];
		bu16 v;
		if (sc == D_ILL) v = 0;
		else do v = fst_rand () & 0xbfff; while (dis16[v] != sc);
		sw[j] = v;
	      }
	    x.w[0] = w0; x.w[1] = w1; x.w[2] = sw[0]; x.w[3] = sw[1]; x.len = 8; x.d0 = want;
	    x.d1 = dis16[sw[0]]; x.d2 = dis16[sw[1]];
	  }
	if (pass == 3)
	  {
	    /* the multi-issue forms with a handler of their own (COMBO8 in tools/gen_fast.py): random words with the
	       form's fixed bits, drawn again until the form's handler is the one picked */
	    int c = k % C8_N;
	    do
	      {
		for (int j = 0; j < 4; j++)
		  x.w[j] = (bu16) ((fst_rand () & ~c8_bits[c][2 * j]) | c8_bits[c][2 * j + 1]);
		x.len = 8; x.d0 = dis32[x.w[0] & 0x3fff]; x.d1 = dis16[x.w[2]]; x.d2 = dis16[x.w[3]];
	      }
	    while (c8_find (&x) != c || (x.w[2] && (x.d1 == D_ILL || (x.w[2] & 0xc000) == 0xc000))
		   || (x.w[3] && (x.d2 == D_ILL || (x.w[3] & 0xc000) == 0xc000)));
	  }
	if (pass >= 2 && k == 0)
	  {
	    printf (pass == 2 ? "fast: and the 32-bit words: %ld forms, %ld runs (%ld with an exception), %ld differ\n"
		    : "fast: and the multi-issue words: %ld forms, %ld runs (%ld with an exception), %ld differ\n", forms, tested, excepts, fails);
	    fflush (stdout);
	  }
	fx.x = x;
	fh_fn fxh = fh_pick (&x);
	fx.s1 = x.len == 8 && x.w[2] ? fs_pick (x.d1, x.w[2]) : 0;
	fx.s2 = x.len == 8 && x.w[3] ? fs_pick (x.d2, x.w[3]) : 0;
	if (pass == 1 && k == 0)
	  {
	    printf ("fast: the 16-bit words: %ld forms, %ld runs (%ld with an exception), %ld differ\n", forms, tested, excepts, fails);
	    fflush (stdout);
	  }
	fh_fn h = fxh;
	if (h == fh_generic)
	  continue;
	forms++;
	for (int r = 0; r < rounds; r++)
	  {
	    bu32 pc = 0x80100000 + 2 * (fst_rand () & 0x7ff);
	    fst_state ();
	    PCREG = pc;
	    cec.ipend = (fst_rand () & 1) ? 0x8000 : 0; cec.imask = 0x1f | (fst_rand () & 0xffe0); cec.ilat = 0;
	    cec.evt[3] = 0x80300000;
	    s0 = cpu->state; c0 = cec;
	    uint64_t t0 = emu_time;
	    memcpy (sbx, mem0, FST_SIZE);
	    struct fst_call ca_ = { h, &fx, pc, 0 };
	    int ra = emu_guard (fst_run, &ca_);
	    sa = cpu->state; ca = cec;
	    uint64_t ta = emu_time;
	    memcpy (mema, sbx, FST_SIZE);
	    cpu->state = s0; cec = c0; emu_time = t0;
	    memcpy (sbx, mem0, FST_SIZE);
	    struct fst_call cb_ = { fh_generic, &fx, pc, 0 };
	    int rb = emu_guard (fst_run, &cb_);
	    int same = ra == rb && (ra || ca_.len == cb_.len) && fst_same (&sa, &cpu->state)
	      && !memcmp (&ca, &cec, sizeof ca) && ta == emu_time;
	    if (same)
	      {
		same = !memcmp (mema, sbx, FST_SIZE);
	      }
	    tested++;
	    excepts += ra != 0;
	    if (!same && fails++ < 20)
	      printf ("DIFFERS: %04x %04x %04x %04x (len %d, decoder %d): exception %d / %d\n", x.w[0], x.w[1], x.w[2], x.w[3], x.len, x.d0, ra, rb);
	    emu_time = t0;
	  }
      }
  printf ("fast: %ld forms, %ld runs (%ld with an exception), %ld differ\n", forms, tested, excepts, fails);
  return fails != 0;
}

/* emulator-jit */
#if defined(__aarch64__) && defined(__APPLE__)
#include "bfin-jit.c"
#else
#include "bfin-jit-none.c"
#endif
