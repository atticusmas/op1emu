/* open-field emulator: keys and knobs from a script (--input FILE).
 *
 * On the unit the keyboard controller (a PSoC on a UART) sends the state of every key; the firmware's handler of
 * that message (0x8fca5436, a word of the controller's table at 0x8490d6c8) compares it with the last state and,
 * for each key that changed, hands the key thread a record {key, value: 127 down or 0 up, the clock at the change
 * (two words)} through 0x8c0b2794 (post), then wakes the key thread through 0x8c0b2530 (give its semaphore).
 * Knob turns reach the key thread as four counters at 0x8497d808 (one word per knob, blue first): the key thread
 * takes the even part of a counter when it wakes and hands the turn on, 1024 a step (0x8c0b26d8..0x8c0b2720).
 *
 * The emulator does what the handler does, from the main thread between two turns of its loop (0x8c0b2ee6, right
 * before its 8 ms delay): it calls the firmware's own post and give functions there, as a call made by the main
 * thread. A turn adds 2 a step to the knob's counter and gives the semaphore. The UART and the PSoC's own message
 * are not modelled; the keyboard state the firmware keeps (+0x823c of the controller's object) does not change.
 *
 * A step is a detent (checked against the firmware 2026-11-30): the reader of the controller's messages (0x8fc8b5c0)
 * hands a turn's knob (0..3, blue first) and signed counts to the accumulate 0x8c0b294c, which adds them to the
 * knob's word under a lock, and gives; it keeps nothing else for a turn. Two counts are one detent of 1024, and the
 * key thread hands the shown controller the knob's number, plus 4 while shift (38) is down. So a turn sent with shift
 * down is another turn: in TE's sound list shift + blue walks the sounds, not the folders. TE's lists move a row per
 * four detents (their own divisor).
 *
 * The script, one event a line, times in ms of the unit's time since the start:
 *   8000 down 38          a key goes down (key numbers: module/build_r6e_card.h, Op1fInput: 0 help, 1 metronome,
 *   8100 up 38            2..5 synth drum tape mixer, 6..9 the keys under the screen, 38 shift, 54..57 the knobs'
 *   9000 press 1          clicks, 61..64 the knobs pressed); press = down, then up 80 ms later
 *   9500 turn 0 3         knob 0 (blue) .. 3 (red), steps (negative the other way)
 *   9900 shot name        the frame buffer to out/shots/name.raw
 *   9950 jack in          a cable into the line input jack (jack out: taken out); see below
 *   9960 volume 16384     messages of the controller's own (--kb-uart or --kb-answers): see "The controller's own messages"
 *   9970 battery present 77 30 -123 4000
 *   9980 power grace
 *   when "TEXT" +MS press 6   an event set off by the firmware's log: MS after the first log line holding TEXT (any
 *                            event of the list but shot and jack; +MS may be left out: at once). Each fires once.
 *   # a comment
 *
 * The line input's jack. The firmware gets "line jack inserted" and "removed" as events of the key thread's loop
 * (0x8c0b3510.., "Event: line jack inserted"): it posts key 58 (0x3a) with the value 1 (in) or 0 (out) to the key
 * thread (records 0x8400dfc8 / 0x8400dfd8), gives its semaphore, and sets the jack's state word 0x8401b040 through
 * 0x8c0e11f8 (1 or 0). A jack event here does the same three calls. Without a cable the input screen skips line in.
 * --line-in (devices.c) puts a cable in at 5 s of the unit's time (--line-in-jack MS; 0 for none). As on the
 * unit, the cable going in switches the input screen's source to line in (0x8d504374 with 1, from 0x8c0d1a70).
 *
 * --kb-handler (and always with the USB MIDI link, src/usbmidi.c): keys 0..63 go in through the keyboard controller's
 * own handler instead, as the controller's report reaches it on the unit: 0x8fca5436 (its object 0x8497d840, a message
 * {0, 0, 0x42, 8, the 64 key bits little endian}) with every key held set. The handler compares the bits with the map
 * it keeps at the object's +0x823c / +0x8240, posts and wakes the key thread for each key that changed, then stores
 * the map (0x8fca54dc, where open-field's base keeps its copy for the door's confirm page: build_door4.s). So code
 * that reads which keys are held (the door's T1 and T2) sees the script's keys. Off by default: the runs stay as
 * they were.
 *
 * --kb-uart (emulator-gaps, 2026-11-30): keys and turns go in as the controller's own bytes on its serial link, the
 * way they reach the firmware on the unit. Read in the firmware (research/knowledge/os/keys-input.md, "The
 * controller's link"):
 *   - The controller's UART receives into a ring by a circular DMA (no receive interrupt). Each audio block the audio
 *     thread polls the link (0x8fca56e4 -> the link's poll 0x11a0109c -> the UART's receive 0x11a00900): the DMA
 *     channel's STAT (+0x30) must say it runs (bits 10:8), the write place is the ring's size less XCNT_CUR (+0x34),
 *     and the new bytes go to the parser 0x8c057a50.
 *   - The parser takes frames ended by a 0 byte, in COBS (a count byte, then that many less one bytes that are not 0;
 *     a 0 stands between two counts): {to and from: the low four bits the receiver's number, 0, kind, length n, n
 *     bytes, a CRC-8 of all before it (the table at 0x840012e0, start 0)}. A whole frame for the firmware's number
 *     goes into the link's queue (0x11a00fe8).
 *   - The same block the audio thread gives a semaphore, and the thread 0x8c0b5478 takes the controller's messages
 *     off the queue (0x8fca4d28): kind 0x42 is the map of the keys held (the handler above), kind 0x45 a list of
 *     {number, counts high, counts low}: numbers 1..4 are the four knobs, their counts signed, handed to the
 *     accumulate 0x8c0b294c. The key thread then does what it does with a record or a knob's counts.
 * The emulator: the DMA channel of the controller's UART (0x20087000 or 0x20089000, by the UART object's port) says it
 * runs and counts as the bytes come, 10 us a byte (1 Mbaud, 8N1), from the script's time on (plus --kb-uart-delay US:
 * the controller's own scan time, not known); the bytes are written into the firmware's ring. Nothing of the firmware
 * is called: the audio thread finds the bytes at its next block, as on the unit. A knob's press is the controller's
 * key 54..57: the firmware hands the modes its down and up as key 61..64 and, when the knob was not turned meanwhile,
 * a click 54..57 behind the up (0x8c0b1d00, 0x8c0b1c30). So with --kb-uart a script's `down 61` .. `up 64` (a knob
 * pressed) are sent as the controller's 54..57 and make the click as a hand's press does; a turn between the two
 * leaves the click out. A script's shots are taken at their own time as well (at the audio block's poll), not at the
 * main loop's next turn. Off by default: the runs stay as they were.
 *
 * The controller's own messages (2026-12-01). Besides keys and turns the controller tells the firmware the volume
 * knob's level, the battery and the power switch. The formats were read in the firmware and each was seen to work
 * in the emulator (what a unit sends, and when, is mostly not known):
 *   volume N            kind 0x45, one triplet {5, N high, N low}: the level, signed 16 bits; 0 mutes, 32767 is
 *                       full (0 dB, as when no level was ever sent). 32768..65535 count as negative: wrong gains.
 *                       The firmware's own curve between: 16384 about -9.1 dB, 8192 about -17.2 dB (measured).
 *   battery S C T I V   kind 0x37, 7 bytes {S, C, T, I high, I low, V high, V low}: S the status (present = 1,
 *                       removed = 0, dead = 2, or a number 0..255), C the charge in %, T the temperature in
 *                       degrees C, I the current in mA (signed; + charging), V the voltage in mV. "battery removed"
 *                       alone sends zeros. Until a report comes the firmware takes it that no battery is in. The
 *                       firmware asserts on any other length, so the length is always 7.
 *   power M             kind 0x31, 1 byte: active (0x10), standby (0x12), lowbatt (0x18): a log line only; off
 *                       (0x14) and charging (0x16): the firmware shuts down and tells the controller 0x51 (with
 *                       --restart the run then stops: src/hle_dev.c); grace (0x20): the "POWER OFF?" popup, which
 *                       waits for an off; or a number 0..255 (0x21 closed the popup in the emulator; what it means
 *                       on a unit is not known; unknown modes are logged by the firmware).
 * They go on the controller's line, which is modelled with --kb-uart or --kb-answers; without either such a line is
 * logged and not sent. With --kb-answers alone the line carries only these messages: keys, turns and shots go the
 * script's own way. --kb-answers (src/hle_dev.c: the controller's answers to the hello, the USB-C state and the
 * charger's current) also sends one battery report as soon as the line is up: present (1), 100 %, 29 C, +45 mA,
 * 4.194 V, the figures of a unit's own log line at 60 s. What a unit sends at power on, and which present status it
 * uses, is not known.
 * --key-log: a line for every record the firmware posts to the key thread (0x8c0b2794) and every count it adds to a
 * knob (0x8c0b294c), with the task that did it: to see when a key arrived, in either mode.
 */
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "emu.h"

#define MAIN_LOOP_PC 0x8c0b2ee6      /* the main thread's loop, right before its 8 ms delay */
#define FW_POST      0x8c0b2794      /* post a key record to the key thread */
#define FW_GIVE      0x8c0b2530      /* wake the key thread */
#define KNOB_COUNTS  0x8497d808
#define RETURN_PC    0x0400fff0      /* a boot ROM address nothing uses: the called function returns here */
#define FW_JACK_SET  0x8c0e11f8      /* the line jack's state (1 in, 0 out) into 0x8401b040 */
#define KEY_LINE_JACK 58             /* the key the line jack's events post: 1 in, 0 out */
#define KB_HANDLER   0x8fca5436      /* the keyboard controller's key map handler (object, message) */
#define KB_OBJECT    0x8497d840      /* its object: the map of the keys held at +0x823c (0..31) and +0x8240 (32..63) */
int emu_kb_handler;                  /* --kb-handler */
static u64 kb_held;

enum { EV_DOWN, EV_UP, EV_TURN, EV_SHOT, EV_JACK, EV_KB };   /* EV_KB: a message of the controller's own: kind in a, length in b, bytes in name */
void hle_input_live_init (void);
struct ev { u64 ms; int kind, a, b; char name[64]; int taken; };
static struct ev *evs;
static int nev, next_ev;
/* events set off by a log line (when "TEXT" +MS ...): waiting, then due at a time */
struct trig { char text[160]; u64 delay; struct ev e; int fired; };
static struct trig *trigs;
static int ntrig;
static struct ev tq[64];
static int ntq;

/* a call into the firmware made from a hook: the registers as they were, restored when it returns */
static struct bfin_cpu_state saved;
static int in_call, pending_give, pending_jack;   /* pending_jack: 1 + the state to set after the give */
extern const char *emu_line_in_path;
u64 emu_line_in_jack_ms = 5000;
static int line_in_jack_done;
static u64 calls_made;

static void call_fw2 (u32 pc, u32 fn, u32 r0, u32 r1)
{
  saved = cpu->state;
  u32 sp = (SPREG - 96) & ~3u;
  SPREG = sp;
  DREG (0) = r0;
  DREG (1) = r1;
  RETSREG = RETURN_PC;
  PCREG = fn;
  in_call = 1;
  calls_made++;
}
static void call_fw (u32 pc, u32 fn, u32 r0) { call_fw2 (pc, fn, r0, DREG (1)); }

static int h_return (u32 pc, void *a)
{
  if (!in_call) { emu_stop ("input: a return to %08x with no call made", pc); return 1; }
  /* everything back as it was at the hook, but the clock */
  bu32 c0 = cpu->state.cycles[0], c1 = cpu->state.cycles[1], c2 = cpu->state.cycles[2];
  u32 ksp = cpu->state.ksp, usp = cpu->state.usp, seqstat = cpu->state.seqstat;
  cpu->state = saved;
  cpu->state.cycles[0] = c0; cpu->state.cycles[1] = c1; cpu->state.cycles[2] = c2;
  cpu->state.ksp = ksp; cpu->state.usp = usp; cpu->state.seqstat = seqstat;
  in_call = 0;
  return 1;          /* PC is the hook's again: it looks for more */
}

static void shot (const char *name)
{
  u32 fb = emu_frame_addr ();
  char path[700];
  snprintf (path, sizeof path, "%s/shots", emu_out_dir);
  mkdir (path, 0755);
  snprintf (path, sizeof path, "%s/shots/%s.raw", emu_out_dir, name);
  FILE *f = fopen (path, "wb");
  if (!f) return;
  for (u32 i = 0; i < 480 * 256 * 2; i++) fputc (mem_read8 (fb + i), f);
  fclose (f);
  LOG ("input: %.3f s: the screen to %s\n", (double) emu_time / CCLK_HZ, path);
}

/* live mode (src/live.c): events from the server, taken at the next turn of the main loop, before the script's */
#define LQ 1024
static struct ev lq[LQ];
static int lq_head, lq_tail;
void hle_input_live (int kind, int a, int b)
{
  if (((lq_tail + 1) % LQ) == lq_head) { LOG ("input: live queue full, event dropped\n"); return; }
  lq[lq_tail] = (struct ev) { 0, kind == 0 ? EV_DOWN : kind == 1 ? EV_UP : EV_TURN, a, b, "" };
  lq_tail = (lq_tail + 1) % LQ;
}

/* for live mode's status: the live events not yet handed in, and the last one handed in */
int hle_input_pending (void) { return (lq_tail - lq_head + LQ) % LQ; }
char hle_input_last[64];

static struct ev *next_due (u64 now_ms)
{
  if (lq_head != lq_tail) { struct ev *e = &lq[lq_head]; lq_head = (lq_head + 1) % LQ; return e; }
  while (next_ev < nev && evs[next_ev].taken) next_ev++;       /* (--kb-uart: sent on the controller's line already) */
  if (next_ev < nev && evs[next_ev].ms <= now_ms) return &evs[next_ev++];
  if (ntq && tq[0].ms <= now_ms) {
    static struct ev e;
    e = tq[0];
    memmove (tq, tq + 1, --ntq * sizeof *tq);
    return &e;
  }
  return 0;
}

/* src/hle.c: every line of the firmware's log (only looked at when the script has "when" lines) */
void hle_input_log_line (const char *line)
{
  for (int i = 0; i < ntrig; i++) {
    if (trigs[i].fired || !strstr (line, trigs[i].text)) continue;
    trigs[i].fired = 1;
    struct ev e = trigs[i].e;
    e.ms = emu_time / (CCLK_HZ / 1000) + trigs[i].delay;
    if (ntq == 64) { LOG ("input: too many events set off at once: '%s' dropped\n", trigs[i].text); continue; }
    int k = ntq++;
    while (k > 0 && tq[k - 1].ms > e.ms) { tq[k] = tq[k - 1]; k--; }
    tq[k] = e;
    LOG ("input: %.3f s: the log said \"%s\": an event at %llu ms\n", (double) emu_time / CCLK_HZ, trigs[i].text,
         (unsigned long long) e.ms);
  }
}
int hle_input_triggers (void) { return ntrig; }

/* ------------------------------------------------------------------ --kb-uart: the controller's bytes (see the top) */
#define KB_UART_OBJ  (KB_OBJECT + 0x81f8)   /* the controller's UART object: the receive's own object (0x11a00900's R0) */
#define KB_LINK      (KB_OBJECT + 4)        /* its link: +0x7f6f the firmware's number, +0x7f70 the controller's */
#define KB_CRC_TABLE 0x840012e0             /* the parser's CRC-8 table (read from the image: nothing of it is kept here) */
#define KB_BYTE_CYC  4000                   /* a byte at 1 Mbaud, 8N1: 10 us */
#define FW_ACCUM     0x8c0b294c             /* (knob, counts): add to a knob's counter */
int emu_kb_uart, emu_key_log;
extern int emu_kb_answers;                 /* src/hle_dev.c: the controller's line is modelled with it too */
#define KB_LINE (emu_kb_uart || emu_kb_answers)
static int kb_battery_sent;
u32 emu_kb_uart_delay_us;
void mmr_add (u32 lo, u32 hi, u32 (*rd) (u32, int, int *), void (*wr) (u32, int, u32, int *), const char *name);
static struct { u64 t; u8 b; } kbq[8192];   /* bytes on the wire: when each has arrived */
static u32 kbq_head, kbq_tail;
static u64 kb_line_free;                    /* when the line has sent all that was given it */
static u32 kb_chan, kb_ring, kb_size, kb_wr;   /* the DMA channel's registers, the firmware's ring, the write place */
static u64 kb_frames, kb_bytes, kb_last_sent;
static int kb_said;

/* the ring and the channel, once the firmware has made the UART's object: 1 when ready */
static int kb_ready (void)
{
  if (kb_chan) return 1;
  u32 vt = mem_read32 (KB_UART_OBJ);
  if ((vt >> 24) != 0x84 && (vt >> 24) != 0x08) return 0;
  u32 base = KB_UART_OBJ + mem_read32 (vt - 0xc);
  u32 size = mem_read32 (base + 0x20), ring = mem_read32 (base + 0x24);
  if (!size || (size & (size - 1)) || size > 65536 || !mem_ptr (ring)) return 0;
  kb_size = size; kb_ring = ring;
  kb_wr = mem_read32 (base + 8) & (size - 1);            /* where the firmware reads next: nothing is waiting */
  kb_chan = mem_read32 (KB_UART_OBJ + 4) ? 0x20089000 : 0x20087000;
  LOG ("input: kb-uart: the controller's UART is port %u (receive DMA %08x), its ring %u bytes at %08x, from place %u\n",
       mem_read32 (KB_UART_OBJ + 4), kb_chan, kb_size, kb_ring, kb_wr);
  return 1;
}
/* the bytes that have arrived by now, into the ring */
static void kb_arrive (void)
{
  while (kbq_head != kbq_tail && kbq[kbq_head % 8192].t <= emu_time) {
    u32 a = kb_ring + kb_wr;
    mem_write8 (a, kbq[kbq_head % 8192].b);
    { extern int pa_cache; void tm_dma (u32, u32, int, const char *); if (pa_cache) tm_dma (a, 1, 1, "the keyboard controller's receive DMA"); }
    kb_wr = (kb_wr + 1) & (kb_size - 1);
    kbq_head++;
  }
}
/* one message (kind, n bytes) onto the line from the time `at` (cycles): framed as the parser wants it */
static void kb_frame (u8 kind, const u8 *pay, int n, u64 at)
{
  u8 m[64], f[72];
  int len = 0, k = 0;
  m[len++] = (u8) (mem_read8 (KB_LINK + 0x7f70) << 4 | (mem_read8 (KB_LINK + 0x7f6f) & 15));
  m[len++] = 0;
  m[len++] = kind;
  m[len++] = (u8) n;
  for (int i = 0; i < n; i++) m[len++] = pay[i];
  u8 crc = 0;
  for (int i = 0; i < len; i++) crc = mem_read8 (KB_CRC_TABLE + (u8) (m[i] ^ crc));
  m[len++] = crc;
  /* COBS: a count byte before each run of bytes that are not 0 */
  int code_at = k++;
  u8 code = 1;
  for (int i = 0; i < len; i++) {
    if (m[i]) { f[k++] = m[i]; code++; }
    else { f[code_at] = code; code_at = k++; code = 1; }
  }
  f[code_at] = code;
  f[k++] = 0;
  u64 t = at + (u64) emu_kb_uart_delay_us * (CCLK_HZ / 1000000);
  if (t < kb_line_free) t = kb_line_free;
  kb_last_sent = t;
  for (int i = 0; i < k; i++) {
    if (kbq_tail - kbq_head >= 8192) { LOG ("input: kb-uart: the line's queue is full, bytes dropped\n"); break; }
    t += KB_BYTE_CYC;
    kbq[kbq_tail % 8192].t = t; kbq[kbq_tail % 8192].b = f[i];
    kbq_tail++;
  }
  kb_line_free = t;
  kb_frames++; kb_bytes += k;
}
/* a message of the controller's own (EV_KB), in words for the log */
static const char *kb_say (const struct ev *e)
{
  static char s[96];
  const u8 *p = (const u8 *) e->name;
  if (e->a == 0x45) snprintf (s, sizeof s, "volume %d", (int) (int16_t) (p[1] << 8 | p[2]));
  else if (e->a == 0x37)
    snprintf (s, sizeof s, "battery status %u, %u %%, %u C, %d mA, %u mV", p[0], p[1], p[2], (int) (int16_t) (p[3] << 8 | p[4]), p[5] << 8 | p[6]);
  else if (e->a == 0x31) snprintf (s, sizeof s, "power mode 0x%02x", p[0]);
  else snprintf (s, sizeof s, "message 0x%02x", e->a);
  return s;
}
/* a script's or the live view's key or turn, as the controller reports it; 0 when it is not the controller's */
static int kb_send (const struct ev *e, u64 at)
{
  if (e->kind == EV_KB) {
    const u8 *p = (const u8 *) e->name;
    char hex[64] = "";
    for (int i = 0; i < e->b && i < 16; i++) snprintf (hex + 3 * i, 4, " %02x", p[i]);
    kb_frame ((u8) e->a, p, e->b, at);
    LOG ("input: %.3f s: %s (the controller's message 0x%02x {%s }, on the line at %.6f s)\n", (double) emu_time / CCLK_HZ,
         kb_say (e), e->a, hex, (double) kb_last_sent / CCLK_HZ);
    snprintf (hle_input_last, sizeof hle_input_last, "%s at %llu ms", kb_say (e), (unsigned long long) (emu_time / (CCLK_HZ / 1000)));
    return 1;
  }
  if (!emu_kb_uart) return 0;                               /* --kb-answers alone: keys and turns go the script's own way */
  if (e->kind == EV_TURN) {
    int c = 2 * e->b;                                       /* two counts a detent */
    u8 pay[3] = { (u8) ((e->a & 3) + 1), (u8) (c >> 8), (u8) c };
    kb_frame (0x45, pay, 3, at);
    LOG ("input: %.3f s: knob %d turned %d step(s) (the controller's message, on the line at %.6f s)\n", (double) emu_time / CCLK_HZ, e->a, e->b, (double) kb_last_sent / CCLK_HZ);
    snprintf (hle_input_last, sizeof hle_input_last, "turn %d %+d at %llu ms", e->a, e->b, (unsigned long long) (emu_time / (CCLK_HZ / 1000)));
    return 1;
  }
  if (e->kind != EV_DOWN && e->kind != EV_UP) return 0;
  int key = e->a >= 61 && e->a <= 64 ? e->a - 7 : e->a;     /* a knob pressed: the controller's 54..57 */
  if (key < 0 || key > 63) return 0;
  u64 bit = 1ull << key;
  kb_held = e->kind == EV_DOWN ? kb_held | bit : kb_held & ~bit;
  u8 pay[8];
  for (int i = 0; i < 8; i++) pay[i] = (u8) (kb_held >> (8 * i));
  kb_frame (0x42, pay, 8, at);
  LOG ("input: %.3f s: key %d %s (the controller's report %016llx, on the line at %.6f s)\n", (double) emu_time / CCLK_HZ, e->a,
       e->kind == EV_DOWN ? "down" : "up", (unsigned long long) kb_held, (double) kb_last_sent / CCLK_HZ);
  snprintf (hle_input_last, sizeof hle_input_last, "%s %d at %llu ms", e->kind == EV_DOWN ? "down" : "up", e->a, (unsigned long long) (emu_time / (CCLK_HZ / 1000)));
  return 1;
}
/* every key and turn that is due goes onto the line, stamped with its own time (the live view's: now) */
static void kb_take_events (void)
{
  if (!kb_ready ()) { if (!kb_said++) LOG ("input: kb-uart: the controller's UART is not set up yet; keys wait\n"); return; }
  if (emu_kb_answers && !kb_battery_sent++) {
    /* --kb-answers: a battery report as soon as the line is up (see the top) */
    struct ev b = { 0, EV_KB, 0x37, 7, { 1, 100, 29, 0x00, 45, 4194 >> 8, 4194 & 0xff } };
    kb_send (&b, emu_time);
  }
  u64 now_ms = emu_time / (CCLK_HZ / 1000);
  if (emu_kb_uart) while (lq_head != lq_tail) { kb_send (&lq[lq_head], emu_time); lq_head = (lq_head + 1) % LQ; }
  for (int i = next_ev; i < nev && evs[i].ms <= now_ms; i++) {
    if (evs[i].taken || evs[i].kind == EV_JACK) continue;
    if (evs[i].kind == EV_SHOT) { if (emu_kb_uart) { shot (evs[i].name); evs[i].taken = 1; } }   /* a shot at its own time too, not at the main loop's turn */
    else if (kb_send (&evs[i], evs[i].ms * (CCLK_HZ / 1000))) evs[i].taken = 1;
  }
  while (ntq && tq[0].ms <= now_ms) {
    if (!kb_send (&tq[0], tq[0].ms * (CCLK_HZ / 1000))) break;
    memmove (tq, tq + 1, --ntq * sizeof *tq);
  }
}
static u32 kb_dma_rd (u32 addr, int size, int *handled)
{
  if (!kb_ready () || (addr & ~0xfffu) != kb_chan) { *handled = 0; return 0; }
  u32 off = addr & 0xfff;
  if (off == 0x30) { kb_take_events (); kb_arrive (); return 0x200; }     /* STAT: it runs (a transfer under way) */
  if (off == 0x34) { kb_arrive (); return kb_size - kb_wr; }              /* XCNT_CUR: what is left of the ring's turn */
  *handled = 0;
  return 0;
}
/* --key-log: what the firmware posts, and when */
static const char *task_now (void)
{
  static char n[20];
  u32 t = mem_read32 (0x11802f24);
  for (int i = 0; i < 16; i++) { n[i] = t ? (char) mem_read8 (t + 52 + i) : 0; if (n[i] < 32 || n[i] > 126) n[i] = 0; }
  n[16] = 0;
  return n[0] ? n : "?";
}
static int h_post_log (u32 pc, void *a)
{
  LOG ("key-log: %.6f s: key %u value %u posted (task %s, called from %08x)\n", (double) emu_time / CCLK_HZ, mem_read32 (DREG (0)), mem_read32 (DREG (0) + 4), task_now (), RETSREG);
  return 0;
}
static int h_accum_log (u32 pc, void *a)
{
  LOG ("key-log: %.6f s: knob %u counts %d added (task %s, called from %08x)\n", (double) emu_time / CCLK_HZ, DREG (0), (int) DREG (1), task_now (), RETSREG);
  return 0;
}

static int h_main_loop (u32 pc, void *a)
{
  if (in_call) return 0;
  if (pending_give) {
    pending_give = 0;
    call_fw (pc, FW_GIVE, 0);
    return 1;
  }
  if (pending_jack) {
    int v = pending_jack - 1;
    pending_jack = 0;
    call_fw (pc, FW_JACK_SET, v);
    return 1;
  }
  u64 now_ms = emu_time / (CCLK_HZ / 1000);
  if (KB_LINE) kb_take_events ();
  struct ev *e, jack_auto = { 0, EV_JACK, 1, 0, "" };
  if (emu_line_in_path && !line_in_jack_done && emu_line_in_jack_ms && now_ms >= emu_line_in_jack_ms) {
    /* --line-in: a cable into the line jack once the unit is up (--line-in-jack MS, 5000 by default: at the first
       pass of the main loop, 2.5 s, the key went nowhere and the source stayed the mic; 0: no cable) */
    line_in_jack_done = 1;
    e = &jack_auto;
    goto key;
  }
  while ((e = next_due (now_ms))) {
    if (e->kind == EV_SHOT) { shot (e->name); continue; }
    if (e->kind == EV_KB) {                                  /* the controller's own message: on its line, or not at all */
      if (KB_LINE && kb_ready ()) kb_send (e, emu_time);
      else LOG ("input: %.3f s: %s not sent: %s\n", (double) emu_time / CCLK_HZ, kb_say (e),
                KB_LINE ? "the controller's line is not up yet" : "the controller's line is modelled only with --kb-uart or --kb-answers");
      continue;
    }
    if (e->kind == EV_TURN) {
      u32 addr = KNOB_COUNTS + 4 * (e->a & 3);
      mem_write32 (addr, mem_read32 (addr) + 2 * e->b);
      LOG ("input: %.3f s: knob %d turned %d step(s)\n", (double) emu_time / CCLK_HZ, e->a, e->b);
      snprintf (hle_input_last, sizeof hle_input_last, "turn %d %+d at %llu ms", e->a, e->b,
                (unsigned long long) (emu_time / (CCLK_HZ / 1000)));
      call_fw (pc, FW_GIVE, 0);
      return 1;
    }
  key:
    if (e->kind == EV_JACK) {                                /* the line jack: key 58 with 1 or 0, then its state */
      u32 rec = ((SPREG - 96) & ~3u) + 32;
      mem_write32 (rec, KEY_LINE_JACK);
      mem_write32 (rec + 4, e->a ? 1 : 0);
      mem_write32 (rec + 8, cpu->state.cycles[0]);
      mem_write32 (rec + 12, cpu->state.cycles[1]);
      LOG ("input: %.3f s: a cable %s the line jack\n", (double) emu_time / CCLK_HZ, e->a ? "into" : "out of");
      call_fw (pc, FW_POST, rec);
      pending_give = 1;
      pending_jack = 1 + (e->a ? 1 : 0);
      return 1;
    }
    if (emu_kb_handler && e->a >= 0 && e->a < 64) {
      /* the controller's report of every key held, to its own handler (see the top) */
      u64 bit = 1ull << e->a;
      kb_held = e->kind == EV_DOWN ? kb_held | bit : kb_held & ~bit;
      u32 msg = ((SPREG - 96) & ~3u) + 32;
      u8 m[12] = { 0, 0, 0x42, 8 };
      for (int i = 0; i < 8; i++) m[4 + i] = kb_held >> (8 * i);
      mem_write_buf (msg, m, sizeof m);
      LOG ("input: %.3f s: key %d %s (the controller's report to its handler: %016llx held)\n", (double) emu_time / CCLK_HZ,
           e->a, e->kind == EV_DOWN ? "down" : "up", (unsigned long long) kb_held);
      snprintf (hle_input_last, sizeof hle_input_last, "%s %d at %llu ms", e->kind == EV_DOWN ? "down" : "up", e->a,
                (unsigned long long) (emu_time / (CCLK_HZ / 1000)));
      call_fw2 (pc, KB_HANDLER, KB_OBJECT, msg);
      return 1;
    }
    /* the record, as the handler of the keyboard's message makes it, in the stack below the call's frame */
    u32 rec = ((SPREG - 96) & ~3u) + 32;
    mem_write32 (rec, e->a);
    mem_write32 (rec + 4, e->kind == EV_DOWN ? 127 : 0);
    mem_write32 (rec + 8, cpu->state.cycles[0]);
    mem_write32 (rec + 12, cpu->state.cycles[1]);
    LOG ("input: %.3f s: key %d %s\n", (double) emu_time / CCLK_HZ, e->a, e->kind == EV_DOWN ? "down" : "up");
    snprintf (hle_input_last, sizeof hle_input_last, "%s %d at %llu ms", e->kind == EV_DOWN ? "down" : "up", e->a,
              (unsigned long long) (emu_time / (CCLK_HZ / 1000)));
    call_fw (pc, FW_POST, rec);
    pending_give = 1;
    return 1;
  }
  return 0;
}

/* a message of the controller's own (see the top): 1 when WHAT is one, its words in ARGS; a mistake stops the run */
static long kb_num (const char *s, long lo, long hi, const char *line)
{
  char *end;
  long v = strtol (s, &end, 0);
  if (!*s || *end || v < lo || v > hi) { fprintf (stderr, "input: '%s' is not a number from %ld to %ld: %s\n", s, lo, hi, line); exit (2); }
  return v;
}
static int kb_parse (const char *what, const char *args, struct ev *e, const char *line)
{
  char t[6][32];
  int n = sscanf (args, "%31s %31s %31s %31s %31s %31s", t[0], t[1], t[2], t[3], t[4], t[5]);
  u8 *p = (u8 *) e->name;
  if (n < 0) n = 0;
  if (!strcmp (what, "volume")) {
    if (n != 1) { fprintf (stderr, "input: volume N (0 mute .. 32767 full): %s\n", line); exit (2); }
    long v = kb_num (t[0], -32768, 65535, line);
    e->a = 0x45; e->b = 3;
    p[0] = 5; p[1] = (u8) (v >> 8); p[2] = (u8) v;
  }
  else if (!strcmp (what, "battery")) {
    /* STATUS [CHARGE TEMP MA MV]: the figures may be left out only for "removed" (zeros) */
    long st = !strcmp (t[0], "present") ? 1 : !strcmp (t[0], "removed") ? 0 : !strcmp (t[0], "dead") ? 2 : -1;
    if (n >= 1 && st < 0) st = kb_num (t[0], 0, 255, line);
    if (!(n == 5 || (n == 1 && st == 0))) {
      fprintf (stderr, "input: battery present|removed|dead|STATUS CHARGE_PCT TEMP_C CURRENT_MA VOLTAGE_MV: %s\n", line);
      exit (2);
    }
    long c = 0, tc = 0, ma = 0, mv = 0;
    if (n == 5) {
      c = kb_num (t[1], 0, 255, line); tc = kb_num (t[2], 0, 255, line);
      ma = kb_num (t[3], -32768, 32767, line); mv = kb_num (t[4], 0, 65535, line);
    }
    e->a = 0x37; e->b = 7;
    p[0] = (u8) st; p[1] = (u8) c; p[2] = (u8) tc;
    p[3] = (u8) (ma >> 8); p[4] = (u8) ma; p[5] = (u8) (mv >> 8); p[6] = (u8) mv;
  }
  else if (!strcmp (what, "power")) {
    static const struct { const char *name; u8 mode; } m[] = {
      { "active", 0x10 }, { "standby", 0x12 }, { "off", 0x14 }, { "charging", 0x16 }, { "lowbatt", 0x18 }, { "grace", 0x20 } };
    if (n != 1) { fprintf (stderr, "input: power active|standby|off|charging|lowbatt|grace|MODE: %s\n", line); exit (2); }
    long v = -1;
    for (unsigned i = 0; i < sizeof m / sizeof *m; i++) if (!strcmp (t[0], m[i].name)) v = m[i].mode;
    if (v < 0) v = kb_num (t[0], 0, 255, line);
    e->a = 0x31; e->b = 1;
    p[0] = (u8) v;
  }
  else return 0;
  e->kind = EV_KB;
  return 1;
}

void hle_input_load (const char *path)
{
  FILE *f = fopen (path, "r");
  if (!f) { fprintf (stderr, "input: cannot open %s\n", path); exit (2); }
  char line[256];
  int cap = 0;
  while (fgets (line, sizeof line, f)) {
    char *c = strchr (line, '#');
    if (c) *c = 0;
    unsigned long long ms;
    char what[32], arg[64] = "";
    int b = 0, n;
    char *w = line;
    while (*w == ' ' || *w == '\t') w++;
    if (!strncmp (w, "when", 4) && (w[4] == ' ' || w[4] == '\t')) {
      /* when "TEXT" [+MS] EVENT ARGS: the event's line without its time */
      char *q1 = strchr (w, '"'), *q2 = q1 ? strchr (q1 + 1, '"') : 0;
      if (!q2) { fprintf (stderr, "input: a when line needs \"TEXT\": %s\n", line); exit (2); }
      trigs = realloc (trigs, (ntrig + 1) * sizeof *trigs);
      struct trig *t = &trigs[ntrig];
      memset (t, 0, sizeof *t);
      snprintf (t->text, sizeof t->text, "%.*s", (int) (q2 - q1 - 1), q1 + 1);
      char *r = q2 + 1;
      while (*r == ' ' || *r == '\t') r++;
      if (*r == '+') { t->delay = strtoull (r + 1, &r, 10); }
      n = sscanf (r, "%31s %63s %d", what, arg, &b);
      t->e = (struct ev) { 0, 0, atoi (arg), b, "" };
      if (n < 1) { fprintf (stderr, "input: a when line without its event: %s\n", line); exit (2); }
      int off = 0;
      sscanf (r, "%*31s %n", &off);
      if (kb_parse (what, r + off, &t->e, line)) ;
      else if (!strcmp (what, "down")) t->e.kind = EV_DOWN;
      else if (!strcmp (what, "up")) t->e.kind = EV_UP;
      else if (!strcmp (what, "turn")) t->e.kind = EV_TURN;
      else if (!strcmp (what, "press")) {          /* down now, up 80 ms later: two triggers on one text */
        t->e.kind = EV_DOWN;
        ntrig++;
        trigs = realloc (trigs, (ntrig + 1) * sizeof *trigs);
        trigs[ntrig] = trigs[ntrig - 1];
        trigs[ntrig].e.kind = EV_UP;
        trigs[ntrig].delay += 80;
      }
      else { fprintf (stderr, "input: a when line takes down, up, press, turn, volume, battery or power: %s\n", line); exit (2); }
      ntrig++;
      continue;
    }
    n = sscanf (line, "%llu %31s %63s %d", &ms, what, arg, &b);
    if (n < 2) continue;
    if (nev + 2 > cap) { cap = cap ? cap * 2 : 64; evs = realloc (evs, cap * sizeof *evs); }
    struct ev e = { ms, 0, atoi (arg), b, "" };
    int off = 0;
    sscanf (line, "%*llu %*31s %n", &off);
    if (off && kb_parse (what, line + off, &e, line)) ;
    else if (!strcmp (what, "down")) e.kind = EV_DOWN;
    else if (!strcmp (what, "up")) e.kind = EV_UP;
    else if (!strcmp (what, "turn")) e.kind = EV_TURN;
    else if (!strcmp (what, "shot")) { e.kind = EV_SHOT; snprintf (e.name, sizeof e.name, "%s", arg); }
    else if (!strcmp (what, "jack")) { e.kind = EV_JACK; e.a = !strcmp (arg, "in"); }
    else if (!strcmp (what, "press")) {
      e.kind = EV_DOWN; evs[nev++] = e;
      e.kind = EV_UP; e.ms = ms + 80;
    }
    else { fprintf (stderr, "input: what is '%s'? (%s)\n", what, line); exit (2); }
    evs[nev++] = e;
  }
  fclose (f);
  /* a stable sort: events of one time keep the script's order */
  for (int i = 1; i < nev; i++)
    for (int j = i; j > 0 && evs[j - 1].ms > evs[j].ms; j--) { struct ev t = evs[j]; evs[j] = evs[j - 1]; evs[j - 1] = t; }
  hle_input_live_init ();
  if (ntrig) fprintf (stderr, "input: %d event(s) and %d set off by the log from %s\n", nev, ntrig, path);
  else fprintf (stderr, "input: %d event(s) from %s\n", nev, path);
}

void hle_input_live_init (void)
{
  static int hooked;
  if (hooked++) return;
  hook_add (MAIN_LOOP_PC, h_main_loop, 0, "input: the main loop");
  hook_add (RETURN_PC, h_return, 0, "input: return");
  if (KB_LINE) {
    mmr_add (0x20087000, 0x20087040, kb_dma_rd, 0, "UART0 receive DMA (kb-uart)");
    mmr_add (0x20089000, 0x20089040, kb_dma_rd, 0, "UART1 receive DMA (kb-uart)");
  }
  if (emu_key_log) {
    hook_add (FW_POST, h_post_log, 0, "key-log: post");
    hook_add (FW_ACCUM, h_accum_log, 0, "key-log: knob counts");
  }
}

void hle_input_report (void)
{
  if (nev) LOG ("input: %d of %d event(s) done, %llu call(s) into the firmware\n", next_ev, nev, (unsigned long long) calls_made);
  if (KB_LINE) LOG ("input: kb-uart: %llu message(s), %llu byte(s) on the controller's line; %u still on the way\n", (unsigned long long) kb_frames, (unsigned long long) kb_bytes, kbq_tail - kbq_head);
}
