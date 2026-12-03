/* open-field emulator: realistic timing, off unless asked for (--timing unit).
 *
 * Off, nothing here runs and the emulator computes what it computed before, byte for byte. On, two things change:
 *
 *  1. Devices take time (tm_dev). The emulator answers the disk at yaffs's functions and the tapes' raw partitions at
 *     the RSI driver's block functions (src/hle_fs.c, src/hle_dev.c): at once, so no thread ever waited on storage.
 *     On the unit those calls wait on the eMMC: the RSI driver submits a transfer and takes the semaphore its
 *     interrupt gives (0x8c05f3ac -> 0x8c04eb1c (semaphore, -1)), and other threads run meanwhile. Here the answer
 *     is still made at once, but the calling thread is then made to wait as long as the unit's would: it calls
 *     FreeRTOS's vTaskDelay (0x8c051478) for the ticks that come closest, so the scheduler runs the other threads,
 *     and returns to its caller with the answer when the delay is over. The eMMC serves one request at a time (a
 *     queue: a request waits for the one before), the tick's rounding is carried per thread, and a wait too short
 *     for a tick, or one asked where a task cannot sleep (no task running, the scheduler suspended, interrupts
 *     masked), spins in the firmware's own busy-wait (0x11a002ec, microseconds) or stalls the core.
 *  2. The core counts cycles as a Blackfin+ would (tm_cpu): src/timing_cpu.c.
 *
 * Every figure is a parameter (--tp NAME=VALUE); research/emulator.md, "Timing", says where each comes from.
 */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "emu.h"
typedef int64_t s64;
void emu_advance (u64 n);

int tm_dev, tm_cpu;               /* --timing unit: both; --timing dev / cpu: one */
int tm_log;                       /* --timing-log: every device wait to emu.log */

/* the parameters (microseconds unless named otherwise); research/emulator.md "Timing" has their evidence */
struct tm_param { const char *name; double v; const char *what; };
static struct tm_param tp[] = {
  /* the eMMC through the RSI driver */
  { "emmc_cmd_us", 60, "a command's own time: the command, the DMA's start, the interrupt and the semaphore" },
  { "emmc_rd_ns_b", 48.0, "reading, per byte (20.8 MB/s: 8 tracks' 6,383 us per 128 KiB chunk on the unit)" },
  { "emmc_wr_ns_b", 80.0, "writing, per byte" },
  { "emmc_wr_busy_us", 300, "the card's busy time after a write command" },
  { "emmc_flush_us", 3000, "CMD6 FLUSH_CACHE (EXT_CSD 32): the card's write cache to the flash" },
  { "emmc_switch_us", 500, "another CMD6 switch" },
  /* yaffs2 on the eMMC, by call */
  { "yaffs_chunk", 2048, "yaffs's chunk, bytes" },
  { "yaffs_rd_chunk_us", 44, "a chunk read's yaffs and driver time beyond the eMMC's transfer (the loader's reads on the unit: 142 us a 2 KiB chunk, 98 of them the transfer)" },
  { "yaffs_call_us", 25, "any yaffs call's own work (the lock, the object's lookup)" },
  { "yaffs_open_us", 80, "an open's lookup of the path, beyond a call" },
  { "yaffs_hdr_writes_open", 1, "object headers written by an open that creates or truncates" },
  { "yaffs_hdr_writes_close", 1, "object headers written by the close of a written file" },
  { "yaffs_hdr_writes_rename", 2, "object headers written by a rename" },
  { "yaffs_hdr_writes_unlink", 1, "object headers written by an unlink / rmdir" },
  { "yaffs_hdr_writes_mkdir", 1, "object headers written by a mkdir" },
  { "yaffs_sync_us", 2000, "yaffs_sync: what is cached, and the checkpoint" },
  /* other devices */
  { "i2c_byte_us", 22.5, "an I2C byte at 400 kHz (9 bits)" },
  { "i2c_call_us", 60, "an I2C transfer's queue to the worker and back" },
  { "te_period_us", 17067, "the display's TE pulse: the median of the base's 'a frame every' means over 171 periods of 128 frames with none missed on the unit (p10 17,056, p90 17,088): 58.6 a second" },
  { "busy_max_us", 250, "waits up to this long spin in the firmware's busy-wait instead of sleeping" },
  { "rom_slice_us", 2, "a boot ROM call (src/rom.c) dearer than this is charged in steps an interrupt can enter between, as on the unit; 0: in one step, as before 2026-12-02 (late audio interrupts under --timing unit)" },
  { 0, 0, 0 }
};
double tm_p (const char *name)
{
  for (int i = 0; tp[i].name; i++) if (!strcmp (tp[i].name, name)) return tp[i].v;
  fprintf (stderr, "timing: no parameter %s\n", name);
  exit (2);
}
/* the CPU model's parameters live in src/timing_cpu.c; --tp sets either */
int tm_cpu_param_set (const char *name, double v);
void tm_cpu_params_log (void);
int tm_param_set (const char *nv)
{
  char n[64];
  const char *eq = strchr (nv, '=');
  if (!eq || eq - nv >= (int) sizeof n) return -1;
  memcpy (n, nv, eq - nv); n[eq - nv] = 0;
  double v = atof (eq + 1);
  for (int i = 0; tp[i].name; i++) if (!strcmp (tp[i].name, n)) { tp[i].v = v; return 0; }
  return tm_cpu_param_set (n, v);
}
int tm_option (const char *mode)
{
  if (!strcmp (mode, "unit")) tm_dev = tm_cpu = 1;
  else if (!strcmp (mode, "dev")) tm_dev = 1;
  else if (!strcmp (mode, "cpu")) tm_cpu = 1;
  else if (!strcmp (mode, "off")) tm_dev = tm_cpu = 0;
  else return -1;
  return 0;
}

static inline u64 us_cycles (double us) { return (u64) (us * (CCLK_HZ / 1000000) + 0.5); }

/* ------------------------------------------------------------------ a thread made to wait */

#define FW_VTASKDELAY   0x8c051478u    /* vTaskDelay (ticks): read; the main loop sleeps 8 ms with it */
#define FW_BUSY_US      0x11a002ecu    /* the firmware's busy-wait (microseconds), on its clock (CYCLES) */
#define FW_SCHED_SUSP   0x11802f4cu    /* uxSchedulerSuspended: vTaskDelay asserts it is 0 (0x8c051498) */
#define FW_CURRENT_TCB  0x11802f24u    /* pxCurrentTCB */
#define TM_RETURN_PC    0x0400ffb0u    /* a boot ROM address nothing uses: the wait returns here */
#define TM_MAGIC        0x544d5754u    /* 'TMWT' */
#define TM_FRAME        32             /* the bytes the wait keeps on the thread's stack */

static u64 tm_waits, tm_sleeps, tm_spins, tm_stalls, tm_wait_cycles;
static struct { u32 tcb; s64 err; } carry[64];
static s64 *carry_of (u32 tcb)
{
  for (int i = 0; i < 64; i++) if (carry[i].tcb == tcb) return &carry[i].err;
  for (int i = 0; i < 64; i++) if (!carry[i].tcb) { carry[i].tcb = tcb; carry[i].err = 0; return &carry[i].err; }
  return &carry[0].err;
}

/* the next core timer tick and its period, in core cycles (src/emu.c) */
int emu_ctimer_next (u64 *when, u64 *period);

/* the hooked function has made its answer (R0, R1) and set PC to the caller's return address; now the thread waits
   `cycles` before that return takes effect */
static void redirect (u32 fn, u32 r0)
{
  u32 sp = SPREG - TM_FRAME;
  mem_write32 (sp + 12, TM_MAGIC);
  mem_write32 (sp + 16, DREG (0));
  mem_write32 (sp + 20, DREG (1));
  mem_write32 (sp + 24, PCREG);
  mem_write32 (sp + 28, SPREG);
  SPREG = sp;
  DREG (0) = r0;
  RETSREG = TM_RETURN_PC;
  PCREG = fn;
}
static int h_tm_return (u32 pc, void *a)
{
  u32 sp = SPREG;
  if (mem_read32 (sp + 12) != TM_MAGIC || mem_read32 (sp + 28) != sp + TM_FRAME) {
    emu_stop ("timing: a return to %08x with no wait of ours on the stack (SP %08x)", pc, sp);
    return 1;
  }
  DREG (0) = mem_read32 (sp + 16);
  DREG (1) = mem_read32 (sp + 20);
  PCREG = mem_read32 (sp + 24);
  mem_write32 (sp + 12, 0);
  SPREG = sp + TM_FRAME;
  return 1;
}

void tm_block (u64 cycles, const char *what)
{
  if (!cycles) return;
  tm_waits++;
  tm_wait_cycles += cycles;
  int user = !(cec.ipend & ~(IVG_EMU_B | IVG_IRPTEN_B));
  int masked = (cec.imask & ~IVG_UNMASKABLE_B) == 0;
  u64 now = emu_time, next, period;
  u32 tcb = mem_read32 (FW_CURRENT_TCB);
  if (user && !masked && !mem_read32 (FW_SCHED_SUSP) && tcb && emu_ctimer_next (&next, &period)
      && cycles > us_cycles (tm_p ("busy_max_us"))) {
    /* sleep: vTaskDelay (n) wakes at the n-th tick from now (next + (n - 1) period); n chosen nearest the target,
       less what this thread's earlier sleeps overshot */
    s64 *err = carry_of (tcb);
    s64 target = (s64) (now + cycles) - *err;
    /* the wake nearest the target: now (no sleep at all, when the thread's sleeps so far overshot), or the n-th tick */
    s64 n = target <= (s64) next ? 1 : 1 + (s64) ((target - (s64) next + (s64) period / 2) / (s64) period);
    if (n < 1) n = 1;
    s64 wake = (s64) next + (n - 1) * (s64) period;
    if (n == 1 && target - (s64) now < (s64) next - target) {
      *err += (s64) now - (s64) (now + cycles);
      if (tm_log) LOG ("timing: %.6f %s: wait %.1f us: not taken (carried %+.1f us)\n", (double) now / CCLK_HZ, what,
                       cycles / 400.0, *err / 400.0);
      return;
    }
    *err += wake - (s64) (now + cycles);
    if (tm_log) LOG ("timing: %.6f %s: wait %.1f us: %s sleeps %lld tick(s), wakes at %.6f (carried %+.1f us)\n",
                     (double) now / CCLK_HZ, what, cycles / 400.0, (char *) mem_ptr (tcb + 52) ? (char *) mem_ptr (tcb + 52) : "?",
                     (long long) n, (double) wake / CCLK_HZ, *err / 400.0);
    tm_sleeps++;
    redirect (FW_VTASKDELAY, (u32) n);
    return;
  }
  if (!masked && cycles >= 400) {
    /* spin in the firmware's busy-wait: interrupts are taken meanwhile, lower threads wait */
    u32 us = (u32) ((cycles + 200) / 400);
    if (tm_log) LOG ("timing: %.6f %s: wait %.1f us: spins (%s)\n", (double) now / CCLK_HZ, what, cycles / 400.0,
                     user ? "short" : "not a task");
    tm_spins++;
    redirect (FW_BUSY_US, us);
    return;
  }
  /* interrupts masked (or under a microsecond): the core stalls */
  if (tm_log) LOG ("timing: %.6f %s: wait %.1f us: the core stalls\n", (double) now / CCLK_HZ, what, cycles / 400.0);
  tm_stalls++;
  emu_advance (cycles);
}

/* ------------------------------------------------------------------ a boot ROM call's time, interruptible
 * src/rom.c answers the boot ROM's functions (memcpy, memset, the float library ...) in one step, and the cycle model
 * gives each its cost (timing_rom.h: a + b x R2). Charged in one step, a long one (a memcpy of a megabyte: about 3 ms)
 * held every event and interrupt off for its whole time: SPORT0's block event then came late, two blocks came at
 * the same moment and the firmware logged `sport[403]: Warning: late audio IRQ` (1,000-2,000 times in 10 minutes of
 * the owner's set, a step in the sound at each). On the unit the ROM's code is plain code: an interrupt enters it
 * between any two instructions (the Blackfin+ Programming Reference, "Events and Interrupts"). So a call dearer than
 * rom_slice_us returns at once with its answer, and the thread then burns the cost at TM_BURN_PC, an address of
 * the boot ROM nothing uses: each visit advances the clock to the next event at most, runs the events and lets a
 * latched interrupt in. The count left and the return address live on the thread's own stack, so an interrupt or a
 * task switch in between is fine. Interrupts masked: nothing enters, as on the unit. */
#define TM_BURN_PC      0x0400ffa0u
#define TM_BURN_MAGIC   0x544d4255u    /* 'TMBU' */
static u64 tm_burns, tm_burn_cycles, tm_burn_entered;
void events_run (void);
extern u64 event_next;
extern volatile int cec_pending;
void tm_rom_charge (u64 cycles, int returned, const char *what)
{
  if (tm_log && cycles >= 40000) LOG ("timing: %.6f the ROM's %s from %08x: %.1f us%s\n", (double) emu_time / CCLK_HZ, what, PCREG, cycles / 400.0,
                                      tm_p ("rom_slice_us") > 0 && returned ? ", burnt interruptibly" : " in one step");
  if (!returned || cycles <= us_cycles (tm_p ("rom_slice_us")) || tm_p ("rom_slice_us") <= 0) { emu_time += cycles; return; }
  u32 sp = SPREG - TM_FRAME;
  mem_write32 (sp + 12, TM_BURN_MAGIC);
  mem_write32 (sp + 16, (u32) cycles);
  mem_write32 (sp + 20, (u32) (cycles >> 32));
  mem_write32 (sp + 24, PCREG);
  mem_write32 (sp + 28, SPREG);
  SPREG = sp;
  PCREG = TM_BURN_PC;
  tm_burns++; tm_burn_cycles += cycles;
}
static int h_tm_burn (u32 pc, void *a)
{
  u32 sp = SPREG;
  if (mem_read32 (sp + 12) != TM_BURN_MAGIC || mem_read32 (sp + 28) != sp + TM_FRAME) {
    emu_stop ("timing: a ROM call's time to burn at %08x with no frame of ours on the stack (SP %08x)", pc, sp);
    return 1;
  }
  u64 left = mem_read32 (sp + 16) | (u64) mem_read32 (sp + 20) << 32, step = left;
  if (event_next <= emu_time) step = 0;
  else if (event_next - emu_time < step) step = event_next - emu_time;
  if (step) emu_advance (step);
  left -= step;
  if (!left) {
    PCREG = mem_read32 (sp + 24);
    mem_write32 (sp + 12, 0);
    SPREG = sp + TM_FRAME;
    return 1;
  }
  mem_write32 (sp + 16, (u32) left);
  mem_write32 (sp + 20, (u32) (left >> 32));
  if (emu_time >= event_next) events_run ();
  if (cec_pending) { u32 before = PCREG; cec_check (); if (PCREG != before) tm_burn_entered++; }
  return 1;
}

/* ------------------------------------------------------------------ the eMMC: one request at a time */

static u64 emmc_free;             /* when the eMMC finishes what it was given */
static u64 emmc_busy_cycles, emmc_requests;
/* a request of `service` cycles on the eMMC, made now: the caller waits for the requests before it and for its own */
/* wbuf (src/wbuf.c), a STAND-IN: this tree's eMMC is a model of times only (no IDMAC, no source 72), so its busy time
   is given to --wbuf as the window in which the IDMAC would be moving data. A register-level eMMC host calls
   wb_note_event itself and this goes */
extern int wb_on, wb_standin; void wb_note_event (const char *what);
static void wb_emmc_start (void *a) { wb_note_event ("emmc busy start (stand-in for the IDMAC)"); }
static void wb_emmc_end (void *a) { wb_note_event ("emmc busy end (stand-in for the IDMAC)"); }
void tm_emmc (u64 service, const char *what)
{
  u64 start = emu_time > emmc_free ? emu_time : emmc_free;
  emmc_free = start + service;
  if (__builtin_expect (wb_on, 0) && wb_standin) { event_at (start, wb_emmc_start, 0); event_at (emmc_free, wb_emmc_end, 0); }   /* wbuf */
  emmc_busy_cycles += service;
  emmc_requests++;
  tm_block (emmc_free - emu_time, what);
}
u64 tm_emmc_transfer (u32 bytes, int write)
{
  double us = tm_p ("emmc_cmd_us") + bytes * (write ? tm_p ("emmc_wr_ns_b") : tm_p ("emmc_rd_ns_b")) / 1000.0;
  if (write) us += tm_p ("emmc_wr_busy_us");
  return us_cycles (us);
}

/* the RSI driver's block functions (src/hle_dev.c): n blocks of 512 bytes */
void tm_rsi (u32 blocks, int write)
{
  tm_emmc (tm_emmc_transfer (blocks * 512, write), write ? "rsi write" : "rsi read");
}
/* CMD6 SWITCH (index, value) */
void tm_rsi_switch (u32 index)
{
  tm_emmc (us_cycles (tm_p ("emmc_cmd_us") + (index == 32 ? tm_p ("emmc_flush_us") : tm_p ("emmc_switch_us"))), index == 32 ? "rsi flush" : "rsi switch");
}

/* yaffs's calls (src/hle_fs.c): kind, the bytes moved, and whether the call wrote object headers */
enum { YF_OPEN, YF_OPEN_W, YF_CLOSE, YF_CLOSE_W, YF_READ, YF_WRITE, YF_SEEK, YF_STAT, YF_UNLINK, YF_RENAME, YF_MKDIR,
       YF_DIR, YF_SYNC, YF_OTHER, YF_DIR_LONG };
static u64 yf_count[16], yf_cycles[16];
void tm_yaffs (int kind, u32 bytes, const char *what)
{
  double chunk = tm_p ("yaffs_chunk");
  u64 cpu = us_cycles (tm_p ("yaffs_call_us")), io = 0;
  u32 chunks = (u32) ((bytes + chunk - 1) / chunk);
  u64 hdr = tm_emmc_transfer ((u32) chunk, 1);
  switch (kind) {
  case YF_OPEN: cpu += us_cycles (tm_p ("yaffs_open_us")); break;
  case YF_OPEN_W: cpu += us_cycles (tm_p ("yaffs_open_us")); io = hdr * (u64) tm_p ("yaffs_hdr_writes_open"); break;
  case YF_CLOSE: break;
  case YF_CLOSE_W: io = hdr * (u64) tm_p ("yaffs_hdr_writes_close"); break;
  case YF_READ:                    /* a chunk: its transfer and yaffs's and the driver's time (the command's in it) */
    io = chunks * us_cycles (chunk * tm_p ("emmc_rd_ns_b") / 1000.0 + tm_p ("yaffs_rd_chunk_us"));
    break;
  case YF_WRITE: io = chunks * hdr; break;
  case YF_UNLINK: io = hdr * (u64) tm_p ("yaffs_hdr_writes_unlink"); break;
  case YF_RENAME: io = hdr * (u64) tm_p ("yaffs_hdr_writes_rename"); break;
  case YF_MKDIR: io = hdr * (u64) tm_p ("yaffs_hdr_writes_mkdir"); break;
  case YF_SYNC: io = us_cycles (tm_p ("yaffs_sync_us")); break;
  case YF_DIR_LONG:                /* readdir of a long name: its object's header read */
    io = us_cycles (chunk * tm_p ("emmc_rd_ns_b") / 1000.0 + tm_p ("yaffs_rd_chunk_us"));
    break;
  default: break;
  }
  yf_count[kind]++;
  yf_cycles[kind] += cpu + io;
  if (io) tm_emmc (cpu + io, what);
  else tm_block (cpu, what);
}

/* an I2C transfer of `bytes` bytes (the address and register bytes counted by the caller) */
void tm_i2c (u32 bytes)
{
  static u64 i2c_free;
  u64 service = us_cycles (tm_p ("i2c_call_us") + bytes * tm_p ("i2c_byte_us"));
  u64 start = emu_time > i2c_free ? emu_time : i2c_free;
  i2c_free = start + service;
  tm_block (i2c_free - emu_time, "i2c");
}

u64 tm_te_period (void) { return us_cycles (tm_p ("te_period_us")); }

void tm_cpu_init (void);
void tm_init (void)
{
  if (!tm_dev && !tm_cpu) return;
  hook_add (TM_RETURN_PC, h_tm_return, 0, "timing: a wait's return");
  if (tm_cpu) hook_add (TM_BURN_PC, h_tm_burn, 0, "timing: a ROM call's time");
  LOG ("timing: on (devices %s, cycles %s)\n", tm_dev ? "yes" : "no", tm_cpu ? "yes" : "no");
  for (int i = 0; tp[i].name; i++) LOG ("timing: %s = %g (%s)\n", tp[i].name, tp[i].v, tp[i].what);
  if (tm_cpu) tm_cpu_init ();
}

void tm_cpu_report (void);
void tm_report (void)
{
  if (!tm_dev && !tm_cpu) return;
  static const char *yn[] = { "open", "open (writes)", "close", "close (written)", "read", "write", "seek", "stat",
                              "unlink", "rename", "mkdir", "dir", "sync", "other", "readdir (long name)" };
  LOG ("timing: %llu waits (%.3f s in all): %llu sleeps, %llu spins, %llu stalls; the eMMC busy %.3f s for %llu requests\n",
       (unsigned long long) tm_waits, (double) tm_wait_cycles / CCLK_HZ, (unsigned long long) tm_sleeps,
       (unsigned long long) tm_spins, (unsigned long long) tm_stalls, (double) emmc_busy_cycles / CCLK_HZ,
       (unsigned long long) emmc_requests);
  for (int k = 0; k < 15; k++)
    if (yf_count[k]) LOG ("timing: yaffs %-16s %8llu calls, %10.3f ms\n", yn[k], (unsigned long long) yf_count[k],
                          (double) yf_cycles[k] / (CCLK_HZ / 1000));
  if (tm_burns) LOG ("timing: %llu boot ROM calls over rom_slice_us burnt %.3f ms interruptibly; interrupts entered %llu times meanwhile\n",
                     (unsigned long long) tm_burns, (double) tm_burn_cycles / (CCLK_HZ / 1000), (unsigned long long) tm_burn_entered);
  if (tm_cpu) tm_cpu_report ();
  { void wb_report (void); wb_report (); }   /* wbuf (src/wbuf.c) */
}

/* ------------------------------------------------------------------ --self-test romslice [US]
 * A long boot ROM call under the cycle model must let an event and an interrupt in on time, as the unit's ROM code
 * does. The test calls the ROM's memset (64 KiB: about 670 us by timing_rom.h) with an event due 10 us into it that
 * latches IVG13, and checks: the event runs within one microsecond of its time, IVG13's handler is entered within
 * 2 us, the call's memory and its whole cost are there when it returns. US sets rom_slice_us (0: the old way, one
 * step, which fails it). */
int emu_run_until (u32 pc);
void mem_init (void); void devices_init (void); void rom_init (void); u64 tm_rom_cost (u32 pc);
extern FILE *emu_log;
static u64 st_ev_due, st_ev_at, st_irq_at;
static void st_event (void *a) { st_ev_at = emu_time; cec_latch (cpu, 13); }
static int st_irq_hook (u32 pc, void *a) { if (!st_irq_at) st_irq_at = emu_time; return 0; }
int tm_selftest (int argc, char **argv)
{
  emu_log = fopen ("/dev/null", "w");
  mem_init ();
  devices_init ();
  rom_init ();
  tm_cpu = 1;
  tm_init ();
  if (argc >= 4) { char nv[64]; snprintf (nv, sizeof nv, "rom_slice_us=%s", argv[3]); tm_param_set (nv); }
  const u32 E = 0x85000000, H = 0x85000100, DST = 0x85100000, N = 65536;
  mem_write16 (E, 0x0000); mem_write16 (E + 2, 0x0000);        /* NOPs: the caller, after the call */
  mem_write16 (H, 0x0011);                                     /* IVG13's handler: RTI */
  hook_add (H, st_irq_hook, 0, "self-test: IVG13 entered");
  memset (&cpu->state, 0, sizeof cpu->state);
  cec.ipend = 1u << 15; cec.imask = 0xffff; cec.ilat = 0; cec.evt[13] = H;
  SPREG = 0x80100000; RETSREG = E; PCREG = 0x04022ea8;         /* memset (DST, 0x5a, N), called from E */
  DREG (0) = DST; DREG (1) = 0x5a; DREG (2) = N;
  u64 t0 = emu_time, cost = tm_rom_cost (0x04022ea8);
  st_ev_due = t0 + 4000;
  event_at (st_ev_due, st_event, 0);
  int done = emu_run_until (E);
  u64 t1 = emu_time;
  int fill = 1;
  for (u32 i = 0; i < N; i += 4) if (mem_read32 (DST + i) != 0x5a5a5a5au) { fill = 0; break; }
  int n = 0, fail = 0;
#define T(what, ok) do { n++; if (!(ok)) fail++; printf ("  %s: %s\n", (ok) ? "ok  " : "FAIL", what); } while (0)
  printf ("--self-test romslice (rom_slice_us = %g): memset of %u bytes, its cost %.1f us; an event due 10 us in\n",
          tm_p ("rom_slice_us"), N, cost / 400.0);
  printf ("  the event ran %.2f us late; IVG13 entered %.2f us after the event's time; the call returned after %.1f us\n",
          st_ev_at ? (st_ev_at - st_ev_due) / 400.0 : -1.0, st_irq_at ? (st_irq_at - st_ev_due) / 400.0 : -1.0, (t1 - t0) / 400.0);
  T ("the call returns to its caller", done && PCREG == E);
  T ("the memory is set", fill);
  T ("the event runs within 1 us of its time, inside the call", st_ev_at && st_ev_at - st_ev_due <= 400);
  T ("the latched interrupt is entered within 2 us", st_irq_at && st_irq_at - st_ev_due <= 800);
  T ("the call's whole cost has gone by when it returns", t1 - t0 >= cost);
  T ("the stack is as before the call", SPREG == 0x80100000);
#undef T
  printf ("%d checks, %d failed\n", n, fail);
  return fail != 0;
}
