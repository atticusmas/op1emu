/* open-field emulator: high-level emulation. Functions of the firmware that are hooked at their address.
 * Each hook names the address, what the firmware function is (and how that was found), and what the hook does.
 */
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sys/stat.h>
#include "emu.h"

static FILE *boot_log;

/* printf of the firmware, from the emulated stack: args is the address of the first variadic argument */
static int emu_format (char *out, int max, u32 fmt_addr, u32 args)
{
  char fmt[512];
  mem_read_str (fmt_addr, fmt, sizeof fmt);
  int n = 0;
  for (const char *f = fmt; *f && n < max - 1; f++) {
    if (*f != '%') { out[n++] = *f; continue; }
    char spec[32]; int k = 0;
    spec[k++] = '%';
    f++;
    while (*f && strchr ("-+ #0", *f) && k < 30) spec[k++] = *f++;
    while (*f && (isdigit ((unsigned char) *f) || *f == '.' || *f == '*') && k < 30) {
      if (*f == '*') { k += snprintf (spec + k, 30 - k, "%d", (int) mem_read32 (args)); args += 4; f++; }
      else spec[k++] = *f++;
    }
    int longs = 0;
    while (*f == 'l' || *f == 'h' || *f == 'z' || *f == 'j' || *f == 't') { if (*f == 'l') longs++; f++; }
    char c = *f;
    if (!c) break;
    char tmp[600];
    switch (c) {
    case 'd': case 'i': case 'u': case 'x': case 'X': case 'o': case 'c':
      if (longs >= 2) {
        u64 v = mem_read32 (args) | (u64) mem_read32 (args + 4) << 32; args += 8;
        spec[k++] = 'l'; spec[k++] = 'l'; spec[k++] = c; spec[k] = 0;
        snprintf (tmp, sizeof tmp, spec, v);
      } else {
        u32 v = mem_read32 (args); args += 4;
        spec[k++] = c; spec[k] = 0;
        snprintf (tmp, sizeof tmp, spec, (c == 'd' || c == 'i') ? (int) v : v);
      }
      break;
    case 'p':
      snprintf (tmp, sizeof tmp, "0x%x", mem_read32 (args)); args += 4;
      break;
    case 's': {
      char s[512];
      u32 p = mem_read32 (args); args += 4;
      if (p) mem_read_str (p, s, sizeof s); else strcpy (s, "(null)");
      spec[k++] = 's'; spec[k] = 0;
      snprintf (tmp, sizeof tmp, spec, s);
      break;
    }
    case 'f': case 'g': case 'e': case 'F': case 'G': case 'E': {
      u32 w = mem_read32 (args); args += 4;
      float fl; memcpy (&fl, &w, 4);
      spec[k++] = c; spec[k] = 0;
      snprintf (tmp, sizeof tmp, spec, (double) fl);
      break;
    }
    case '%': strcpy (tmp, "%"); break;
    default: snprintf (tmp, sizeof tmp, "%%%c", c);
    }
    for (char *t = tmp; *t && n < max - 1; t++) out[n++] = *t;
  }
  out[n] = 0;
  return n;
}

/* 0x8c053a20: the firmware's log(level, file, line, format, ...) (docs/firmware-interfaces.md). The hook prints the
 * line as the unit's log file has it, and lets the firmware's own function run on. */
static int hook_log (u32 pc, void *arg)
{
  u32 level = DREG (0), file = DREG (1), line = DREG (2);
  u32 fmt = mem_read32 (SPREG + 12);
  char path[256], text[1024], tag[128];
  mem_read_str (file, path, sizeof path);
  const char *slash = strrchr (path, '/');
  const char *base = slash ? slash + 1 : path;
  int i = 0;
  /* the unit's log shows the tag in small letters ("main_thread" for ../src/main/Main_thread.cpp) */
  while (base[i] && base[i] != '.' && i < 127) { tag[i] = base[i] >= 'A' && base[i] <= 'Z' ? base[i] + 32 : base[i]; i++; }
  tag[i] = 0;
  emu_format (text, sizeof text, fmt, SPREG + 16);
  int tl = strlen (text);
  while (tl && (text[tl - 1] == '\n' || text[tl - 1] == '\r')) text[--tl] = 0;
  u64 us = emu_time / (CCLK_HZ / 1000000);
  char letter = level == 1 ? 'E' : level == 2 ? 'W' : level == 3 ? 'I' : level == 4 ? 'D' : '?';
  char line_out[1400];
  if (!slash && !strchr (path, '.'))
    snprintf (line_out, sizeof line_out, "%4llu.%03llu.%03llu: %c %s\n", us / 1000000, (us / 1000) % 1000, us % 1000, letter, text);
  else
    snprintf (line_out, sizeof line_out, "%4llu.%03llu.%03llu: %c %s[%u]: %s\n", us / 1000000, (us / 1000) % 1000, us % 1000,
              letter, tag, line, text);
  { extern u64 pa_last_log; pa_last_log = emu_time; }
  fputs (line_out, stdout);
  if (boot_log) { fputs (line_out, boot_log); fflush (boot_log); }
  extern int emu_live;
  extern void live_log_line (const char *);
  if (emu_live) live_log_line (line_out);
  { extern int hle_input_triggers (void); extern void hle_input_log_line (const char *);
    if (hle_input_triggers ()) hle_input_log_line (line_out); }      /* "when" lines of an input script */
  { extern void usbhost_log_line (const char *); usbhost_log_line (line_out); }   /* --usb-host: the client may wait for a line */
  return 0;
}

/* 0x8c053a50: assert(message) (docs/firmware-interfaces.md): print and stop */
static int hook_assert (u32 pc, void *arg)
{
  char m[512];
  mem_read_str (DREG (0), m, sizeof m);
  fprintf (stdout, "ASSERT: %s (from %08x)\n", m, RETSREG);
  LOG ("assert: %s (from %08x)\n", m, RETSREG);
  return 0;
}

void rom_init (void);
void rom_report (void);
void hle_fs_init (void);
void hle_dev_init (void);
void hle_fs_report (void);
/* FreeRTOS's tasks: the port's context restore at 0x8c04f1ac takes the TCB from pxCurrentTCB (the word at
   0x11802f24, read from the restore code); FreeRTOS v10's TCB has the task's name at +52 and its saved context
   at the address in its first word, with the task's PC (RETI) at +0xac of it (the restore code's offsets). */
#define MAXTCB 64
static u32 tcbs[MAXTCB]; static u64 tcb_runs[MAXTCB]; static int ntcb;
static u32 last_tcb;
static int hook_task_switch (u32 pc, void *arg)
{
  u32 t = mem_read32 (0x11802f24);
  int i;
  for (i = 0; i < ntcb && tcbs[i] != t; i++);
  if (i == ntcb && ntcb < MAXTCB) {
    tcbs[ntcb++] = t;
    char name[20]; mem_read_str (t + 52, name, 17);
    LOG ("task: first run of '%s' (TCB %08x) t=%llu\n", name, t, (unsigned long long) emu_insns);
  }
  if (i < MAXTCB) tcb_runs[i]++;
  last_tcb = t;
  return 0;
}
void hle_tasks_report (FILE *f)
{
  for (int i = 0; i < ntcb; i++) {
    char name[20]; mem_read_str (tcbs[i] + 52, name, 17);
    u32 ctx = mem_read32 (tcbs[i]);
    fprintf (f, "task %-16s TCB %08x switched in %8llu times, saved PC %08x %s%s\n", name, tcbs[i],
             (unsigned long long) tcb_runs[i], mem_read32 (ctx + 0xac), emu_sym (mem_read32 (ctx + 0xac)),
             tcbs[i] == mem_read32 (0x11802f24) ? "  (running)" : "");
    if (tcbs[i] == mem_read32 (0x11802f24)) {
      u32 fp = FPREG;
      fprintf (f, "     now: PC %08x RETS %08x, frames:", PCREG, RETSREG);
      for (int k = 0; k < 12 && fp && mem_ptr (fp); k++) { fprintf (f, " %08x", mem_read32 (fp + 4)); fp = mem_read32 (fp); }
      fprintf (f, "\n");
    } else {
      /* the frames: RETS at +0xa8 of the context, FP at +0x18; each frame [FP] = the caller's FP, [FP+4] = RETS */
      u32 fp = mem_read32 (ctx + 0x18);
      fprintf (f, "     RETS %08x, frames:", mem_read32 (ctx + 0xa8));
      for (int k = 0; k < 10 && fp && mem_ptr (fp); k++) { fprintf (f, " %08x", mem_read32 (fp + 4)); fp = mem_read32 (fp); }
      fprintf (f, "\n");
    }
  }
}

/* --json-keys: log every key the firmware asks of a JSON object (jsoncpp's operator[] at 0x8c085e84, get at
   0x8c084f74, isMember at 0x8c085068: docs/firmware-interfaces.md), once per caller and key */
int emu_json_keys;
static int hook_json_key (u32 pc, void *arg)
{
  if (!emu_json_keys) return 0;
  static u32 seen[8192]; static int nseen;
  char key[128];
  mem_read_str (DREG (1), key, sizeof key);
  u32 from = RETSREG;
  if (from >= 0x8c083000 && from < 0x8c087000) from = mem_read32 (FPREG + 4);   /* inside jsoncpp: its caller */
  if (from >= 0x8c083000 && from < 0x8c087000) return 0;
  u32 h = from * 31;
  for (char *k = key; *k; k++) h = h * 131 + (u8) *k;
  for (int i = 0; i < nseen; i++) if (seen[i] == h) return 0;
  if (nseen < 8192) seen[nseen++] = h;
  LOG ("json: %s \"%s\" from %08x\n", (const char *) arg, key, from);
  return 0;
}

/* --log-call ADDR: log the arguments of every call of ADDR (R0-R2, then the stack's 4th to 8th) */
static int hook_log_call (u32 pc, void *arg)
{
  LOG ("call %08x from %08x: R0 %08x R1 %08x R2 %08x stack %08x %08x %08x %08x %08x\n", pc, RETSREG, DREG (0),
       DREG (1), DREG (2), mem_read32 (SPREG + 12), mem_read32 (SPREG + 16), mem_read32 (SPREG + 20),
       mem_read32 (SPREG + 24), mem_read32 (SPREG + 28));
  return 0;
}
void hle_log_call (u32 addr) { hook_add (addr, hook_log_call, 0, "log call"); }

/* debugging Box2D: b2BroadPhase::ComputeBounds (this, lower, upper, &aabb) at 0x8c065030 (GUESS) */
static int hook_b2_bounds (u32 pc, void *arg)
{
  u32 ab = mem_read32 (SPREG + 12);
  float f[4]; for (int i = 0; i < 4; i++) { u32 w = mem_read32 (ab + 4 * i); memcpy (&f[i], &w, 4); }
  u32 t = DREG (0);
  float wl[4]; for (int i = 0; i < 4; i++) { u32 w = mem_read32 (t + 4 * i); memcpy (&wl[i], &w, 4); }
  LOG ("b2 bounds: aabb (%g, %g)..(%g, %g) this+0: %g %g %g %g\n", f[0], f[1], f[2], f[3], wl[0], wl[1], wl[2], wl[3]);
  return 0;
}
void hle_b2_debug (void) { hook_add (0x8c065030, hook_b2_bounds, 0, "b2 bounds"); }

/* --frames MS: every MS of the unit's time, write the frame buffer (*0x0801b804, 480 x 256 RGB565) to
   out/frames/NNNNNN.raw when it changed since the last one written (NNNNNN = the unit's time in ms) */
static u32 frames_every;
static u64 frames_hash;
static void frames_event (void *arg)
{
  u32 fb = emu_frame_addr ();
  u8 *p = mem_ptr (fb), *q = mem_ptr (fb + 480 * 256 * 2 - 1);
  if (p && q == p + 480 * 256 * 2 - 1) {
    u64 h = 1469598103934665603ull;
    for (u32 i = 0; i < 480 * 256 * 2; i += 2) h = (h ^ *(u16 *) (p + i)) * 1099511628211ull;
    if (h != frames_hash) {
      frames_hash = h;
      char path[700];
      snprintf (path, sizeof path, "%s/frames/%06llu.raw", emu_out_dir, (unsigned long long) (emu_time / (CCLK_HZ / 1000)));
      FILE *f = fopen (path, "wb");
      if (f) { fwrite (p, 1, 480 * 256 * 2, f); fclose (f); }
    }
  }
  event_at (emu_time + (u64) frames_every * (CCLK_HZ / 1000), frames_event, 0);
}
void hle_frames (u32 ms)
{
  char path[600];
  snprintf (path, sizeof path, "%s/frames", emu_out_dir);
  mkdir (path, 0755);
  frames_every = ms;
  event_at ((u64) ms * (CCLK_HZ / 1000), frames_event, 0);
}

/* --dump-at MS DIR: at MS of the unit's time, the regions the capture kit takes off the unit, in its formats
   (research/unit-capture.md, "The capture's format"): memory/l1a.bin 0x11800000 16 KiB, l1b.bin 0x11900000 32 KiB,
   scratch.bin 0x11b00000 8 KiB, l2.bin 0x08000000 256 KiB, ddr.bin all 256 MiB from 0x80000000, ddr-hashes.bin
   FNV-1a of each 4 KiB page's 1,024 little-endian words, partition-table.bin 0x84020000 4 KiB, and shots/tape.raw
   the frame handed to the display (480 columns of 256 RGB565 pixels). Read as the host sees memory (no CPLB). */
static char dump_dir[512];
static void dump_region (const char *name, u32 base, u32 size)
{
  char path[700];
  snprintf (path, sizeof path, "%s/memory/%s", dump_dir, name);
  FILE *f = fopen (path, "wb");
  if (!f) return;
  u8 *b = malloc (size);
  mem_read_buf (base, b, size);
  fwrite (b, 1, size, f);
  fclose (f);
  free (b);
}
static void dump_event (void *arg)
{
  char path[700];
  snprintf (path, sizeof path, "%s/memory", dump_dir); mkdir (dump_dir, 0755); mkdir (path, 0755);
  snprintf (path, sizeof path, "%s/shots", dump_dir); mkdir (path, 0755);
  dump_region ("l1a.bin", 0x11800000, 0x4000);
  dump_region ("l1b.bin", 0x11900000, 0x8000);
  dump_region ("scratch.bin", 0x11b00000, 0x2000);
  dump_region ("l2.bin", 0x08000000, 0x40000);
  dump_region ("partition-table.bin", 0x84020000, 0x1000);
  dump_region ("ddr.bin", 0x80000000, 0x10000000);
  snprintf (path, sizeof path, "%s/memory/ddr-hashes.bin", dump_dir);
  FILE *f = fopen (path, "wb");
  for (u32 pg = 0; f && pg < 0x10000; pg++) {
    u32 h = 2166136261u;
    for (u32 i = 0; i < 1024; i++) { h ^= mem_read32 (0x80000000 + pg * 4096 + 4 * i); h *= 16777619u; }
    fwrite (&h, 4, 1, f);
  }
  if (f) fclose (f);
  u32 fb = emu_frame_addr ();
  snprintf (path, sizeof path, "%s/shots/tape.raw", dump_dir);
  f = fopen (path, "wb");
  if (f) { u8 *b = malloc (480 * 256 * 2); mem_read_buf (fb, b, 480 * 256 * 2); fwrite (b, 1, 480 * 256 * 2, f); fclose (f); free (b); }
  snprintf (path, sizeof path, "%s/info.txt", dump_dir);
  f = fopen (path, "w");
  if (f) {
    fprintf (f, "unit time %.6f s, CYCLES %llu, instructions %llu, frame %08x\n", (double) emu_time / CCLK_HZ,
             (unsigned long long) emu_time, (unsigned long long) emu_insns, fb);
    void hle_tasks_report (FILE *f);
    hle_tasks_report (f);
    fclose (f);
  }
  LOG ("dump: the capture's regions written to %s at %.3f s\n", dump_dir, (double) emu_time / CCLK_HZ);
}
void hle_dump_at (u32 ms, const char *dir)
{
  snprintf (dump_dir, sizeof dump_dir, "%s", dir);
  event_at ((u64) ms * (CCLK_HZ / 1000), dump_event, 0);
}

void hle_init (void)
{
  hook_add (0x8c085e84, hook_json_key, "lookup", "json lookup");
  hook_add (0x8c084f74, hook_json_key, "get", "json get");
  hook_add (0x8c085068, hook_json_key, "has", "json has");
  hook_add (0x8c04f1ac, hook_task_switch, 0, "task switch");
  rom_init ();
  hle_fs_init ();
  { void usbmidi_init (void); usbmidi_init (); }     /* --usb-midi-socket / --usb-midi-port (src/usbmidi.c) */
  { void usbhost_init (void); usbhost_init (); }     /* --usb-host (src/usbhost.c) */
  hle_dev_init ();
  char path[600];
  snprintf (path, sizeof path, "%s/boot.log", emu_out_dir);
  boot_log = fopen (path, "w");
  hook_add (0x8c053a20, hook_log, 0, "log");
  hook_add (0x8c053a50, hook_assert, 0, "assert");
}

void hle_report (void)
{
  rom_report ();
  void hle_dev_report (void);
  hle_dev_report ();
  { void usbmidi_report (void); usbmidi_report (); }
  { void usbhost_report (void); usbhost_report (); }
  hle_fs_report ();
  if (boot_log) fclose (boot_log);
}

/* live mode: a session writes its own boot.log (src/live.c) */
void hle_boot_log_flush (void) { if (boot_log) fflush (boot_log); }
void hle_boot_log_reopen (const char *dir)
{
  char path[700];
  if (boot_log) fclose (boot_log);
  snprintf (path, sizeof path, "%s/boot.log", dir);
  boot_log = fopen (path, "w");
}

/* live mode's status: where a task waits, by its name: its saved PC and the first return addresses of its frames */
int hle_task_where (const char *name, char *out, int max)
{
  for (int i = 0; i < ntcb; i++) {
    char n[20]; mem_read_str (tcbs[i] + 52, n, 17);
    if (strcmp (n, name)) continue;
    if (tcbs[i] == mem_read32 (0x11802f24)) return snprintf (out, max, "running");
    u32 ctx = mem_read32 (tcbs[i]);
    int k = snprintf (out, max, "%08x", mem_read32 (ctx + 0xac));
    u32 fp = mem_read32 (ctx + 0x18);
    for (int j = 0; j < 4 && fp && mem_ptr (fp) && k < max - 10; j++) {
      k += snprintf (out + k, max - k, " < %08x", mem_read32 (fp + 4));
      fp = mem_read32 (fp);
    }
    return k;
  }
  return snprintf (out, max, "?");
}
