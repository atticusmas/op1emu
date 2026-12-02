/* open-field emulator: high-level stand-ins for devices of the unit that the emulator does not model at the
 * register level. Each hook says which firmware function it replaces, how that was found, and what it answers.
 */
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdint.h>
#include <errno.h>
#ifdef _WIN32
#include <process.h>
#endif
#ifdef __APPLE__
#include <crt_externs.h>
#include <mach-o/dyld.h>
#endif
#include "emu.h"

static void ret (u32 v) { DREG (0) = v; PCREG = RETSREG; }

/* 0x8c055fb4 spi_flash_read: the SPI flash's only reader is the metadata (metadata.cpp, 0x8c054c58: "failed to
 * read metadata from spi" when it answers 0). We have nothing of the unit's flash, so the read fails and the
 * firmware goes on without its metadata. (The unit's log has no such line: its read works.) */
static int h_spi_flash_read (u32 pc, void *a)
{
  LOG ("dev: spi flash read (metadata) answered 'failed': the unit's SPI flash is not here\n");
  ret (0);
  return 1;
}

/* 0x8c0e3684 i2c_transfer (i2c.cpp): 22 callers (the codec, MFi, the fuel gauge...); R0 is the device's address.
 * The firmware queues a request to its I2C worker and waits on a semaphore for the worker's status (0 = done),
 * which it returns ("Error waiting for I2C semaphore" at 0x8c0e3748). Answered at once: done, and a read leaves
 * the caller's buffer as it is. Device 0x10 (the MFi chip) answers nothing on the owner's unit (its log:
 * "twi.irq addr: 0x10, error: 6"), so it fails here too. */
static u64 i2c_calls[128];
/* The codec at 0x1a (Codec.cpp), as a register file: the firmware reads its 16-bit registers with
 * i2c_transfer (0x1a, register, 2 or 4 = the width, 4, buffer, 0, 1, 0, 3) (0x8c0d9e54, 0x8c0d9eb0) and writes
 * with a 6 where the reads have 4 (0x8c0d9cc4). (On the wire a read's bytes come high byte first and
 * i2c_transfer swaps them, 0x8c0e3772.) Values: register 0 is the chip's id, 0x6360 (Codec.cpp: "Invalid device ID, expected 0x6360"),
 * and bit 7 of 0x1880 and 0x1980 is set (the firmware waits for them at 0x8c0db1b0 and 0x8c0db1c6). Everything else reads as written. */
#define CODEC_REGS 4096
static struct { u32 reg, val; int used; } codec[CODEC_REGS];
/* status bits the firmware waits for (each found where it loops on a read: 0x8c0db1b0, 0x8c0db1c6) */
static u32 codec_ready (u32 reg) { return reg == 0x1880 || reg == 0x1980 ? 0x80 : 0; }
static u32 codec_get (u32 reg)
{
  if (reg == 0) return 0x6360;
  for (int i = 0; i < CODEC_REGS && codec[i].used; i++) if (codec[i].reg == reg) return codec[i].val | codec_ready (reg);
  return codec_ready (reg);
}
static void codec_set (u32 reg, u32 v)
{
  int i;
  for (i = 0; i < CODEC_REGS && codec[i].used && codec[i].reg != reg; i++);
  if (i < CODEC_REGS) { codec[i].used = 1; codec[i].reg = reg; codec[i].val = v; }
}
static int h_i2c_transfer (u32 pc, void *a)
{
  u32 dev = DREG (0) & 0x7f, reg = DREG (1), width = DREG (2);
  u32 len = mem_read32 (SPREG + 12), buf = mem_read32 (SPREG + 16);
  if (!i2c_calls[dev]++) LOG ("dev: first I2C transfer to device 0x%02x (from %08x)\n", dev, RETSREG);
  /* the class-D amplifier at 0x38 (class_d.cpp): its registers are 16-bit addresses sent first (two bytes at
     [SP+0x1c]), the byte read lands in the buffer at [SP+16] (0x8c0de64c). Its id register 0x24ff must read
     0x41..0x43 (0x8c0dee64); the unit's log says "chip id ok (42)", so 0x42. Its other registers read 0 */
  if (dev == 0x38 && buf) {
    u32 tx = mem_read32 (SPREG + 0x1c);
    if (tx && mem_read8 (tx) == 0x24 && mem_read8 (tx + 1) == 0xff) mem_write8 (buf, 0x42);
  }
  if (dev == 0x1a && buf) {
    if (len == 4 && (width == 2 || width == 4)) {
      u32 v = codec_get (reg);
      /* the whole i2c_transfer is replaced, its byte swap (0x8c0e3772) too: the value goes in as the caller reads it */
      for (u32 i = 0; i < width; i++) mem_write8 (buf + i, v >> (8 * i));
    } else if (len == 6) {
      codec_set (reg, mem_read16 (buf));
    }
  }
  ret (dev == 0x10 ? 13 : 0);
  { extern int tm_dev; void tm_i2c (u32 bytes); if (tm_dev) tm_i2c (3 + (width < 64 ? width : 64)); }   /* --timing */
  return 1;
}

/* 0x8c0567f0 kb_request (link, type, payload, bytes, answer, timeout_ms) (docs/firmware-interfaces.md): a request
 * to the keyboard controller (a PSoC on a serial link; the firmware logs "failed to communicate with psoc" when it
 * is not there). Only the key map request (0x41) is answered, as the loader reads it (build_m4_loader.cpp): byte 2
 * the type 0x42, byte 3 the length 8, the map from byte 4, no key down; and the time the unit's answer took
 * (2,158,616 cycles in its log) goes by. Other requests: no answer, at once (--kb-answers answers three more). */
u64 emu_kb_keys_low, emu_kb_keys_high;
int emu_kb_answers;                  /* --kb-answers: see below, and src/hle_input.c (the battery report at the start) */
static int h_kb_request (u32 pc, void *a)
{
  u32 type = DREG (1), answer = mem_read32 (SPREG + 16);
  if (type == 0x41 && answer) {
    u8 msg[12] = { 0, 0, 0x42, 8 };
    for (int i = 0; i < 4; i++) { msg[4 + i] = emu_kb_keys_low >> (8 * i); msg[8 + i] = emu_kb_keys_high >> (8 * i); }
    mem_write_buf (answer, msg, sizeof msg);
    void emu_advance (u64 n);
    emu_advance (2158616);
    LOG ("dev: keyboard controller: key map request answered (0x42, 8 bytes)\n");
    ret (1);
    return 1;
  }
  /* --kb-answers: the controller's answers to three more requests, as a frame {header, 0, kind, n, n bytes} in the
     answer buffer (the caller reads the bytes from +4). The formats were read in the firmware; the answers are those
     of a unit plugged into a computer, as its own logs show them. At once: how long a unit takes is not known.
       0x05 the link's hello: any answer will do (none: "failed to communicate with psoc"); kind 0x06, no bytes.
       0x4c the USB-C state: kind 0x4d {0 attached, 0x12 power to source, 0x21 data role device, 0}. Without it the
            firmware says "no fusb response from psoc_kb, defaulting to USB Device." and goes on as if this came.
       0x33 the charger's current: kind 0x35 (the only kind usbcontrol takes at the USB start) {0 valid, 50: x 10 mA}:
            500 mA, which ends the firmware's asking. Without it the main loop asks again every turn from 3 s after
            the USB start, for good. */
  if (emu_kb_answers) {
    static const struct { u8 req, kind, n, b[4]; const char *what; } ans[] = {
      { 0x05, 0x06, 0, { 0 }, "the link's hello" },
      { 0x4c, 0x4d, 4, { 0x00, 0x12, 0x21, 0x00 }, "the USB-C state: attached, power to source, data device" },
      { 0x33, 0x35, 2, { 0x00, 50 }, "the charger's current: 500 mA" } };
    for (unsigned i = 0; i < sizeof ans / sizeof *ans; i++) {
      if (type != ans[i].req) continue;
      if (answer) {
        u8 msg[8] = { 0x48, 0, ans[i].kind, ans[i].n };      /* 0x48: from the controller (4), the request's tag 8 */
        memcpy (msg + 4, ans[i].b, ans[i].n);
        mem_write_buf (answer, msg, 4 + ans[i].n);
      }
      static u64 told[3];
      if (told[i]++ < 3) LOG ("dev: keyboard controller: request 0x%02x answered with 0x%02x (%s; --kb-answers, from %08x)\n",
                              type, ans[i].kind, ans[i].what, RETSREG);
      ret (1);
      return 1;
    }
  }
  /* any other request: no answer, at once. The real function would send it on the UART and wait out its
     timeout (100 ms at most callers) in a busy loop; request 0x33 comes about every 130 ms from the main thread,
     so the main thread spun nearly all the time and the display thread drew 17 frames a second, not 60 */
  static u8 seen[256];
  if (!seen[type & 0xff]) {
    seen[type & 0xff] = 1;
    LOG ("dev: keyboard controller: request 0x%02x not answered (from %08x, timeout %u ms)\n", type, RETSREG,
         mem_read32 (SPREG + 20));
  }
  ret (0);
  return 1;
}

void hle_dev_report (void)
{
  for (int d = 0; d < 128; d++) if (i2c_calls[d]) LOG ("dev: I2C device 0x%02x: %llu transfers\n", d, (unsigned long long) i2c_calls[d]);
}

/* The eMMC's raw partitions (src/disk/emmc_partition.cpp: the tapes' audio, outside yaffs) are read and written
 * through the RSI driver (blackfin-common/rsi/rsi.c): read one block 0x8c06004c (sector, buffer), read n blocks
 * 0x8c0600d8 (sector, buffer, n), write n blocks 0x8c060ad8 and 0x8c060b88 (sector, buffer, n), each answering 0
 * when done (their asserts name rsi.c:251, 269, 311, 333; emmc_partition's read at 0x8d5004bc calls them with
 * the sector, its buffer and at most 128 blocks). The emulator answers them from a sparse file in the disk's
 * folder, .emmc.img (512-byte blocks; never listed to the firmware: names with a dot are not). The eMMC's own
 * driver is never started (its init 0x8d5014b4 is answered with 0), so without these the first read of a tape
 * block takes the driver's semaphore before it exists (FreeRTOS's queue.c:1393 assert, then abort).
 * What the unit's tapes hold is not here (the copy of the disk has only the tapes' maps): a block never written
 * reads as zeros, silence. */
extern char emu_disk_dir[512];
static u64 emmc_reads, emmc_writes;
static int emmc_fd (void)
{
  static char open_dir[512];
  static int fd = -1;
  if (fd >= 0 && !strcmp (open_dir, emu_disk_dir)) return fd;
  if (fd >= 0) close (fd);
  char p[700];
  snprintf (p, sizeof p, "%s/.emmc.img", emu_disk_dir);
  fd = open (p, O_RDWR | O_CREAT, 0644);
#ifdef _WIN32
  { void win_sparse (int fd); if (fd >= 0) win_sparse (fd); }   /* win/win_compat.c: NTFS leaves the holes out only when told */
#endif
  snprintf (open_dir, sizeof open_dir, "%s", emu_disk_dir);
  return fd;
}
static int h_rsi (u32 pc, void *a)
{
  int write = (int) (intptr_t) a;
  u32 sector = DREG (0), buf = DREG (1), n = pc == 0x8c06004c ? 1 : DREG (2);
  int fd = emmc_fd ();
  u32 bytes = n * 512;
  /* the first time: emmc_partition.cpp's table of raw partitions (16 entries of 20 bytes at 0x84020c4c: the start
     and the size in 512 KiB units at +4 and +8, open at +0x10), for the log */
  static int table_logged;
  if (!table_logged++)
    for (int i = 0; i < 16; i++) {
      u32 e = 0x84020c4c + 20 * i;
      if (mem_read32 (e + 4) || mem_read32 (e + 8))
        LOG ("emmc: partition %d: start %u, size %u (512 KiB units), open %u, word0 %08x\n", i, mem_read32 (e + 4),
             mem_read32 (e + 8), mem_read8 (e + 0x10), mem_read32 (e));
    }
  u8 *tmp = calloc (1, bytes ? bytes : 1);
  if (write) {
    mem_read_buf (buf, tmp, bytes);
    if (fd >= 0) pwrite (fd, tmp, bytes, (off_t) sector * 512);
    if (emmc_writes++ < 20) LOG ("emmc: write %u block(s) at sector %u from %08x (from %08x)\n", n, sector, buf, RETSREG);
  } else {
    if (fd >= 0) pread (fd, tmp, bytes, (off_t) sector * 512);   /* past the end: stays zero */
    mem_write_buf (buf, tmp, bytes);
    static long emmc_log_max = -1;
    if (emmc_log_max < 0) emmc_log_max = getenv ("OP1EMU_EMMC_LOG") ? atol (getenv ("OP1EMU_EMMC_LOG")) : 20;
    if (emmc_reads++ < emmc_log_max) LOG ("emmc: read %u block(s) at sector %u to %08x (from %08x)\n", n, sector, buf, RETSREG);
  }
  free (tmp);
  ret (0);
  { extern int tm_dev; void tm_rsi (u32 blocks, int write); if (tm_dev) tm_rsi (n, write); }   /* --timing */
  return 1;
}

/* --timing (src/timing.c): CMD6 SWITCH. 0x8c060c28 (EXT_CSD index, value) sends the eMMC's CMD6 and answers 0 when it
   was taken (it then reads EXT_CSD back: 0x8c060a44, 0x8c060820); partition_sync (0x8d500f94) uses it through
   0x8c060cf8 for index 32 (FLUSH_CACHE), others for 33 (CACHE_CTRL), 34 (POWER_OFF_NOTIFICATION), 163 (BKOPS_EN).
   The emulator has no card behind the RSI driver, so the command fails ("command 6, 0x3200100 failed, r:
   ADI_RSI_CRC_ERROR") unless --timing is on: then it is answered as done, after the card's time. */
static int h_rsi_switch (u32 pc, void *a)
{
  u32 index = DREG (0);
  static u64 n;
  if (n++ < 5) LOG ("emmc: CMD6 switch EXT_CSD[%u] = %u answered done (from %08x)\n", index, DREG (1), RETSREG);
  ret (0);
  void tm_rsi_switch (u32 index);
  tm_rsi_switch (index);
  return 1;
}

/* The FM radio's tune (src/bf/fm_radio.cpp): after it asks the chip (a Silicon Labs receiver on I2C) to tune, the
 * firmware waits at 0x8c0e0f4c (timeout in ms) for the word 0x8401b018 to fall to 0, which the chip's "tune complete"
 * interrupt does on the unit; it retries every 100 ms ("FM tuning failed!") and the thread that asked never moves on.
 * Choosing the radio as the input (key 46 on the synth screen, after the input key) did that to the key thread.
 * The emulator has no FM chip and no line from it: at the wait the tune is taken as complete (the word set to 0),
 * so the radio "tunes" at once and plays nothing (its I2C answers zeros). Invented, as the rest of the radio. */
static u64 fm_tunes;
static int h_fm_tune_wait (u32 pc, void *a)
{
  if (fm_tunes++ < 5) LOG ("dev: FM tune taken as complete (from %08x)\n", RETSREG);
  mem_write32 (0x8401b018, 0);
  return 0;            /* the firmware's own wait runs on and finds it done */
}

/* The unit's restart (--restart N; on with the USB MIDI link). When the firmware restarts itself (the base's door
 * after a pack change: restart(code, delay) 0x8c0df868 records the time, the main loop's quit path runs once the delay
 * is over, 0x8c0b2fcc -> 0x8c0b2bac), its last act is a message to the keyboard controller, the PSoC that also keeps
 * the power: type 0x51 through the controller's send 0x11a00cf0 (link, type, payload, bytes), three bytes: a 16-bit
 * word (0x8400e070) and 0 when a restart was asked (0x0801b7f4 holds its time), 5 when not (taken to be: switch off).
 * The PSoC then starts the unit again; the bootloader runs and boots the OS from its partition.
 * Type 0x51 is sent at other times too (at the start, from 0x8c0b1a66 after the display's init, with 20 in the third
 * byte): only the quit path's call (returning to 0x8c0b2c16) is taken for the restart.
 * The emulator does that with a new process: 100 ms of the unit's time after the message, it runs itself again with
 * the same options and the same disk (the firmware's files as they were left), adding --restarted K. The logs of
 * the start before are kept beside the new ones (boot-before-K.log, emu-before-K.log). Without the option, or in
 * the live view, the run stops there (before: the unit sat with its main thread ended). The bootloader itself is not
 * modelled: it is taken to boot the OS as at power on. */
int emu_restart_max = -1, emu_restarted;
#ifdef _WIN32
int win_run_child (const char *exe, char *const *argv);     /* win/win_compat.c: the exit code, or -1 */
int win_keep_log (const char *from, const char *to);
int win_self_path (char *buf, size_t size);                 /* GetModuleFileNameA: 0 when it does not fit */
#endif
#if defined (__linux__)
int emu_argc;                       /* main's own (src/emu.c): the restart runs the emulator again with them */
char **emu_argv;
#endif
static void restart_now (void *arg)
{
#if !defined (__APPLE__) && !defined (_WIN32) && !defined (__linux__)
  emu_stop ("restart: not on this host yet");
#else
#ifdef __APPLE__
  char *const *argv = *_NSGetArgv ();
  int argc = *_NSGetArgc ();
  char exe[1024];
  uint32_t sz = sizeof exe;
  if (_NSGetExecutablePath (exe, &sz)) { emu_stop ("restart: the emulator's own path is not known"); return; }
#elif defined (__linux__)
  /* Linux: the arguments main kept, and the running binary through /proc (docs/PORTING.md) */
  char *const *argv = emu_argv;
  int argc = emu_argc;
  char exe[] = "/proc/self/exe";
  if (!argv) { emu_stop ("restart: the emulator's own arguments are not known"); return; }
#else
  char *const *argv = __argv;
  int argc = __argc;
  char exe[1024];
  if (!win_self_path (exe, sizeof exe)) { emu_stop ("restart: the emulator's own path is not known"); return; }
#endif
  char **nv = calloc (argc + 4, sizeof *nv), k[16];
  int n = 0;
  /* --restarted K goes in front of every other option (the watchdog-24 job's fix). It was put before the last
     argument, taken for the image's path; a runner that hands the options over in another order (the disk last) then
     had the start after the restart read the disk's folder as the image ("read: Is a directory"). */
  snprintf (k, sizeof k, "%d", emu_restarted + 1);
  nv[n++] = argv[0]; nv[n++] = "--restarted"; nv[n++] = k;
  for (int i = 1; i < argc; i++) {
    if (!strcmp (argv[i], "--restarted") && i + 1 < argc) { i++; continue; }
    nv[n++] = argv[i];
  }
  nv[n] = 0;
  LOG ("restart: %.3f s: the unit starts again (start %d): %s with the same disk %s\n", (double) emu_time / CCLK_HZ,
       emu_restarted + 1, exe, emu_disk_dir);
  char a[700], b[700];
  const char *names[] = { "boot.log", "emu.log" };
  fflush (stdout); fflush (stderr);
  extern FILE *sport_raw;
  if (sport_raw) fflush (sport_raw);
  if (emu_log) fflush (emu_log);
  extern void hle_boot_log_flush (void);
  hle_boot_log_flush ();
  for (int i = 0; i < 2; i++) {
    snprintf (a, sizeof a, "%s/%s", emu_out_dir, names[i]);
    snprintf (b, sizeof b, "%s/%.*s-before-%d.log", emu_out_dir, (int) (strlen (names[i]) - 4), names[i], emu_restarted + 1);
#ifdef _WIN32
    win_keep_log (a, b);          /* a log that is open here cannot be renamed: it is copied instead */
#else
    rename (a, b);
#endif
  }
  fprintf (stderr, "restart: the unit restarts: start %d (the logs before kept as boot-before-%d.log)\n", emu_restarted + 1, emu_restarted + 1);
  void usbmidi_before_exec (void);
  usbmidi_before_exec ();
#ifdef _WIN32
  /* the new emulator runs as a child that this process waits for, so that whoever started it keeps seeing one process
     that ends when the unit does; the child dies with this process (a job object) */
  int code = win_run_child (exe, nv);
  if (code < 0) { emu_stop ("restart: could not run the emulator again"); return; }
  _exit (code);
#else
  execv (exe, nv);
  emu_stop ("restart: could not run the emulator again (%s)", strerror (errno));
#endif
#endif
}
/* The watchdog job's copy: how long a stretch of code takes, between two addresses given in the environment
 * (PF_ENTRY, PF_EXIT, hex): the count, the mean and the most, in core cycles, logged every 100 passes. */
static u64 pf_t0, pf_sum, pf_most, pf_n;
static int pf_in (u32 pc, void *a) { pf_t0 = emu_time; return 0; }
static int pf_out (u32 pc, void *a)
{
  if (!pf_t0) return 0;
  u64 d = emu_time - pf_t0; pf_t0 = 0; pf_sum += d; pf_n++; if (d > pf_most) pf_most = d;
  if (pf_n % 100 == 0) LOG ("pf: %llu passes, %llu cycles on average, %llu at most (%.1f us on average at 400 MHz)\n", pf_n, pf_sum / pf_n, pf_most, (double) pf_sum / pf_n / 400.0);
  return 0;
}
/* A read that never comes back, staged: PF_STALL=pc,n,to (hex, decimal, hex). At the n-th time the instruction at pc
 * is reached, interrupts are masked for good and the core goes to the endless loop at `to` instead: nothing runs
 * any more, as with a core stuck in a bus access. Time goes on, so the watchdog timer runs out. */
static u32 pf_stall_to; static long pf_stall_n;
static int pf_stall (u32 pc, void *a)
{
  if (pf_stall_n <= 0 || --pf_stall_n) return 0;
  bu32 cec_cli (SIM_CPU *c);
  cec_cli (cpu);
  LOG ("pf: %.3f s: the read at %08x is made to stand for good (interrupts masked, the core at %08x)\n", (double) emu_time / 4e8, pc, pf_stall_to);
  PCREG = pf_stall_to;
  return 1;
}
void pf_init (void)
{
  const char *st = getenv ("PF_STALL");
  if (st) {
    u32 pc = strtoul (st, (char **) &st, 16); pf_stall_n = strtol (st + 1, (char **) &st, 10); pf_stall_to = strtoul (st + 1, 0, 16);
    hook_add (pc, pf_stall, 0, "pf stall");
  }
  const char *a = getenv ("PF_ENTRY"), *b = getenv ("PF_EXIT");
  if (a && b) { hook_add (strtoul (a, 0, 16), pf_in, 0, "pf entry"); hook_add (strtoul (b, 0, 16), pf_out, 0, "pf exit"); }
}
/* The watchdog job's copy: a system soft reset (a write of 1 to RCU0_CTL). MODEL, not known of the chip: main memory
 * keeps its contents over the reset (the whole of DDR is written to OUT/ddr-kept.bin and read back before the image is
 * laid down at the next start), every other memory starts as at power on. The bootloader is not modelled. */
void emu_soft_reset (void)
{
  char f[700];
  snprintf (f, sizeof f, "%s/ddr-kept.bin", emu_out_dir);
  FILE *o = fopen (f, "wb");
  u8 *m = mem_ptr (0x80000000);
  if (o && m) { fwrite (m, 1, 0x10000000, o); fclose (o); }
  LOG ("reset: %.3f s: a system reset is asked of the reset control (RCU0_CTL = 1) at %08x; main memory kept in %s\n", (double) emu_time / CCLK_HZ, PCREG, f);
  fprintf (stderr, "reset: a system reset asked at %.3f s, PC %08x\n", (double) emu_time / CCLK_HZ, PCREG);
  if (emu_restart_max <= emu_restarted) { emu_stop ("a system reset was asked (--restart N to boot it again)"); return; }
  event_at (emu_time + CCLK_HZ / 1000, restart_now, 0);
}
#define QUIT_SEND_RETURN 0x8c0b2c16   /* the quit path's call of the send (0x8c0b2c0e): other 0x51s go on at the start */
static int h_ctl_send (u32 pc, void *a)
{
  if (DREG (1) != 0x51 || RETSREG != QUIT_SEND_RETURN) return 0;
  u8 p[3] = { 0 };
  mem_read_buf (DREG (2), p, 3);
  LOG ("restart: %.3f s: the keyboard controller is told 0x51 (%02x %02x %02x, from %08x): %s\n", (double) emu_time / CCLK_HZ,
       p[0], p[1], p[2], RETSREG, p[2] == 0 ? "start again" : "switch off");
  extern int emu_live;
  if (p[2] != 0) { emu_stop ("the unit switched itself off (the controller's 0x51 with %u)", p[2]); return 0; }
  if (emu_live || emu_restart_max <= emu_restarted) {
    emu_stop ("the unit restarts%s", emu_live ? " (the live view: press restart)" : " (--restart N to boot it again)");
    return 0;
  }
  event_at (emu_time + CCLK_HZ / 10, restart_now, 0);
  return 0;
}

void hle_dev_init (void)
{
  if (emu_restart_max > 0) hook_add (0x11a00cf0, h_ctl_send, 0, "the keyboard controller's send (restart)");
  hook_add (0x8c0e0f4c, h_fm_tune_wait, 0, "fm tune wait");
  hook_add (0x8c0e3684, h_i2c_transfer, 0, "i2c_transfer");
  { extern int msi_mode; if (!msi_mode) {   /* emulator-fidelity: with --msi the driver's own code runs */
  hook_add (0x8c06004c, h_rsi, (void *) 0, "rsi read block");
  hook_add (0x8c0600d8, h_rsi, (void *) 0, "rsi read blocks");
  hook_add (0x8c060ad8, h_rsi, (void *) 1, "rsi write blocks");
  hook_add (0x8c060b88, h_rsi, (void *) 1, "rsi write blocks");
  { extern int tm_dev; if (tm_dev) hook_add (0x8c060c28, h_rsi_switch, 0, "rsi CMD6 switch (timing)"); }
  } }
  hook_add (0x8c0567f0, h_kb_request, 0, "kb_request");
  hook_add (0x8c055fb4, h_spi_flash_read, 0, "spi_flash_read");
}
