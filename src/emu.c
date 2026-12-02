/* open-field emulator of the OP-1 Field (ADSP-BF707, Blackfin+).
 *
 * The instruction semantics are GDB 14.2's bfin-sim.c (core/), with the Blackfin+ forms added.
 * Everything else is here: the memory map of the BF707, the LDR boot stream, the core event controller,
 * the core timer, the run loop with hooks, and the log of what the firmware touched.
 */
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <signal.h>
#include <time.h>
#include <sys/stat.h>
#include <stddef.h>
#include "emu.h"

static SIM_CPU cpu0;
SIM_CPU *cpu = &cpu0;
u64 emu_time, emu_insns;
u64 fb_due, fb_due_all;           /* emulator-perf: the block engine's deadlines (events, below) */
FILE *emu_log;
int emu_verbose;
char emu_out_dir[512] = "out";
uint32_t emu_watch_lo = 0, emu_watch_hi = 0;
u8 *hook_page;

/* ------------------------------------------------------------------ memory */

uint8_t **emu_page;
static uint8_t **emu_page_raw;                       /* every RAM page, always (emu_page may leave out pages the CPLBs deny) */
uint8_t **emu_page_r, **emu_page_w, **emu_page_x;   /* the core's tables (CPLBs, below) */
static u32 *ram_pages;                               /* the pages that are RAM, for the CPLB tables */
static int n_ram_pages;
static uint8_t **chk_r, **chk_w, **tm_page;          /* emulator-timing: the CPLB check's tables, the timed table (below) */
static void tm_page_sync (void);
extern int tm_cpu;
unsigned char *emu_code_page;    /* 1 where a 4 KiB page holds cached instructions (core/bfin-sim.c) */
uint32_t *emu_code_gen;          /* each page's count of writes since its instructions were cached */
#define RING 4096
u32 ring[RING];                 /* (emulator-perf: also the block engine's, core/bfin-fast.c) */
static jmp_buf step_jb;
struct region { u32 base, size; u8 *mem; const char *name; };
static struct region regions[] = {
  { 0x11800000, 0x8000, 0, "L1 data A" },
  { 0x11900000, 0x8000, 0, "L1 data B" },
  { 0x11a00000, 0x10000, 0, "L1 code" },
  { 0x11b00000, 0x4000, 0, "L1 scratch" },
  { 0x08000000, 0x100000, 0, "L2" },
  { 0x80000000, 0x10000000, 0, "DDR" },
};
#define NREGIONS (sizeof regions / sizeof regions[0])

void bfin_dispatch_init (void);
void mem_init (void)
{
  bfin_dispatch_init ();
  emu_page = calloc (1 << 20, sizeof (u8 *));
  emu_page_raw = calloc (1 << 20, sizeof (u8 *));
  emu_code_page = calloc (1 << 20, 1);
  emu_code_gen = calloc (1 << 20, sizeof (uint32_t));
  hook_page = calloc (1 << 20, 1);
  ram_pages = calloc (1 << 17, sizeof (u32));
  for (unsigned i = 0; i < NREGIONS; i++) {
    regions[i].mem = calloc (1, regions[i].size);
    { void pa_garbage (u8 *, u32, const char *); pa_garbage (regions[i].mem, regions[i].size, regions[i].name); }
    for (u32 off = 0; off < regions[i].size; off += 4096) {
      emu_page[(regions[i].base + off) >> 12] = emu_page_raw[(regions[i].base + off) >> 12] = regions[i].mem + off;
      ram_pages[n_ram_pages++] = (regions[i].base + off) >> 12;
    }
  }
  emu_page_r = emu_page_w = emu_page_x = emu_page;
  chk_r = chk_w = emu_page;
  if (tm_cpu) { tm_page_sync (); emu_page_r = emu_page_w = tm_page; }   /* emulator-timing */
}

/* more RAM where the emulator puts something of its own (the boot ROM's data tables) */
void mem_map (u32 base, u32 size)
{
  u8 *m = calloc (1, size);
  for (u32 off = 0; off < size; off += 4096) {
    if (!emu_page_raw[(base + off) >> 12] && n_ram_pages < (1 << 17)) ram_pages[n_ram_pages++] = (base + off) >> 12;
    emu_page[(base + off) >> 12] = emu_page_raw[(base + off) >> 12] = m + off;
  }
  tm_page_sync ();                 /* emulator-timing (nothing without it) */
}

/* (speed) the host's side looks in the core's read or write table first, which holds the same page wherever the
   CPLBs let the core through, and falls back to emu_page: one table hot in the host's caches, not two */
static inline u8 *host_page_r (u32 pg) { u8 *p = emu_page_r[pg]; return p ? p : emu_page_raw[pg]; }
static inline u8 *host_page_w (u32 pg) { u8 *p = emu_page_w[pg]; return p ? p : emu_page_raw[pg]; }
u8 *mem_ptr (u32 a)
{
  u8 *p = host_page_r (a >> 12);
  return p ? p + (a & 0xfff) : 0;
}
/* the host's side (the loader, HLE, reports): RAM as it is, no CPLB */
static uint32_t raw_read_split (uint32_t a, int size);
static void raw_write_split (uint32_t a, int size, uint32_t v);
u32 mem_read32 (u32 a) { u8 *p = host_page_r (a >> 12); if (p && (a & 0xfff) <= 0xffc) return *(u32 *) (p + (a & 0xfff)); return raw_read_split (a, 4); }
u16 mem_read16 (u32 a) { u8 *p = host_page_r (a >> 12); if (p && (a & 0xfff) <= 0xffe) return *(u16 *) (p + (a & 0xfff)); return raw_read_split (a, 2); }
u8 mem_read8 (u32 a) { u8 *p = host_page_r (a >> 12); return p ? p[a & 0xfff] : raw_read_split (a, 1); }
extern int pa_l1par;
static inline void host_write (u32 a, int size, u32 v)
{
  u8 *p = host_page_w (a >> 12);
  if (__builtin_expect (pa_l1par, 0) && a - 0x11800000u < 0x400000u) { void pa_l1_mark (u32, u32); pa_l1_mark (a, size); }
  emu_code_write (a);
  if (__builtin_expect (a - emu_watch_lo < emu_watch_hi - emu_watch_lo, 0)) emu_watch_hit (a, size, v);
  if (p && (a & 0xfff) <= (u32) (0x1000 - size)) { memcpy (p + (a & 0xfff), &v, size); return; }
  raw_write_split (a, size, v);
}
void mem_write32 (u32 a, u32 v) { host_write (a, 4, v); }
void mem_write16 (u32 a, u16 v) { host_write (a, 2, v); }
void mem_write8 (u32 a, u8 v) { host_write (a, 1, v); }
int mem_read_str (u32 a, char *buf, int max)
{
  int i;
  for (i = 0; i < max - 1; i++) {
    u8 *p = mem_ptr (a + i);
    if (!p || !*p) break;
    buf[i] = *p;
  }
  buf[i] = 0;
  return i;
}
void mem_read_buf (u32 a, void *buf, u32 n)
{
  u8 *b = buf;
  for (u32 i = 0; i < n; i++) { u8 *p = mem_ptr (a + i); b[i] = p ? *p : 0; }
}
void mem_write_buf (u32 a, const void *buf, u32 n)
{
  const u8 *b = buf;
  for (u32 i = 0; i < n; i++) { u8 *p = mem_ptr (a + i); if (p) *p = b[i]; }
  emu_code_write_range (a, n);
}
void emu_code_write_range (u32 a, u32 n)
{
  if (!n) return;
  if (__builtin_expect (pa_l1par, 0) && a - 0x11800000u < 0x400000u) { void pa_l1_mark (u32, u32); pa_l1_mark (a, n); }
  { void pa_code_write_range (u32, u32, const char *); extern int pa_hazards; if (__builtin_expect (pa_hazards, 0)) pa_code_write_range (a, n, "a ROM copy or a hook, called from this address"); }
  for (u32 pg = a >> 12; pg <= (a + n - 1) >> 12 && pg < (1u << 20); pg++) if (emu_code_page[pg]) emu_code_gen[pg]++;
}

/* an access that crosses a 4 KiB page: RAM on both sides is done a byte at a time (the Blackfin+ core of the unit
   runs the firmware's misaligned word stores, so they must work); anything else is an MMR access */
static uint32_t raw_read_split (uint32_t a, int size)
{
  u8 *p0 = emu_page_raw[a >> 12], *p1 = emu_page_raw[(a + size - 1) >> 12];
  if (!p0 || !p1) return mmr_read (a, size);
  u32 v = 0;
  for (int i = 0; i < size; i++) v |= (u32) emu_page_raw[(a + i) >> 12][(a + i) & 0xfff] << (8 * i);
  return v;
}
static void raw_write_split (uint32_t a, int size, uint32_t v)
{
  emu_code_write (a + size - 1);
  u8 *p0 = emu_page_raw[a >> 12], *p1 = emu_page_raw[(a + size - 1) >> 12];
  if (!p0 || !p1) { mmr_write (a, size, v); return; }
  for (int i = 0; i < size; i++) emu_page_raw[(a + i) >> 12][(a + i) & 0xfff] = v >> (8 * i);
}
/* the core's slow path: an access its table did not let through at once (a page the CPLBs must check, an MMR, not
   RAM, or across a page): the CPLB check first (it raises the exception the hardware raises), then the access */
static void cplb_check_data (u32 a, int size, int write);
extern int tm_cpu;
void tm_data (u32 a, int size, int write);
extern int pa_l1par; void pa_l1_access (u32 a, int size, int write);
uint32_t bus_read_split (uint32_t a, int size)
{
  if (__builtin_expect ((a >> 16) == 0x11a0, 0)) emu_l1code_data_read (a);
  if (__builtin_expect (pa_l1par, 0) && a - 0x11800000u < 0x400000u) pa_l1_access (a, size, 0);
  if (__builtin_expect (tm_cpu, 0)) {
    /* emulator-timing: the access's cycles (the core's tables send every access outside L1 here). One inside a
       page the CPLBs let through at once: read as the core's fast path would have */
    u8 *p = chk_r[a >> 12];
    tm_data (a, size, 0);
    if (p && (a & 0xfff) <= (u32) (0x1000 - size)) {
      p += a & 0xfff;
      return size == 4 ? *(u32 *) p : size == 2 ? *(u16 *) p : *p;
    }
    cplb_check_data (a, size, 0);
    return raw_read_split (a, size);
  }
  cplb_check_data (a, size, 0);
  return raw_read_split (a, size);
}
void bus_write_split (uint32_t a, int size, uint32_t v)
{
  if (__builtin_expect (pa_l1par, 0) && a - 0x11800000u < 0x400000u) pa_l1_access (a, size, 1);
  if (__builtin_expect (tm_cpu, 0)) {
    u8 *p = chk_w[a >> 12];
    tm_data (a, size, 1);
    if (p && (a & 0xfff) <= (u32) (0x1000 - size)) {     /* (the bus's own inline step counted the page's write) */
      memcpy (p + (a & 0xfff), &v, size);
      return;
    }
    cplb_check_data (a, size, 1);
    raw_write_split (a, size, v);
    return;
  }
  cplb_check_data (a, size, 1);
  raw_write_split (a, size, v);
}

void emu_watch_hit (uint32_t a, int size, uint32_t v)
{
  LOG ("watch: write%d [%08x] = %08x at pc %08x (%s) t=%llu\n", size * 8, a, v, PCREG, emu_sym (PCREG),
       (unsigned long long) emu_insns);
}

/* ------------------------------------------------------------------ the LDR boot stream */

static u32 load_ldr (const char *path)
{
  { /* the watchdog job's copy: after a system reset main memory is what it was (MODEL), then the image is laid down */
    extern int emu_restarted; char kf[700];
    snprintf (kf, sizeof kf, "%s/ddr-kept.bin", emu_out_dir);
    FILE *k = emu_restarted > 0 ? fopen (kf, "rb") : 0;
    u8 *m = mem_ptr (0x80000000);
    if (k && m) { size_t got = fread (m, 1, 0x10000000, k); fclose (k); remove (kf); fprintf (stderr, "reset: main memory as before the reset (%zu bytes read back), then the image\n", got); }
  }
  FILE *f = fopen (path, "rb");
  if (!f) { perror (path); exit (1); }
  fseek (f, 0, SEEK_END);
  long n = ftell (f);
  fseek (f, 0, SEEK_SET);
  u8 *d = malloc (n);
  if (fread (d, 1, n, f) != (size_t) n) { perror ("read"); exit (1); }
  fclose (f);
  long off = 0;
  u32 entry = 0;
  int records = 0;
  while (off + 16 <= n) {
    u32 code, target, count, arg;
    memcpy (&code, d + off, 4); memcpy (&target, d + off + 4, 4);
    memcpy (&count, d + off + 8, 4); memcpy (&arg, d + off + 12, 4);
    u8 x = 0;
    for (int i = 0; i < 16; i++) x ^= d[off + i];
    if ((code >> 24) != 0xad || x) { fprintf (stderr, "bad LDR header at 0x%lx\n", off); exit (1); }
    int fill = code & 0x100, first = code & 0x4000, final = code & 0x8000, ignore = code & 0x1000;
    if (first) entry = target;
    if (!ignore && count) {
      { void pa_l1_mark (u32, u32); if (pa_l1par && target - 0x11800000u < 0x400000u) pa_l1_mark (target, count); }
      if (fill) {
        for (u32 i = 0; i < count; i += 4) {
          u8 *p = mem_ptr (target + i);
          if (!p) { fprintf (stderr, "fill outside RAM at %08x\n", target + i); exit (1); }
          memcpy (p, &arg, 4);
        }
      } else {
        { void pa_image_range (u32, u32); pa_image_range (target, count); }
        for (u32 i = 0; i < count; i++) {
          u8 *p = mem_ptr (target + i);
          if (!p) { fprintf (stderr, "record outside RAM at %08x\n", target + i); exit (1); }
          *p = d[off + 16 + i];
        }
      }
    }
    records++;
    off += 16 + (fill ? 0 : count);
    if (final) { if (!entry) entry = target; break; }
  }
  /* the boot loader (te-boot) leaves its copy of the whole file at 0x8a000000, where nothing of the OS writes: the
     unit's DDR there, read 80 s after a boot, held open-field-os.ldr byte for byte (all 514 of its 4 KiB blocks;
     research/emulator.md, "Fidelity against the unit"). The same bytes here, so memory matches the unit's */
  if (n <= 0x2000000) mem_write_buf (0x8a000000, d, n);
  free (d);
  LOG ("ldr: %s: %d records, entry %08x\n", path, records, entry);
  return entry;
}

void emu_l1code_data_read (uint32_t a)
{
  static int on = -1; static unsigned long said;
  if (on < 0) on = getenv ("L1CODE_FAULT") != 0;
  if (mmr_store_get (0x1fc00004) & 0x10000) return;
  if (said++ < 20) LOG ("l1code: a data read of L1 code at %08x from pc %08x with bit 16 of the data memory control off%s\n", a, PCREG, on ? ": a fault" : " (the chip faults here; L1CODE_FAULT makes the emulator do so)");
  if (on) cec_exception (cpu, VEC_CPLB_VL);
}
static void cplb_check_fetch (u32 a);
uint16_t emu_ifetch_fault (uint32_t a)
{
  cplb_check_fetch (a);
  u8 *p = emu_page_raw[a >> 12];
  if (p) return *(uint16_t *) (p + (a & 0xfff));
  emu_stop ("instruction fetch from %08x, which is not RAM (from %08x, RETS %08x)", a, ring[(emu_insns - 1) & (RING - 1)], RETSREG);
  longjmp (step_jb, 2);
}

/* ------------------------------------------------------------------ the core event controller (from GDB's dv-bfin_cec.c) */

struct cec_state cec;
void *emu_cec_ptr (void) { return &cec; }   /* emulator-jit: the CEC for core/bfin-jit.c's self-test */
volatile int cec_pending;
int stop_flag;                  /* (emulator-perf: read by the block engine) */
static int cplb_is_reg (u32 a);
static void emu_code_flush_all (void) { }   /* the decoded instructions stay valid: only which pages the core may use changed */
void cplb_changed (void);
void cplb_mode_sync (void);
extern int emu_rom_real;          /* --rom: the boot ROM's own code is mapped (src/rom.c) */
static char stop_why[512];

#define __cec_get_ivg(val) (ffs ((val) & ~IVG_IRPTEN_B) - 1)
#define _cec_get_ivg() __cec_get_ivg (cec.ipend & ~IVG_EMU_B)

int cec_get_ivg (SIM_CPU *c) { return _cec_get_ivg (); }
bool cec_is_supervisor_mode (SIM_CPU *c) { return (cec.ipend & ~(IVG_EMU_B | IVG_IRPTEN_B)) != 0; }
bool cec_is_user_mode (SIM_CPU *c) { return !cec_is_supervisor_mode (c); }
/* Blackfin+: SYSCFG bit 6 lets user mode use the supervisor's instructions (CLI, STI, the RETx registers). The
   firmware's FreeRTOS port sets it right before it starts the first task in user mode (0x8c04f09c), and its tasks
   then enter critical sections with CLI. (Inferred from that code: without it the first CLI of a task faults.) */
void cec_require_supervisor (SIM_CPU *c) { if (cec_is_user_mode (c) && !(SYSCFGREG & 0x40)) cec_exception (c, VEC_ILL_RES); }
void mmu_check_cache_addr (SIM_CPU *c, bu32 addr, bool write, bool inst) { }
uint64_t emu_cycles (void) { return emu_time; }

static void imask_write (u32 v) { cec.imask = (v & IVG_MASKABLE_B) | (cec.imask & IVG_UNMASKABLE_B); }

static void cec_raise (int ivg)
{
  int curr_ivg = _cec_get_ivg ();
  bool irpten = cec.ipend & IVG_IRPTEN_B;
  bool snen = SYSCFGREG & SYSCFG_SNEN;
  if (curr_ivg == -1) curr_ivg = IVG_USER;
  if (ivg == -1) {
    if (irpten) return;
    ivg = __cec_get_ivg (cec.ilat & cec.imask);
    if (ivg < 0) return;
    if (ivg > curr_ivg) return;
    if (!snen && ivg == curr_ivg) return;
  }
  cec.ilat |= 1 << ivg;
  if (ivg <= IVG_EVX) {
    if (ivg == IVG_EMU || ivg == IVG_RST) goto process_int;
    if (curr_ivg <= ivg) {
      SET_EXCAUSE (VEC_UNCOV);
      { void sec_core_event (int); sec_core_event (6); }   /* fidelity-sec: the SEC's source 6 */
      emu_stop ("double fault at %08x (exception 0x%x while at IVG%d, RETX %08x)", PCREG, EXCAUSE, curr_ivg, RETXREG);
      longjmp (step_jb, 2);
    }
    goto process_int;
  } else if (irpten && curr_ivg != IVG_USER) {
  } else if (!(cec.imask & (1 << ivg))) {
  } else if (ivg < curr_ivg || (snen && ivg == curr_ivg)) {
    u32 oldpc;
  process_int:
    cec.ipend |= 1 << ivg;
    cec.ilat &= ~(1 << ivg);
    oldpc = PCREG;
    switch (ivg) {
    case IVG_EMU: RETEREG = oldpc; emu_stop ("emulation event at %08x", oldpc); break;
    case IVG_RST: emu_stop ("core reset requested at %08x", oldpc); break;
    case IVG_NMI: RETNREG = oldpc; break;
    case IVG_EVX:
      if (EXCAUSE >= 0x20) RETXREG = oldpc;
      else RETXREG = hwloop_get_next_pc (cpu, oldpc, INSN_LEN);
      break;
    case IVG_IRPTEN: emu_stop ("raise 4"); break;
    default: RETIREG = oldpc | (ivg == curr_ivg ? 1 : 0); break;
    }
    { extern int spec_on; void spec_irq (int, u32); if (__builtin_expect (spec_on, 0) && ivg != IVG_EMU && ivg != IVG_RST)
        spec_irq (ivg, ivg == IVG_EVX ? RETXREG : oldpc); }   /* spec (src/spec.c): the flushed instructions' loads */
    { void pa_irq_entry (int, u32); extern int pa_hazards, pa_sec_nest; if (__builtin_expect (pa_hazards | pa_sec_nest, 0)) pa_irq_entry (ivg, oldpc); }
    { extern int wb_on; void wb_irq_entry (int, u32); if (__builtin_expect (wb_on, 0)) wb_irq_entry (ivg, oldpc); }   /* wbuf (src/wbuf.c) */
    if ((cec.evt_override & 0xff80) & (1 << ivg)) PCREG = cec.evt[1];
    else PCREG = cec.evt[ivg];
    BFIN_CPU_STATE.did_jump = true;
    if (ivg >= IVG_IVHW) cec.ipend |= IVG_IRPTEN_B;
  }
  DIS_ALGN_EXPT &= ~1;
  if (curr_ivg == IVG_USER && (cec.ipend & ~(IVG_EMU_B | IVG_IRPTEN_B))) {
    for (int i = 0; i < 2; ++i) if (!(LBREG (i) & 1)) LBREG (i) |= 1;
    USPREG = SPREG;
    SPREG = KSPREG;
    void cplb_mode_sync (void);
    cplb_mode_sync ();
  }
}

void cec_check (void)
{
  cec_pending = 0;
  if (cec.ilat & cec.imask) cec_raise (-1);
}

static const char *excp_name (int e)
{
  switch (e) {
  case 0x21: return "undefined instruction";
  case 0x22: return "illegal instruction combination";
  case 0x23: return "data CPLB protection violation";
  case 0x24: return "misaligned data";
  case 0x25: return "unrecoverable";
  case 0x26: return "data CPLB miss";
  case 0x27: return "data CPLB multiple hit";
  case 0x28: return "watchpoint";
  case 0x2a: return "misaligned instruction";
  case 0x2b: return "instruction CPLB protection violation";
  case 0x2c: return "instruction CPLB miss";
  case 0x2d: return "instruction CPLB multiple hit";
  case 0x2e: return "illegal supervisor resource";
  default: return e < 0x10 ? "EXCPT" : "?";
  }
}

int emu_stop_on_undef = 1;
int emu_loop_mode = 2;    /* the meaning of bits 10-11 in a P-register LSETUP: 0 none, 1 one more trip, 2 no trip when 0 */
static int decode_test_mode;
static jmp_buf decode_jb;
void cec_exception (SIM_CPU *c, int excp)
{
  if (decode_test_mode) longjmp (decode_jb, excp ? excp : 1);
  if (excp >= VEC_SIM_BASE) {
    emu_stop ("simulator exception %d at %08x", excp, PCREG);
    longjmp (step_jb, 2);
  }
  if (excp >= 0x20) {
    u16 w[4];
    for (int i = 0; i < 4; i++) { u8 *p = mem_ptr (PCREG + 2 * i); w[i] = p ? *(u16 *) p : 0; }
    LOG ("exception 0x%02x (%s) at %08x [%04x %04x %04x %04x] t=%llu\n", excp, excp_name (excp), PCREG,
         w[0], w[1], w[2], w[3], (unsigned long long) emu_insns);
    if (emu_stop_on_undef && (excp == VEC_UNDEF_I || excp == VEC_ILGAL_I)) {
      emu_stop ("%s at %08x: %04x %04x %04x %04x", excp_name (excp), PCREG, w[0], w[1], w[2], w[3]);
      longjmp (step_jb, 2);
    }
  }
  if (excp < 0x20) {
    static int nlow;
    if (nlow++ < 50) LOG ("exception 0x%02x (EXCPT) at %08x RETS %08x t=%llu\n", excp, PCREG, RETSREG, (unsigned long long) emu_insns);
  }
  SET_EXCAUSE (excp);
  cec_raise (IVG_EVX);
  if (EXCAUSE >= 0x20) longjmp (step_jb, 1);
}

void cec_hwerr (SIM_CPU *c, int hwerr)
{
  LOG ("hardware error %d at %08x t=%llu\n", hwerr, PCREG, (unsigned long long) emu_insns);
  SET_HWERRCAUSE (hwerr);
  cec_latch (c, IVG_IVHW);
}

void cec_latch (SIM_CPU *c, int ivg)
{
  cec.ilat |= 1 << ivg;
  cec_pending = 1; fb_due_all = 0;
}

static u32 ret_reg (int ivg)
{
  switch (ivg) {
  case IVG_EMU: return RETEREG;
  case IVG_NMI: return RETNREG;
  case IVG_EVX: return RETXREG;
  default: return RETIREG;
  }
}

void cec_return (SIM_CPU *c, int ivg)
{
  int curr_ivg;
  u32 newpc;
  BFIN_CPU_STATE.did_jump = true;
  cec.ipend &= ~IVG_EMU_B;
  curr_ivg = _cec_get_ivg ();
  if (curr_ivg == -1) curr_ivg = IVG_USER;
  if (ivg == -1) ivg = curr_ivg;
  if (curr_ivg == IVG_USER) cec_exception (c, VEC_ILL_RES);
  if (ivg > IVG15 || ivg < 0) { emu_stop ("return from ivg %d", ivg); longjmp (step_jb, 2); }
  newpc = ret_reg (ivg);
  bool snen = newpc & 1;
  PCREG = newpc & ~1;
  if (!snen) cec.ipend &= ~(1 << ivg);
  if (ivg >= IVG_IVHW || ivg == IVG_RST) cec.ipend &= ~IVG_IRPTEN_B;
  if (_cec_get_ivg () == -1) {
    static int user_logged;
    if (user_logged++ < 5) LOG ("cec: return from IVG%d to user mode at %08x (from %08x) t=%llu\n", ivg, PCREG,
                                ring[(emu_insns - 1) & (RING - 1)], (unsigned long long) emu_insns);
    for (int i = 0; i < 2; ++i) if (LBREG (i) & 1) LBREG (i) &= ~1;
    KSPREG = SPREG;
    SPREG = USPREG;
    void cplb_mode_sync (void);
    cplb_mode_sync ();
  }
  cec_pending = 1; fb_due_all = 0;
}

void cec_push_reti (SIM_CPU *c) { cec.ipend &= ~IVG_IRPTEN_B; cec_pending = 1; fb_due_all = 0; }
void cec_pop_reti (SIM_CPU *c) { cec.ipend |= IVG_IRPTEN_B; }
bu32 cec_cli (SIM_CPU *c) { cec_require_supervisor (c); u32 old = cec.imask; imask_write (0); return old; }
void cec_sti (SIM_CPU *c, bu32 ints) { cec_require_supervisor (c); imask_write (ints); cec_pending = 1; fb_due_all = 0; }

u32 cec_mmr_read (u32 addr)
{
  switch (addr & 0xff) {
  case 0x00: return cec.evt_override;
  case 0x04: return cec.imask;
  case 0x08: return cec.ipend;
  case 0x0c: return cec.ilat;
  case 0x10: return cec.iprio;
  case 0x18: return cec.sid;
  }
  LOG ("cec: read of unknown %08x\n", addr);
  return 0;
}

void cec_mmr_write (u32 addr, u32 v)
{
  switch (addr & 0xff) {
  case 0x00: cec.evt_override = v; break;
  case 0x04: imask_write (v); cec_pending = 1; fb_due_all = 0; break;
  case 0x08: break;                                       /* IPEND is read only */
  case 0x0c: cec.ilat &= ~(v & ~IVG_UNMASKABLE_B); break;  /* write 1 to clear */
  case 0x10: cec.iprio = v; break;
  case 0x18: { void sec_ack (void); sec_ack (); } break;   /* fidelity-sec: always the acknowledge */ //   /* CEC_SID: the handler writes it back (--sec-nest: the SEC may then hand on the next) */
  default: LOG ("cec: write of unknown %08x = %08x\n", addr, v);
  }
}

/* ------------------------------------------------------------------ events */

#define MAX_EVENTS 64
struct event { u64 when; event_fn fn; void *arg; int live; };
static struct event events[MAX_EVENTS];
u64 event_next = ~0ull;
/* emulator-perf (speed): the block engine's deadlines (core/bfin-fast.c, fb_due_set): the clock at which a block's
   instruction must look at what the run loop checks after it. fb_due: no later than event_next and than the clock
   by the 65536th instruction; fb_due_all: also 0 while an interrupt is latched (cec_pending) or the emulator stops.
   Whatever makes one of those due earlier lowers them (fb_due_lower; fb_due_all 0 with cec_pending or stop_flag) */
static inline void fb_due_lower (u64 t) { if (t < fb_due) fb_due = t; if (t < fb_due_all) fb_due_all = t; }

static void event_recompute (void)
{
  event_next = ~0ull;
  for (int i = 0; i < MAX_EVENTS; i++)
    if (events[i].live && events[i].when < event_next) event_next = events[i].when;
  fb_due_lower (event_next);
}

int event_at (u64 when, event_fn fn, void *arg)
{
  for (int i = 0; i < MAX_EVENTS; i++)
    if (!events[i].live) {
      events[i] = (struct event) { when, fn, arg, 1 };
      if (when < event_next) event_next = when;
      fb_due_lower (event_next);
      return i;
    }
  emu_stop ("too many events");
  return -1;
}

void event_cancel (int id)
{
  if (id >= 0 && id < MAX_EVENTS) { events[id].live = 0; event_recompute (); }
}

int emu_event_when (int id, u64 *when)
{
  if (id < 0 || id >= MAX_EVENTS || !events[id].live) return 0;
  *when = events[id].when;
  return 1;
}

void events_run (void)
{
  for (int i = 0; i < MAX_EVENTS; i++)
    if (events[i].live && events[i].when <= emu_time) {
      events[i].live = 0;
      events[i].fn (events[i].arg);
    }
  event_recompute ();
}

/* time goes by in a hook (a device's answer that takes as long as the unit's): the clock and CYCLES */
void bfin_cycles_sync (SIM_CPU *cpu);
void bfin_cycles_skew (SIM_CPU *cpu, u64 time, u64 cycles);
extern u64 bfin_cyc_t;
void emu_advance (u64 n)
{
  bfin_cycles_sync (cpu);          /* emulator-perf: the lazy counter to now, then as before, then from the new now */
  emu_time += n;
  bfin_cyc_t = emu_time;
  if (SYSCFGREG & SYSCFG_CCEN) {
    u64 cyc = ((u64) CYCLES2SHDREG << 32 | CYCLESREG) + n;
    CYCLESREG = cyc; CYCLES2SHDREG = cyc >> 32; CYCLES2REG = cyc >> 32;
  }
}

/* the core sleeps: jump to the next event */
static u64 idle_count, idle_skipped;
extern int emu_live;
void live_idle (u64 t);
void live_poll (void);
void live_end (const char *why);
void live_init (const char *path, u64 fork_ms);
void emu_idle (SIM_CPU *c)
{
  idle_count++;
  if (emu_live && event_next != ~0ull && event_next > emu_time) live_idle (event_next);
  if (event_next == ~0ull) {
    if (!(cec.ilat & cec.imask)) { emu_stop ("IDLE with nothing to wake the core at %08x", PCREG); longjmp (step_jb, 2); }
    return;
  }
  if (event_next > emu_time) {
    idle_skipped += event_next - emu_time;
    emu_advance (event_next - emu_time);
  }
}

/* ------------------------------------------------------------------ the core timer (TCNTL, TPERIOD, TSCALE, TCOUNT) */

static struct { u32 tcntl, tperiod, tscale, tcount; u64 last; int ev; } ct = { .ev = -1 };

static void ctimer_sync (void)
{
  if ((ct.tcntl & 3) == 3) {
    u64 ticks = (emu_time - ct.last) / (ct.tscale + 1);
    ct.last += ticks * (ct.tscale + 1);
    if (ticks >= ct.tcount) ct.tcount = 0;
    else ct.tcount -= ticks;
  } else ct.last = emu_time;
}

static void ctimer_schedule (void);
static void ctimer_fire (void *arg)
{
  ct.ev = -1;
  ctimer_sync ();
  if ((ct.tcntl & 3) != 3) return;
  if (ct.tcount == 0) {
    ct.tcntl |= 8;                         /* TINT */
    cec_latch (cpu, IVG_IVTMR);
    if (ct.tcntl & 4) ct.tcount = ct.tperiod;
    else { ct.tcntl &= ~2; return; }
  }
  ctimer_schedule ();
}

static void ctimer_schedule (void)
{
  if (ct.ev >= 0) { event_cancel (ct.ev); ct.ev = -1; }
  if ((ct.tcntl & 3) != 3 || (ct.tcount == 0 && !(ct.tcntl & 4))) return;
  u64 when = ct.last + (u64) (ct.tcount ? ct.tcount : 1) * (ct.tscale + 1);
  ct.ev = event_at (when, ctimer_fire, 0);
}

static u32 ctimer_read (u32 addr)
{
  ctimer_sync ();
  switch (addr & 0xf) {
  case 0x0: return ct.tcntl;
  case 0x4: return ct.tperiod;
  case 0x8: return ct.tscale;
  default: return ct.tcount;
  }
}

static void ctimer_write (u32 addr, u32 v)
{
  ctimer_sync ();
  switch (addr & 0xf) {
  case 0x0: ct.tcntl = v & 0xf; break;     /* as GDB's model: TINT is written as given */
  case 0x4: ct.tperiod = v; ct.tcount = v; break;
  case 0x8: ct.tscale = v & 0xff; break;
  default: ct.tcount = v; break;
  }
  ct.last = emu_time;
  ctimer_schedule ();
}

/* emulator-timing (src/timing.c): the core timer's next tick and its period in core cycles; 0 when it does not run */
int emu_ctimer_next (u64 *when, u64 *period)
{
  if (ct.ev < 0 || (ct.tcntl & 3) != 3 || !(ct.tcntl & 4)) return 0;
  extern int emu_event_when (int id, u64 *when);
  if (!emu_event_when (ct.ev, when)) return 0;
  *period = (u64) (ct.tperiod ? ct.tperiod : 1) * (ct.tscale + 1);
  return 1;
}

/* ------------------------------------------------------------------ MMRs */

#define MMR_HASH 65536
struct mmr_cell { u32 addr, value; u8 used, seen_r, seen_w; };
static struct mmr_cell mmr_cells[MMR_HASH];

static int mmr_cells_used;
static struct mmr_cell *mmr_cell (u32 addr)
{
  u32 h = (addr * 2654435761u) >> 16;
  for (;;) {
    if (mmr_cells_used > MMR_HASH - 16) { static struct mmr_cell spare; emu_stop ("too many MMR addresses"); return &spare; }
    struct mmr_cell *c = &mmr_cells[h & (MMR_HASH - 1)];
    if (!c->used) { c->used = 1; c->addr = addr; mmr_cells_used++; return c; }
    if (c->addr == addr) return c;
    h++;
  }
}
u32 mmr_store_get (u32 addr) { return mmr_cell (addr)->value; }
void mmr_store_set (u32 addr, u32 v) { mmr_cell (addr)->value = v; }
/* emulator-jit: the MMR store kept and put back (core/bfin-jit.c's self-test runs a program twice from one state) */
void emu_mmr_snapshot (int restore)
{
  static struct mmr_cell *keep;
  static int keep_used;
  if (!keep) keep = malloc (sizeof mmr_cells);
  if (restore) { memcpy (mmr_cells, keep, sizeof mmr_cells); mmr_cells_used = keep_used; }
  else { memcpy (keep, mmr_cells, sizeof mmr_cells); keep_used = mmr_cells_used; }
}
u64 emu_mmr_hash (void)
{
  u64 h = 0x12345;
  for (int i = 0; i < MMR_HASH; i++)
    if (mmr_cells[i].used) h = (h ^ mmr_cells[i].addr) * 0x100000001b3ull ^ mmr_cells[i].value, h *= 0x9e3779b97f4a7c15ull;
  return h;
}

/* device models register here: a read or write callback for a range */
typedef u32 (*mmr_rd) (u32 addr, int size, int *handled);
typedef void (*mmr_wr) (u32 addr, int size, u32 v, int *handled);
struct mmr_dev { u32 lo, hi; mmr_rd rd; mmr_wr wr; const char *name; };
static struct mmr_dev devs[128];
static int ndevs;
void mmr_add (u32 lo, u32 hi, mmr_rd rd, mmr_wr wr, const char *name)
{
  devs[ndevs++] = (struct mmr_dev) { lo, hi, rd, wr, name };
}

int mmr_log_all;
void pa_sys_read (u32 addr, int size); extern int pa_hazards; void pa_bp_clear (void);
u32 mmr_read (u32 addr, int size)
{
  u32 v;
  if (__builtin_expect (pa_hazards, 0)) pa_sys_read (addr, size);
  /* core MMRs */
  if ((addr & 0xfff00000) == 0x1fc00000) {
    if (addr >= 0x1fc02000 && addr < 0x1fc02040) return cec.evt[(addr - 0x1fc02000) >> 2];
    if (addr >= 0x1fc02100 && addr < 0x1fc02120) return cec_mmr_read (addr);
    if (addr >= 0x1fc03000 && addr < 0x1fc03010) return ctimer_read (addr);
  }
  for (int i = 0; i < ndevs; i++)
    if (addr >= devs[i].lo && addr < devs[i].hi && devs[i].rd) {
      int handled = 1;
      v = devs[i].rd (addr, size, &handled);
      if (handled) {
        if (mmr_log_all) LOG ("mmr rd%d %08x -> %08x pc %08x (%s)\n", size * 8, addr, v, PCREG, devs[i].name);
        return v;
      }
    }
  struct mmr_cell *c = mmr_cell (addr);
  v = c->value;
  /* DMEM_CONTROL and IMEM_CONTROL read back bit 0 set: the unit's log says "control 0x00000207" where the
     firmware wrote 0x206 (the loader's op1f_boot_control reads 0x1fc00004) */
  if (addr == 0x1fc00004 || addr == 0x1fc01004) v |= 1;
  if (size == 2) v &= 0xffff; else if (size == 1) v &= 0xff;
  if (!c->seen_r || mmr_log_all) {
    c->seen_r = 1;
    LOG ("mmr first rd%d %08x -> %08x pc %08x %s t=%llu\n", size * 8, addr, v, PCREG, emu_sym (PCREG), (unsigned long long) emu_insns);
  }
  if (!((addr >= 0x1fc00000 && addr < 0x20000000) || (addr >= 0x20000000 && addr < 0x40000000)))
    LOG ("bus: read%d of %08x (not RAM, not MMR) at pc %08x\n", size * 8, addr, PCREG);
  return v;
}

/* fidelity-sec: the watchdog, the fault road and the soft reset by RCU0_CTL ("the watchdog job's copy") are in src/sec2.c */
void mmr_write (u32 addr, int size, u32 v)
{
  if (__builtin_expect (pa_hazards, 0) && addr == 0x1fc0a000 && (v & 1) && emu_insns > 100) pa_bp_clear ();
  if ((addr & 0xfff00000) == 0x1fc00000) {
    if (addr >= 0x1fc02000 && addr < 0x1fc02040) { cec.evt[(addr - 0x1fc02000) >> 2] = v; return; }
    if (addr >= 0x1fc02100 && addr < 0x1fc02120) { cec_mmr_write (addr, v); return; }
    if (addr >= 0x1fc03000 && addr < 0x1fc03010) { ctimer_write (addr, v); return; }
  }
  for (int i = 0; i < ndevs; i++)
    if (addr >= devs[i].lo && addr < devs[i].hi && devs[i].wr) {
      int handled = 1;
      devs[i].wr (addr, size, v, &handled);
      if (handled) {
        if (mmr_log_all) LOG ("mmr wr%d %08x <- %08x pc %08x (%s)\n", size * 8, addr, v, PCREG, devs[i].name);
        return;
      }
    }
  struct mmr_cell *c = mmr_cell (addr);
  if (size == 2) v = (c->value & 0xffff0000) | (v & 0xffff);
  else if (size == 1) v = (c->value & 0xffffff00) | (v & 0xff);
  u32 old = c->value;
  c->value = v;
  { extern int pa_cache; void pa_dma_cfg (u32, u32); if (__builtin_expect (pa_cache, 0) && (addr & 0xff) == 0x08 && (v & 1) && addr >= 0x20000000) pa_dma_cfg (addr - 8, v); }
  if (old != v && cplb_is_reg (addr)) cplb_changed ();
  if (!c->seen_w || mmr_log_all) {
    c->seen_w = 1;
    LOG ("mmr first wr%d %08x <- %08x pc %08x %s t=%llu\n", size * 8, addr, v, PCREG, emu_sym (PCREG), (unsigned long long) emu_insns);
  }
  if (!((addr >= 0x1fc00000 && addr < 0x20000000) || (addr >= 0x20000000 && addr < 0x40000000)))
    LOG ("bus: write%d of %08x = %08x (not RAM, not MMR) at pc %08x\n", size * 8, addr, v, PCREG);
}


/* ------------------------------------------------------------------ CPLBs: the core's memory protection
 *
 * The ADSP-BF70x Blackfin+ Programming Reference, chapter 7 ("CPLB Page Descriptors", the L1DM and L1IM register
 * tables): 16 data and 16 instruction entries, each an address (aligned to its page) and a word of properties:
 * bit 0 VALID, 1 LOCK, 2 UREAD, 3 UWRITE (data), 4 SWRITE (data), 7 DIRTY (data: a write to a page without it is a
 * protection fault), 14:12 cacheability, 19:16 PSIZE (a page of 4^(PSIZE + 5) bytes, 1 KiB to 1 GiB). An access that
 * no valid entry matches takes the default register's properties when its EOM bit is set for that space (L1, the
 * 4 MiB from 0x11800000, or system memory), and is a miss otherwise; two matching entries are a multiple hit. MMRs
 * (0x1fc00000..0x2fffffff) are not checked: the firmware's tables cover none of them and it reads them all along.
 * Registers (the firmware's own accesses, emu.log): L1DM_DCTL 0x1fc00004 (bit 1 ENCPLB), L1DM_DSTAT 0x1fc00008,
 * L1DM_DCPLB_FAULT_ADDR 0x1fc0000c, L1DM_DCPLB_DFLT 0x1fc00010 (bit 11 L1SWRITE, 10 L1UWRITE, 9 L1UREAD, 8 L1EOM,
 * 7 SYSSWRITE, 6 SYSUWRITE, 5 SYSUREAD, 4 SYSEOM), ADDR[n] 0x1fc00100 + 4n, DATA[n] 0x1fc00200 + 4n; the same at
 * 0x1fc01xxx for instructions. Faults: EXCAUSE 0x26 data miss, 0x23 data protection, 0x27 data multiple hit, 0x2c
 * fetch miss, 0x2b fetch protection, 0x2d fetch multiple hit; DSTAT/ISTAT bits 15:0 the entries, 16 a write, 17
 * supervisor mode; the fault address register the address.
 *
 * The core's tables (core/emu_bus.h) are rebuilt whenever a CPLB register is written: a page is in a mode's read,
 * write or fetch table when one whole entry (or the default) lets that access through for the whole page; anything
 * else (a miss, a fault, 1 KiB entries, a multiple hit) is left out, and the access goes through cplb_check_*,
 * which raises the exception. --no-cplb keeps the CPLBs unchecked (as before 2026-11-24).
 */
int emu_cplb = 1;
/* the watchdog job's copy: with L1CODE_FAULT, data reads of L1 code take the bus's slow path, where they are checked */
static void l1x_apply (void)
{
  static int on = -1;
  if (on < 0) on = getenv ("L1CODE_FAULT") != 0;
  if (!on) return;
  static u8 **tab;
  if (!tab) tab = malloc (sizeof (u8 *) << 20);
  if (emu_page_r != tab) memcpy (tab, emu_page_r, sizeof (u8 *) << 20);
  for (u32 pg = 0x11a00; pg < 0x11a10; pg++) tab[pg] = 0;
  emu_page_r = tab; chk_r = tab;
}
static int cplb_d_on, cplb_i_on;
static u8 **cplb_tab[6];         /* read user, read supervisor, write user, write supervisor, fetch user, fetch supervisor */
static int cplb_alias[6];        /* (speed) a table that holds the same pages as an earlier one is used through it: one
                                    table in all when the CPLBs give every mode the same access, as this firmware's do, so
                                    the host's caches see one table, as before the CPLBs were modelled */
static u64 cplb_faults;
static u32 cplb_size (u32 data) { u32 ps = (data >> 16) & 0xf; return ps > 10 ? 0 : 1024u << (2 * ps); }
static int cplb_mmr (u32 a) { return a >= 0x1fc00000 && a < 0x30000000; }
static int cplb_l1 (u32 a) { return a >= 0x11800000 && a < 0x11c00000; }
static u32 cplb_reg[2][2][16];    /* (speed) [data, instructions][address, properties][n]: the registers as last written */
static u32 cplb_match (u32 base, u32 a)
{
  int side = base == 0x1fc01100;
  u32 m = 0;
  for (int i = 0; i < 16; i++) {
    u32 d = cplb_reg[side][1][i];
    if (!(d & 1)) continue;
    u32 sz = cplb_size (d);
    if (sz && !((a ^ cplb_reg[side][0][i]) & ~(sz - 1))) m |= 1u << i;
  }
  return m;
}
static int cplb_uniform;          /* (speed) every mode's every table the same: emu_page itself is that table */
/* emulator-timing (--timing unit / cpu): the core's data accesses outside L1 must reach the cycle model
   (src/timing_cpu.c), which sits on the bus's slow path; so the core's read and write tables (emu_page_r, _w) are then
   tm_page: emu_page with every page outside L1 left out. The CPLB check (cplb_check_data) keeps looking at the
   tables the CPLBs make (chk_r, chk_w: what emu_page_r and _w are without the model). Only for this firmware's
   uniform tables (every mode the same) or the CPLBs off; with anything else the data side is not timed (logged). */
void tm_cpu_page (u32 pg, u32 cacheable);
static u32 cplb_match (u32 base, u32 a);
static void tm_page_sync (void)
{
  if (!tm_cpu) return;
  if (!tm_page) tm_page = calloc (1 << 20, sizeof (u8 *));
  for (int k = 0; k < n_ram_pages; k++) {
    u32 pg = ram_pages[k], a = pg << 12;
    int l1 = a >= 0x11800000 && a < 0x11c00000;
    tm_page[pg] = l1 ? emu_page[pg] : 0;
    u32 d = 0;
    if (cplb_d_on) { u32 m = cplb_match (0x1fc00100, a); if (m && !(m & (m - 1))) d = cplb_reg[0][1][__builtin_ctz (m)]; }
    tm_cpu_page (pg, d);
  }
}
void cplb_mode_sync (void)
{
  if (cplb_uniform || (!cplb_d_on && !cplb_i_on)) {
    emu_page_r = emu_page_w = emu_page_x = emu_page;
    chk_r = chk_w = emu_page;
    if (tm_cpu && tm_page) emu_page_r = emu_page_w = tm_page;
    l1x_apply ();
    return;
  }
  int user = cec_is_user_mode (cpu);
  emu_page_r = cplb_d_on ? cplb_tab[cplb_alias[user ? 0 : 1]] : emu_page;
  emu_page_w = cplb_d_on ? cplb_tab[cplb_alias[user ? 2 : 3]] : emu_page;
  emu_page_x = cplb_i_on ? cplb_tab[cplb_alias[user ? 4 : 5]] : emu_page;
  chk_r = emu_page_r; chk_w = emu_page_w;
  l1x_apply ();
  if (tm_cpu) { static int said; if (!said++) LOG ("timing: the CPLBs differ by mode: the data side is not timed\n"); }
}
static void cplb_rebuild (void)
{
  for (int side = 0; side < 2; side++)
    for (int i = 0; i < 16; i++) {
      cplb_reg[side][0][i] = mmr_store_get ((side ? 0x1fc01100 : 0x1fc00100) + 4 * i);
      cplb_reg[side][1][i] = mmr_store_get ((side ? 0x1fc01200 : 0x1fc00200) + 4 * i);
    }
  cplb_d_on = emu_cplb && (mmr_store_get (0x1fc00004) & 2);
  cplb_i_on = emu_cplb && (mmr_store_get (0x1fc01004) & 2);
  if ((cplb_d_on || cplb_i_on) && !cplb_tab[0])
    for (int t = 0; t < 6; t++) cplb_tab[t] = calloc (1 << 20, sizeof (u8 *));
  if (cplb_d_on || cplb_i_on)
    for (int k = 0; k < n_ram_pages; k++) {
      u32 pg = ram_pages[k], a = pg << 12;
      u8 *p = emu_page_raw[pg];
      for (int side = 0; side < 2; side++) {       /* 0 data, 1 instructions */
        u32 base = side ? 0x1fc01100 : 0x1fc00100;
        int whole = 0, part = 0; u32 d = 0;
        for (int i = 0; i < 16; i++) {
          u32 di = mmr_store_get (base + 0x100 + 4 * i);
          if (!(di & 1)) continue;
          u32 sz = cplb_size (di), ea = mmr_store_get (base + 4 * i);
          if (!sz) continue;
          if (sz >= 4096) { if (!((a ^ ea) & ~(sz - 1))) { whole++; d = di; } }
          else if ((ea & ~0xfffu) == a) part++;
        }
        int ur = 0, uw = 0, sw = 0, ok = 1;
        if (part || whole > 1) ok = 0;
        else if (whole) { ur = d >> 2 & 1; uw = (d >> 3 & 1) && (d >> 7 & 1); sw = (d >> 4 & 1) && (d >> 7 & 1); }
        else {
          u32 df = mmr_store_get (side ? 0x1fc01010 : 0x1fc00010), l1 = cplb_l1 (a);
          ok = df >> (l1 ? 8 : 4) & 1;
          ur = df >> (l1 ? 9 : 5) & 1; uw = df >> (l1 ? 10 : 6) & 1; sw = df >> (l1 ? 11 : 7) & 1;
        }
        if (side == 0) {
          cplb_tab[0][pg] = ok && ur ? p : 0; cplb_tab[1][pg] = ok ? p : 0;
          cplb_tab[2][pg] = ok && uw ? p : 0; cplb_tab[3][pg] = ok && sw ? p : 0;
        } else {
          cplb_tab[4][pg] = ok && ur ? p : 0; cplb_tab[5][pg] = ok ? p : 0;
        }
      }
    }
  for (int t = 0; t < 6; t++) {
    cplb_alias[t] = t;
    if (!cplb_tab[0]) continue;
    for (int u = 0; u < t; u++) {
      if (cplb_alias[u] != u) continue;
      int same = 1;
      for (int k = 0; k < n_ram_pages && same; k++) same = cplb_tab[t][ram_pages[k]] == cplb_tab[u][ram_pages[k]];
      if (same) { cplb_alias[t] = u; break; }
    }
  }
  /* (speed) when one table serves every mode and access (this firmware's CPLBs: every entry allows user reads and
     writes), it goes into emu_page itself, so the core's fast path reads the same table as with no CPLBs; the host's
     side finds a page left out in emu_page_raw */
  int uniform = (cplb_d_on || cplb_i_on) && cplb_d_on == cplb_i_on;
  for (int t = 1; t < 6 && uniform; t++) uniform = cplb_alias[t] == 0;
  cplb_uniform = uniform;
  for (int k = 0; k < n_ram_pages; k++) {
    u32 pg = ram_pages[k];
    emu_page[pg] = uniform ? cplb_tab[0][pg] : emu_page_raw[pg];
  }
  emu_code_flush_all ();
  tm_page_sync ();
  cplb_mode_sync ();
}
static int cplb_is_reg (u32 a)
{
  u32 o = a & ~0x1000u;
  return (a & 0xffffe000) == 0x1fc00000 && (o == 0x1fc00004 || o == 0x1fc00010 || (o >= 0x1fc00100 && o < 0x1fc00140)
                                             || (o >= 0x1fc00200 && o < 0x1fc00240));
}
static void cplb_fault (int side, u32 a, int write, u32 entries, int cause)
{
  int user = cec_is_user_mode (cpu);
  mmr_store_set (side ? 0x1fc01008 : 0x1fc00008, (entries & 0xffff) | (u32) write << 16 | (u32) !user << 17);
  mmr_store_set (side ? 0x1fc0100c : 0x1fc0000c, a);
  if (cplb_faults++ < 50)
    LOG ("cplb: %s %s at %08x (%s mode, entries %04x) at pc %08x %s t=%llu\n", side ? "fetch" : write ? "write" : "read",
         cause == 0x26 || cause == 0x2c ? "miss" : cause == 0x27 || cause == 0x2d ? "multiple hit" : "protection violation",
         a, user ? "user" : "supervisor", entries, PCREG, emu_sym (PCREG), (unsigned long long) emu_insns);
  cec_exception (cpu, cause);
}
static void cplb_check_one (int side, u32 a, int write)
{
  u32 base = side ? 0x1fc01100 : 0x1fc00100, m = cplb_match (base, a);
  int user = cec_is_user_mode (cpu);
  if (m & (m - 1)) { cplb_fault (side, a, write, m, side ? 0x2d : 0x27); return; }
  int ok, ur, uw, sw;
  if (m) {
    u32 d = cplb_reg[side][1][__builtin_ctz (m)];
    ok = 1; ur = d >> 2 & 1; uw = (d >> 3 & 1) && (d >> 7 & 1); sw = (d >> 4 & 1) && (d >> 7 & 1);
  } else {
    u32 df = mmr_store_get (side ? 0x1fc01010 : 0x1fc00010), l1 = cplb_l1 (a);
    ok = df >> (l1 ? 8 : 4) & 1; ur = df >> (l1 ? 9 : 5) & 1; uw = df >> (l1 ? 10 : 6) & 1; sw = df >> (l1 ? 11 : 7) & 1;
  }
  if (!ok) { cplb_fault (side, a, write, 0, side ? 0x2c : 0x26); return; }
  if (side || !write ? (user && !ur) : !(user ? uw : sw)) cplb_fault (side, a, write, m, side ? 0x2b : 0x23);
}
/* spec (src/spec.c): the data CPLB that a wrong-path load at a would meet, without a fault: 0 the CPLBs off, 1 an
   entry (its properties in *props), 2 the default lets it through, 3 a miss, 4 a multiple hit */
int emu_spec_cplb (u32 a, u32 *props)
{
  if (!cplb_d_on) return 0;
  u32 m = cplb_match (0x1fc00100, a);
  if (m & (m - 1)) return 4;
  if (m) { *props = cplb_reg[0][1][__builtin_ctz (m)]; return 1; }
  u32 df = mmr_store_get (0x1fc00010);
  return df >> (cplb_l1 (a) ? 8 : 4) & 1 ? 2 : 3;
}
/* spec, --spec-fault: the cancelled load's data CPLB miss, delivered at the instruction pc */
void emu_spec_cplb_miss (u32 a, u32 pc)
{
  PCREG = pc;
  cplb_fault (0, a, 0, 0, 0x26);
}
static void cplb_check_data (u32 a, int size, int write)
{
  if (!cplb_d_on || cplb_mmr (a)) return;
  uint8_t **t = write ? chk_w : chk_r;
  if (t[a >> 12] && t[(a + size - 1) >> 12]) return;     /* (speed) both pages go through whole: an access across them */
  cplb_check_one (0, a, write);
  if (((a + size - 1) ^ a) >> 10) cplb_check_one (0, a + size - 1, write);    /* across a 1 KiB boundary */
}
static void cplb_check_fetch (u32 a)
{
  if (cplb_i_on) cplb_check_one (1, a, 0);
}
/* rom.c's functions run in place of ROM code that would make these accesses: the same check over a range */
void emu_cplb_check_range (u32 a, u32 n, int write)
{
  if (!cplb_d_on || !n) return;
  for (u32 x = a & ~0x3ffu; x - (a & ~0x3ffu) <= (a + n - 1) - (a & ~0x3ffu); x += 0x400) {
    u32 at = x < a ? a : x;
    u8 *p = (write ? chk_w : chk_r)[at >> 12];
    if (!p) cplb_check_data (at, 1, write);
  }
}
void cplb_changed (void) { cplb_rebuild (); }
static void cplb_report (FILE *f)
{
  for (int side = 0; side < 2; side++) {
    u32 base = side ? 0x1fc01100 : 0x1fc00100;
    fprintf (f, "cplb: %s CPLBs %s, control %08x, defaults %08x\n", side ? "instruction" : "data",
             (side ? cplb_i_on : cplb_d_on) ? "on" : "off", mmr_store_get (side ? 0x1fc01004 : 0x1fc00004),
             mmr_store_get (side ? 0x1fc01010 : 0x1fc00010));
    for (int i = 0; i < 16; i++) {
      u32 d = mmr_store_get (base + 0x100 + 4 * i), ea = mmr_store_get (base + 4 * i);
      if (!d && !ea) continue;
      fprintf (f, "cplb:   %s%-2d %08x..%08x data %08x%s%s%s%s%s%s cache %u\n", side ? "I" : "D", i, ea, ea + cplb_size (d) - 1, d,
               d & 1 ? " valid" : "", d & 2 ? " lock" : "", d & 4 ? " uread" : "", !side && d & 8 ? " uwrite" : "",
               !side && d & 16 ? " swrite" : "", !side && d & 128 ? " dirty" : "", (d >> 12) & 7);
    }
  }
  fprintf (f, "cplb: %llu faults raised\n", (unsigned long long) cplb_faults);
}

/* ------------------------------------------------------------------ symbols (names we gave to firmware addresses) */

struct sym { u32 addr; char name[64]; };
static struct sym *syms;
static int nsyms;
static int sym_cmp (const void *a, const void *b)
{
  u32 x = ((const struct sym *) a)->addr, y = ((const struct sym *) b)->addr;
  return x < y ? -1 : x > y;
}
static void syms_load (const char *path)
{
  FILE *f = fopen (path, "r");
  if (!f) return;
  char line[256];
  syms = calloc (65536, sizeof *syms);
  while (fgets (line, sizeof line, f) && nsyms < 65536) {
    u32 a; char n[64];
    if (line[0] == '#') continue;
    if (sscanf (line, "%x %63s", &a, n) == 2) { syms[nsyms].addr = a; strcpy (syms[nsyms].name, n); nsyms++; }
  }
  fclose (f);
  qsort (syms, nsyms, sizeof *syms, sym_cmp);
}
const char *emu_sym (u32 pc)
{
  static char buf[4][96];
  static int k;
  int lo = 0, hi = nsyms - 1, best = -1;
  while (lo <= hi) { int m = (lo + hi) / 2; if (syms[m].addr <= pc) { best = m; lo = m + 1; } else hi = m - 1; }
  char *b = buf[k++ & 3];
  if (best >= 0 && pc - syms[best].addr < 0x4000) snprintf (b, 96, "%s+0x%x", syms[best].name, pc - syms[best].addr);
  else b[0] = 0;
  return b;
}

/* ------------------------------------------------------------------ hooks */

struct hook { u32 pc; hook_fn fn; void *arg; const char *name; u64 count; };
#define HOOK_HASH 4096
static struct hook hooks[HOOK_HASH];
void hook_add (u32 pc, hook_fn fn, void *arg, const char *name)
{
  u32 h = (pc * 2654435761u) >> 20;
  while (hooks[h & (HOOK_HASH - 1)].fn) h++;
  hooks[h & (HOOK_HASH - 1)] = (struct hook) { pc, fn, arg, name, 0 };
  hook_page[pc >> 12] = 1;
  void bfin_fast_flush (void);
  bfin_fast_flush ();              /* emulator-perf: no block holds an address with a hook (core/bfin-fast.c) */
}
/* emulator-perf: 1 when an address has a hook */
int hook_at (u32 pc)
{
  u32 h = (pc * 2654435761u) >> 20;
  for (;;) {
    struct hook *k = &hooks[h & (HOOK_HASH - 1)];
    if (!k->fn) return 0;
    if (k->pc == pc) return 1;
    h++;
  }
}
int hook_run (u32 pc)
{
  u32 h = (pc * 2654435761u) >> 20;
  for (;;) {
    struct hook *k = &hooks[h & (HOOK_HASH - 1)];
    if (!k->fn) return 0;
    if (k->pc == pc) { k->count++; return k->fn (pc, k->arg); }
    h++;
  }
}
u32 hle_arg (int n)
{
  if (n == 0) return DREG (0);
  if (n == 1) return DREG (1);
  if (n == 2) return DREG (2);
  return mem_read32 (SPREG + 4 * n);
}
void hle_return (u32 value)
{
  DREG (0) = value;
  PCREG = RETSREG;
}

/* ------------------------------------------------------------------ run */

static u64 max_insns = ~0ull;
static u32 break_pc = 0xffffffff;
static u32 trap_lo = 0, trap_hi = 0;    /* stop when the PC enters [lo, hi) */
static u64 trace_from = ~0ull;

void emu_stop (const char *why, ...)
{
  va_list ap;
  va_start (ap, why);
  vsnprintf (stop_why, sizeof stop_why, why, ap);
  va_end (ap);
  stop_flag = 1; fb_due_all = 0;
}

void emu_dump_state (FILE *f)
{
  fprintf (f, "pc %08x %s  insns %llu  time %.6f s\n", PCREG, emu_sym (PCREG), (unsigned long long) emu_insns,
           (double) emu_time / CCLK_HZ);
  for (int i = 0; i < 8; i++) fprintf (f, "R%d %08x%s", i, DREG (i), i == 3 || i == 7 ? "\n" : "  ");
  for (int i = 0; i < 6; i++) fprintf (f, "P%d %08x%s", i, PREG (i), i == 3 ? "\n" : "  ");
  fprintf (f, "SP %08x  FP %08x\nRETS %08x  RETI %08x  RETX %08x  SEQSTAT %08x  SYSCFG %08x\n", SPREG, FPREG, RETSREG,
           RETIREG, RETXREG, SEQSTATREG, SYSCFGREG);
  fprintf (f, "IPEND %04x  IMASK %04x  ILAT %04x  SID %u  LC0 %x LT0 %08x LB0 %08x  LC1 %x LT1 %08x LB1 %08x\n",
           cec.ipend, cec.imask, cec.ilat, cec.sid, LCREG (0), LTREG (0), LBREG (0), LCREG (1), LTREG (1), LBREG (1));
  fprintf (f, "last PCs:");
  for (int i = 64; i > 0; i--) fprintf (f, "%s%08x", (i % 8) == 0 ? "\n  " : " ", ring[(emu_insns - i) & (RING - 1)]);
  fprintf (f, "\n");
}

bu32 interp_insn_bfin_cached (SIM_CPU *cpu, bu32 pc);
int emu_dcache = 1;               /* --no-dcache: every instruction decoded each time, as before */
int emu_fast = 1;                 /* emulator-perf, --no-fast: no block engine (core/bfin-fast.c), the plain loop */
int bfin_fast_run (SIM_CPU *cpu);
static inline void step_once (void)
{
  u32 oldpc = PCREG, len;
  BFIN_CPU_STATE.did_jump = false;
  len = emu_dcache ? interp_insn_bfin_cached (cpu, oldpc) : interp_insn_bfin (cpu, oldpc);
  /* (speed) away from both loops' last instructions, hwloop_get_next_pc is the next instruction and no count goes
     down (both test oldpc == LB first): so only an instruction at LB0 or LB1 takes the long way */
  if (oldpc != LBREG (0) && oldpc != LBREG (1)) {
    if (!BFIN_CPU_STATE.did_jump && len) PCREG = oldpc + len;
    return;
  }
  if (!BFIN_CPU_STATE.did_jump) PCREG = hwloop_get_next_pc (cpu, oldpc, len);
  for (int i = 1; i >= 0; --i)
    if (LCREG (i) && oldpc == LBREG (i)) {
      LCREG (i)--;
      if (LCREG (i)) break;
    }
}

void periodic_init (void);
void periodic_tick (void);
extern u64 periodic_next;

/* --profile: every 65536 instructions, the running task (FreeRTOS's pxCurrentTCB at 0x11802f24, its name at +52)
   and the PC's 256-byte block are counted; the most counted go to out/emu.log at the stop */
int emu_profile;
#define PROF_N 8192
static struct { u32 key; u64 n; char name[16]; } prof_task[64], prof_pc[PROF_N];
static void profile_sample (void)
{
  if (emu_time < (u64) emu_profile * (CCLK_HZ / 1000)) return;
  u32 tcb = mem_read32 (0x11802f24), pc = PCREG >> 8;
  for (int i = 0; i < 64; i++) {
    if (prof_task[i].key == tcb && prof_task[i].n) { prof_task[i].n++; break; }
    if (!prof_task[i].n) { prof_task[i].key = tcb; prof_task[i].n = 1; mem_read_str (tcb + 52, prof_task[i].name, 16); break; }
  }
  u32 h = (pc * 2654435761u) & (PROF_N - 1);
  for (int k = 0; k < PROF_N; k++, h = (h + 1) & (PROF_N - 1)) {
    if (prof_pc[h].n && prof_pc[h].key == pc) { prof_pc[h].n++; break; }
    if (!prof_pc[h].n) { prof_pc[h].key = pc; prof_pc[h].n = 1; mem_read_str (tcb + 52, prof_pc[h].name, 16); break; }
  }
}
#ifdef EMU_OPSTATS
unsigned long long emu_opstat[128], emu_opstat_par, emu_opstat_hwloop;
#endif
static void profile_report (void)
{
#ifdef EMU_OPSTATS
  { unsigned long long all = 0; for (int i = 0; i < 128; i++) all += emu_opstat[i];
    for (int i = 0; i < 128; i++) if (emu_opstat[i]) LOG ("opstat: %3d %12llu %5.2f%%\n", i, emu_opstat[i], 100.0 * emu_opstat[i] / all);
    LOG ("opstat: in parallel slots %llu; instructions %llu\n", emu_opstat_par, (unsigned long long) emu_insns); }
#endif
  u64 all = 0;
  for (int i = 0; i < 64; i++) all += prof_task[i].n;
  if (!all) return;
  LOG ("profile: %llu samples from %d ms of the unit's time\n", (unsigned long long) all, emu_profile);
  for (int i = 0; i < 64; i++) if (prof_task[i].n) LOG ("profile: task %-16s %5.1f%%\n", prof_task[i].name, 100.0 * prof_task[i].n / all);
  for (int r = 0; r < 30; r++) {
    int best = -1;
    for (int i = 0; i < PROF_N; i++) if (prof_pc[i].n && (best < 0 || prof_pc[i].n > prof_pc[best].n)) best = i;
    if (best < 0) break;
    LOG ("profile: pc %08x..%08x %5.1f%% (%s) %s\n", prof_pc[best].key << 8, (prof_pc[best].key << 8) + 0xff,
         100.0 * prof_pc[best].n / all, prof_pc[best].name, emu_sym (prof_pc[best].key << 8));
    prof_pc[best].n = 0;
  }
}

/* emulator-perf: --checkpoint FILE N [M]: every N instructions (a multiple of 65536), at the same point of the run
   loop as the instruction limit's test, one line of hashes of the whole architectural state: the core's registers
   (all of bfin_cpu_state up to its per-instruction scratch), the CEC, the clock, the events, the MMR store, the
   ring of last PCs; every M-th line also a hash of every RAM page. Two runs of the same image and input, one with
   the plain interpreter and one with a faster engine, must write the same file (bin/ckdiff.py finds the first
   line that differs). --ckpt-trace FROM COUNT FILE: the core's registers after each of COUNT instructions from
   instruction FROM, to find the first instruction that differs. Reads the state only. */
static FILE *ckpt_f, *ckpt_tf;
void emu_ckpt_sync (void) { bfin_cycles_sync (cpu); }   /* the lazy CYCLES counter to now */
static u64 ckpt_every, ckpt_mem_every = 16, ckpt_n, ckpt_tfrom = ~0ull, ckpt_tto;
void emu_ckpt_sync (void);          /* the engine makes its lazy state architectural (emu_ckpt.c) */
static inline u64 ck_rotl (u64 x, int r) { return (x << r) | (x >> (64 - r)); }
static u64 ck_hash (const void *p, size_t n, u64 seed)
{
  const u8 *b = p;
  u64 a0 = seed + 0x9e3779b97f4a7c15ull, a1 = seed ^ 0xc2b2ae3d27d4eb4full, a2 = ~seed, a3 = seed * 0x165667b19e3779f9ull;
  size_t i = 0;
  for (; i + 32 <= n; i += 32) {
    u64 w[4]; memcpy (w, b + i, 32);
    a0 = ck_rotl (a0 + w[0] * 0xc2b2ae3d27d4eb4full, 31) * 0x9e3779b185ebca87ull;
    a1 = ck_rotl (a1 + w[1] * 0xc2b2ae3d27d4eb4full, 31) * 0x9e3779b185ebca87ull;
    a2 = ck_rotl (a2 + w[2] * 0xc2b2ae3d27d4eb4full, 31) * 0x9e3779b185ebca87ull;
    a3 = ck_rotl (a3 + w[3] * 0xc2b2ae3d27d4eb4full, 31) * 0x9e3779b185ebca87ull;
  }
  for (; i < n; i++) a0 = ck_rotl (a0 ^ b[i], 7) * 0x9e3779b185ebca87ull;
  u64 h = ck_rotl (a0, 1) + ck_rotl (a1, 7) + ck_rotl (a2, 12) + ck_rotl (a3, 18) + n;
  h ^= h >> 33; h *= 0xff51afd7ed558ccdull; h ^= h >> 33;
  return h;
}
static u64 ck_cpu (void)
{
  return ck_hash (&cpu->state, offsetof (struct bfin_cpu_state, did_jump), 1);
}
static void ckpt_write (void)
{
  emu_ckpt_sync ();
  u64 hc = ck_cpu ();
  u64 hcec = ck_hash (&cec, sizeof cec, 2) ^ (u64) cec_pending;
  u64 hev = 3;
  for (int i = 0; i < MAX_EVENTS; i++) if (events[i].live) hev = ck_hash (&events[i].when, 8, hev + i);
  hev ^= event_next;
  u64 hmmr = 4;
  for (int i = 0; i < MMR_HASH; i++)
    if (mmr_cells[i].used) { u32 kv[2] = { mmr_cells[i].addr, mmr_cells[i].value }; hmmr = ck_hash (kv, 8, hmmr + i); }
  u64 hring = ck_hash (ring, sizeof ring, 5);
  fprintf (ckpt_f, "%llu t=%llu pc=%08x cpu=%016llx cec=%016llx ev=%016llx mmr=%016llx ring=%016llx",
           (unsigned long long) emu_insns, (unsigned long long) emu_time, PCREG, (unsigned long long) hc,
           (unsigned long long) hcec, (unsigned long long) hev, (unsigned long long) hmmr, (unsigned long long) hring);
  { static u64 dump_at = 1; if (dump_at == 1) { const char *e = getenv ("OP1EMU_CKPT_DUMP_AT"); dump_at = e ? strtoull (e, 0, 0) : 0; }
    if (dump_at && emu_insns == dump_at) {        /* every RAM page, its page number first, for bin/memdiff.py */
      char p[700]; snprintf (p, sizeof p, "%s/ckpt-dump-%llu.bin", emu_out_dir, (unsigned long long) emu_insns);
      FILE *f = fopen (p, "wb");
      for (int k = 0; f && k < n_ram_pages; k++) { u32 pg = ram_pages[k]; fwrite (&pg, 4, 1, f); fwrite (emu_page_raw[pg], 1, 4096, f); }
      if (f) fclose (f);
    } }
  if (ckpt_n++ % ckpt_mem_every == 0) {
    u64 hm = 6;
    for (int k = 0; k < n_ram_pages; k++) {
      u32 pg = ram_pages[k];
      hm = ck_hash (emu_page_raw[pg], 4096, hm ^ pg);
    }
    fprintf (ckpt_f, " mem=%016llx", (unsigned long long) hm);
  }
  fputc ('\n', ckpt_f);
}
static void ckpt_trace_one (void)
{
  emu_ckpt_sync ();
  struct bfin_cpu_state *s = &cpu->state;
  fprintf (ckpt_tf, "%llu t=%llu pc=%08x cpu=%016llx", (unsigned long long) emu_insns, (unsigned long long) emu_time,
           PCREG, (unsigned long long) ck_cpu ());
  for (int i = 0; i < 16; i++) fprintf (ckpt_tf, " %08x", s->dpregs[i]);
  fprintf (ckpt_tf, " I %08x %08x %08x %08x A %02x%08x %02x%08x ASTAT %08x CYC %08x %08x %08x LC %x %x ipend %x ilat %x\n",
           s->iregs[0], s->iregs[1], s->iregs[2], s->iregs[3], s->ax[0], s->aw[0], s->ax[1], s->aw[1], ASTAT,
           s->cycles[0], s->cycles[1], s->cycles[2], s->lc[0], s->lc[1], cec.ipend, cec.ilat);
}

static volatile sig_atomic_t interrupted;
static void on_sigint (int s) { interrupted = 1; }

/* emulator-perf, for measuring the live view's speeds in batch runs: --te-every N lets the display's TE pulse through
   once in N, as the live view's frame skipping does (src/live.c: 60, 30, 20 or 15 frames a second); --speed-report
   MS writes the host's CPU time at every MS of the unit's time to OUT/speed.txt */
static int te_every, te_count;
static int te_every_gate (void) { return (te_count++ % te_every) == 0; }
static u64 speed_ms, speed_next, speed_stop;
static FILE *speed_f;
static void speed_report (void)
{
  if (emu_time < speed_next) return;
  fprintf (speed_f, "%.3f %.4f %llu\n", (double) emu_time / CCLK_HZ, (double) clock () / CLOCKS_PER_SEC, (unsigned long long) emu_insns);
  fflush (speed_f);
  while (speed_next <= emu_time) speed_next += speed_ms * (CCLK_HZ / 1000);
  if (speed_stop && emu_time >= speed_stop) emu_stop ("unit time limit");
}

/* --frame-every MS (or OP1EMU_FRAME_EVERY=MS; off unless given): for a viewer of running emulators
   (scripts/emu_wall.py). At most every MS of WALL time, and only when the screen changed, the frame handed to the
   display (480 columns of 256 RGB565 pixels, as out/frame.raw) goes to out/frame-now.raw, written to a temporary
   file and renamed, so a reader never sees half a frame. It only reads memory: what the run computes and every
   other file it writes stay byte for byte the same. The file is removed at the end of the run (exit, SIGTERM,
   SIGHUP), so a finished out/ holds the same files as without the option. */
#include <fcntl.h>
#include <unistd.h>
static u64 fe_ns, fe_next, fe_hash;
static char fe_path[600], fe_tmp[620];
static void frame_now_poll (void)
{
  struct timespec ts;
  clock_gettime (CLOCK_MONOTONIC, &ts);
  u64 now = (u64) ts.tv_sec * 1000000000ull + (u64) ts.tv_nsec;
  if (now < fe_next) return;
  fe_next = now + fe_ns;
  u32 fb = emu_frame_addr ();
  u8 *p = mem_ptr (fb), *q = mem_ptr (fb + 480 * 256 * 2 - 1);
  if (!p || q != p + 480 * 256 * 2 - 1) return;
  u64 h = 1469598103934665603ull ^ fb;
  for (int i = 0; i < 480 * 256 * 2 / 8; i++) { u64 w; memcpy (&w, p + 8 * i, 8); h = (h ^ w) * 1099511628211ull; }
  if (h == fe_hash) return;
  int fd = open (fe_tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (fd < 0) return;
  int ok = write (fd, p, 480 * 256 * 2) == 480 * 256 * 2;
  close (fd);
  if (ok && rename (fe_tmp, fe_path) == 0) fe_hash = h;
  else unlink (fe_tmp);
}
static void frame_now_remove (void) { unlink (fe_tmp); unlink (fe_path); }
static void frame_now_signal (int s) { frame_now_remove (); signal (s, SIG_DFL); raise (s); }
static void frame_now_init (u64 ms)
{
  if (!ms) return;
  fe_ns = ms * 1000000ull;
  snprintf (fe_path, sizeof fe_path, "%s/frame-now.raw", emu_out_dir);
  snprintf (fe_tmp, sizeof fe_tmp, "%s/.frame-now.raw.tmp", emu_out_dir);
  atexit (frame_now_remove);
  signal (SIGTERM, frame_now_signal);
  signal (SIGHUP, frame_now_signal);
}

/* the run loop's work every 65536 instructions */
static inline void periodic (void)
{
  if (speed_f) speed_report ();
  if (ckpt_f && emu_insns % ckpt_every == 0) ckpt_write ();
  if (emu_profile) profile_sample ();
  if (emu_live) live_poll ();
  if (__builtin_expect ((emu_insns & 0xfffff) == 0, 0)) {
    if (emu_insns >= max_insns) emu_stop ("instruction limit");
    if (interrupted) emu_stop ("interrupted");
    if (emu_log) fflush (emu_log);
    if (fe_ns) frame_now_poll ();
  }
}

extern int tm_cpu;
void pa_step (u32 pc); extern int pa_sti_block;
void tm_step_plain (u32 pc);
void tm_data (u32 a, int size, int write);
static void run (void)
{
  int r = setjmp (step_jb);
  if (r == 1) { emu_insns++; emu_time++; bfin_cycles_skew (cpu, 1, 0); INSN_LEN = 0; }   /* (INSN_LEN: as the
     next instruction's steps would leave it before anything reads it; the block engine's lean handlers keep it) */
  /* (speed) the checks only a debugging option needs, behind one test */
  const int debug = trace_from != ~0ull || break_pc != 0xffffffff || trap_hi != trap_lo || ckpt_tf;
  /* emulator-perf: the block engine (core/bfin-fast.c) runs what it can; the instructions it leaves (a hook at the
     address, the boot ROM's range, one the decoded cache does not take) go through the loop below, one at a time */
  const int fast = emu_fast && emu_dcache && !debug;
  while (!stop_flag) {
    if (fast) {
      int k = bfin_fast_run (cpu);
      if (k == 2) break;
      if (k == 0) { periodic (); continue; }
    }
    u32 pc = PCREG;
    ring[emu_insns & (RING - 1)] = pc;
    if (__builtin_expect (hook_page[pc >> 12], 0) && (bfin_cycles_sync (cpu), hook_run (pc))) {
      if (stop_flag) break;
      continue;
    }
    if (__builtin_expect ((pc >> 20) == 0x040, 0) && !emu_rom_real) {
      emu_stop ("a boot ROM function the emulator does not have: %08x, called from %08x (RETS %08x)", pc,
                ring[(emu_insns - 1) & (RING - 1)], RETSREG);
      break;
    }
    if (__builtin_expect (debug, 0)) {
    if (__builtin_expect (emu_insns >= trace_from, 0)) {
      fprintf (stderr, "%10llu %08x %-28s R0=%08x R1=%08x R2=%08x R3=%08x P0=%08x P1=%08x P2=%08x SP=%08x CC=%d\n",
               (unsigned long long) emu_insns, pc, emu_sym (pc), DREG (0), DREG (1), DREG (2), DREG (3), PREG (0),
               PREG (1), PREG (2), SPREG, CCREG);
    }
    if (pc == break_pc) { emu_stop ("break at %08x", pc); break; }
    if (__builtin_expect (pc - trap_lo < trap_hi - trap_lo, 0)) {
      emu_stop ("PC entered %08x..%08x at %08x, from %08x", trap_lo, trap_hi, pc, ring[(emu_insns - 1) & (RING - 1)]);
      break;
    }
    }
    if (__builtin_expect (tm_cpu, 0)) tm_step_plain (pc);   /* emulator-timing: the cycle model, before it runs */
    if (__builtin_expect (pa_l1par, 0)) { void pa_l1_step (u32); pa_l1_step (pc); }
    if (__builtin_expect (pa_hazards, 0)) pa_step (pc);     /* emulator-parity: the checker */
    step_once ();
    emu_time += CYCLE_DELAY;
    emu_insns++;
    if (__builtin_expect (emu_time >= event_next, 0)) events_run ();
    if (__builtin_expect (pa_sti_block, 0)) pa_sti_block--;   /* 19000010 as the silicon: no interrupt gets in here */
    else if (__builtin_expect (cec_pending, 0)) cec_check ();
    if (__builtin_expect (debug, 0) && ckpt_tf && emu_insns > ckpt_tfrom && emu_insns <= ckpt_tto) ckpt_trace_one ();
    if (__builtin_expect ((emu_insns & 0xffff) == 0, 0)) periodic ();
  }
}

/* emulator-parity's self-test: run from the present PC until it reaches pc (1), or a stop (0) */
int emu_run_until (u32 pc)
{
  break_pc = pc; stop_flag = 0; max_insns = emu_insns + 200000;
  run ();
  int ok = PCREG == pc; stop_flag = 0; break_pc = 0xffffffff;
  return ok;
}

/* call a function and run it until it returns to ret (src/selftest.c's comparison of the ROM's code with rom.c's):
   0 when it returned, 1 when it stopped (an exception, a fetch outside memory), 2 when it ran more than max
   instructions. No events, hooks or interrupts: the function alone. */
int emu_call (u32 fn, u32 ret, u64 max)
{
  RETSREG = ret;
  PCREG = fn;
  stop_flag = 0;
  volatile u64 n = 0;
  if (setjmp (step_jb)) { stop_flag = 0; return 1; }
  while (PCREG != ret && (PCREG >> 19) == (0x04000000 >> 19)) {
    if (n++ >= max) return 2;
    step_once ();
    emu_insns++;
    emu_time++;
    bfin_cycles_skew (cpu, 1, CYCLE_DELAY);
    if (stop_flag) { stop_flag = 0; return 1; }
  }
  return 0;
}

/* emulator-perf: fn (arg) with the core's exceptions caught (core/bfin-fast.c's self-test): 0, or the longjmp's
   code (1 an exception, the core then at its vector; 2 a stop) */
int emu_guard (void (*fn) (void *), void *arg)
{
  int r = setjmp (step_jb);
  if (r) return r;
  fn (arg);
  return 0;
}

/* one instruction at PC (src/selftest.c): 1 when it raised an exception (the core is then at its vector) */
int emu_step_one (void)
{
  if (setjmp (step_jb)) return 1;
  step_once ();
  bfin_cycles_skew (cpu, 0, CYCLE_DELAY);
  return 0;
}

void devices_init (void);
void devices_report (void);
void hle_report (void);

/* --decode-test FILE: run each instruction of FILE (lines "w0hex w1bytes<TAB>text") once in a sandbox and print the
   ones the instruction set refuses. */
static int decode_test (const char *path)
{
  FILE *f = fopen (path, "r");
  if (!f) { perror (path); return 1; }
  char line[512];
  int bad = 0, n = 0;
  decode_test_mode = 1;
  while (fgets (line, sizeof line, f)) {
    unsigned w0, b0, b1;
    if (sscanf (line, "%4x%2x%2x", &w0, &b0, &b1) != 3) continue;
    u32 w1 = b1 << 8 | b0;
    memset (&cpu0.state, 0, sizeof cpu0.state);
    for (int i = 0; i < 8; i++) { DREG (i) = 0x100 + i; }
    for (int i = 0; i < 6; i++) PREG (i) = 0x80100000 + 0x1000 * i;
    SPREG = 0x80180000; FPREG = 0x80181000;
    for (int i = 0; i < 4; i++) { IREG (i) = 0x80190000 + 0x1000 * i; LREG (i) = 0; MREG (i) = 4; BREG (i) = IREG (i); }
    u32 pc = 0x80000000;
    mem_write16 (pc, w0); mem_write16 (pc + 2, w1); mem_write16 (pc + 4, 0); mem_write16 (pc + 6, 0);
    PCREG = pc;
    cec.ipend = IVG15_B;
    n++;
    int r = setjmp (decode_jb);
    if (r == 0) interp_insn_bfin (cpu, pc);
    else { bad++; char *t = strchr (line, '\t'); printf ("refused (exception 0x%x): %04x %04x %s", r, w0, w1, t ? t + 1 : "\n"); }
  }
  fprintf (stderr, "%d of %d forms refused\n", bad, n);
  return 0;
}

/* --exec-test W0 W1 [W2 W3] R0..R7: run one instruction with these data registers, print R0..R7 and A0/A1 */
static int exec_test (int argc, char **argv)
{
  u16 w[4] = { 0 };
  int i = 2, nw = 0;
  for (; i < argc && nw < 4 && strlen (argv[i]) == 4; i++) w[nw++] = strtoul (argv[i], 0, 16);
  memset (&cpu0.state, 0, sizeof cpu0.state);
  for (int r = 0; r < 8 && i < argc; r++, i++) DREG (r) = strtoul (argv[i], 0, 16);
  for (int k = 0; k < 4; k++) mem_write16 (0x80000000 + 2 * k, w[k]);
  PCREG = 0x80000000;
  cec.ipend = IVG15_B;
  decode_test_mode = 1;
  if (!setjmp (decode_jb)) interp_insn_bfin (cpu, 0x80000000);
  for (int r = 0; r < 8; r++) printf ("R%d=%08x ", r, DREG (r));
  printf ("\nA0=%02x:%08x A1=%02x:%08x CC=%d AC0=%d\n", AXREG (0) & 0xff, AWREG (0), AXREG (1) & 0xff, AWREG (1), CCREG, ASTATREG (ac0));
  return 0;
}

static double emu_seconds; static void emu_seconds_stop (void *a) { emu_stop ("the time limit (--seconds)"); }
int pa_option (int argc, char **argv, int *i); void pa_init (void); void pa_report (void); void pa_step (u32 pc);
void pa_sys_read (u32 addr, int size); void pa_irq_entry (int ivg, u32 oldpc); void pa_bp_clear (void);
extern int pa_hazards, pa_sti_block;
int wb_option (int argc, char **argv, int *i);   /* wbuf (src/wbuf.c) */
int main (int argc, char **argv)
{
#if defined (__linux__)
  { extern int emu_argc; extern char **emu_argv; emu_argc = argc; emu_argv = argv; }   /* the restart's (src/hle_dev.c) */
#endif
  if (argc >= 3 && !strcmp (argv[1], "--self-test") && !strcmp (argv[2], "msi")) { extern int msi_selftest (void); return msi_selftest (); }   /* emulator-fidelity */
  if (argc >= 3 && !strcmp (argv[1], "--self-test") && !strcmp (argv[2], "wbuf")) { extern int wb_selftest (void); return wb_selftest (); }   /* wbuf */
  { extern int selftest_main (int, char **);
    if (argc >= 3 && !strcmp (argv[1], "--self-test") && !strcmp (argv[2], "parity")) { extern int pa_selftest (void); return pa_selftest (); }
    if (argc >= 3 && (!strcmp (argv[1], "--self-test") || !strcmp (argv[1], "--rom-compare") || !strcmp (argv[1], "--rom-call"))) return selftest_main (argc, argv); }
  if (argc >= 3 && !strcmp (argv[1], "--self-test") && !strcmp (argv[2], "parity")) { extern int pa_selftest (void); return pa_selftest (); }
  if (argc >= 3 && !strcmp (argv[1], "--exec-test")) { mem_init (); emu_log = stderr; return exec_test (argc, argv); }
  if (argc == 3 && !strcmp (argv[1], "--decode-test")) {
    emu_log = stderr;
    mem_init ();
    return decode_test (argv[2]);
  }
  const char *ldr = 0, *syms_path = 0, *log_path = 0, *live_path = 0;
  emu_slot_notes = getenv ("OP1EMU_SLOT_NOTES") != 0;
  u64 live_fork_ms = 6000;
  for (int i = 1; i < argc; i++) {
    if (!strcmp (argv[i], "--max") && i + 1 < argc) max_insns = strtoull (argv[++i], 0, 0);
    else if (!strcmp (argv[i], "--break") && i + 1 < argc) break_pc = strtoul (argv[++i], 0, 16);
    else if (!strcmp (argv[i], "--trace-from") && i + 1 < argc) trace_from = strtoull (argv[++i], 0, 0);
    else if (!strcmp (argv[i], "--syms") && i + 1 < argc) syms_path = argv[++i];
    else if (!strcmp (argv[i], "--log") && i + 1 < argc) log_path = argv[++i];
    else if (!strcmp (argv[i], "--out") && i + 1 < argc) snprintf (emu_out_dir, sizeof emu_out_dir, "%s", argv[++i]);
    else if (!strcmp (argv[i], "--watch") && i + 1 < argc) {
      char *e; emu_watch_lo = strtoul (argv[++i], &e, 16); emu_watch_hi = *e == ':' ? strtoul (e + 1, 0, 16) : emu_watch_lo + 4;
    }
    else if (!strcmp (argv[i], "--mmr-all")) mmr_log_all = 1;
    else if (!strcmp (argv[i], "--trap") && i + 1 < argc) { char *e; trap_lo = strtoul (argv[++i], &e, 16); trap_hi = strtoul (e + 1, 0, 16); }
    else if (!strcmp (argv[i], "--disk") && i + 1 < argc) { extern char emu_disk_dir[512]; snprintf (emu_disk_dir, 512, "%s", argv[++i]); }
    else if (!strcmp (argv[i], "-v")) emu_verbose++;
    else if (!strcmp (argv[i], "--rom-trace") && i + 1 < argc) { extern u32 emu_rom_trace; emu_rom_trace = strtoul (argv[++i], 0, 16); }
    else if (!strcmp (argv[i], "--b2")) { extern void hle_b2_debug (void); (void) 0; }
    else if (!strcmp (argv[i], "--frames") && i + 1 < argc) i++;
    else if (!strcmp (argv[i], "--frame-every") && i + 1 < argc) i++;   /* frame_now_init, below */
    else if (!strcmp (argv[i], "--input") && i + 1 < argc) i++;
    else if (!strcmp (argv[i], "--profile") && i + 1 < argc) emu_profile = atoi (argv[++i]);
    else if (!strcmp (argv[i], "--loop-mode") && i + 1 < argc) emu_loop_mode = atoi (argv[++i]);
    else if (!strcmp (argv[i], "--live") && i + 1 < argc) live_path = argv[++i];
    else if (!strcmp (argv[i], "--no-sport")) { extern int emu_sport; emu_sport = 0; }
    else if (!strcmp (argv[i], "--no-dcache")) emu_dcache = 0;
    else if (!strcmp (argv[i], "--no-fast")) emu_fast = 0;
    else if (!strcmp (argv[i], "--no-jit")) { extern int emu_jit; emu_jit = 0; }   /* emulator-jit: the block engine without its JIT */
    else if (!strcmp (argv[i], "--no-cplb")) emu_cplb = 0;
    else if (!strcmp (argv[i], "--rtc") && i + 1 < argc) { extern void emu_rtc_option (const char *); emu_rtc_option (argv[++i]); }
    else if (!strcmp (argv[i], "--dump-at") && i + 2 < argc) i += 2;
    else if (!strcmp (argv[i], "--rom") && i + 1 < argc) { extern const char *emu_rom_path; emu_rom_path = argv[++i]; }
    else if (!strcmp (argv[i], "--live-frames") && i + 1 < argc) { extern int live_frame_skip; live_frame_skip = strcmp (argv[++i], "full") != 0; }
    else if (!strcmp (argv[i], "--audio-raw") && i + 1 < argc) { extern FILE *sport_raw; sport_raw = fopen (argv[++i], "wb"); }
    else if (!strcmp (argv[i], "--line-in") && i + 1 < argc) { extern const char *emu_line_in_path; emu_line_in_path = argv[++i]; }
    else if (!strcmp (argv[i], "--line-in-jack") && i + 1 < argc) { extern u64 emu_line_in_jack_ms; emu_line_in_jack_ms = strtoull (argv[++i], 0, 0); }
    else if (!strcmp (argv[i], "--line-in-start") && i + 1 < argc) { extern u64 emu_line_in_start_ms; emu_line_in_start_ms = strtoull (argv[++i], 0, 0); }
    else if (!strcmp (argv[i], "--sport-sid") && i + 1 < argc) { extern int emu_sport_sid; emu_sport_sid = atoi (argv[++i]); }
    else if (!strcmp (argv[i], "--live-fork-ms") && i + 1 < argc) live_fork_ms = strtoull (argv[++i], 0, 0);
    else if (!strcmp (argv[i], "--live-spare")) { extern int live_spare; live_spare = 1; }
    else if (!strcmp (argv[i], "--checkpoint") && i + 2 < argc) {
      ckpt_f = fopen (argv[++i], "w"); ckpt_every = strtoull (argv[++i], 0, 0);
      if (i + 1 < argc && argv[i + 1][0] != '-' && strchr (argv[i + 1], '.') == 0) ckpt_mem_every = strtoull (argv[++i], 0, 0);
      if (!ckpt_f || !ckpt_every || ckpt_every % 65536 || !ckpt_mem_every) { fprintf (stderr, "--checkpoint FILE N [M]: N a multiple of 65536\n"); return 2; }
    }
    else if (!strcmp (argv[i], "--ckpt-trace") && i + 3 < argc) {
      ckpt_tfrom = strtoull (argv[++i], 0, 0); ckpt_tto = ckpt_tfrom + strtoull (argv[++i], 0, 0); ckpt_tf = fopen (argv[++i], "w");
      if (!ckpt_tf) { perror ("--ckpt-trace"); return 2; }
    }
    else if (!strcmp (argv[i], "--fixed-file-times")) { extern int emu_fs_fixed_times; emu_fs_fixed_times = 1; }
    else if (!strcmp (argv[i], "--te-every") && i + 1 < argc) { extern int (*te_gate) (void); te_every = atoi (argv[++i]); if (te_every > 1) te_gate = te_every_gate; }
    else if (!strcmp (argv[i], "--speed-report") && i + 1 < argc) { char *e; speed_ms = strtoull (argv[++i], &e, 0); if (*e == ':') speed_stop = strtoull (e + 1, 0, 0) * (CCLK_HZ / 1000); }
    else if (!strcmp (argv[i], "--json-keys")) { extern int emu_json_keys; emu_json_keys = 1; }
    else if (!strcmp (argv[i], "--usb-midi-socket") && i + 1 < argc) { extern const char *emu_usbmidi_socket; emu_usbmidi_socket = argv[++i]; }
    else if (!strcmp (argv[i], "--usb-midi-port") && i + 1 < argc) { extern const char *emu_usbmidi_port; emu_usbmidi_port = argv[++i]; }
    else if (!strcmp (argv[i], "--kb-handler")) { extern int emu_kb_handler; emu_kb_handler = 1; }
    else if (!strcmp (argv[i], "--kb-uart")) { extern int emu_kb_uart; emu_kb_uart = 1; }               /* emulator-gaps: src/hle_input.c */
    else if (!strcmp (argv[i], "--kb-uart-delay") && i + 1 < argc) { extern u32 emu_kb_uart_delay_us; emu_kb_uart_delay_us = strtoul (argv[++i], 0, 0); }
    else if (!strcmp (argv[i], "--key-log")) { extern int emu_key_log; emu_key_log = 1; }
    else if (!strcmp (argv[i], "--restart") && i + 1 < argc) { extern int emu_restart_max; emu_restart_max = atoi (argv[++i]); }
    else if (!strcmp (argv[i], "--restarted") && i + 1 < argc) { extern int emu_restarted; emu_restarted = atoi (argv[++i]); }
    else if (!strcmp (argv[i], "--log-call") && i + 1 < argc) { static u32 lc[16]; static int nlc; if (nlc < 16) lc[nlc++] = strtoul (argv[++i], 0, 16); }
    /* emulator-timing (src/timing.c): realistic timing, off unless asked for */
    else if (!strcmp (argv[i], "--timing") && i + 1 < argc) { extern int tm_option (const char *); if (tm_option (argv[++i])) { fprintf (stderr, "--timing unit|dev|cpu|off\n"); return 2; } }
    else if (!strcmp (argv[i], "--tp") && i + 1 < argc) { extern int tm_param_set (const char *); if (tm_param_set (argv[++i])) { fprintf (stderr, "--tp NAME=VALUE: no such parameter (%s)\n", argv[i]); return 2; } }
    else if (!strcmp (argv[i], "--timing-log")) { extern int tm_log; tm_log = 1; }
    else if (!strcmp (argv[i], "--seconds") && i + 1 < argc) emu_seconds = atof (argv[++i]);   /* emulator-fidelity: stop after this much of the unit's time */
    else if (pa_option (argc, argv, &i)) ;
    else if (wb_option (argc, argv, &i)) ;   /* wbuf (src/wbuf.c) */
    else if (({ int spec_option (int, char **, int *); spec_option (argc, argv, &i); })) ;   /* spec (src/spec.c): --spec-hang, --spec-count */
    else if (!strcmp (argv[i], "--sec-book")) { extern int sec_book; sec_book = 1; }   /* the event controller by the book (src/sec2.c), one source at a time */
    else if (({ int msi_option (int, char **, int *); msi_option (argc, argv, &i); })) ;   /* emulator-fidelity: --msi */
    else if (argv[i][0] != '-') ldr = argv[i];
    else { fprintf (stderr, "unknown option %s\n", argv[i]); return 2; }
  }
  if (!ldr) {
    fprintf (stderr, "usage: op1emu [--max N] [--break PC] [--trace-from N] [--syms FILE] [--log FILE] [--out DIR] "
                     "[--watch LO[:HI]] [--mmr-all] <os.ldr>\n");
    return 2;
  }
  mkdir (emu_out_dir, 0755);
  char path[600];
  snprintf (path, sizeof path, "%s/emu.log", emu_out_dir);
  emu_log = fopen (log_path ? log_path : path, "w");
  setvbuf (stdout, 0, _IOLBF, 0);
  mem_init ();
  if (syms_path) syms_load (syms_path);
  u32 entry = load_ldr (ldr);
  /* the state at the OS's entry (assumed): as after a core reset, which is how te-boot is taken to start the OS
     (the OS itself sets the software reset vector RCU0_SVECT0 = 0x20000020 to its entry). The OS's start-up code
     is written for this state: RAISE 15, then RTI out of the reset level. */
  memset (&cpu0, 0, sizeof cpu0);
  PCREG = entry;
  cec.ipend = IVG_RST_B | IVG_IRPTEN_B;
  cec.imask = IVG_UNMASKABLE_B;
  SYSCFGREG = 0x30;
  { extern int sec_book, pa_sec_nest, msi_mode; if (pa_sec_nest || msi_mode) sec_book = 1;   /* --sec-nest and --msi need the book's controller */
    if (sec_book) SEQSTATREG = 0x80000; }   /* fidelity-sec: the unit reads 0x80000 at every point (bit 19, NSPECABT: sticky, set at a reset's entry when it broke off a register read) */
  devices_init ();
  { void msi_init (void); msi_init (); }
  if (emu_seconds > 0) event_at ((u64) (emu_seconds * CCLK_HZ), emu_seconds_stop, 0);   /* emulator-fidelity: the eMMC host at register level (--msi) */
  hle_init ();
  pa_init ();
  { void tm_init (void); tm_init (); }       /* emulator-timing: nothing unless --timing */
  { void spec_init (void); spec_init (); }   /* spec: nothing unless --spec-hang or --spec-count */
  { extern void hle_frames (u32); for (int i = 1; i < argc; i++) if (!strcmp (argv[i], "--frames") && i + 1 < argc) hle_frames (atoi (argv[i + 1])); }
  { extern void hle_b2_debug (void); for (int i = 1; i < argc; i++) if (!strcmp (argv[i], "--b2")) hle_b2_debug (); }
  { extern void hle_log_call (u32); for (int i = 1; i < argc; i++) if (!strcmp (argv[i], "--log-call") && i + 1 < argc) hle_log_call (strtoul (argv[i + 1], 0, 16)); }
  { extern void hle_dump_at (u32, const char *); for (int i = 1; i < argc; i++) if (!strcmp (argv[i], "--dump-at") && i + 2 < argc) hle_dump_at (atoi (argv[i + 1]), argv[i + 2]); }
  { extern void hle_input_load (const char *); for (int i = 1; i < argc; i++) if (!strcmp (argv[i], "--input") && i + 1 < argc) hle_input_load (argv[i + 1]); }
  { extern const char *emu_line_in_path; extern void hle_input_live_init (void); if (emu_line_in_path) hle_input_live_init (); }
  if (live_path) live_init (live_path, live_fork_ms);
  if (speed_ms) { char sp[700]; snprintf (sp, sizeof sp, "%s/speed.txt", emu_out_dir); speed_f = fopen (sp, "w"); speed_next = 0; }
  signal (SIGINT, on_sigint);
  { u64 fe = 0; const char *e = getenv ("OP1EMU_FRAME_EVERY"); if (e) fe = strtoull (e, 0, 0);
    for (int i = 1; i < argc; i++) if (!strcmp (argv[i], "--frame-every") && i + 1 < argc) fe = strtoull (argv[i + 1], 0, 0);
    if (!emu_live) frame_now_init (fe); }
  clock_t t0 = clock ();
  run ();
  double secs = (double) (clock () - t0) / CLOCKS_PER_SEC;
  bfin_cycles_sync (cpu);
  if (emu_live) live_end (stop_why);
  fprintf (stderr, "\nstopped: %s\n", stop_why);
  emu_dump_state (stderr);
  fprintf (stderr, "%.1f s on the host, %.1f M instructions/s; %llu IDLEs, %.3f s of the unit's time skipped in them\n",
           secs, emu_insns / secs / 1e6, (unsigned long long) idle_count, (double) idle_skipped / CCLK_HZ);
  void hle_tasks_report (FILE *f);
  hle_tasks_report (stderr);
  { void bfin_fast_stats (void); bfin_fast_stats (); void bfin_jit_stats (void); bfin_jit_stats (); }
  if (emu_log) {
    fprintf (emu_log, "stopped: %s\n", stop_why);
    emu_dump_state (emu_log);
    hle_tasks_report (emu_log);
    cplb_report (emu_log);
  }
  devices_report ();
  hle_report ();
  { void wdg_kick_report (void); pa_report (); wdg_kick_report (); }   /* fidelity-sec: now in src/sec2.c */
  { void msi_report (void); msi_report (); }
  { void tm_report (void); tm_report (); }
  { void spec_report (void); spec_report (); }   /* spec */
  { extern void hle_input_report (void); hle_input_report (); }
  profile_report ();
  /* the screen: the frame buffer pointer at 0x0801b804 (firmware-facts.md), 480 x 256 RGB565 */
  {
    u32 fb = emu_frame_addr ();
    char fp[600];
    snprintf (fp, sizeof fp, "%s/frame.raw", emu_out_dir);
    FILE *f = fopen (fp, "wb");
    if (f && mem_ptr (fb)) {
      for (u32 i = 0; i < 480 * 256 * 2; i++) fputc (mem_read8 (fb + i), f);
      fprintf (stderr, "frame buffer %08x written to %s\n", fb, fp);
    } else fprintf (stderr, "no frame buffer (pointer %08x)\n", fb);
    if (f) fclose (f);
  }
  if (emu_log) fclose (emu_log);
  if (ckpt_f) fclose (ckpt_f);
  if (ckpt_tf) fclose (ckpt_tf);
  return 0;
}

/* OP1EMU_SLOT_NOTES=1: each slot that loads half of a data register another part of its multi-issue instruction
   writes (core/bfin-sim.h, DREG_NEWEST), named once by the slot's address (the instruction's + 4 or + 6): the
   instructions whose results changed on 2026-11-28 */
int emu_slot_notes;
void emu_note_halfload (bu32 pc)
{
  static u32 seen[512];
  static int n;
  for (int i = 0; i < n; i++) if (seen[i] == pc) return;
  if (n < 512) seen[n++] = pc;
  LOG ("note: a slot loads half of a register its instruction also writes, at %08x (t=%.6f s)\n", pc, (double) emu_time / CCLK_HZ);
}

/* combinations of a multi-issue instruction the older cores refuse (see core/bfin-sim.c) */
static u32 combo_seen[256];
static int ncombo;
void emu_note_combination (bu32 pc)
{
  for (int i = 0; i < ncombo; i++) if (combo_seen[i] == pc) return;
  if (ncombo < 256) combo_seen[ncombo++] = pc;
  LOG ("note: a multi-issue combination the older cores refuse, at %08x (run as Blackfin+ code)\n", pc);
}
