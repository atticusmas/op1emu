# Firmware facts (OS 1.7.3, the owner's unit)

> **New facts go in [os/](os/README.md); this file is kept for its history.** The OS atlas (`research/knowledge/os/`, 2026-11-24) holds everything here, merged by topic with the other sources. Add new facts to the atlas's topic files, not here.

Addresses and meanings found in the owner's own firmware (`unit/backups/install-2026-11-22/os-1.7.3-yours.ldr`), with how each was found. **Proved** means seen on the unit (a log or a screenshot). **Read** means read in the firmware with the tools in `tools/` (`bfin_sweep.py`, `ldr_xref.py`, `bfin_callers.py`) over the records in `research/meter/rec`. **Taken** means taken from another author's working pack.

How to read the firmware: see [workflow.md](workflow.md#reading-the-firmware).

## Tape

| What | Where | Status | Notes |
| --- | --- | --- | --- |
| Tape mode | `0x11905a04` (u8: 0 stop, 1 record, 2 play) | Taken (hasis addrs.h) | |
| Tape speed sign | `0x11905a0c` (< 0 reverse) | Taken | Not the varispeed amount |
| Playhead | `0x11905a18` (samples << 6) | Taken | |
| Selected track | `0x11905a08` | Taken | |
| Track mutes 1–4 | `0x11902e34` (a byte each) | Taken | |
| **Loop set (on/off as the user sets it)** | **`0x11905a4d`** (u8) | **Read + proved** 2026-11-23 | TE's tape screen draws its loop marks only when it is set (`0x8fc81638`, `0x8fc83040`); the tape keys test it (`0x8c0c1a78`). It stays set while stopped |
| Loop engaged (while playing) | `0x11905a4e` (u8) | Read + proved | Set with the loop while the tape plays, **cleared by stop**. The word `0x11905a4c` reads `0x00010100` with both set |
| Loop crossfade flag | `0x8400129d` (u8) | Read + proved | **Not** "loop on": playback sets it only within 297 samples of the loop's ends (`0x8f01f3c0`..`0x8f01f438`). Its setter `0x8fc23368` is what markers calls "LOOP_ON"; lanes reads it as loop on. Both are mistaken |
| Loop in / out | `0x84c62220` / `0x84c62224` (int, samples) | Proved | Setters `0x8f020144` / `0x8f0201a8` |
| Varispeed (grey knob) | `0x84c62228` (16-bit, semitones × 1024, −24 .. +12) | Taken (save mod) + proved | TE shows whole steps. Apply a written value with `0x8d50ff34(0, 0)` (save mod's way) |
| Tape grid level | `0x848ce520` (0..3; shift + stop adds 1) | Read + proved | Ticks a bar {1, 2, 4, 8} in 4/4; meter replaces the table |
| Record state | `0x848ce528` (0 idle, 2 REC held, 5 shift+REC armed, 3/4/6 recording, 8 playing) | Read | |
| Tape view centre | `0x84c9fdbc` (float seconds) | Taken (lanes) | |
| Tape view scale | `0x848d9ce4` (float px a second) | Taken | |
| Tape cache slots | `0x84c68ae8`, 24 records of 28 bytes | Taken (8 tracks) | Used by deck for waveforms |
| Undo snapshot index | `0x848cff90` | Taken | |
| TE's clip store | `0x8401ebe4` → 512 records of 28 bytes (+0 track, +0x14 start, +0x18 stop, samples), has-bits at +0x3800; a record's index seems to be the clip's `id` in `user/tapeNN.json` (the drawing order seen in the emulator matches) | Taken (lanes) + read | Edits change it at once: deck reads it every frame. Clips.cpp's asserts name it |
| **TE's clip store edit state** | **`0x8401ebe0`** (word, just before the store's pointer): 0 idle; not 0 while a lift, drop or slide of the clip store runs (`Clips.cpp` asserts name CSSIdle / CSSLift / CSSDrop; `0x8d4ed6fc` tests == 2) | Read 2026-11-24 | The stock tape screen gives no clip its active colour while it is not 0: `0x8d4ed6e4` answers `[0x8401ebe0] == 0`, asked at `0x8fc83d14`. deck v19 reads it |
| **How the stock tape screen draws clips** | Per clip `0x8fc839dc`, called from `0x8fc836a8` for every record in index order (the iterator `0x8d4edd04` walks 0..511): x(t) = (t − view) × scale + 240.0 (`0x8fc82580`, the view `[0x84c9fdbc]`, the scale `[0x848d9ce4]`); the bar from x0 = x(start) to x1 = max(x(stop) − 1.5, x0 + 1.0), clamped to 0..479, in 1/1024 px; filled by `0x11a0a680`: column floor(x0) at the colour × (1 − frac(x0)), full columns to floor(x1), column floor(x1) + 1 at the colour × frac(x1) (each 8-bit channel × coverage / 1024, then RGB565), written over what is there, so the later record wins a shared column; rows y − 3 .. y + 3, y = 190.1 + track × 7.5 | **Read + seen** in the emulator 2026-11-24 (the model gives the stock shots' edge pixels: e.g. at rest on tape 6, column 234 = #000400 = track_inactive × 0.073, left clip record 8 over right clip record 0) | So a clip's bar is [x(start), x(stop) − 0.5): a cut between two clips is a dark notch about a pixel wide. deck v19 draws its lanes' clips by this rule |
| **The stock clip colours** | Read from tape.svg at the screen's start (`0x8fc80c9c`): `track_active` #E52817 at screen + 0x1c, `track_inactive` #2B4261 at + 0x20, the `clips` group's line #29221D at + 0x24 | Read + seen (shots: #e72810, #294163, #292018 in RGB565) | Other tracks' clips #29221D; the selected track's (screen + 0xd0) #2B4261, but the one under the head #E52817 |
| **The clip under the head** | The selected track's clip with start ≤ pos < stop, pos = (int)(view × 44100.0f) (`0x8fc83d68`, the test `0x8d4ede02`) | Read + seen (emulator: red follows the head across cuts; a split at the head turns the part before it blue) | deck v19 does the float multiply in integers (`dk_view_pos`, checked against the Mac's float on 200,000 values) |
| The take while recording | Its span at tape screen + 0x7c .. + 0x80, the selected track; drawn active; a clip of that track it overlaps (`0x8d4ede24`: same track, touching counts) is drawn as its pieces either side (`0x8fc83a5e`), each tested for the head | Read + seen (emulator shot: the take red, the clip's rest after the head red too) | |
| Lift / drop highlight | The clipboard code (`audio_clipboard.cpp`) sets a range through `0x8fc809fc` (start `0x848d9cf0`, end `0x848d9cf4`, track `0x848d9cfc`; `B[0x84c9fddc]`: all tracks) and clears it to -1 (`0x8fc809cc`); the lift sets it while it copies the audio (set `0x8f00a7d2`, cleared `0x8f00a850`; the drop likewise), so on the unit it stays up about a second. A clip is lit when stop ≤ end, start ≤ its start and (all or its track) (`0x8fc8379e`); its colour is the palette word `[0x84c96ae8]` (#CDD0C2) times the ramp's level, each 8-bit channel × level >> 10 (`0x8fc83da0`). The ramp `0x84c9fff8` {u8 started; level +4; target +8; rates +0xc/+0x10} steps about 1 a ms between 1024 (`[0x84ca0010]`) and 307 (`[0x84c9fdd8]`), turning at each end (`0x8fc847c6..0x8fc848cc`): a triangle 1024 → 307 → 1024 of about 1.4 s, restarted at 1024 by each new range | Read; seen in the emulator (the range written and cleared with `--watch`; there a lift takes ~3 ms, so the pulse is not seen) | **Mirrored by deck v20** (reads the range, the track, the flag, the level and the palette word each frame) |
| Tape edit keys | 10 lift (from the head to the clip's end: `tape_c[1573]: do_lift: ch=0, start=1005887, end=1459872`), 11 drop at the head (`do_drop`), 12 split at the head (no log line; the clip parts at the head) | **Proved in the emulator** 2026-11-24 | Shift held + the blue knob turned lifted the clip under the head (a slide); letting go of shift dropped it back (`do_lift` / `do_drop` lines). Keys 36 / 37 glide the view back and forward over about 0.6 s |
| Undo / redo | Hold the **tape key (4)** and press **36** (undo) or **37** (redo): the key handler's jump tables at `0x84010540` (keys 4..20) and `0x84010584` (keys 36..47); key 4 down sets `B[0x84010218]`, and 36 / 37 then call `0x8fc231a4` / `0x8fc2324c` (`tape_snapshots.c`) in place of gliding the view. Shift + 36 / 37 does nothing. The header shows UNDO / REDO | Read + **proved in the emulator** 2026-11-24 (the snapshot index moves; the clips come back) | Every lift, drop and split makes a snapshot (`0x848cff90` 0..7) |
| Shift + lift | Lifts the loop's range on every track (four `do_lift` lines, one a track) | Seen in the emulator | |
| A slide (shift + blue knob) | A lift of the clip under the head when the knob first turns, a drop where it is when shift is let go (`do_lift` / `do_drop`). While it is held stock draws the lifted clip as a 3-px line in its lane's middle (#AD2008 / #FF3410 / #A52008), still (no pulse); with shift held, an ochre line (#8C6539 / #846131) runs through the lanes over the loop's range. The highlight range is up only at the lift and at the drop. The held clip is not in TE's clip store and not in the highlight range; where stock keeps it was not found | Seen in the emulator (frames every 50 ms, `--watch` on the range) | Not mirrored by deck v20 (its lane is empty while held) |
| **Tape block map in memory** | `W[0x84c68d88 + snapshot × 22160 + track × 1938 + chunk × 2]` (snapshot `[0x848cff90]`, tracks 0..3, chunks 0..968), the block of each chunk (0xffff none); its getter `0x8fc225bc`, setter `0x8fc22650`; each snapshot a whole copy. A write never goes into a mapped block: it takes a new one ("Failed to allocate chunk for write"), so **a chunk's block changes exactly when its audio does** (a lift clears the lifted chunks' blocks; a drop or a take gives new ones; a split changes none; an undo brings the old map back) | Read + **proved with `--watch`** (the snapshots after a lift and a drop: only the edited chunks changed) | deck v20 keys its measured peaks to these blocks |
| **Tape cache loading** | A slot is (re)assigned at `0x8fc21506` (logical, then frame_pos = logical << 14, then valid = 0); `0x8fc217a0` loads its four tracks with `0x8fc21bac (track, logical << 17, 0x20000)` (a block 0xffff is filled with zeros, else the partition is read synchronously at **block << 17**, `0x8d500688`), then sets valid (+0) and clears stale (+1). An edit marks the slots over its chunks stale (`0x8fc21938`) and they are loaded again within a few ms | Read + seen (`--log-call` on the loader and the partition read, `--watch` on the slots) | A stale slot holds the old audio: never measure it (deck v19 did: the flat line after a drop) |
| Sync mode | `[0x8490c8f4]` (the getter `0x8fc9e7f0`): 0 FREE, 1 BEAT MATCH (the tempo screen's second knob; the other modes need an outside clock). The tape screen keeps it at its object + 0xef (`0x8fc842ee`) and draws its grid ticks only when it is not 0 (`0x8fc83346`); nothing else of the tape screen changes in FREE (the timecode stays) | Read + **proved in the emulator** (`--watch` while turning the knob; stock's ruler with and without FREE) | deck v20: no ticks, tempo, bar.beat or loop bars in FREE |

## Metronome

| What | Where | Status | Notes |
| --- | --- | --- | --- |
| Beat-one test (meter's place M1) | `0x8f00f20c` | Read | n mod 4 == 1, in stock |
| Click flags | `0x848c71fc` (play), `0x848c71fd` (accent) | Read | Written right after M1 |
| Metronome sound type | `0x848c7200` (word; setter `0x8f00f240`) | Read | 0: `0x8f00ee44`, 1: `0x8f00ecf4` |
| **Sound 0 accents, sound 1 doesn't** | | Read; proved by ear (sound 1, no accent) | Sound 0 plays the accented click at full level and the others at half. Sound 1 never reads the accent flag. **meter v7 gives sound 1 a pitch accent: beat one a fifth higher, same level (place M4, below)**. v6's level accent (M3) never went on the unit |
| Metronome level | `W[0x84be196e]` | Read | The level setter `0x8f00f284` (asserts 0..32768) writes it into both halves of the word `0x84be196c`. The tempo screen's 4th knob turns it |
| Click's starting level | `W[0x84be1980]` | Read | Both sounds write it when a click starts; the type setter `0x8f00f240` clears it |
| Sound 1's click start (meter v6's place M3, dropped in v7) | `0x8f00ed24` (8 bytes, sum `0x76e90cd4`) | Read; simulator-tested | Two steps put level × ½ in R1; the code behind adds ¼ and stores the click's starting level. meter v6's `op1f_meter_click_level`: beat one R1 = level >>> 1 (the firmware's value), other beats R1 = (level − 16384) >>> 2, so the click starts at exactly half (rounded down), sound 0's rule. Changes R1 and CC only, no stack |
| **What sets sound 1's pitch** | `[0x84be1990]` = N, the half-period less one | Read; modelled | A square wave at full scale (state `W[0x84be1998]`), turned over every N + 1 samples by a counter (`[0x84be1994]`) that runs on and is not reset at a click. When a click starts: N = 100 − k, k = level × 80 / 32768 rounded down. So the level sets the pitch: 218.3 Hz at the bottom, 1002.3 Hz at the top (44.1 kHz). Then a one-pole low-pass, coefficient c = `W[0x84be198c]` = level × 655 / 32768 + 163 (state `W[0x84be198e]`), and the envelope `W[0x84be1980]` × 0x7ff0 / 0x8000 a sample (a time constant of about 46 ms) |
| **Sound 1's pitch (meter's place M4, v7)** | **`0x8f00ed4c`** (8 bytes, sum `0x3e9028e7`) | Read; simulator-tested | Two steps that put k in R1; behind them c (R0.H) and 100 − R1 are stored. `op1f_meter_click_pitch`: R1 = k exactly (other beats stock); on beat one the half-period becomes the whole number nearest 2/3 of it and c × 3/2, so the level stays (±0.3 dB in a model). Changes R1, R2, CC and R0.H; P0 kept on the stack |
| **What sets sound 0's pitch** | its coefficient g = the level (`W[0x84be196c]`'s low half, read every block at `0x8f00eeb2`) | Read; modelled | No oscillator: a pulse of one block (64 samples) of 0x3333 on beat one, 0x1999 otherwise (the stock accent), through two filter stages with feedback (states `W[0x84be199a]`, `W[0x84be199c]`). It rings at about 6.9 kHz × g, heavily damped (Q about 1.7, 1.5 to 18 ms). In a model: 133 Hz at g 0.02, 689 Hz at 0.1, 3.7 kHz at 0.5, no ring near 1. The level knob is this sound's tone, not its loudness |
| Switching the metronome sound | key 57 = the 4th (orange) knob's press | Read; the palmcreek field companion agrees ("metronome sound" on the 4th knob's tap); seen in the emulator (2026-11-24: key 57 → `0x8c0c4ef4` → `0x8f00f260`), not yet on the unit | Handler `0x8c0c4ef4` (a word of the tape controller's table at `0x84010708`) calls `0x8f00f260`, which toggles the type (+1, & 1) through the setter. Keys 54..57 are the knob presses, blue to orange |

**How M3 was proved (read 2026-11-24, `bfin_sweep` over `0x8f00ecf4..0x8f00ee44`):**

- **R1 is the accent at the place on every path.** The caller loads it last, zero-extended (`0x8f00f1c2`; only `0x8f00f1a2` and `0x8f00f21a` write the byte, each 0 or 1). Inside sound 1 nothing writes R1 before the place. The one detour (a guarded static set up on the first call, through `0x8fcc6cfe` and `0x8fcc6cf6`) touches only R0, P1 and CC. R0 is the level, 1..32767: the place is skipped when the word reads 0 or less.
- **Nothing jumps into the 8 bytes.** `research/meter/scripts/targets.py` over the function and 4 KB either side found no target inside, and the function's hardware loop starts later (`0x8f00edb8`). `bfin_callers` lists calls and absolute jumps only, not short branches.
- **Live after it:** P1 (the level word's address), P5, SP and FP. R0 and R1 are written again before they are read (only R1's low half feeds the add behind). R2 and R3 are written before they are read, and so is CC. P0 is written at `0x8f00eda4` before any read.
- **The sweep misprints the D800 forms with width code 3.** It prints them as byte accesses, with bit 6 as a P register. In this firmware they are half-register accesses, and bit 6 picks the high half. So "B[0x84be198c] = P0" is the store of R0.H, and "P3 = B[0x84be198c]" is the load of R3.H. The evidence: the same addresses are read and written with the 16-bit form; the next instruction reads R3.H; and a write to P3, which the function never saves, would break the calling rules. So P0 was never live (meter keeps it anyway). The same misprint is in sound 0 (`0x84be199a`, `0x84be199c`).
- **Tested off the unit:** `tests/meter_routines.cpp` covers every level 1..32767 with flag 0 and 1, and flags 2..255 at random levels. It checks the level both ways, R1 bit for bit on beat one, and every other register (P0 and SP included). The C model of the firmware's multiply and saturating add was first held against the real instruction forms in the simulator, in a scratch harness kept out of every repository: 131,068 checks, 0 failed; a mutation fails 32,767.
- **[I] A level of 32768** (the setter allows it) would sit in the word as 0x8000, which reads as negative, so sound 1 would skip its click start. Whether the knob can reach it is unknown.

**How M4 was proved (read 2026-11-24):**

- **The place:** at `0x8f00ed4c`, R1 holds the firmware's constant 80, R0.L the level (loaded at `0x8f00ed36`), and R0.H the coefficient (just worked out). Behind it: R2 = 100 is written, R0.H is stored as the coefficient, and R0 = R2 − R1 is stored as N. So the live registers are R0 (its high half), R1 (as the result), P5, SP and FP. R2 and CC are written before they are read; P0 is first written at `0x8f00eda4`; P1 is not read after `0x8f00ed36`. No branch lands inside the 8 bytes (`targets.py`), and the hardware loop comes later.
- **The flag does not reach it in R1.** The click level's steps at `0x8f00ed24` overwrite R1 whenever the level is above 0. So the routine reads the flag's byte `0x848c71fd`. Only the metronome's work of a block (`0x8f00f148`) writes that byte (`0x8f00f1a2`, `0x8f00f21a`), on the same audio thread, just before it calls the sound. The sound's one caller loads R1 from that same byte. The routine reaches it through a word of the pack's, `op1f_meter_accent_at`, so the simulator's test can point it at a byte of its own: the simulator maps no memory at `0x848c71fd`.
- **Octave or fifth:** at whole samples, the octave (N >> 1) is exact for odd k but up to 74 cents flat on the even ones. The fifth (the whole number nearest 2h/3) is never more than a third of a sample off: at most 39 cents, 11 on average. Hence the fifth.
- **Tested:** a scratch harness ran the firmware's own instruction forms (the coefficient, the two steps and the subtraction behind) for all 65,536 level words against the C model and the routine: 327,680 checks, 0 failed. `tests/meter_routines.cpp`: 2,848,612 checks, 0 failed. Four broken routines fail it: the flag inverted 360,144, P0 not restored 143,328, the fifth rounded down 49,738, the coefficient unscaled 73,588.
- **Why sound 0 keeps its level accent:** its pitch is the filter coefficient, which is the level word itself, read every block. A pitch accent would need two places (equal pulses at the click start, and a scaled coefficient for the click's blocks). The ratio would not be exact: the frequency stops being proportional to g at the top. And there is no room for a fifth above g ≈ 2/3 (an octave above 1/2) within the range the firmware uses. With the pulses made equal, beat one at those levels would sound like the others.
- **[I]** The counter is not reset at a click, so the first half-cycle of a click that changes pitch may be longer or shorter than the rest, by up to the old half-period. Stock has a random phase at every click start too.

## The BPM page's metronome (the tempo screen; found 2026-11-24 for meter v8)

**Read** in the owner's firmware (`tools/bfin_sweep.py` over `research/meter/rec`, `tools/ldr_xref.py`, `tools/bfin_callers.py`) and **proved in the emulator** (`emulator/`, the unit's image with its packs and its disk; runs in the session's scratch folder, shots in `unit/compare/meter-v8/`), never on the unit unless said.

| What | Where | Status | How found / notes |
| --- | --- | --- | --- |
| The tempo screen | `TempoScreen.cpp` (assert text at `0x848d47f0`); constructor `0x8fc36cb4`, its draw `0x8fc37258 (this, dt)`; the screen object is a static at `0x84c97768` | Read + emulator | `tempo.svg` at `0x848d4668` is loaded only there; node names are `0x848d4674` + offsets (link, free, freeicon, … metronomelevel +0xac, metronomeclick +0xbc, pendulum +0xcc, pendulum2 +0xd8) |
| The draw's `dt` | the frame interval in ms (16 or 17; at most 29 seen, also when the screen comes back) | Emulator (`--log-call 8fc290f6`, 1,875 frames) | not the time since the screen was last drawn |
| **The orange knob on the tempo screen** | the tempo controller, a singleton at **`0x849a8bd8`** (getter `0x8c0c52a8`; vtable `0x840106fc`); its knob method **`0x8c0c5444 (ctrl, knob, turn)`** jumps through `0x84010724` by knob; knob 3 → `0x8c0c5574` | Read + emulator (`--log-call`: R0 `0x849a8bd8`, R1 3, R2 the turn) | It moves the value object at ctrl+0x68 with `0x8c0b67c8 (obj, turn)`: steps = the turn's low 16 bits, signed, >> 10 (one event of more than 31 steps overflows: +40 gave −24 in the emulator); clamped to min..max; then level = value × 511 to the setter `0x8f00f284`, then `0x8c0c3740` (a singleton's getter) and `0x8c0c2280` (a redraw request through `0x8fca1ed2`) |
| Its value object | ctrl+0x68: +0xc divisor 1, +0x10 raw value, +0x14 min 0, +0x18 max 64, +0x1c invert 0, +0x1d wrap 0 (made by `0x8c0b6720` in the constructor `0x8c0c51bc`) | Read + emulator | 0..64, a step a detent, so the level is 0..32704 in steps of 511. The unit's saved level was 37 (18907) |
| **The orange press** | key 57 → the controller's key method **`0x8c0c4ef4 (ctrl, record)`** (record[0] the key) → `0x8f00f260` (the sound) + `0x8c0c3740` + `0x8c0c2280`; it answers 1 | Read + emulator | the knob's click, made by the firmware from a press without a turn |
| **The level line** | `metronomelevel` scaled about its foot: level = `W[0x84be196e]` (signed) / 32768.0 (`0x8f00f2d8`, asserted 0..1), L = int(level × 1024) = W >> 5; matrix move(−foot)·scale(1024, L)·move(foot), each product floored >> 10 (`0x8c03da94`): `[1024,0,0, 0,L,0, 0, py + floor(−py·L/1024), 1024]`, py = `0x36600` (217.5 px) | Read + **proved in the emulator**: meter's line pixel-identical to stock's at levels 0, 13, 35, 50, 64 | the line's box (minx, maxx, miny, maxy in 1024ths) is kept at this+0x80: `0x75ccc`, `0x75ccc`, `0x6400`, `0x36600` |
| **The click dot** (`metronomeclick`) | shown while the sound `[0x848c7200]` is 0, hidden otherwise | Read (`0x8fc374e4`) + emulator + **the unit's shot** 2026-11-23 22:18 (the dot lit on sound 0) | it is not a beat flash |
| **The arm** | x = phase + 0.5, less 1 while above 1 (phase = `0x8f00f304`: hi/lo of the 64-bit at `0x84be1978`, 1/16384 steps: where the metronome is in its beat). While the tape's mode word `[0x11905a04]` is 1 or 2 and x fell below the last x (`0x84c97800`), the way `B[0x84c977fc]` turns. c = sinf(x·π/2 + π/2); angle = ((way ? c : 1 − c) × 1.5 − 0.75) × 1024, to int (1024ths of a radian, ±768). It is slewed through the value at **`0x84c97804`** (set `0x8fc29068`, step `0x8fc290f6 (obj, dt)`: at most rate × dt >> 10, get `0x8fc290bc`; made at first use, guard `0x84c97750`, by `0x8fc29086 (obj, 0x5000)`). Both arms turn by it every draw: `0x8fc2facc (x, y, angle)` answers the matrix (a struct in P0; a sine table at `0x08011684`) | Read + **proved in the emulator**: every frame of 1,875 (stock) and 868 (meter v8) matches a float32 model of this law exactly; the slew holds | the extremes (±0.75 rad) fall at half a beat; at the click the arm is at ±0.31 rad. Stopped, the phase stays, so the arm rests where it was |
| The arms' pivots | the pendulum's box centre x and foot y, in 1024ths: `pendulum` (`0x75cff`, `0x4600`) at `0x84c97718/1c`; `pendulum2` (`0x39000`, `0x1ea00`) at `0x84c97724/28` | Emulator (`--watch`) | worked out by the constructor from the nodes' boxes |
| **One paint for the icon** | `0x8fc25ebc (screen, name)` = the node lookup and then `0x8fc25df4`, which gives the node (a group) the paint of its first shape and answers the paint entry; the tempo screen uses it for `metronomeicon` and `blue` | Read + **proved in the emulator** | so the stock icon's polygon is drawn with the pendulum's paint: stroke 2, no cap (not tempo.svg's 1.3, square). meter's copy matches it only so (105 pixels differed at 1.3, 6 with the cap, 0 without) |
| The label maker's size and place | `0x8fc25abc (screen, node, align)`: the label's letters are the placeholder's box height, rounded, in px; its place is the floor of the box's middle (centred) or left, and the floor of its top | Read | so a value made in a copy of a stock placeholder (`playbpm` 25 px, `cms`, `ips`) stands exactly where the stock value does. The tempo screen makes its values with `0x8fc25d64 (screen, name, 1)` (centred) |
| The link's colour | written into the link's paint (`this+0x40`, found with `0x8fc25f74`) at every draw (`0x8fc372c8..0x8fc37378`) from a colour table at `0x84c96ac8` by the sync mode (`0x8fc9e7f0`): +0x1c, +0x18 or +0x38 | Read + emulator (pixels) | with the unit's sync (beat match) the link and LINK are #8C6539 on screen, the ochre box's #8A653C, not tempo.svg's #8A6449; in FREE #292018 (dim). The big figures (#396184) and the values (#A5A6A5) are as meter draws them |
| Sync mode | the ochre knob (2nd) on the tempo screen; from the unit's beat match, three steps down give FREE, whose middle column shows `freeicon` (TE's big metronome, its `pendulum2` swinging with the same angle) | Emulator | the link's word and dots dim in FREE |
| meter v5–v7's middle metronome | the corner icon scaled 2× drew a long diagonal stroke through the bob in the firmware's renderer (the bob's path has zero-length and back-turning segments) | Emulator only (no unit shot of v5's page): may be the emulator's guessed ROM float routines | v8 uses TE's own big metronome instead |

## Screen and pictures

| What | Where | Status | Notes |
| --- | --- | --- | --- |
| Frame buffer | `*(u16**)0x0801b804` | Taken (markers) | 480 × 256 RGB565, pixel index `y + ((479 − x) << 8)`, 216 rows shown |
| TE's font | `content/display/op_font_34.svg` on the unit's disk, **not in the firmware** | Read + copied | 68 stroke glyphs: a–z drawn as capitals, 0–9, punctuation, icons (NOTE1-3, LOOP, PLAY …). Kerning: `content/kerntable.json`. Loaded by `Font.cpp` |
| op1f_text size | the 34 font at 0.75 (15 px letters), 1.5 px strokes | Calibrated (`scripts/tefont.py`) | One size only |
| The font's and kerning's paths | `content/display/` + `op_font_34.svg` (the format `content/display/%s` at `0x848daf5c`, the name at `0x848d2e30`); `content/kerntable.json` (a text of its own at `0x8401f5a8`) | Read (firmware strings) | deck v17 reads both from the display thread |
| kerntable.json | 219 pairs in the drawing's units, all multiples of 0.5 (-5.5 .. 4.5); the key `".0"` twice (-3.0, then -4.0) | Read (the owner's copy) | Python's json and deck keep the last (-4.0); which one TE's own reader keeps is not known |
| The stock tape's big figures | timecode: TE's digits at 0.75 (15 px), 2 px strokes, y 2.5..17.5 in tape.svg (the shot shows them at y 4..19); track number about 30 px tall (TE's font at 1.5), 2 px strokes, at x 1..33 | Read (tape.svg) + measured (shot 2026-11-23 22:19) | deck v17 uses both sizes |
| Screens registry | `0x8fc261fc()` → 86 screen pointers; byte +0x10 = drawn this frame | Taken (lanes) | Ids 59..85 are popups/notices |
| Tape screen id | 27 | Taken | |

## Files on the unit's disk, from a pack (deck v17, 2026-11-24)

A pack's `op1f_read` reaches only its own folders under `user/pf/`. deck v17 reads TE's font in `content/` with the firmware's own file functions, as the base's picture maker (`module/build_r2_art.cpp`) does, from its frame function (the display thread), never while `f->disk`:

- `file_size` `0x8c051f9c` (`-1`: no file, nothing logged), then `file_open` `0x8fc8a9d8` with the mode **"rb" at `0x848daec0`**, `file_read` `0x8fc8a9a8` (buffer, 1, size, descriptor), one more 1-byte read that must give 0, `file_close` `0x8fc8a994`.
- **`docs/firmware-interfaces.md` (and `profiles/op1f-1.7.3-interfaces.json`) say the "rb" text is at `0x848daa84`. In the owner's OS 1.7.3 that address holds `speedbox`; `rb` is at `0x848daec0`** (read in `research/meter/rec`; every module of the base uses `0x848daec0`). Upstream's page is wrong there; worth telling upstream.
- Status: read + used by the base; deck's own use not yet run on the unit.

## The base's picture format (docs/base.md)

- `op1f picture 1`: one of the unit's pictures with our bytes added at the end.
- `op1f picture 2`: up to 8 `from NAME BYTES CRC` sources, then `c` (copy a stretch), `m` (a stretch moved and scaled) and `a` (our bytes). With this a page can be built from the unit's own tempo.svg, icons and font glyphs **without the pack carrying them**.
- Rules: path commands M L H V C S z only; only elements, attributes and colours the unit's own pictures use.

### Building a page from the unit's own pictures (meter v5, 2026-11-23)

meter's page v5 is made this way: `op1f-packs/scripts/meter_face.py` (it finds every stretch by structure, by the unit's element ids, so nothing is hand-counted). Read from the owner's copy `unit/display/` (OS 1.7.3: `tempo.svg` 43,996 bytes, CRC-32 eb050950; `op_font_34.svg` 31,151 bytes, 060b80b6).

- **tempo.svg's structure** (the BPM page), top to bottom:
  - the head (prologue and root tag, 371 bytes), then `bg` (a hidden rect);
  - `static`: the plum outlines (#331C29, stroke 2): left panel `rect` 2.5,25 160×192.5, its divider at y 122.5, the right panel `rect` 295,25 160×192.5 with dividers at y 122.5 and 167.5 and x 375; the right edge's plum line at x 471.2 (y 25..217.5). Inside `static` too: the words IPS (`ipslabel`) and PLAY BPM (`playbpmlabel`);
  - `blue`: the big BPM figures (`bpm_1_`, 50 px tall, #365C84, stroke 1.3), a smaller set (`bpm_x5F_small`) and the SONG BPM label (`song_bpm`, #2B4261);
  - `tapespeedlabel` (#A2A4A6), `cmslabel` (#5B6670); `metronomelevel_1_` (the red level line, #CC1F00, x 471.2, 217.5 → 25); `metronomeicon_1_` (a `pendulum` group, path + line at stroke 2, and a polygon at 1.3; box 465..477.5 × 2.5..17.5); `metronomeclick` (the red click dot, a path);
  - `link`: two ochre dots (`circle`s at 150,10 and 300,10, r 5, #8A6449), two lines (150.8 → 200, 252.5 → 300.6), and the letters LINK as polylines, a line and a group;
  - `playbpm`, `tapespeed_x5F_small`, `tapespeed`, `cms`, `ips`: the values; a `FIXME - PLACEHOLDERS` group (two red arrows over the middle, hidden on the unit);
  - `beatmatch`: the words BEAT MATCH (#CDD0C2), the ochre box (one path, #8A653C, 167.5..290 × 167.5..217.5), and `beatmatchicon` (the four dots, the tape icon `T`, the MIDI socket);
  - `po`, `posync`, `syncmatch`, `ext`, `free`, `tap`: the other sync modes' icons and words.
- **Words are positioned so:** SONG BPM's letters 24.5..136 × 2.5..17.6 (15 px glyph art, the size op1f_text sets); TAPE SPEED from x 310.7; PLAY BPM 26..136 × 136.6..151.8; its value 54.7..105 × 172.5..197.5; 38 at 327..345.6 × 137.4..152.5, CMS 391.4..437.5; IPS 397.5..433.5 × 187.4..202.5. Labels and values are centred in their cells.
- **The BPM page's big figures are TE's font at 2.5 times**: the font's digits are 20 units tall (y 85..105 in op_font_34.svg) and the big BPM figures 50 px, with the same 1.3 stroke. So `m F … 2500 dx dy` of a digit is exactly the stock look. Boxes are about 4 font units apart (5 beside a 1); the 1 is a single line.
- **op_font_34.svg's glyphs are black** (`stroke="#000000"`): a copy must change the colour. The way (fx train's fxpresets did it first): `c` the tag up to the `#`, `a` six hex digits of ours, `m` the rest (which holds the geometry). An `m` stretch may start inside a tag, after the colour's closing quote; the mapper reads what comes before the first `>` as the rest of a tag. The same split leaves out an `id="…"`, so the made picture holds no id of the unit's (only our `mt_*` and the root's `Layer_1`).
- **What `m` maps**: x, y, x1, y1, x2, y2, cx, cy, r, rx, ry, width, height, points, d, translate. **`stroke-width` is not scaled**: a glyph at 2.5× keeps its 1.3 px stroke (which is right for the big figures), and the metronome at 2× keeps 2 and 1.3. The scale is whole thousandths, the same in x and y. A horizontal line can be shortened by scaling it about one of its ends (y stays put); the level line cut into 15 pieces at scale 0.066 each.
- **NOTE1..3** are a circle (fill #000000, stroke #CDD0C2) and a stem line (#000000): recolour both fill and stroke for a solid head (TE's st.svg draws its note with fill = stroke). There is **no eighth note (flag) anywhere** in TE's 90 pictures: meter adds a flag of its own.
- **What the tools miss**: `picture_make.py check` and `census` passed a picture whose stretches joined into broken XML (a merged `c` one byte short of its `/>`). Neither parses the made picture. meter_face.py now parses what it makes and refuses to write otherwise. Do the same for any page built from stretches. `picture_provenance.py measure --sources 8` reports the bytes of ours that are any stock picture's (meter v5: 0).
- **Sizes**: meter v5's instructions are 23,172 bytes (450 lines: 2 `from`, 75 `c`, 49 `m`, 72 `a`; 20,160 bytes ours, mostly the beat dots) and make a 28,766-byte picture. The unit logs `artwork <name>: put together on the unit, N bytes … in N cycles` when it makes one.

## Where hasis's packs are wrong (worth telling hasis)

- markers' "LOOP_ON" (`0x8fc23368`) only sets the crossfade flag, not the loop switch. lanes reads the crossfade flag as "loop on".

## The processor and the boot (found while building the emulator, 2026-11-24; see ../emulator.md)

All **read** in the owner's firmware unless marked; **proved in the emulator** means the firmware ran past it in `emulator/` (not on the unit).

| What | Where / value | Status | How found |
| --- | --- | --- | --- |
| Entry of os.ldr | `0x11a00000` (L1 code), the FIRST record's target | Read | `tools/ldr_inspect.py`; the start-up's first instruction is CSYNC |
| Core MMRs | at **`0x1fc00000`** (not `0xffe00000`): EVT0-15 `0x1fc02000..`, IMASK `0x1fc02104`, IPEND `0x1fc02108`, ILAT `0x1fc0210c`, core timer `0x1fc03000..`, CPLBs `0x1fc00100/0x1fc01100/..200` | Read + proved in the emulator | the start-up writes EVT2.. at `0x1fc02008` |
| CEC_SID | `0x1fc02118`: the system interrupt being served | Read | the IVG11 handler `0x11a09ef8` reads it, writes it back, calls the handler table `0x11905d48` (index bytes at `0x1190623c`) and writes the number to `0x2000400c` |
| All system interrupts | reach the core as **IVG11** | Read | EVT11 = `0x11a09ef8` set apart from EVT4-14 = `0x11a08a34` |
| SYSCFG bit 6 | lets user mode use CLI/STI | Read + proved in the emulator | FreeRTOS's port sets it at `0x8c04f09c` before it starts the first task with RTI into user mode (`USP = P0` in the restore at `0x8c04f1ac`) |
| RCU0_SVECT0 | `0x20000020` = `0x11a00000` | Read | first instructions of the start-up |
| SEC0 | `0x20004000`: GCTL +0, RAISE +8, END +0xc, CCTL0 +0x400, SCTLn +0x800+8n | Read | constants of the SEC driver `0x8fcc9f78..0x8fcca35e` |
| CGU0 | `0x20002000`: STAT at +8, bit 2 = PLL locked | Read + proved in the emulator | `0x8fcc8f0a` reads +8 with a mask; the caller waits for bit 2 |
| TWI0 (I2C) | `0x2004a000` (16-bit registers, ADI layout) | Read | the driver at `0x8fccc64e..` |
| SPI (flash) | `0x20057000` (ADI SPI layout: CTL +4 .. STAT +0x40) | Read | driver `0x8fcca8ce..`; the SPI flash holds the unit's metadata (`metadata.cpp`) |
| MSI (eMMC) | `0x20076000` (Synopsys DesignWare MMC layout: CMD +0x2c, RESP +0x30.., FIFO +0x100) | Read | the RSI driver `0x8c05f1ca..0x8c05fd92` |
| USB | `0x200d0000` (MUSB layout, 8/16-bit registers) | Read | |
| DMA channels | `0x20040000 + 0x80·n`; SPORT0 A/B DMA at `0x2004e000/80`; SPORT0 A/B at `0x2007e000/0x2007f000` | Read | constants near the display and sport code |
| Frame buffer at boot | `*(u16**)0x0801b804` = `0x8c000000` | Proved in the emulator | the start screen drew there |
| CCLK | 400 MHz; FreeRTOS tick 1 ms (core timer, TPERIOD 400000, `0x8c04f00c`) | Read | constants at `0x840004cc` (400,000,000) |
| The firmware's clock | `0x8c053ab0`: `base + ((CYCLES64 - base) >> k)`, base `0x840004b0`, k `0x840004b8` (0 in the image) | Read | the ROM routine `0x04022340` is a 64-bit shift (a divide by zero would stop the clock) |
| FreeRTOS v10.0.0 | pxCurrentTCB at `0x11802f24`; TCB name at +52; context's PC (RETI) at +0xac, RETS +0xa8, FP +0x18 | Read + proved in the emulator | the port's restore code `0x8c04f1ac..0x8c04f29a` |
| Tasks | main_task, Keyhandler, BgWorker, SeqThread, GfxThread, Tmr Svc, IDLE | Proved in the emulator | |
| DSP self-test | `fract_test.cpp` runs at `[init dsp (9)]` and asserts the core's fractional arithmetic | Proved in the emulator | it caught the emulator's 72-bit accumulator and rounding |
| Mount point | yaffs2 at `/yaffs2`; TE's file layer calls the reldir form with the root object for relative paths | Read | `0x8c051b58..0x8c052080`, `yaffs_te_drv.c` at `0x8d5018e4..0x8d501a16` |

### The boot ROM's library (the firmware calls 59 functions in the BF707's ROM, which is not in os.ldr)

Named from their call sites (`emulator/tools/rom_calls.py` lists them; `emulator/src/rom.c` has the evidence per function). Sure: `0x040218e2` fadd, `0x040218e0` fsub, `0x04021ac0` fmul, `0x040219e4` fdiv, `0x04021854` int→float, `0x04020fd8` float→int, `0x04015188` cosf, `0x0401cfb8` sinf, `0x0401a450` log10f, `0x0401a76c` logf, `0x04016a40` expf, `0x0401adec` modff, `0x04020218` and `0x040201c4` memcpy/memmove, `0x04022ea8` memset, `0x04023048` memchr, `0x04023068` memcmp, `0x040231b4` strcmp, `0x040232b4` strncmp, `0x04023238` strcpy, `0x040232e4` strncpy, `0x0402319c` strchr, `0x04023384` strrchr, `0x04023364` strpbrk, `0x04022a84` the compiler's switch (table: N, values, default, targets), `0x040224a2` int64 multiply, `0x04022e6c`/`0x04023434`/`0x04023564` Dinkumware `_FDtest`/`_FDscale`/`_FDnorm`. ROM data: ctype tables at `0x04023daa` (classify), `0x04023fe6` (tolower), `0x040241ea` (toupper). The rest are guesses (signed/unsigned divisions, fract16/32 conversions, sqrtf, fmodf): see `rom.c`.

### The Blackfin+ instructions the firmware uses (beyond the classic Blackfin)

Decoded in `emulator/core/bfin-sim.c` (see ../emulator.md): `DAxx` 32-bit immediate to any register; `D800` absolute load/store (flags word: bits 0-2 register, bit 9 store, bits 10-11 width 0 word/1 half/2 byte/3 half register, bit 6 P-reg/sign/high half); `DE00`/`DC00` CALL/JUMP absolute; LSETUP with an immediate count (`E0Cx/E0Dx`); `Rn = !CC` (`0x0210 | n`); add/subtract with carry (dsp32alu aopcde 25); 32×32 multiplies in dsp32mult with op1 = 1 (`R = R*R`, `(R1:0) = R*R`, `(A1:0) op= R*R`, extraction with convergent rounding); P-register loads in the third slot. **In a multi-issue instruction every slot reads the registers as they were before it** (`R0 = R1 - R0 || [P5] = R0` stores the old R0).

### Devices, threads and keys (found while building the emulator, 2026-11-24, second part)

Same marks as above: **Read** in the owner's firmware, **proved in the emulator** = the firmware ran past it in `emulator/`, never on the unit.

| What | Where / value | Status | How found |
| --- | --- | --- | --- |
| I2C transfer | `0x8c0e3684 (dev, reg, width, mode, buffer, …)`: the codec's reads pass the register in R1 and the width (2 or 4) in R2, mode 4 = read, 6 = write; other devices send their register as bytes from a buffer at `[SP+0x1c]` | Read + proved in the emulator | its callers: the codec's read `0x8c0d9e54` (16-bit), `0x8c0d9eb0` (32-bit), write `0x8c0d9cc4`; the class-D's read `0x8c0de64c` |
| Codec (Cirrus, I2C `0x1a`) | id register 0 = `0x6360` (Codec.cpp: "Invalid device ID, expected 0x6360"); its start waits for bit 7 of registers `0x1880` and `0x1980` (`0x8c0db1b0`, `0x8c0db1c6`); its I2C is guarded by the mutex at `0x0801b0e4`; a read's bytes come high byte first and `i2c_transfer` swaps them (`0x8c0e3772`) | Read + proved in the emulator | with these answers the emulated log goes on as the unit's: `EnableMicBias MIC_INTERNAL`, `SetMicBias`, `Enable CP2`, `enable line in input` |
| Class-D amplifier (I2C `0x38`) | id register `0x24ff`, accepted 0x41..0x43 (`0x8c0dee64`, 5 tries 10 ms apart); the unit reads 0x42 ("chip id ok (42)") | Read | |
| Display TE (frame pacing) | pin interrupt block PINT2 at `0x20041200` (ADI PINT layout), SEC source **22**; pin mask `0x80`; handler `0x8c0ddca4` registered at `0x8c0de3ce`; it calls the frame callback in `0x8401afb8` (set by `0x8c0e0bd4`), which is `0x8c0b1998`: it gives the display thread's semaphore (`[0x8400db24]`) | Read + proved in the emulator | without the pulse the display thread (`0x8c0b18a0`, "gfx thread done") never ran; with a 60 Hz pulse the base's frames come, "a frame every 15553 us" |
| The SEC's handler table | `0x11905d48` (handler, argument pairs) indexed by the bytes at `0x1190623c`; every system source goes through the same wrapper `0x11a090a0`, whose argument is the driver's object | Read | |
| UARTs | UART0 `0x2005f000`, UART1 `0x2005f400` (ADI layout: CTL +4, STAT +8, CLK +0x10 = `0x80000064` = 1 Mbaud from SCLK0 100 MHz, IMSK_SET +0x18 = 0x35); their DMA: TX `0x20086000`/`0x20088000`, RX `0x20087000`/`0x20089000` (ADI DMA layout; RX circular, 4096 bytes at `0x800021a0`/`0x80005220`); the UART class's table `0x84000640`; SEC sources 49 (port 0) and 52 (port 1) | Read | the first write of each register in the emulator's log; the driver's objects as the SEC wrapper's arguments: {table, port, …, 1000000} |
| UART receive | `0x11a00900 (uart, port)`: RX DMA's STAT & 0x700 (running) and XCNT_CUR give the write position; new bytes go to the parser `0x8c057a50` | Read | |
| Keyboard controller (PSoC) | its class's table at `0x8490d6b4` (the text "PSOC" behind it); the handler of its key message (`msg[2] == 0x42`, 64 key bits from `msg+4`) is `0x8fca5436`: it keeps the last state at `this+0x823c` and, per changed key, posts a record {key, 127 down / 0 up, CYCLES lo, hi} to the key thread (`0x8c0b2794`) and wakes it (`0x8c0b2530`) | Read | |
| Key thread | queue of 256 records × 16 bytes at `0x8497c7f4` (head +0x1000, tail +0x1004), its semaphore at `[0x8497c7e8]`, "waiting" byte `0x8497c7f0`; a record goes to `0x8c0b1d00`: down → `0x8c0b1ae8` (with shift `0x8c0b1b58`), up → `0x8c0b1b8c`; keys 54..57 the knob presses | Read | |
| Knob turns | four counters (one word per knob, blue first) at `0x8497d808`; when the key thread wakes it takes the even part of each and calls `0x8c0b1bc0 (knob, part << 9)`: 1024 a step | Read | `0x8c0b26d8..0x8c0b2720` |
| Shift | `shift()` `0x8fc24ca4` reads the byte `0x84c96230`, set by `0x8fc24cb8` | Read | |
| The main thread's loop | `0x8c0b2ec0..`: calls `0x8c0a4560("/yaffs2", 75)` (yaffs's background garbage collection, a GUESS) then sleeps 8 ms (`0x8c051478`, at `0x8c0b2ee8`) | Read + proved in the emulator | the emulator injects keys there |
| Clearing a frame | `0x8c0e4110 (frame, wait)`: fills 480 × 224 pixels of a frame with 0 through **CRC0 in fill mode** (`0x200b0000`: count +4 = 0xd200 words, fill value +0x18, CTL 0x20 then bit 0) and its DMA `0x200a1000` (2D: 28 × 16 bytes of each 512-byte column, 480 columns), then waits for the DMA's STAT to show idle; called at the start of a full redraw (`0x11a0a0cc`, timed with CYCLES into `0x080114a8`) | Read + proved in the emulator | without a model of it every screen was drawn over the last one (the tempo screen over the tape screen); the watch on one pixel showed no CPU write of 0 |
| The display's bus | the panel (`boe_239.cpp`) is written through CRC1 `0x200b1000` and the DMA `0x200a3000` towards `0x70000000` (the static memory bus), and the frame by the DMA `0x200a2000` (2D, the same 448-of-512-byte columns) from the frame at `*0x0801b804` | Read | the first MMR writes of the display driver `0x8c0dd9c0..0x8c0ddc5e` |
| Frames | the display thread toggles between the two frame pointers at `0x8401afbc` and `0x8401afc0`, sets `0x0801b804`, draws (`0x8fca6940`), flushes the cache (`0x11a09d48 (start, end, invalidate)`: FLUSH/FLUSHINV per line) and hands the frame over (`0x8c0e0bf4`) | Read | |
| Busy-wait delay | `0x11a002ec (us)`: spins on the firmware's clock (`0x8c053ab0`); `kb_request` waits out its timeout with it, and the class-D's id tries are 10 ms apart through it | Read + proved in the emulator | the emulator's profiler: 90% of the main thread's time there while request 0x33 went unanswered |
| Keyboard controller requests | 0x41 key map (the loader, at the start); 0x05 (`0x8fca5630`), 0x73 (`0x8d4e4486`), 0x4c (`0x8c0dca5e`) at the start; **0x33 every turn of the main loop** (`0x8c0dcd2e`, timeout 100 ms); what 0x33, 0x4c, 0x05, 0x73 ask is not known | Read + seen in the emulator | the emulator's log of unanswered requests with their callers |

## Found while building the capture kit (zcap, 2026-11-24; see ../unit-capture.md)

Same marks: **Read** in the owner's firmware (`bfin_sweep`, `ldr_xref`, `bfin_callers` over `research/meter/rec`), **seen in the emulator** = the firmware's own code did it in `emulator/` (not the unit).

| What | Where / value | Status | How found |
| --- | --- | --- | --- |
| **The memory the firmware takes as memory** | DDR `0x80000000..0x90000000`, L1 scratch `0x11b00000..0x11b02000`, L1 data B `0x11900000..0x11908000`, L1 data A `0x11800000..0x11808000`, L2 `0x08000000..0x0803ffff` (256 KiB), ROM `0x04000000..0x04080000` (512 KiB) | Read | the call-stack reader's address check `0x8c053cb8` (`callstack.cpp`) |
| **Data CPLB table** | `0x8491b6c0` ({address, flags} pairs, -1 at the end): L2 one 256 KiB page, ROM two 256 KiB pages (`0x04000000`, `0x04040000`), DDR four 64 MiB pages, `0x70000000` (the display's bus) 4 KiB, `0x40000000`/`0x44000000` 64 MiB, `0x38000000` 4 KiB; flags `0x109d`: valid, user read and write, supervisor write, L1 cacheable. ICPLB table `0x8491b720`. Page size field bits 16-19 = 4^n KiB | Read | installed by the start-up at `0x11a08b9c..0x11a08cb6`. **In the emulator only the first entry of each is installed** (an emulator fault in that loop) |
| L1 code as data | only with bit 16 of DMEM_CONTROL (`0x1fc00004`) set | Read | open-field's `module/build_j_boot.s` (te-boot's way) |
| DMEM_CONTROL | `0x207` on the unit (the loader's log) | Proved | bank B is all loaded by records (SRAM); bank A's records end at `0x11803000`, its upper half taken for cache |
| The SEC's sources | 0..106: the driver refuses a source above 106 (`0x8fcca130`, `0x8fcca170`); SCTL n at `0x20004800 + 8n` | Read | |
| **i2c_transfer's arguments** | `0x8c0e3684 (dev, reg, width, bytes, buffer, a5, a6, tx, a8)`: nine, six on the stack (`[FP+0x14]..[FP+0x28]` after its LINK); its first 8 bytes LINK, push, SP adjust | Read | the device `0x11` caller `0x8c0e10a8` passes (0x11, 0, width, count, buffer, 0, 1, R1, 3) |
| I2C at the start | device `0x11`: about 4,000 transfers before the first frame (from `0x8c0e10ac`), none after; the FM radio's chip (silabs) taking its patch is the likely reading | Seen in the emulator | zcap's per-kind drop count, then its compact records |
| **kb_request's answer** | the controller's message copied whole (253 bytes) into `answer`: byte 2 its type, byte 3 its payload's length, the payload from byte 4; the result is non-zero when answered | Read | open-field's loader (`build_m4_loader.cpp`) |
| **The SPI flash's metadata** | `0x8c054c58` clears 64 bytes, then `0x8c055fb4 (buffer, ?, &out, 0)`, which reads 40 bytes at flash `0xc000` through `0x8c055ce0 (dest, flash address, bytes, flag)` and checks the magic `0xdeadbabe` before it copies the fields; `0x8c055ce0` has that one caller | Read | |
| **UART receive parser** | `0x8c057a50 (uart, bytes, from)`: the new bytes are in the UART object's ring, base `[uart+0x10c]`, size `[uart+0x110]` (a power of two), from `from & (size-1)`; callers `0x11a004f6`, `0x11a009ac` (L1) and `0x8fc8b51a` | Read | |
| **The eMMC's raw partitions** | `src/disk/emmc_partition.cpp`, table at `0x84020c4c`: 16 × {name, start, length (512 KiB units), -, open byte at +16}: tape01..08.raw (1 GiB each from 4 GiB), album/side_a, side_b (64 MiB), usbdisk.img (256 MiB, the USB disk mode's FAT image), clipboard/track_1..4.raw (128 MiB), crossfades (128 MiB). open `0x8d501008 (name)` sets the open byte (asserts it was clear), close `0x8d500438`; read `0x8d500688 (partition, offset, bytes, buffer)`, aligned read `0x8d5004bc`, write `0x8d500b88`; the aligned read takes the disk lock (`0x8c0a2928`/`0x8c0a2940`, the semaphore at `0x080152b4`) and reads up to 128 sectors at a time through `0x8c060fa8 (sector, buffer, sectors)` → `0x8c0600d8`, 0 when it read, retrying for ever | Read | |
| **The tape's layout** | `tapeNN.raw` is 8,192 chunks of 128 KiB (16,384 frames of 8 bytes); `user/tapeNN_map.bin` = "MB", u16 1, 3,876 u16: track t's 969 segments of 16,384 samples from index 969 t, the chunk number, 0xffff for none. While playing, the firmware reads each track's chunk five segments ahead of the play-head, at `chunk << 17` | Read (hasis's markers reads chunks at `p << 17` too) + **seen in the emulator** with the unit's maps (every segment under a clip mapped) | zcap's partition-read records with the play-head |
| Crossfades | 512 frames (4 KiB) a padding slot at `slot << 12` in `crossfades`; `user/padding_index.json` maps a clip's padding id to its slot | Read | `0x8f00e5f0..0x8f00e8ea` |
| The PC handler | `0x8f0108d6`, reached from the MIDI-in dispatcher only when the filter `0x8d5041c0` lets the message through (a state check, not just the channel): markers' place at the dispatcher's entry sees more | Read | |


### Sound, the raw eMMC and the tapes (found with the emulator, 2026-11-24, third part)

| What | Where / value | Status | How |
| --- | --- | --- | --- |
| SPORT0 send DMA interrupt | SEC source 35, handler `0x8d4e6078` installed at `0x8d4e6274` | Read + run in the emulator | the handler clears the send DMA's STAT bit 0 and gives the audio thread's semaphore; it logs a late block beyond 2176 us = 1.5 x (64 frames at 44.1 kHz) |
| SPORT0 send buffer | one self-linked descriptor `0x11b01d5c` -> `0x119005a0`; CFG `0x04a14325`: 8-byte elements, XCNT 4 XMOD 512, YCNT 64 YMOD -1528: 8 slots of 32 bits a frame, 64 frames a block | Read + measured | slots 0/1 = codec left/right (a synth F3 comes out at 174.3 Hz, C4 at 261.4 Hz), 2/3 the same, 6/7 a mono sum, 4/5 silent |
| Raw eMMC partitions | table of 16 x 20 bytes at `0x84020c4c` (+4 start, +8 size in 512 KiB units, +0x10 open); tape N = partition N-1 at 4 GiB + (N-1) GiB, 1 GiB each | Read in the emulator's memory | `src/disk/emmc_partition.cpp`; read `0x8d5004bc` (partition, offset, len, buffer), RSI block functions `0x8c06004c`, `0x8c0600d8`, writes `0x8c060ad8`, `0x8c060b88` |
| Tape block map | `user/tapeNN_map.bin`: "MB", u16 version 1, 4 x 969 u16 block numbers (0xffff empty); a chunk = 16384 frames | Read + proved | block b = the partition's 128 KiB block **b** (byte offset b << 17; corrected 2026-11-24, it said b+1: see the row "The emulator's tapes are one block off"), L/R int32 frames |
| Piano key numbers | F3..E5 = 39 13 40 14 41 15 42 28 32 29 22 30 31 23 48 24 49 25 50 51 26 52 27 53 | 39 and 28 proved by pitch; the rest the OP-1 scan order | |
| Transport | record 33, play 34, stop 35; 36/37 move the tape on the tape screen | Proved in the emulator | |

## Found comparing the emulator with the unit's capture (2026-11-24; see ../emulator.md, "Fidelity against the unit")

Marks: **Reference** = the ADSP-BF70x Blackfin+ Programming Reference (rev 1.0); **measured on the ROM** = the boot ROM's own code (the owner's capture) run in the emulator against rom.c (`op1emu --rom-compare`, `--rom-call`); **capture** = the unit's memory at 79.8 s (`unit/capture/2026-11-24-run2`).

| What | Where / value | Status | How found |
| --- | --- | --- | --- |
| **LSETUP with an immediate count of 0** | count -1: the counter is loaded with 0xffffffff, a loop left only by a jump; 860 such loops in the image (220 run in a boot); the compiler puts a jump back to the top after the bottom, so they also work as software loops, but the CPLB install (`0x11a08be4`) has none | Reference (uimm10's encoding, LoopSetup) | the emulator read it as 0 and installed one CPLB of each kind |
| LSETUPZ / LSETUPLEZ | bits 10-11 of the second word (LOP): 01 skip the loop at a count of 0, 10 skip at a count of 0 or less (signed); also with `LC = P >> 1` | Reference | 125 + 42 loops in the image |
| **Mixed 32-bit multiply** (`R = R * R (M, T)`, `0xc331`) | not shifted left (only a signed, not mixed fraction is); the compiler divides by constants with it (records of 28 bytes: × `0x92492493`, `>>> 4`) | Reference ("MAC Operation", the (M) option) | the tape browser's crash in the emulator |
| **CPLBs on the unit** | data: L2 256 KiB, ROM 2 × 256 KiB, DDR 4 × 64 MiB (`0x0004109d`/`0x0008109d`: user read/write, supervisor write, dirty, write-back), `0x70000000` and `0x38000000` 4 KiB not cacheable, `0x40000000..0x47ffffff` 2 × 64 MiB; instructions: L2, ROM, DDR, `0x40000000..0x47ffffff` (`0x00041005`/`0x00081005`); defaults data `0xf00` (L1 open, a system miss faults), instructions `0x300`; none locked (`[0x11906208]` = `0x1fc00100` on the unit) | Read + seen in the emulator + capture (zcap could read exactly L2's first 256 KiB, the ROM, DDR) | registers: L1DM_DCTL `0x1fc00004`, DSTAT `+8`, FAULT_ADDR `+0xc`, DFLT `+0x10`, ADDR[n] `+0x100`, DATA[n] `+0x200`; the same at `0x1fc01xxx` |
| **The RTC** | one word, `0x200d1280` (ADI driver `0x8fcc9f16`): seconds 5:0, minutes 11:6, hours 16:12, days since 1970-01-01 from bit 17; local time; the firmware's reading skips 2000-12-30 and -31 (later days read two on), its setting does the same, so the unit's word is the plain count less two; ends in 2059 (15-bit days) | Read + measured in the emulator; capture (struct tm at `0x08014440` = 13:52:02 24/11/2026) | `rtc.cpp` prints `RTC: dd/mm yyyy hh:mm:ss` when the seconds are 0 |
| **Keyboard-controller request 0x33** | `UsbControl.cpp` (`0x8c0dcd2a`, every turn of the main loop): the answer at `0x0801b120`, byte 4 must be 0, byte 5 × 10 = a current in mA ("not enumerated within 3 seconds. set charger iLim %dmA") | Read | not answered in the emulator yet |
| **te-boot's copy of the firmware** | the whole `open-field-os.ldr` at `0x8a000000`, still there 80 s after the start | Capture (514 of 514 pages) | the emulator puts it there too |
| Uninitialised DDR | memory never written since power-on reads with many `0x55`/`0xaa` bytes | Capture (35,459 pages) | |
| The image's DDR map | data and bss `0x84000000..0x84d262a0`; OS heap the 20 MiB fill at `0x8c0e4234`; heap0 the 27.5 MiB fill at `0x8d518598` (the base's `heap0`); the tape cache the 12 MiB fill at `0x8f021280` (24 slots of 512 KiB); code `0x8c03c000..`, `0x8d4e4234..`, `0x8f002fac..`, `0x8fc21280..0x8fccdd38`; frames `0x88000000`, `0x8c000000` | Read (the LDR's records) + the firmware's log | |
| **Boot ROM functions, measured** | `0x04022340` 64-bit shift **left**; `0x040217d0` float **>=**; `0x0402101c` float to unsigned of the **magnitude**; `0x04021bdc` a signed value with 15 fraction bits to float (truncating); `0x0401d8e4` tan(x) of a Q31 x in radians, 0 beyond pi/4; `0x040230c4` and `0x040201c4` copy forward a byte at a time (`0x04020218` is the memmove); strncmp answers -1/0/1; an invalid float operation gives `0xffffffff`; the divide takes a denormal as (1 + m 2^-23) 2^-127 and flushes results of 2^-126 or less | Measured on the ROM | every rom.c function: 39 of 55 bit-exact on every input tried |

## Tape screen, clip store, tape cache, block map and edits (deck v20 work, 2026-11-24)

Everything learned while making deck v20 (lift/drop/slide highlight, waveforms that follow edits, FREE). OS 1.7.3. Found by reading the firmware in the owner's records (`research/meter/rec`, listings kept outside the repository) and checked in the emulator (`--watch`, `--log-call`, frames every 50 ms, shots). Confidence: **proven** (seen to behave so in the emulator, or a value checked against data), **seen** (observed, cause not read), **read** (from the code only), **inferred**. "Used by" names our packs.

### The highlight of a lift, drop or slide

| What | Where | Type, units, range | How found | Confidence | Used by |
| --- | --- | --- | --- | --- | --- |
| Highlight range start / end | `0x848d9cf0` / `0x848d9cf4` | i32 samples; -1 when none | `--watch`: the lift writes the lifted range, the drop the dropped range, each cleared about 3 ms later in the emulator | proven | deck v20 |
| Highlight track | `0x848d9cfc` | i32 track 0..3; -1 when none | the same watch | proven | deck v20 |
| Highlight on every track | `B[0x84c9fddc]` | u8 flag | read in the in-range test | read | deck v20 |
| Word written with the range | `0x848d9cf8` | i32, -1 seen | the watch (set to -1 at a drop) | seen | none |
| Set / clear functions | set `0x8fc809fc` (start, end, track from the clipboard), clear `0x8fc809cc` (all to -1) | | read; callers in `audio_clipboard.cpp`: the lift's completion sets at `0x8f00a7d2` and clears at `0x8f00a850`, more sets at `0x8f00a964`, `0x8f00b2d8`, clears at `0x8f00abd2`, `0x8f00ad30`, `0x8f00b37c` | read | |
| When it is up | from the start of a lift's (or drop's) audio copy to its end: on the unit about a second (the owner: "it takes a sec for a lift to load"), in the emulator ~3 ms | | watch + the owner's report | proven (emulator), seen (unit) | |
| Which clips are lit | a clip with stop ≤ end and start ≥ start, on the highlight track or any track when the flag is set (`0x8fc8379e`) | | read | read; deck's test checks it | deck v20 |
| Lit colour | palette word `[0x84c96ae8]` (light grey #CDD0C2, 3 bytes R, G, B) times the level: each 8-bit channel × level >> 10, then to 565 (`0x8fc83da0`) | | read + host test | read | deck v20 |
| The level's ramp | object at `0x84c9fff8`: u8 started (+0), i32 level (+4), i32 target (+8), rate up (+0xc) 0x400, rate down (+0x10) 0x400 | level 307..1024 | read; stepped by `0x8fc29068` each tape screen frame (`0x8fc84520` steps this and three other ramps: `0x84c9ffbc`, `0x84c9ffd0`, `0x84c9ffe4`) | read | deck v20 reads +4 |
| Ramp limits | high `[0x84ca0010]` = 1024, low `[0x84c9fdd8]` = 307; turns at each end (`0x8fc847c6..0x8fc848cc`) | about 1 per ms: a triangle 1024 → 307 → 1024 of about 1.4 s; a new range restarts it at 1024 going down | read | read | |
| The frame's time step | `[0x84ca000c]` (ms since the last frame, as the ramps take it) | | read | read | |

### The slide (shift + blue knob)

| What | Detail | How found | Confidence |
| --- | --- | --- | --- |
| What it does | The first turn with shift held lifts the clip under the head (`do_lift`); letting shift go drops it where it now is (`do_drop`, same track). Small turns (3 detents) moved it nowhere in the emulator; 20 detents moved it 1.4 s | emulator log lines | proven |
| Stock's look while held | the lifted clip drawn as a 3-px line in its lane's middle: #AD2008 / #FF3410 / #A52008, still (no pulse); its lane otherwise empty | frames every 50 ms | seen |
| Stock's look with shift held | an ochre line (#8C6539 above #846131, dark edges #420C00 / #4A0C00 inside a red bar) through the lanes over the loop's range | frames | seen |
| The highlight range during a slide | up only for the lift and the drop (a few ms in the emulator), not while held | watch on `0x848d9ce0..0x848d9d00` | proven |
| Where the held clip is kept | **not found**: not in the clip store's has-bits (deck saw no clip), not in the highlight range; `[0x848d9ce8]` / `[0x848d9cec]` were not written during it | negative result | proven (negative) |
| `0x8fc83e34` | draws two small triangles at the sample positions `[0x848d9ce8]` and `[0x848d9cec]` (both must be ≥ 0) in the palette's light grey × the ramp `0x84c9ffe4`; not the slide's held clip | read | read |

### Clip store and clip drawing (additions)

| What | Where | Detail | Confidence | Used by |
| --- | --- | --- | --- | --- |
| Clip store edit state | `0x8401ebe0` | not 0 while the store runs a lift, drop or slide (v19); deck v20 also scans the block map while it is not 0 | read + seen | deck v19, v20 |
| A split | makes a snapshot (the undo index moves) but changes no block | `--watch` on the map + deck's debug log | proven | deck v20 |

### Undo and redo

| What | Where | Detail | How found | Confidence |
| --- | --- | --- | --- | --- |
| Keys | hold the tape key (4), press 36 = undo, 37 = redo | key 4 down sets `B[0x84010218]`; the jump tables `0x84010540` (keys 4..20) and `0x84010584` (keys 36..47) send 36 / 37 to `0x8c0c3c6e` / `0x8c0c3d14`, which call `0x8fc231a4` (undo) / `0x8fc2324c` (redo) when the byte is set, else glide the view | read + emulator (the clips come back, UNDO / REDO in the header) | proven |
| Shift + 36 / 37 | nothing | emulator | proven (negative) |
| Snapshot index | `0x848cff90`, 0..7: each lift, drop and split moves it on; at 7 it stays (oldest dropped) | deck's debug log | proven |
| Snapshot functions | commit `0x8fc23128` (called by lift and drop), undo `0x8fc22bb4` via `0x8fc231a4`, redo `0x8fc22c14` via `0x8fc2324c`; the texts "Cannot undo: already at first snapshot" / "Cannot redo: already at latest snapshot" are `tape_snapshots.c`'s | read | read |
| Users of the index | `0x8fc22a1c`, `0x8fc22af8`, `0x8fc22c18`, `0x8fc22d90`, `0x8fc22f5a` (loads of the address) | `ldr_xref` | read |
| Shift + lift | lifts the loop's range on every track (four `do_lift` lines ~8 ms apart) | emulator | proven |

### Tape block map in memory

| What | Where | Type, units, range | How found | Confidence | Used by |
| --- | --- | --- | --- | --- | --- |
| The map | `0x84c68d88` + snapshot × 22160 + track × 1938 + chunk × 2 | u16 block number (0..8191) or 0xffff (none); tracks 0..3, chunks 0..968 (16384 frames each) | getter `0x8fc225bc (track, chunk)` reads it with the current snapshot `[0x848cff90]`; setter `0x8fc22650 (track, chunk, block)`; `--watch` showed whole copies of the map for each new snapshot and only the edited chunks changed | proven | deck v20 |
| Block bitmap | `0x84c94208` | which blocks are in use | read | read | |
| Copy-on-write | a write takes a new block ("Failed to allocate chunk for write" at `0x8fc21ea8`); a mapped block is never written | read + watch | proven |
| What an edit does to it | lift: the lifted chunks to 0xffff, the partial edge chunks (and one before, for a fade) to new blocks; drop: new blocks for the dropped chunks; split: nothing; undo / redo: the old snapshot's map | watch on the drop scenario | proven |
| The file | `user/tapeNN_map.bin`: "MB", u16 version 1, then 4 × 969 u16 | | proven |

### Tape cache (additions)

| What | Where | Detail | How found | Confidence | Used by |
| --- | --- | --- | --- | --- | --- |
| Slot data | slot i's audio at `0x8f021280 + i × 0x80000`, track t at + t × 0x20000 (16384 stereo i32 frames) | slot records' +16 (written once at start, `0x8fc213f0`) | watch | proven | deck |
| Assigning a slot | `0x8fc21506` logical chunk (+6), `0x8fc2150e` frame_pos (+12) = logical << 14, then `0x8fc21516` valid (+0) = 0, stale (+1) = 0, write_pending (+2) = 0 | watch | proven | |
| Loading it | `0x8fc217a0`: unless the open tape `0x8fc219a8` (returns `[0x848cfcec]`, -1 none) is < 0, loads tracks 0..3 with `0x8fc21bac (track, logical << 17, 0x20000, dest)`; then valid = (logical unchanged), stale = 0 (`0x8fc21834`, `0x8fc2183c`) | read + `--log-call` | proven | |
| Loading a track | `0x8fc21bac`: for each block-sized piece, the map's block; 0xffff: zeros (ROM memset); else the partition read `0x8d500688 (partition, offset = block << 17, bytes, buffer)`, synchronous | read + `--log-call` | proven | |
| Stale | `0x8fc21938` sets +1 on the slots over chunks whose audio an edit changed; they are loaded again within a few ms (emulator) | watch | proven | deck v20 never measures a stale slot |
| Which chunks are cached | at the start, around the head and the loop's end; while playing, about 5 chunks (1.8 s) ahead | log-call + deck's debug log | seen | |
| Raw partitions | tape N's partition starts at 4 GiB + (N − 1) GiB of the eMMC; block b of a tape at the partition's offset b << 17 | the emulator's RSI log: tape 6, map block 790 read at sector 19,076,608 | proven | |
| **The emulator's tapes are one block off** (fixed 2026-11-24 15:30) | `emulator/tools/make_tapes.py` wrote block b at b + 1: in the emulator a run of consecutive blocks played the chunk before, a lone block played silence. A scratch copy written at b matched the export everywhere | comparison of deck's lanes with the export; then the firmware's read path: the tape engine calls `0x8d500688 (partition, byte offset, bytes, buffer, track, segment)` with offset = map[track][segment] << 17 (94 of 94 reads), the partition read maps offset to sector as start × 1024 + offset / 512 with nothing added; with the image at b, 58 of 58 cache buffers equal the export's frames of their segment | proven (emulator, the firmware's own code) | deck (its waveforms from the tape cache) |

### Sync mode and the grid

| What | Where | Detail | How found | Confidence | Used by |
| --- | --- | --- | --- | --- | --- |
| Sync mode | `0x8490c8f4` (getter `0x8fc9e7f0`) | i32: 0 FREE, 1 BEAT MATCH; set at `0x8fc9f128`; the tempo screen's second knob steps it (down from BEAT MATCH: FREE; up: stays, no other mode without an outside clock); 2 and 4 are treated alike by `0x8fc81cdc` (other modes, not seen) | `--watch` while turning; the tempo screen's shots | proven | deck v20 |
| The tape screen's copy | its object + 0xef (u8), written each frame at `0x8fc842f6` (and `0x8fc80ba8`) | | read | read | |
| Grid ticks | drawn by `0x8fc83334` only when + 0xef is not 0: none in FREE; the ruler's tan line, the timecode and everything else stay | read + stock shots with and without FREE | proven | deck v20 |
| Grid level table | `0x848d9f24` + level × 4 (with the level `[0x848ce520]`) | read | read | deck (meter replaces it) |
| The tempo | `0x8490c8fc` float BPM; `0x8490cc91` near it | | taken | deck, meter |

### The timecode in the emulator

| What | Detail | Confidence |
| --- | --- | --- |
| Stock's timecode after an edit | read 1:00:04, 2:00:12 in the emulator where deck read 0:33:04, 1:06:12: an emulator fault in a mixed-mode (signed × unsigned) multiply that stock's `0x8fc80fb8` uses to divide by 60; still seen in the copy of `op1emu` used on 2026-11-24 afternoon. deck's timecode is right | proven (deck right, emulator wrong) |

### In detail: everything found on 2026-11-24 afternoon (emulator fidelity work; for the OS atlas)

Confidence: **proven** = seen on the unit (capture or log); **seen** = the firmware's own code did it in the emulator; **read** = disassembly (`tools/bfin_sweep.py` over `research/meter/rec`); **inferred** = from the surrounding code or names, not checked. "Packs" = which of ours (or others') use it.

**The firmware's time base (its microsecond clock)**

| What | Where | Type, units | How found, confidence | Packs |
| --- | --- | --- | --- | --- |
| Time since start | `0x8c053ab0` (reads `CYCLES`/`CYCLES2` into a 64-bit value, subtracts the 64-bit base at `0x840004b0`, shifts it left by `[0x840004b8]` through the ROM's `0x04022340`, adds an offset); `0x8c053b0c` the same then divides by the 64-bit `[0x840004bc]` (ROM `0x04020b22`); `0x8c053b84` with 400 | cycles at 400 MHz | read; the values proven in the capture's DDR: base 0, shift 0, `0x840004bc` = 400,000 (cycles a ms), `0x840004c4` = 1,000,000, `0x840004cc` and `0x840004d4` = 400,000,000, `0x840004dc` = 1,000,000,000 | none; the base reads CYCLES itself |
| Log verbosity | `[0x11802ff4]` (word): log calls of `rtc.cpp` and `UsbControl.cpp` are skipped when it is below 3 | 0..? | read (`CC = R0 < 3` before the log call, twice); inferred to be the global log level | none |

**The real-time clock (`blackfin-common/bf_common/rtc.cpp`, ADI's RTC driver)**

| What | Where | Type, units | How found, confidence | Packs |
| --- | --- | --- | --- | --- |
| RTC0 clock register | `0x200d1280` (32-bit) | seconds 5:0, minutes 11:6, hours 16:12, days 31:17 (15 bits: the clock ends in 2059) | read (`0x8fcc9f42` loads it; `0x8fcc9e26` unpacks with EXTRACT 6@0, 6@6, 5@12 and `>> 17`) + seen (setting it moves the logged date) | none |
| Other RTC0 registers the driver opens with | `0x200d128c` (read), `0x200d1288` (written 1), `0x200d1298` (read, written 0), from `0x8fcc98xx`/`0x8fcc99e2` | | seen (the emulator's first-access log) | none |
| Driver "get date" | `0x8fcc9f16 (struct tm *)`: answers 4 when not opened (`B[0x8491c26c]` = 0), 9 for a null pointer, 0 when done | | read | none |
| Days to a date | the base date `0x8491c270` = 1970, `0x8491c274` = 1, `0x8491c278` = 1 (image and unit), its day number from `0x8fcc9ac6` plus the register's days; **2000-12-30 and -31 are skipped** (the next day after 2000-12-29 reads 2001-01-01; every later day two on) | | seen (set word, logged date; the same with the ROM's code and rom.c) | none |
| Read into the shared struct | `0x8c0559c0`: `0x8fcc9f16` into the `struct tm` at **`0x08014440`** (L2), then `mktime` (`0x8fcc5430`) into the `time_t` at **`0x0801443c`** | tm: sec, min, hour, mday, mon (0..11), year − 1900, wday, yday, isdst | read; proven in the capture (13:52:02 24/11/2026, `time_t` 1,795,528,322 = that local time read as UTC) | none |
| The minute's log line | `0x8c055564 (struct tm *)` prints `RTC: dd/mm yyyy hh:mm:ss` (rtc.cpp:138) when the verbosity allows; called at `0x8c055c0c` when `tm_sec` is 0, and at start | | read + proven (the unit's log every minute) | none |
| Start | `0x8c0559f4`: when `B[0x84000a14]` is 0, opens the driver (`0x8fcc99be`); on failure logs "RTC initialisation failed" (rtc.cpp:101) and sets a default date (`tm_year` 118, 2018) through `0x8fcc5430` | | read | none |
| The unit's clock | keeps local time | | proven (13:51 on this Mac's clock, Pacific) | |
| Looked for, not there | the RTC is not in the blocks `0x20043000` (written at `0x8c0e257e..0x8c0e25c4`: words at +0x08, +0x0c, +0x14, +0x60..+0x70) or `0x2005d000` (`0x8c0dd78c`: +0x0c, +0x10, +0x14); their purpose not known | | seen | |

**The keyboard controller's request 0x33 (`src/bf/UsbControl.cpp`)**

| What | Where | Type, units | How found, confidence | Packs |
| --- | --- | --- | --- | --- |
| The request | from the main loop, `0x8c0dcd2a` and `0x8c0dcdaa`: `kb_request (0x8497d844, 0x33, 0, 0, 0x0801b120, 100 ms)` | | read; seen (sent about every 130 ms) | none |
| Its answer | at **`0x0801b120`** (L2): byte 4 a status (must be 0), byte 5 a current in 10 mA steps (× 10 = mA) | | read | none |
| Its use | under 500 mA (`0x1f4`) and verbosity 3: logs "not enumerated within 3 seconds. set charger iLim %dmA" with 1000 (UsbControl.cpp:222); a second path keeps the highest current seen and sends it back divided by 10 (× `0xcccccccd`, `>> 3`) into `B[0x0801b125]` with a 2-byte request: the charger's input current limit while USB enumerates | | read | none |
| A timer | `0x0801b110` +8 / +0xc compared with 3000 (ms) through `0x8fca8374` | ms | read; inferred "3 seconds since USB connect" | none |

**CPLBs (memory protection) at start-up**

| What | Where | How found, confidence | Packs |
| --- | --- | --- | --- |
| The installer | `0x11a08b80 (flags)`: bit 5 the data table `0x8491b6c0`, bit 4 the instruction table `0x8491b720`; bit 1 of the flags picks which cache bits are kept in DATA (`& ~0x2000` or `& ~0x7000`); first `0x11a08d18` with the table and `0x1004`; all 16 DATA cleared; two passes, locked entries (DATA bit 1) first, 16 at most (more: an error path at `0x11a08c14`); after the first pass the next ADDR register's address goes to `[0x11906208]` and `[0x1190620c]` (`0x1fc00100` on the unit and in the emulator: no locked entry) | read + seen + proven (the L1 word) | zcap reads the CPLB registers (it reads only covered memory) |
| Tables | `{address, data}` words, `-1` at the end; the contents above ("Found comparing...") | read + seen | |
| Defaults | `0x1fc00010` ← `0xf00` at `0x11a0012c`; `0x1fc01010` ← `0x300` at `0x11a00134` | seen | |
| Control | `IMEM_CONTROL` read and written 1 at `0x11a08f34`/`0x11a08f3a`, `DMEM_CONTROL` at `0x11a08f46`/`0x11a08f4c`; later `0x207` (bit 1: CPLBs on) | seen + proven (the loader logs `control 0x00000207` on the unit) | the loader reads DMEM_CONTROL |

**The tape browser (shift + tape), where the emulator's multiply fault showed**

| What | Where | How found, confidence | Packs |
| --- | --- | --- | --- |
| Its controller | `tape_browser_controller.cpp`, `0x8c0d7490`..`0x8c0d76a8`; a vector of 28-byte records, its length `(end − begin) / 28` by `R = R * R (M, T)` with `0x92492493` then `>>> 4` (`0x8c0d73de`, `0x8c0d74c2`) | read + seen | none |
| Allocation | `operator new` `0x8d4e63bc` → `op1_heap_malloc` `0x8d4e42a4` (`op1_heap_bf.cpp:41` "op1_heap_malloc error"); free `0x8d4e43d6` | seen (call stacks) | none |
| What it shows | STUDIO 4-TRACK, the tape's length (DUR 6 MIN), TYPE 4-TRACK / STUDIO, REELS: the tapes by their labels from `user/tape_index.json`, the current one marked; NAME, LOAD, NEW, DELETE | seen | none |

**The DDR layout, from the image's records and the unit's memory**

| Range | What | How found, confidence |
| --- | --- | --- |
| `0x80000000..0x84000000` | below the image: the base's and packs' working memory (on the unit at the capture: deck 899,540 bytes at `0x800dd3c0`, zcap at `0x801ba000`, porta 4,416 at `0x80e04ff8`, beignet's master block 1,408 at `0x80e06148`), the rest unused | proven (the unit's log) |
| `0x84000000..0x840b0bec` | the image's data | read (LDR records) |
| `0x840b0bec..0x848c3eec` | bss, 8 MiB | read |
| `0x848c3eec..0x8491c7d4`, `0x8491c7d4..0x84d262a0` | data and bss; bss 4 MiB | read |
| `0x88000000`, `0x8c000000` | the two frames, 240 KiB each | known before; proven (the capture's frame `0x8c000000`) |
| **`0x8a000000..0x8a202000`** | **te-boot's copy of the whole firmware file**, left by the bootloader | proven (514 of 514 pages equal to `open-field-os.ldr`) |
| `0x8c03c000..0x8c0e4234`, `0x8d4e4234..0x8d518598`, `0x8f002fac..0x8f021280`, `0x8fc21280..0x8fccdd38` | code | read |
| `0x8c0e4234..0x8d4e4234` | the OS heap (20 MiB fill; 18,432 KiB in use by its allocator, state at `0x8c0e4240`) | read + the base's log |
| `0x8d518598..0x8f002fac` | heap0 (27.5 MiB fill; the base's `heap0`) | read + the base's log |
| `0x8f021280..0x8fc21280` | the tape cache (12 MiB: 24 slots of 512 KiB = 4 tracks × 128 KiB, cleared by 128 KiB memsets from `0x8fc21c62`) | read + seen |
| Never written since power-on | reads with many `0x55` and `0xaa` bytes (15 to 25 % of a page) | proven (35,459 pages) |

**The unit's state at the capture (2026-11-24 13:52, 79.8 s after its start)**: tape 7 at 3:58:07, 76.1 BPM, SPD +8, stopped, on the tape screen (deck 17's); beignet as the master effect; meter 8, zcap 2, no zprobe; aud 16.7 % (8.6 s); OS heap 4,480 KiB free at its top, top chunk `0x8ce84198`; heap0 18,412 KiB free. Proven (shot and log).

**Boot ROM functions (measured against the ROM's own code; for the next person writing HLE)**: see the table above and research/emulator.md, "Fidelity against the unit"; each rule is in `emulator/src/rom.c` next to its function. Not yet named: `0x040204ec` (one call in yaffs), `0x04020860` (the audio driver); with `--rom` they run.

**Negative results**: no firmware variable for the volume knob was looked for (the owner: an analog pot after the firmware); the keyboard controller's requests 0x05, 0x73, 0x4c (start-up) not read yet; the libm functions' algorithms not read (their results differ from correctly rounded ones by up to 3 ulp; sin and cos reduce their argument differently past a few hundred radians); integer division by 0 gives the ROM routine's own leftovers (e.g. 0x12345678 / 0 = 0x16e5d4c3).

## Tempo, sync modes and the beat grid (loop-to-tempo research, 2026-11-24; ../loop-to-tempo.md)

Marks: **read** = read in the owner's firmware (`tools/bfin_sweep.py`, `ldr_xref.py`, `bfin_callers.py` over `research/meter/rec`, and a scanner of every 8-byte absolute form, `py/xr.py` in the session's scratch folder: `ldr_xref` misses the `D800` absolute loads and stores); **seen** = in the emulator (`--log-call`, `--watch`, shots; the owner's disk, tapes 4 and 6); never on the unit. Packs using each: deck v20 reads `0x8490c8fc` and `0x8490c8f4`; meter reads none of these (its places are in the metronome and grid code).

### The tempo state (`tempo.cpp`)

| What | Where | Type, units, range | How found | Status |
| --- | --- | --- | --- | --- |
| **Sync mode** | **`0x8490c8f4`** (word); getter `0x8fc9e7f0` (27 callers) | **0 FREE, 1 BEAT MATCH, 2 MIDI SYNC, 3 PO SYNC, 4 PO SYNC with the link red** (the incoming clock drives the tape) | read; seen (`--watch` and shots of TE's page: tape 6 loads 1; the 2nd encoder steps 0..4; `unit/compare/loop-to-tempo/`) | seen |
| A flag set with the mode | `B[0x8490c8f8]` | set to 1 by the mode setter; read by `0x8fc9e818` (modes 2/4) and `0x8fc9efa8` (the external-clock/tap state machine) | read | read |
| **Song tempo** | **`0x8490c8fc`** (float BPM); getter `0x8fc9e804` (12 callers) | 40.0 ..220.0 (asserted: `tempo.cpp:384 bpm >= 40.f && bpm <= 220.f`, text `0x8490c950`) | read; seen (tape 6: 173.7 written as 173.70183) | seen |
| Option of modes 3/4 | `0x8490c918` (word 0..1), setter `0x8fc9e754`, getter `0x8fc9e7dc` | index into `{12, 6}` at `0x8490c924` (MIDI clocks per sync pulse: 8ths or 16ths); the tempo controller's index 5 sets it in modes 3/4 only | read | read |
| **Tempo setter** | **`0x8fc9f07c (bpm float, round)`** | refuses (asserts) outside 40..220; when the mode is not 0 and `round` is set, rounds so that a 4/4 bar is an **even whole number of samples**: bpm = 10584000 / (2 × round(10584000 / bpm / 2)) (`0x8fc9e766`); stores, then applies (`0x8fc9ebd0`). Callers pass `round` = (the tape's `version` word `[0x848ce52c]` > 0) | read; seen (173.7 → 173.70183; 148.90712 → 148.90683, a bar of 71,078 samples) | seen |
| **Mode setter** | **`0x8fc9f114 (mode)`** | stores the mode, sets `B[0x8490c8f8]`, applies the tempo, then `B[0x84be1971]` = mode ∈ {3, 4} (`0x8f00ec98`) and `B[0x84c6221c]` = mode ∈ {2, 4} (`0x8f01e584`). It does not touch the tape speed | read; seen | seen |
| Apply | `0x8fc9ebd0` | metronome beat length (`0x8f00f350`), the 96-ppq tick length `[0x84d20e80]` (from 2646000 / (96 × bpm)), the metronome's phase increment `[0x84be1974]` = int(bpm × 1662149.125) (= bpm × 2^42 / 2646000) | read | read |

### The tempo screen's controller (TE's BPM page; singleton `0x849a8bd8`, vtable `0x840106fc`, knob method `0x8c0c5444 (ctrl, index, turn)`, table `0x84010724`)

| Index | Handler | Value object | What it does |
| --- | --- | --- | --- |
| 0 (1st, blue) | `0x8c0c5470` | ctrl+0x08: 40..220, step 1 | the song tempo in whole BPM (`0x8fc9f07c (value, version > 0)`), and ctrl+0x88 = value × 10 |
| 1 (2nd encoder) | `0x8c0c54f0` | ctrl+0x28: 0..4, **4 detents a mode** (raw = mode × 4; mode = raw / 4, so the first detent down from a fresh state already changes it) | `0x8fc9eb40` (clears the tap/external state at `0x84d20f8c`), then the mode setter `0x8fc9f114` |
| 2 (3rd, grey) | `0x8c0c5530` | none | the tape speed: `0x8d50ff34 (0, turn)` then apply; in modes 2/4 only while `0x8f01fac0` answers 0 |
| 3 (4th, orange) | `0x8c0c5574` | ctrl+0x68 | the metronome level (above) |
| 4 = shift + blue | `0x8c0c55b0` | ctrl+0x88: 400..2200 | the song tempo in tenths (bpm = value / 10). Seen: shift + blue +1 gave 173.7 → 173.8 → 173.9; blue alone then gave 174.0 |
| 5 = shift + 2nd | `0x8c0c5628` | ctrl+0x48: 0..1 | modes 3/4 only: the option `0x8490c918`. Seen: index 5 with shift held; nothing in BEAT MATCH |

- Value objects: `0x8c0b6720` makes one, `0x8c0b67c8 (obj, turn)` moves it, **`0x8c0b6900 (obj, value)` sets it** (raw = value × divisor, asserts min..max, then a redraw request). `0x8c0c5028 (ctrl)` sets the two tempo objects from the current tempo; `0x8c0c5130` sets them all from a tape's values and applies (`0x8c0c5090`). A pack that sets the tempo or mode through the setters must also set these objects, or the next turn on TE's page starts from the old value. Read; the calls seen working in the emulator (loop-to-tempo prototype).
- PLAY BPM on the page = song × the tape's speed ratio when the mode is not 0 (`0x8fc37462`, the ratio from `0x8fc9f15c` kept at `0x84c977f8`), = song in FREE. Seen: tape 6 at 173.7 and SPD −2: BEAT MATCH shows PLAY BPM 154.8, FREE 173.7.

### What the modes change (read, unless marked)

| Consumer | FREE (0) | not 0 | Where |
| --- | --- | --- | --- |
| Tape screen grid | not drawn | drawn | `[screen+0xef]` = mode ≠ 0 (`0x8fc842ee`), tested at `0x8fc83346`. deck v20 mirrors it |
| Tempo rounding | none | bar = even samples | `0x8fc9f0d2` |
| Next bar / snap after undo | no bar line | bar line | `0x8c0c2c6c`, `0x8c0c2e16` (research/meter/report.md 1b, 1c) |
| MIDI start/SPP at play | — | modes 1, 3 send SPP and start/continue | `0x8fc97f78..0x8fc98018` |
| Tape speed source | varispeed | modes 2, 4: an external rate `[0x11905a5c]` (Q27) while `B[0x84c6221c]`; else varispeed | `0x8f01fca8` |
| Sync pulses (PO) | — | modes 3, 4: a counter wrapping at `{12, 6}[option]` MIDI clocks | `0x8fc97f88..0x8fc97fb6` |
| Metronome | **the same code**: beats from the tape position while it plays, in every mode | | `0x8f00f148` is called from the audio loop (`0x11a030d4`) unconditionally |

Modes 2..4 on the page: MIDI SYNC (link red, middle empty in the emulator), PO SYNC (the pocket operator picture, link ochre), PO SYNC with the link red (seen). tempo.svg's groups: `beatmatch`, `po`, `posync`, `syncmatch`, `ext`, `free`, `tap`.

- **Tap tempo** (the metronome key on the tempo page): the controller's key method `0x8c0c4ef4` sends key 1 to `0x8c0c4e04` (tap state at `0x84d20f8c`, `0x8fc9eb70`, `0x8fc9ea80`) **only while the tape speed ratio is exactly 1.0 (`0x8f01fba4`) and the mode is not 2 or 4**; keys 36/37 there set the external-clock state (`0x8490c90c..0x8490c914`) in modes 2/4. Read.

### The tape speed (varispeed)

- `W[0x84c62228]`: semitones × 1024, **rest value 512** (the middle of step 0); the firmware uses only **whole semitones**: ratio = table `0x848cdcf8`[(W >> 10) + 24] / 2^27, 37 entries (−24..+12) (`0x8f01fba4`, asserts the range). Read; seen (tape 6: −1737 → −2 semitones → PLAY BPM 173.7 × 0.891 = 154.8; tape 4: 10062 → +9, the beat of 17,769.5 tape samples took 0.2395 s, 17769.5 / 44100 / 2^(9/12) = 0.2396).
- Step: `0x8d50ff34 (which 0, turn)` (writes the word, then the play rate `[0x11905a58]` while playing or recording). Readers: `0x8c0c3844`, `0x8fc84138` (tape screen), `0x8f01fba8`/`0x8f01fc18`.
- **The tape file has no speed member**: save mod adds `save_mod.tape_speed` (the word as is). The tempo never changes the speed and the speed never changes the song tempo, in any mode (read: no writer of the word in the tempo code).

### The beat grid has no origin: beat 1 is tape position 0 everywhere

| Consumer | How it finds beats / bars | Where | Status |
| --- | --- | --- | --- |
| **Metronome beat number** | n = ceil(pos / L), pos = playhead `[0x11905a18]` >> 6 (read at **`0x8f00ef6a`**), L = `[0x84be1978]` / 16384 (samples a beat, Q14, = 2646000 / bpm); answers −1 unless n changed since the last block (last pos `0x848c7204`). Accent: n mod 4 = 1 (meter's M1). So bar lines at 0, 4L, 8L … | `0x8f00ef54`, one caller `0x8f00f1ec` | read; seen (tape 4 at 148.90683: accents at 639,702 = 9 bars, detected 84 samples later) |
| Metronome phase (the BPM page's arm) | at play start: phase `[0x84be197c]` = fmod(pos, L) × 16384 (pos read at **`0x8f00f070`**); then advanced by `[0x11905a14] >>> 7` a block | `0x8f00f02c`, `0x8f00f0ac` (from L1 `0x11a05682`) | read |
| Click timing | once per 64-sample block: a click can be up to 64 × speed samples late (1.45 ms of output) | `0x8f00f148` | read; seen (detected 50..110 tape samples after the line at +9 semitones) |
| **Tape screen grid** | ticks at t = k × s seconds, k = 0, 1, 2 … (s = 240 / (bpm × N), N = ticks a bar); every N-th a bar tick; drawn until x ≥ 480. The first k is max(0, −int(loop_in s / s)), always 0 | `0x8fc83334` (k made a float at **`0x8fc833d0`**) | read |
| Next / previous bar | walks k × step from 0 until past the playhead, then moves the head (and sends SPP) | `0x8c0c2340`, `0x8c0c29a4` (step `0x8fc9f16c`) | read |
| Snap, next clip edge or bar, drop snap | multiples of the step from 0 | `0x8c0c2e04`, `0x8c0c2b7c`, `0x8f00aa7c` | read (report 1b, 1c) |
| **MIDI SPP out** | round(pos × 16 × bpm / 10584000) sixteenths; **with the setting `spp_from_loop` (byte `0x84013474`) on and pos ≥ loop_in, pos − loop_in** | `0x8fc92178..0x8fc921fa`, also at play start `0x8fc97fe4` | read |
| MIDI SPP in (modes 2/4) | clocks = SPP × 6, plus loop_in / (samples a clock) when `spp_from_loop` is on | `0x8fc91900` → `0x8fc9ec44` | read |
| MIDI clock and sequencer ticks | a free-running 96-ppq accumulator `[0x84d1ccf4]` (ticks of `[0x84d20e80]` samples), counters `0x8490c900` (÷4: a MIDI clock), `0x8490c908` (÷48), `0x8490c904` (sync pulses); they tick with the tape stopped (seen) and are not set from the tape position | `0x8fc97d9c..0x8fc98018` | read; seen |

So no tape file, setting or variable holds a grid origin; the only offset in the firmware is `spp_from_loop`, and it applies to MIDI song position only. **Negative result**: searched every absolute reference to the playhead word and the loop words and every reader of the tempo; no other offset.

### What a tape keeps (`user/tapeNN.json`; save code `0x8c0c1bf0..0x8c0c1d50`, key names at `0x8401026c..0x84010360`)

| Member | From | Notes |
| --- | --- | --- |
| `temposyncout` | **the sync mode** `[0x8490c8f4]` (despite its name) | all of the owner's tapes: 1 (BEAT MATCH) |
| `temposynctype` | the option `[0x8490c918]` | all 0 |
| `tempobpmdecimal` | int(bpm × 10 + 0.5) | so a tape keeps the tempo to 0.1 BPM: a fitted 148.90683 comes back as 148.9 (then rounded again in BEAT MATCH) |
| `tempometronomelevel`, `tempometronometype` | the level word / 32768 × 64 (a float, 0..64; a knob step is 511/512 of 1), sound 0/1 | seen once in the emulator: tape 4's 4.990 was written back as 3.992 after one load and save with no level change (the load seems to drop the fraction, so the level falls a step a cycle): check on the unit |
| `version` | `[0x848ce52c]` | also the `round` flag of the tempo setter |
| `loop`, `loop_in`, `loop_out`, `pos`, `track` | | samples |

Not kept: the tape speed (save mod keeps it), any grid origin, the grid level. Seen: after the loop-to-tempo fit the emulator wrote tape 4's file with `tempobpmdecimal` 1489 and `temposyncout` 1 (on stop). The unit-wide `op1.json` has `tempobpm`, `tempobpmdecimal`, `temposyncout` (4 on the owner's unit; what it is used for was not read) and `tempometronomelevel` under `knobs`.

### A grid origin, as places (loop-to-tempo prototype; ../loop-to-tempo.md)

| Place | Address, sum | Thread | What stands there (our words) | Status |
| --- | --- | --- | --- | --- |
| P1 | `0x8f00ef6a`, `0x5075df6d` | audio | the metronome's new-beat search: the load of the play-head into R1 (R2 and CC written behind it) | sum and targets checked; **seen as an emulator hook**: play-head + shift put the accent on tape 4's loop start at every wrap |
| P2 | `0x8f00f070`, `0x496eee2c` | audio | the metronome's phase set at play start: the load of the play-head into R0 | sum and targets checked; hooked in the emulator |
| G3 | `0x8fc833d0`, `0x70ccca87` | display | the tape screen's grid: the call that makes the tick's number a float | sum and targets checked; **seen as a hook**: k − shift / (44100 s) put the bar ticks on the loop-start mark to the pixel |

None overlaps meter's places or any of 1,621 places in the 55 profiles of this folder. Stock seen in the same run: with a loop that is not a whole number of beats, the metronome fires an extra click at every wrap (beat number changed), 23 ms after the last one on tape 4.

## From the OG port study (og-port, 2026-11-24): the Field and the OG OP-1's R246

Compared with TE's own OG firmware R246 (`og-port/fw/op1_246.op1`, from https://teenage.engineering/_software/op-1/op1_246.op1, SHA-256 `c5315218…13a9`, the hash op1r asks for). OG-only facts are in og-port's write-up. Marks as above. Lists of both firmwares' strings are in `og-port/scan/` (outside every repository).

### Lineage: 1.7.3 is R246's code base, moved to a new core and RTOS

| What | Detail | How found | Confidence |
| --- | --- | --- | --- |
| Shared source files | 144 source files named in assertion texts are in both (R246 names 255, 1.7.3 names 289): `VoiceCtl.cpp`, `Adsr.cpp`, `PlayerManager.cpp`, `TapeController.cpp`, `TapeScreen.cpp`, `TempoScreen.cpp`, `metronome.cpp`, `tape_c.cpp`, `audio_clipboard.cpp`, `Clips.cpp`, `fx_types.cpp`, `instr_types.cpp`, `KeyHandler.cpp`, `Screen.cpp`, `Raster.cpp`, `svg_loader.cpp`, `Font.cpp`, the engines `dsynth.cpp`, `Fm.cpp`, `DrWave.cpp`, `Cls.cpp`, `Dssd.cpp`, `St.cpp`, `Pd.cpp`, `Ptch.cpp`, `Slump.cpp`, `Pls.cpp`, `T10.cpp`, the libraries jsoncpp, Box2D, yaffs2, db2, rapidxml, agg | `og-port/tools/ldr_strings.py` over both LDRs | read |
| Identical strings | 735 distinct strings of 5+ printable characters are in both | the same | read |
| R246 only | VDK (the file `OP1_vdk.ldr`, `OP_Main.cpp`), sqlite's own files, `Iter.cpp`, `Mmmf.cpp`, `LanderScreen.cpp`, `BodeAudioEngine.cpp`, `nand.cpp`, `fat_manager.cpp` | the same | read |
| 1.7.3 only | FreeRTOS (`bos-freertos.c`, `heap_4.c`, `queue.c`, `port.c`), eMMC (`emmc_partition.cpp`, `tape_chunks.cpp`), MTP, BLE and iAP2, `CS43131.cpp`, `Vocoder.cpp`, `DnaScreen.cpp`, `EqScreen.cpp`, `TapeSimulator.cpp`, `fract_test.cpp`, paths under `../src/dsp`, `../src/gui/screens`, `../blackfin-common` | the same | read |
| **The metronome is R246's, moved** | R246's level setter `0x019de670` (asserts `level >= 0 && level <= 32768`, `metronome.cpp:115`) works out k = level × 80, the coefficient level × 655 + 163 and N = 100 − k, and stores them in its state at `0x01AADABC`. 1.7.3 asserts the same text at `metronome.cpp:211` (setter `0x8f00f284`) and does the same arithmetic with the same constants at sound 1's click start (`0x8f00ed24`..`0x8f00ed4c`, places M3/M4 above). Same algorithm, other place in the code, other compiler | R246: `bfin-elf-objdump` over its record `463_019da6c4`; 1.7.3: the meter work above | read |
| Screens | 49 of R246's 61 `content/display` pictures have a 1.7.3 picture of the same name (tape, tempo, mixer, dsynth, fm, cls, pd, st, eq, master, tombola, …). R246's `iter.svg` and `mmmf.svg` (its hidden iter engine and filter effect, which every op1r / kennel engine and effect rides) are not on the Field | file lists | read |
| What it means for a firmware patch of R246 | each hook can be found again in 1.7.3 by its assertion text, its source file and its constants, but no address, offset or byte pattern carries over: VDK → FreeRTOS, BF52x → BF70x memory map, another compiler | the above | inferred |

### The Field and OG plugins (proven off the unit, og-port's prototype)

| What | Detail | How found | Confidence |
| --- | --- | --- | --- |
| Level 9's block is the OG engine's | 128 frames at 88,200 Hz, 6 voices, the unit's envelope and velocity after the render, a phase step of 2^32 a cycle: the same as R246's iter-slot engines (op1r `op1_engine_t`, Opus `struct opus_engine`). OG int16 → Q1.31 by `<< 16` | the headers; og-port's host test | proven (host) |
| Level 8's block is the OG effect's | 64 frames at 44.1 kHz; OG FX are mono at the synth and drum (their bus is mono), stereo only on the master | the headers | read |
| OG plugin source runs unchanged on the Field's ABI | op1r's fmbell, supersaw (engines), tape, stutter, reverb (effects), their C compiled as C++ with the packs' flags (bf707) against a copy of the op1r SDK whose R246 addresses point at a shim: outputs bit for bit the same as op1r's own host build (55,296 samples, 0 differ; a broken pitch fails 20,017) and the same in GDB's Blackfin simulator as on the Mac (CRCs) | `og-port/tests/host_compare.py`, `sim_check.py` | proven (host, simulator); not on the unit |
| The OG's addresses are not on the Field | R246 plugin code uses `0xFF80xxxx` (BF52x L1), `0xFFB0xxxx` (scratchpad), `0x01xxxxxx` (the OG's SDRAM) as immediates (kennel's format doc: "no relocation"); the Field maps none of them (L1 `0x118…`–`0x11b…`, L2 `0x08…`, DDR `0x8…`) | emulator/src/emu.c; kennel `docs/plugin-format.md` | read: an unchanged OG binary faults on the Field |
| DDR is executable | the instruction CPLBs I3–I6 cover `0x80000000`..`0x8fffffff` (above), so code copied into working memory can run, after a data-cache flush and an instruction-cache invalidate of its lines | the CPLB table | inferred (not tried) |
| **OG plugins run under the Field's firmware and base** | `ogport.pack` (op1r's fmbell and supersaw as level 9 engines; tape, stutter, reverb as level 8 effects on delay, grid, spring; 13,060 bytes): placed, joined (3 names), listed (effects entries 17–19, engines 33–34); `synth 1 rides 'fmbell'`: 5,951 renders, 9,083 cycles at most, 7,745 on average, 0 over; `synth 3 rides 'tape'`: 2,996 calls, 45,744 at most, 44,122 on average, 0 over. The output (SPORT0 slots 0/1) has the played notes at their pitches: 440.0 Hz, 262.0 Hz, then a chord at 220.0 Hz strongest | og-port's copy of the emulator (`og-port/emu/`, runs `engine1`, `fx3`), the unit's image and disk | seen in the emulator; not on the unit |
| An OG effect picked from TE's own list | shift + T3 on synth 1, the blue knob: TE's effect list shows the packs' effects among its own, by name (AMP, CWO, DELAY, FAZER, GRID, MOTHER, NITRO, PHONE, PORTA, PUNCH, REVERB, SPRING, STUTTER, TAPE, …), **4 turn steps an entry**; each entry passed is picked at once (`effect: synth 1 rides 'porta'`, then `… rides nothing now: another effect was picked`). 32 steps from MOTHER: `synth 1 rides 'tape'`; fx train then also runs it as its wagon k1 (`chain synth: … k0 spring on | k1 tape on 44861/46189`), i.e. hosted through level 8's list. The output after a 150 ms note: discrete repeats every 0.18–0.19 s decaying over ~4 s | og-port emulator runs `walk`, `tape5` (shots in `runs/walk/out/shots`) | seen in the emulator; the repeats read as the echo (inferred: fx train's spring is in the same chain) |
| The base keeps only `.sounds` entries it wrote | entries added by hand to `user/pf/.sounds` (another slot's effect or engine) are dropped at the start: `keeps: … 2 let go: their sound changed`; changing the values of an entry the base wrote, and that slot's `fx_type`, is kept | the emulator runs `fx2`, `fx3` | seen in the emulator (the check itself not read) |

**The tape engine's reads (2026-11-24, for os/tape.md)**: `0x8d500688 (partition, byte offset, bytes, buffer, track, segment, ...)`, called from `0x8fc21c96` (the tape cache's filler) with partition = tape − 1, offset = map[track][segment] << 17, 128 KiB, the buffer = the cache slot's data + track × 128 KiB (e.g. `0x8f621280`, `0x8f641280`, `0x8f681280` for tracks 0, 1, 3 of one slot); a partition entry at `0x84020c4c + 20 × partition` (+4 start, +8 size, both in 512 KiB units; +0x10 open); the offset and length are checked against the size (`<< 19`); an unaligned head or tail goes through a 4 KiB bounce buffer at `0x08023ae0` (L2); the sectors, start × 1024 + offset / 512, go to the RSI driver (`0x8c060fa8`, which calls the block reads `0x8c06004c`/`0x8c0600d8`). Seen in the emulator (proven by the audio landing right); read.

## Recording with the loop on, the order of an edit's steps, and reading the tape (deck v21 work, 2026-11-24)

Found with the stable emulator (multiply, CPLB and tape-block layout fixed) on the owner's tape 6, loop set to 20..26 s in a scratch copy of its `tape06.json`; firmware read with the tools; listings outside the repository.

### The take while recording

| Address / file | Name | What it is and does | Type, units, range | How found | Conf. | Used by |
| --- | --- | --- | --- | --- | --- | --- |
| `0x84c9fe58` | the tape screen's object | `this` of the tape screen's draw and of its clip drawing `0x8fc836a8` (called from `0x8fc847bc`) | object | `--log-call 0x8fc836a8` (R0 every frame) | seen | deck v21 (fields below) |
| `0x84c9fecf` | recording (object + 0x77) | 1 while a take is recorded (written every block), 0 otherwise | u8 | `--watch 0x84c9fec0:0x84c9fee0` while recording | seen | deck v21 |
| `0x84c9fed4` / `0x84c9fed8` | the take's span (object + 0x7c / + 0x80) | first and last sample recorded; written by the tape engine at `0x8f01e4c0` / `0x8f01e4c4` every block; the start only falls and the end only rises: **at a loop's wrap the head goes back to the loop's in and the span becomes the whole loop** (1005855..1146455 before the wrap, 882000..1146599 after it, the loop being 882000..1146600) | i32 samples | the same watch | seen | deck v21 |
| `0x8fc836c6..0x8fc836de` | stock's take test | the take is drawn only when the recording byte is set and start < end; it is drawn red over the selected track's lane from start to end, the clips under it cut around it (`0x8fc83958`, `0x8d4ed84a`) | | read | read | deck |
| - | stock's look at a wrap | the view jumps to the loop's in with the head; the take shows from the loop's in to its end (the pass before stays shown, the part not yet recorded again too); no flicker, no frame without the take | | frames every 50 ms | seen | deck v21 mirrors it |
| - | deck v20 at a wrap (the bug) | deck kept its own take as [where recording began, the head], moving its start down when the head went back: after a wrap only [loop in, head] was red and what the pass before had recorded vanished (TE has no clip there until recording stops) | | frames | seen | fixed in v21 |

### The order of a lift's and a drop's steps (why a drop could turn silent on the unit)

Seen with `--log-call` on the map setter `0x8fc22650`, the stale marker `0x8fc218f8`, the highlight's set `0x8fc809fc` / clear `0x8fc809cc`, the partition read `0x8d500688` and write `0x8d500b88`:

1. the highlight is set (`0x8f00a7d6` for a lift, `0x8f00a968` for a drop);
2. chunk after chunk: the tape's block read (128 KiB), written to the clipboard partition (partition 11; a lift) or to a new tape block (a drop), then the map entry set (a lift: 0xffff; a drop: the new block; the edges' chunks first, through a 4 KiB bounce for the fade);
3. **only then** the cache slots over the whole range are marked stale, once (`0x8fc218f8 (start, end)` from `0x8f020cce` / `0x8f02115e`: a slot whose frame_pos..+16384 meets the range and whose dirty word is 0);
4. the highlight is cleared (`0x8f00a854` / `0x8f00abd6`).

On the unit step 2 takes about a second (28 chunks × 256 KiB of eMMC traffic). Meanwhile the map already names the new blocks while the cache still holds the old audio, not yet stale: a slot measured then gives the old audio under the new block, which nothing corrects. deck v20 did that (the owner: parts that showed while lifted went silent when dropped); v21 measures nothing while the highlight is up or the clip store busy, nor for half a second after. In the emulator the whole of it fits between two frames, so the race cannot be seen there; the order is the firmware's.

| Address | Name | What | Conf. |
| --- | --- | --- | --- |
| `0x8fc218f8` | mark stale | (start frame, end frame): every cache slot whose chunk meets the range gets stale = 1; one whose dirty word (+4) is not 0 goes to an error path | read + seen |
| `0x8fc2294e`, `0x8fc227c8` | the map's writers in an edit | callers of the setter: new blocks (a drop, a lift's edges) / 0xffff (a lift) | seen |
| `0x8f020b46` | the lift's clipboard write | writes each lifted chunk to partition 11 (`clipboard/track_N.raw`) at the clipboard's offset | seen |
| `0x8fc21f30` / `0x8fc21f6a` / `0x8fc21fdc` | the copy of a block | read a tape block into a 128 KiB buffer (`0x8cbb10c0`), write it to a new block; a 4 KiB bounce (`0x84bdda2c`) for the fade at a cut | seen |

### Reading the tape's audio from a pack (deck v21)

| What | Detail | Conf. |
| --- | --- | --- |
| The call | `0x8d500688 (partition, byte offset, bytes, buffer, …)`: R0..R2, the buffer as the 4th argument on the stack; the 5th and 6th (track, segment) are not read by the read path | read |
| Its checks | offset and bytes whole sectors (else an error path), partition < 16, the partition open (`[0x84020c4c + 20 × p + 0x10]`, else an error path); takes the disk lock (`0x8c0a2928`, released by `0x8c0a2940`) for each 4 KiB-aligned piece, reads synchronously through the RSI driver (which retries for ever) | read |
| The tape TE has open | `[0x848cfcec]` (0..7, -1 none; `0x8fc219a8` answers it); tape N is partition N − 1 | read + seen |
| deck v21's use | 16 KiB of one block every other frame, only while the tape stands still on the tape screen, out of the disk mode, no edit in progress or just done, only the open tape's partition; a chunk's codes kept only if its block and TE's edits did not change while it was read. A block 0xffff is silence (no read), as TE's filler makes it. In the emulator: 25 chunks in 8 s, codes equal to the owner's export; no error line; the emulator answers the eMMC at once, so the time a read takes on the unit is not known: the unit's log line says it (`… chunks read from the tape (N cycles each at most …)`) | seen (emulator) |

### Sync / tempo screen (confirmed again)

The stable emulator: the tempo screen's second knob down from BEAT MATCH gives FREE ([0x8490c8f4] = 0); up from BEAT MATCH stays (no outside clock).

Open questions from the v21 work:
- **Recording over audio, with a silent input (the emulator has no input yet):** after recording track 1 over its clips for three loop passes, the audio TE's cache gave back (and the clip TE made) was the old audio, level for level. Either TE's tape mixes the input into what is there, or the take never replaced it: not settled until a run with an input.
- **The time a 16 KiB partition read takes on the unit**: unknown (the emulator answers at once); deck v21 logs its cycles.
- **The tape screen's view at a wrap**: stock's frame just after a wrap showed 0:21:05 then 0:20:01 (a glide of the view back to the loop's in over two frames?), deck's 0:20:01 at once: not looked into.
