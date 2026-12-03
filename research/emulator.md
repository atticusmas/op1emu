# An emulator of the OP-1 Field (built 2026-11-23/24, overnight)

Goal: run the exact image on the owner's unit (`firmware/open-field-os.ldr`, OS 1.7.3 with open-field's loader, SHA-256 `ccbabb28…dfe7`, the `output.sha256` of `install-page/builder/loader.json` and the image in `plan.json`) on this Mac, so packs can be tested end to end without the device.

The code is in `emulator/`. Its README says how to build and run it. Nothing in it touches the unit.

## Where it stands (2026-11-24, 15:30)

**Measured against the owner's unit** ("Fidelity against the unit", below): the capture of 2026-11-24 (the boot ROM, L1, L2, DDR, a shot, the log) gave the emulator the boot ROM's own code (`--rom`, the owner's capture; src/rom.c stays the default) and a test of every rom.c function against it; it found three faults of the core (the mixed 32-bit multiply, the loop count of -1, LSETUPLEZ), the CPLBs now installed and checked as on the unit, the unit's RTC, and the bootloader's copy of the firmware in DDR. Shift + tape opens TE's tape browser. The emulator's memory at the capture's moment, page by page against the unit's: every difference has a cause found, most of them the unit's DRAM never written since power-on and the disk copy being older than the capture.

## Where it stood (2026-11-24, 12:40)

**A live view: the unit playable in a browser** (http://localhost:8020/, `emulator/live.sh`; "The live view" below). It runs on the unit's own disk (the copy of 2026-11-24) with the owner's tapes' audio, makes sound (SPORT0 and its DMA interrupt modelled: the audio thread runs), answers the tape engine's raw eMMC reads, and starts a fresh session from the booted unit in under a second. Every mode key, tape play and stop, the mixer's meters, synth notes and five restarts in a row pass over the WebSocket (`tools/live_test.mjs`); shift + metronome opens meter's page in the real page in headless Chrome (`tools/page_test.mjs`). The emulator is 3 times faster than this morning (99.7 M instructions a second, byte-identical results); in the live view the unit runs at real time on the idle tape screen and at 0.90x while the tape plays (it draws 15 frames a second when it falls behind).

## Where it stood (2026-11-24, 04:15)

**The unit's image boots to its main loop, all eleven packs load and run, the screen draws, and keys and knobs go in from a script.** Concretely, in the emulator:

- The firmware's own log comes out line by line as the unit writes it (`out/boot.log`). Of the unit's 149 lines up to `smx_usb[668]: usb device driver init done`, 72 are written word for word, 67 are the same line with other numbers or names (cycle counts, the deck and meter versions, the stand-in content), 10 are missing (the I2C driver's own error lines). See "The boot log against the unit's".
- open-field's loader places and joins all 11 packs of the unit's `user/pk`. For the nine packs whose files are the unit's, its lines carry the unit's byte counts, checksums, places moved and names joined; the addresses and "sums as linked" of the packs placed after deck differ, because deck 17 is 11,840 bytes larger than the unit's deck 2.
- The base's `cards:` lines, `folders:`, `door:`, `memory:`, `keeps:`, `effects:`, `engines:`, `op1f_tape_art` (pictures put together on the unit: byte counts identical to the unit's for fx train's five LFO pictures and loopback's micline), fx train's `chain`/`fx`/`presets` lines, markers, meter, recstart, save mod and zprobe all run. The base's frame lines (`op1f_cost`, `op1f_cfw`) report a frame every 16.7 ms, the display's pace.
- The screen: the start screen (`1.7.3 - open-field 0.14`), TE's tape screen with its reels, deck's tape screen, TE's tempo screen, meter's page.
- Keys from a script: **shift and the metronome key open meter's page** (`page: 'meter' opened in mode 2 … under screen 77`), **three steps of the blue knob set it to 7/4** (`meter: set to 7/4`, `meter: kept with the tape: 7/4`), shift and the metronome key close it again (`page: 'meter' closed`).
- About 35-43 million instructions a second: the boot to the main loop (4.4 s of the unit's time) takes about 100 s of the host's time; after that the unit idles most of the time on a still screen and the emulator skips the idle time, so 60 s of the unit's time take about 150 s.

What it is **not** yet: the stand-in for the unit's factory content is invented (the unit's own files were not at hand), there is no sound (the audio thread never gets a SPORT interrupt), no USB, no Bluetooth (nordic), no MIDI, and two packs run newer versions than the unit's (deck 17 for the unit's 2, meter 7 for the unit's 4: the unit's files of those versions were not found). Every invented part is listed below.

## How to run it

```bash
cd emulator && make && python3 -I tools/make_disk.py
```

```bash
cd emulator && ./run.sh 300 --max 40000000000 --frames 100 --input input/meter-page.txt
```

```bash
cd emulator && ../.venv/bin/python tools/frames_png.py out/shots out/shots
```

`run.sh SECONDS [options]` copies `disk/` to `out/disk` (a fresh disk each run) and boots for at most that long on the host. Outputs:

| File | What |
| --- | --- |
| `out/stdout.txt`, `out/boot.log` | The firmware's log, as the unit writes it |
| `out/emu.log` | The emulator's own notes: the first access of every MMR, models, hooks, input events, the stop |
| `out/stderr.txt` | The stop: registers, and every FreeRTOS task with its saved PC and call frames |
| `out/frames/NNNNNN.raw` | `--frames MS`: the frame buffer every MS of the unit's time, when it changed (NNNNNN = ms) |
| `out/shots/NAME.raw` | `shot NAME` lines of the input script |
| `out/disk/` | The emulated disk after the run (the firmware writes its log, tapes, pack folders there) |

`tools/frames_png.py` turns `.raw` frames into PNGs (one file or a folder). `tools/logdiff.py out/boot.log <unit log>` compares the log with the unit's.

**The input script** (`--input FILE`, example `emulator/input/meter-page.txt`): one event a line, times in ms of the unit's time: `6000 down 38`, `6100 up 38`, `6000 press 1` (down, up 80 ms later), `8500 turn 0 3` (knob 0 blue, 1 ochre, 2 grey, 3 orange, steps, negative the other way), `8000 shot NAME`. Key numbers as `module/build_r6e_card.h` gives them: 0 help, 1 metronome, 2..5 synth, drum, tape, mixer, 6..9 the keys under the screen, 38 shift, 54..57 the knobs' clicks. Events are handed in from the main thread's loop, which turns every 8 ms of the unit's time.

Options of `op1emu`: `--max N` instructions, `--break PC`, `--trap LO:HI`, `--trace-from N`, `--watch LO[:HI]`, `--mmr-all`, `--disk DIR`, `--frames MS`, `--input FILE`, `--json-keys` (log every JSON member the firmware asks for: how the stand-in content was found), `--log-call ADDR`, `--rom-trace ADDR`, `--loop-mode N`, `--profile MS` (from MS of the unit's time, sample the running task and the PC every 65536 instructions; the most sampled go to `out/emu.log`), `-v`; since 2026-11-24 also `--rom FILE`, `--no-cplb`, `--rtc host|now|DATE`, `--dump-at MS DIR`, and the self-tests `--self-test mult`, `--self-test cplb`, `--rom-compare ROM [N [ADDR]]`, `--rom-call ROM ADDR R0..R3` ("Fidelity against the unit"); `OP1EMU_EMMC_LOG=N` logs the first N eMMC reads (20 by default). `./op1emu --decode-test FILE` runs each instruction form of FILE once and lists the ones the core refuses.

## The live view (2026-11-24)

### How to run it

```bash
emulator/live.sh
```

- http://localhost:8020/ on this Mac. The page puts the trailing slash itself when it is opened at `/op1`.
- `http://localhost:8020/plain.html`: the same live screen with plain buttons, no drawing.
- The page: the device is an original vector drawing (`emulator/web/make_device.py` writes `device.svg`; reference photos were only looked at, nothing of them is in it), the screen a 480 x 216 canvas where the display sits (nearest-neighbour at 1 device pixel per unit pixel or more; the "screen" button shows it large, pixel for pixel). Click = press; right-click = hold (latch) and right-click again to let go; the computer's Shift holds shift; wheel or drag turns an encoder, a click presses it. The keyboard map is on the page's `?` sheet (tracker layout: Z..M / S D F H J for F3..E4, Q..U / 2 3 4 6 7 for F4..E5; F1..F4 modes, F5..F8 T1..T4, Space play, Enter stop, Backspace record, arrows octave).
- Status line: state, the unit's time, speed against real time, frames a second, the output's level ("out", dBFS), the last key handed in and whether the key thread took it ("· taken", or "· N waiting"). When the key thread leaves a key waiting for more than 2 s the line says where it waits and to restart.
- "sound": the unit's output in the browser (Web Audio, a 0.12 s buffer); below real time it has gaps and the line says so. "wav": the session's last 30 s as a WAV (`audio.wav?seconds=N`). "restart": a fresh session from the booted unit.

### How it works

- `op1emu --live SOCKET` (`emulator/src/live.c`): the emulator listens on a Unix socket. The first connection sees the boot (frames, log lines). At the unit's 6.000 s (`--live-fork-ms`) the process forks: the child carries on as the first session; the parent stays frozen there and forks a new session for every later connection (the server's restart). A session clones the disk (APFS clone, instant), opens the firmware's open files again in the clone at the same place, and writes its own logs and `audio.wav` in `out/live/s-PID/`.
- Messages out: 'F' a frame (the unit's ms, 480 x 216 RGB565 row-major) only when the frame handed to the display changed, checked at most 120 times a unit second; 'A' 8 blocks of sound (16-bit stereo); 'S' status JSON; 'L' a log line. In: `down N`, `up N`, `turn K S`, `quit`, handed to the key thread at the next turn of the main thread's loop (every 8 ms of the unit's time) by the path `--input` uses.
- Pacing: a session's unit time never runs ahead of the wall clock (the emulator sleeps inside IDLE's skip and between 65536-instruction slices); behind it, it runs flat out and makes up at most 250 ms. Nothing the emulator computes changes: no event is added, only the host's sleeping.
- `emulator/tools/live_server.py` (standard library only): runs a copy of the emulator in `out/live/`, under `--bin`'s own file name (`out/live/op1emu` by default; `--bin op1emu-c9` runs `out/live/op1emu-c9`, so a tool that looks for `out/live/op1emu` among the processes will miss it), so a rebuild never touches a running view, serves `emulator/web/`, bridges the WebSocket (`ws`, relative to the page: frames zlib'd, sound as is), downloads the WAV, releases a viewer's held keys when it goes, kills the old session on restart, serialises restarts (one at a time, one a second).

### Keys: the firmware's numbers, with the evidence

The numbers are the firmware's own count (the key thread's records). 0..9, 36..38, 54..57 and 61..64 were already in `module/build_r6e_card.h` and `docs/base.md`. The rest follow the original OP-1's key scan order (`third-party/op1emu_op1emu/gui/ui.json`, MIT: number = (GPIO bank - 3) x 16 + bit), which gives every number the card names; each was then tried on the unit's firmware in the emulator (`emulator/input/keys.txt`, `tools/live_test.mjs`).

| Key | Number | Evidence in the emulator |
| --- | --- | --- |
| help, metronome | 0, 1 | card; 1 opens the tempo screen |
| synth, drum, tape, mixer | 2, 3, 4, 5 | card; each switches the screen (live_test) |
| T1..T4 | 6..9 | card |
| lift, drop, split | 10, 11, 12 | 10 lifts track 1's region off tape 6, 11 drops it back at the head, 12 splits (keys.txt shots) |
| sound keys 1..8 | 45, 46, 47, 16, 17, 18, 19, 20 | on the synth screen 46 picks slot 2 (the amps pack's engine), 16 slot 4 (phase), 20 slot 8 (a voice engine); 45, 47, 17..19 by the scan order |
| sequencer | 21 | opens a sequencer's page ("HOLD OFF") |
| record, play, stop | 33, 34, 35 | 33 held arms the tape ("ARM"), 34 starts it (time runs, sound, meters), 35 stops it (it coasts, then stands) |
| octave down, up | 36, 37 | card; on the tape screen they move the tape back and forward |
| shift | 38 | card; shift + metronome opens meter's page |
| input (mic), COM | 43, 44 | 43 turns the tape's input off and on ("IN OFF"), 44 opens the OUTPUT screen (mixdown, FM 87.00) |
| piano F3..E5 | 39 13 40 14 41 15 42 28 32 29 22 30 31 23 48 24 49 25 50 51 26 52 27 53 | 39 sounds at 174.3 Hz (F3), 28 at 261.4 Hz (C4), measured in SPORT0's output |
| encoder press | 61..64 | card (54..57 the click the firmware makes of it) |

### Sound: SPORT0 and its DMA interrupt

- The audio driver (`0x8d4e5e3c..0x8d4e606a`) sets SPORT0's half A to receive and half B to send, each through a DMA channel (`0x2007e000`, `0x2007f000`) on a descriptor list in L1 scratch; its start (`0x8d4e5f5c`) enables both DMAs, then both halves. The send DMA's handler `0x8d4e6078` is installed for SEC source 35 (`0x8d4e6274`: `0x8fcc8bf0 (35, handler)`); it clears the send DMA's done bit (STAT +0x30, write 1) and gives the audio thread's semaphore, and logs a late block beyond 2176 us: 1.5 blocks of 64 frames at 44.1 kHz.
- Model (`emulator/src/devices.c`): while the send DMA and half B are on, every 64/44100 s of the unit's time STAT bit 0 is set and source 35 raised. The send list is one descriptor pointing to itself (`0x11b01d5c` -> buffer `0x119005a0`); its CFG `0x04a14325` is 2D with 8-byte elements (XCNT 4, XMOD 512, YCNT 64, YMOD -1528): a frame is 8 32-bit slots, 4 planes of 512 bytes. Slots 0/1 carry the codec's left and right (a synth note there has the note's pitch), 2/3 the same, 6/7 a mono sum, 4/5 nothing. The receive side reads silence. The base logs `aud 10% ... blk 689/s`.
- `--audio-raw FILE` writes every block as moved (8 slots); the live view writes slots 0/1 to the session's `audio.wav` and streams them.

### The eMMC's raw partitions and the tapes' audio

- A tape's audio is not in yaffs: `src/disk/emmc_partition.cpp` reads it from raw partitions through the RSI driver (`blackfin-common/rsi/rsi.c`), whose own start the emulator answers with 0 (yaffs is answered at its functions). Before 2026-11-24 the first tape read (as soon as the audio thread ran) took the RSI driver's semaphore before it existed: FreeRTOS's `queue.c:1393` assert, then abort ("exception caught iid 0"), and every key after a mode change was lost.
- The emulator now answers the RSI driver's block functions (read one `0x8c06004c` (sector, buffer); read n `0x8c0600d8`, write n `0x8c060ad8` and `0x8c060b88` (sector, buffer, n)) from a sparse file in the session's disk, `.emmc.img`.
- The partition table (16 entries of 20 bytes at `0x84020c4c`, filled by the firmware; logged at the first read): tape N is partition N - 1, starting at 8192 + 2048 (N - 1) in 512 KiB units (4 GiB + (N - 1) GiB), 1 GiB each; partitions 8..15 are smaller (64 MiB to 256 MiB) and not used here.
- `user/tapeNN_map.bin`: "MB", a 16-bit version 1, then 4 tracks x 969 chunks of 16-bit block numbers (0xffff: nothing there); a chunk is 16384 frames (969 chunks: 6 minutes). Block b is at the partition's byte offset b << 17 (its 128 KiB block b): 16384 frames of one track, left and right 32-bit words in turn, read straight into the tape cache's slot (track t at the slot's data + t x 128 KiB, as deck documents). **Proven 2026-11-24 from the firmware's own reads** (corrected: until then this said block b + 1, and `make_tapes.py` wrote it so): the tape engine calls the partition read `0x8d500688 (partition, byte offset, bytes, buffer, track, segment)` with offset = map[track][segment] << 17 for all 94 reads of tape 6 playing (track 0 segment 62: map 790, offset `0x062c0000`, sector 19076608 = tape 6's start 18432 × 1024 + offset / 512), and the partition read adds nothing (its sector arithmetic, read). The first look had taken sector 19076608 for segment 61's map value 789: the engine reads segments ahead, and runs of consecutive blocks hid the shift. With the image rewritten at b, all 58 cache buffers filled before the unit's 9 s held exactly the export's frames of their own segment (the old image: 52 the segment before, 6 other).
- `emulator/tools/make_tapes.py` fills `.emmc.img` from the owner's export (`emulator/tapes/<name>/track_1..4.wav`, matched to the disk's tapes by identical clips). Proof: the peak codes deck measured on the unit from the unit's own cache (`user/pf/deck/t6k1..4.pk`, `t5k1,3,4.pk`) equal the codes computed from the export at every measured 256-frame block: 36,864 of 36,864 for tape 6 and 5,824 of 5,824 for tape 5. (Tape 3's files differ: deck measured that tape before later edits, it seems; not proven.) Playing tape 6 in the emulator: the mixer's meters move, the output peaks at -6 dBFS, and its loudness follows the export's mix at the playhead (correlation 0.73 at 22.77 s, the playhead, at the rate of SPD -2). A sample-for-sample match of the output was not shown (varispeed and the owner's master chain lie between).
- Not done: the clips' "padding" blocks (`padding_index.json`) are not filled; they were not read while playing.

### Speed: before and after

Measured on this Mac (M1 Max, one core), booting the invented disk with `input/meter-page.txt` for 2.2 G instructions (to the unit's 26.5 s), each result compared with the morning's run (`results/meter-page/boot.log`): **boot log, every frame and every shot byte for byte the same** at each step.

| Build | M instructions/s | Host time |
| --- | --- | --- |
| The morning's (`-O2`) | 33.4 | 65.9 s |
| The trace's text no longer formatted (GDB's decoders printed every constant into a string nobody read: 40% of the time, macOS `sample`) | 45.2 | 48.7 s |
| `-O3 -mcpu=apple-m1` | 51.3 | 42.9 s |
| + profile-guided optimisation (`make pgo`) | 70.7 | 31.1 s |
| + link-time optimisation | 72.9 | 30.2 s |
| + dispatch tables in place of the decoder's chain of tests, profile made again | 74.7 | 29.5 s |
| + NOP slots of a multi-issue instruction passed by, the run loop's debugging tests behind one flag, no hardware-loop work when no loop counts | 80.2 | 27.5 s |
| + a decoded-instruction cache (below), profile made again | 94.0 | 23.4 s |
| + dsp32alu entered at its first test that can pass for the instruction's aopcde, profile made again | 98.7 | 22.3 s |
| + the hardware-loop work only at a loop's last instruction | **99.7** | **22.1 s** |

On the real disk with sound running (the boot, then the tape playing; `--audio-raw` writes every block SPORT0 sends), each step was also compared with the step before: the boot log and all 15.6 MB of the sound byte for byte the same. That mix runs slower per instruction (the audio thread's DSP code): 77.7 M a second before the cache, 92.6 after the last step.

- **The decoded-instruction cache** (`core/bfin-sim.c`, `interp_insn_bfin_cached`; `--no-dcache` turns it off): each instruction's words, its length and the decoders its words lead to are found once and kept by its address (65536 entries); it then runs through the same decoders, with the same steps before and after, as `interp_insn_bfin`. An entry holds while its 4 KiB page has not been written since: every write path of the emulator into a page that holds cached code counts up that page's number (`core/emu_bus.h`, `mem_write_buf`, the ROM's memcpy and memset), and the loader's writes at the start make its entries again. The 8-byte forms, a 32-bit word in a slot and illegal words are not cached.
- **dsp32alu**: its 45 tests each ask for their own values of aopcde, so a table made from the tests (at the build of the file) says, for each aopcde, which is the first test that can pass; the tests before it are passed by, the rest run in their order as before.

In a live session on this Mac (`node` driving `ws`, the machine otherwise quiet; the unit's speed against the wall clock):

| | This morning | Now |
| --- | --- | --- |
| Idle on the tape screen | about 0.6x | **1.00x** (paced: it sleeps when ahead) |
| The tape playing | 0.25 to 0.45x | **0.90x** |

The live view also leaves display frames out when the host falls behind real time (60, 30, 20 or 15 a second of the unit's time, `--live-frames full` keeps all 60; sound and keys run at full rate); the status's fps is the unit's own display rate. Both figures above are with it: 15 frames a second. What is left between 0.90x and 1.0x while playing: the per-instruction steps of GDB's decoders and the DSP decoders' own work. Next: a lazy CYCLES counter and the same first-test table for dsp32mac, dsp32mult and the shifts (a few % each); a JIT for a large step.

What it means for the unit: with its sound running and its screen drawn 60 times a second, the unit itself executes about 100 M instructions a unit second on the idle tape screen and about 200 M while the tape plays (the emulator's profiler: display thread 61%, audio thread 38%); with 15 frames a second, about 64 M and 85 M. The idle loop is already skipped (IDLE jumps to the next event).

### What is not done or not proven

- Real time while the tape plays (0.90x, above). With sound on, the browser plays gaps whenever the unit runs below real time.
- Volume knob: on the unit it sets the output's loudness after the firmware (the firmware never reads it); on the page it sets the browser's playback level (wheel or drag; kept in the browser), and nothing is sent to the emulator. Encoder clicks come from the firmware's own handling of a press (61..64); a turn while pressed is not sent. (2026-11-28, the gestures runs stockC and stockD: in an `--input` script a press `down 62` / `up 62` made no click, with or without `--kb-handler`, and muted nothing on the mixer's levels page; a script must send the click itself as 54..57. research/knowledge/os/contradictions.md.)
- Four sound keys (45, 47, 17, 18, 19: slots 1, 3, 5..7) rest on the scan order alone; none is known wrong. The shots for the rest: `emulator/results/live-view/keys-evidence.png` (`emulator/input/keys.txt`).
- The FM radio: choosing it as the input (46 after the input key) made the firmware wait for the FM chip's "tune complete" forever and the key thread stopped; the emulator now takes every tune as complete at once (`0x8c0e0f4c`, `src/hle_dev.c`); the radio plays nothing.
- The receive side (microphone, line in) is silence unless `--line-in` (line in only, 2026-11-24 night); USB audio, MIDI, Bluetooth, the radio: not modelled.
- Tape audio: the padding blocks; recording writes into the session's `.emmc.img` (in the emulator only, gone with the session).

### For a public release (the owner's plan: bring your own firmware and unit files; GPL-3 because of bfin-sim.c)

What would have to move out of the code tree into a folder made at setup from the user's own files: the LDR (already read from `unit/install-folder`), `disk/` and `.emmc.img`, `syms.txt` (names partly from the firmware's strings), `web/te_glyphs.json` (TE's glyph paths, copied from the unit's `op_font_34.svg`: should be made at setup by `make_device.py` from the user's unit), the unit's pictures, `pgo/op1emu.profdata` (made from a run of the firmware: harmless numbers, but make it at setup), `tapes/`, `results/`. Comments in `src/` name firmware addresses and say in our own words what stands there (as open-field does); no instruction listing is in the sources. The device drawing is original; a photo skin, if ever wanted, stays a private option.

## USB MIDI (2026-11-26)

A USB MIDI link to the emulated unit, **off unless asked for** (`src/usbmidi.c`, built in `emulator-usbmidi/`, the candidate in `emulator-usbmidi/candidate/`): open-field's door (the install page's protocol), `scripts/save_logs.mjs`, `scripts/unit_packs.mjs`, zprobe's probe and, LOCAL ONLY, the install page itself talk to the emulated unit as they do to the real one. The firmware's path is in the OS atlas: [knowledge/os/midi-usb.md](knowledge/os/midi-usb.md), "USB MIDI inside the firmware".

### How to use it

- `op1emu --usb-midi-socket PATH`: a Unix socket at PATH (`%p` = the process id); one client at a time; raw MIDI bytes both ways, as an app sees the unit's port. No system-wide port is made. Tests use this.
- `op1emu --usb-midi-port NAME`: a CoreMIDI virtual port (a source and a destination, both NAME) for this Mac's apps. Refused when NAME holds "op-1", "op1", "op 1" or "op_1" in any case: the install page and our scripts take the first port named like the real unit, which may be plugged in. CoreMIDI is loaded (dlopen) only then, and only in the process that runs the unit (in the live view: the session, after its fork). Every app sees the port while it lives (Ableton Live runs here): make it for a while only.
- Our scripts: `node scripts/unit_packs.mjs --socket PATH`, `node scripts/save_logs.mjs --socket PATH` (the logs go into the system's temporary folder, `op1emu-logs/`, never `unit/logs/`; `--out DIR`), or `--port NAME` for a MIDI port of exactly that name. Without either they take the real unit's "OP-1" port as before.
- `emulator/tools/usbmidi_door.mjs SOCKET hello|list|install FILE [NAME]|restart|soak SECONDS` (the install page's own door client: the whole change and the check after the restart) and `emulator/tools/usbmidi_probe.mjs SOCKET hello|log [n]|shot OUT.png` (zprobe's wire; `PROBE_CH`, default 4).
- The install page: `http://localhost:8010/?port=OPF-EMU` with `op1emu --usb-midi-port OPF-EMU` (LOCAL ONLY: localhost only, kept for the tab; `?port=` clears it).
- The live view: `tools/live_server.py --usb-midi` (each session's socket `out/live/usbmidi-PID.sock`, the running one's at `out/live/usbmidi.sock`) or `--usb-midi-port NAME`.

### The level: HLE at TE's USB glue, in the interrupt's context

Chosen over a register model of the USB controller (MUSB at `0x200d0000`) because what the link is for (TE's USB-MIDI parsing, the SysEx buffer and the main thread's hand-on, the door, `midi_out` and its ring) all lies above TE's own function driver, which has a small, clear interface; a register model would have to play the host's whole enumeration on endpoint 0 (descriptors, SET_ADDRESS, SET_CONFIGURATION), smxUSBD's request queue and the controller's DMA, and a configured device would also wake the USB audio endpoints and their SOF-timed rate tracking (`0x8d4e79b0`), none of which the door needs and every one a place for the emulator to go wrong. The HLE keeps every line the door depends on the firmware's own:

| The unit | The emulator |
| --- | --- |
| The host enumerates and configures the device; TE's device event 6 sets `0x84009cd8` = 1 | Once TE's driver is up (its state `[0x08014f84]` and handler, the receive function, the ring on, USB mode 1) the emulator sets `0x84009cd8` = 1. smxUSBD's own device state (6 when configured) is left as the boot leaves it (1), so USB audio stays idle |
| A bulk OUT packet on endpoint 8: the USB interrupt (SEC 77, IVG11) calls TE's OUT completion, which sets `[state+8]` and calls `0x8d4e59f8 (0, 2, bytes)` | The emulator raises SEC 77; in the handler `0x8c08febc` (entered by the firmware's own IVG11 path) it writes at most 512 bytes into `0x11900388`, sets `[state+8]` there and calls `0x8d4e59f8 (0, 2, bytes)`, then returns 1 ("served in the interrupt") |
| `midi_out` -> the ring -> TE's IN endpoint send `0x8c091e40` -> the controller; the IN completion calls `0x8d4e59f8 (0, 9, bytes)` from the interrupt | `0x8c091e40` is answered: the bytes go to the client, the transfer is done 250 us later (about 1 MB/s, the speed measured from the unit), SEC 77 raised and `0x8d4e59f8 (0, 9, bytes)` called from the handler |

Invented: the times (a received packet each 125 us at most while the host has data, a transfer done in 250 us, a look at the client every 1 ms); the host's packetising (cable 0, the CIN of each message, a SysEx three bytes a packet, as the USB MIDI 1.0 spec and a Mac's driver do it); the data's place (the endpoint's DMA buffer is not modelled: the data is put straight into `0x11900388`, the buffer event 2 copies it to, and the copy then copies it onto itself). Not modelled: smxUSBD's endpoint code and requests, endpoint 0, the controller's registers, DMA (source 78), bus reset, suspend, a cable pulled, the host's own flow (a Mac's driver reads whenever it likes; here every transfer completes), cables other than 0, USB host mode (the unit as a host), Bluetooth MIDI.

Time: the link's tick is an event every 1 ms of the unit's time (125 us while data waits), so with the link on the IDLE skip never jumps more than 1 ms. In batch runs the unit's clock is paced to the wall clock while a client is connected (it never runs ahead; behind, it runs flat out), so the client's timeouts and the unit's mean the same; the live view paces itself as before.

### Keys and the restart, for the install path

- **Keys** (`--kb-handler`, on with the link): the door's confirm page reads the keyboard controller's map of the keys held, through the base's copy taken at the map handler's store (`0x8fca54dc`, `module/build_door4.s`), which the emulator's key path (post and wake, above the handler) never reached: T1 counted as "not held". With the option a key goes in as the controller's report reaches its handler on the unit: `0x8fca5436 (0x8497d840, {0, 0, 0x42, 8, the 64 bits held})` from the main thread's loop. The handler posts the changed keys and stores the map, so the door sees T1. Keys 64 and up and the line jack keep the old path; knobs are unchanged.
- **Log triggers** in an input script: `when "TEXT" +MS down|up|press|turn ...`: the event MS after the first log line holding TEXT (each fires once). The install test: `when "the confirm page is asked for" +1500 down 6`, `+1900 up 6`. **From base 46 (0.28) the card's line reads `door: the confirm page is asked to stand above every page`, so that text never fires: use `when "confirm page is asked" +1500 press 6`, which both forms hold** (2026-11-28, door-install). Any test that reads the unit's logs through the door needs `--rtc host`: the door lists `logs/` by name, the greatest newest, and without a clock the emulator's start logs as `log_1970-…`, older than every log the disk already holds.
- **The restart** (`--restart N`, on with the link): the firmware's last act before a restart is the keyboard controller's message 0x51 (`0x11a00cf0 (link, 0x51, payload, 3)`, from the main loop's quit path `0x8c0b2bac`; the third byte 0 = start again, 5 = switch off). 100 ms later the emulator runs itself again (exec, same options plus `--restarted K`) on the same disk: a fresh unit that boots from the firmware file, as the PSoC and the bootloader do. The logs of the start before stay as `boot-before-K.log` and `emu-before-K.log`. The socket's client sees the link close and connects again, as a Mac sees the unit's USB port go and come back. Without the option the run stops there; the live view stops the session (restart it from the page).

## Speed, part 2 (2026-11-26, emulator-perf)

A faster op1emu that computes exactly what `emulator/stable/op1emu` computes, made in `emulator-perf/` (a copy of the baseline `emulator-base-2026-11-26/`; `emulator/` untouched). The step-by-step log with every measurement: `emulator-perf/PERF-LOG.md`. This section holds what was learned; it is kept current while the work goes on.

### How "exactly the same" is checked

- **The suite** (`emulator-perf/bin/suite.py`): 9 cases, each in a fresh folder with a fresh APFS clone of its disk and relative paths: the speed bench (invented disk, `--no-sport`, meter-page.txt, 2.2 G instructions), the owner's disk with the tape playing and sound (`--audio-raw`), keys.txt, a pack-heavy disk (base 42, deck 23, meter 10, hasis's markers 93, recstart 14, loopback 3, guitar 1; `--line-in` GuitarSet's pickup), `--rom` with the owner's ROM capture, the N1 firmware file, `--self-test mult`, `--self-test cplb`, `--rom-compare`. Every file a run writes is compared byte for byte with stable's: stdout, boot.log, emu.log, frame.raw, every frame and shot, audio.raw, stderr (less its host-timing line), the disk's files after the run. **Proven repeatable**: the baseline rebuilt here (its code sections are byte for byte stable's) gives all 9 the same.
- **The differential mode** (`--checkpoint FILE N [M]`, src/emu.c): every N instructions a line of hashes of the whole architectural state (every register of `bfin_cpu_state` up to its per-instruction scratch, the CEC, emu_time, the live events, the MMR store, the ring of last PCs), every M-th line a hash of all RAM; `--ckpt-trace FROM COUNT FILE` the registers after each instruction of a window, `OP1EMU_CKPT_DUMP_AT=N` all of RAM. The baseline with only this code added (`emulator-perf/base-ckpt/`) writes the reference streams; a candidate's must be the same line for line (N = 2^20, M = 64: about 3,000 checkpoints and 50 hashes of all memory a case, on the 6 firmware cases).
- **Found with it: the baseline is not repeatable in memory.** The firmware's `stat` (`put_stat`, src/hle_fs.c) gets the host file's atime, mtime and ctime, and a file the firmware writes gets the wall clock's time, so two runs of the same binary differ in those words of memory (seen: `0x84944d04` held a time of 2026-11-26, two seconds apart in two runs). No output of the suite depends on it, but the checkpoints do; `--fixed-file-times` (off by default) answers one fixed time. The times do reach the log: with it, a few cycle counts in the firmware's own log lines differ (a path that looks at the times), the same in every run.

### What the time went into (macOS `sample`, the decoders kept out of line; the tape case)

- `run` 31%, the cached dispatch 33%, `cycles_inc` 6%, the decoders together about 30%: about 110 host instructions of bookkeeping an instruction (the run loop's tests and global updates, the cache's lookup, the per-instruction setup, the switch).
- **The instruction mix** (the tape playing, 3.0 G instructions): 66% 16-bit, 16% 32-bit, 17.5% multi-issue (8 bytes), 2% the 8-byte Blackfin+ forms (never cached). Of the 16-bit words CCflag 13%, LDST 12%, BRCC 11% (a conditional branch every nine 16-bit instructions: straight runs are short), REGMV 6%, COMP3op 6%, COMPI2opD 5%, COMPI2opP 3.6%. Of the slots of multi-issue instructions 31% are NOP, then LDST, LDSTii, dspLDST. Of the 32-bit first words 12% are MNOP (a multi-issue instruction of two loads or stores), then dsp32alu, the Blackfin+ 32-bit multiply, dsp32shiftimm. The distribution is flat: the most common 16-bit word is 2% of them.

### The steps (each verified: the suite and the checkpoints the same)

| Step | What | Bench, side by side with the baseline |
| --- | --- | --- |
| Lazy CYCLES | CYCLES = emu_time + a constant between the points where the two move differently; brought to now (`bfin_cycles_sync`) before every access to CYCLES, CYCLES2 or SYSCFG (reg_read / reg_write are their only paths), before every hook (HLE reads the registers: `hle_input.c`), in emu_advance, at a checkpoint; corrected where emu_time moves another amount (an exception's longjmp: emu_time + 1, CYCLES + 0) | ×1.055 |
| The block engine (`core/bfin-fast.c`) | straight runs of decoded instructions in one 4 KiB page, to the first that can jump or wait (ProgCtrl but NOP, BRCC, UJUMP, CALLa, LoopSetup), to a hook's address, to one the cache does not take; run through the cached path's own steps (`dce_exec`, one function shared with the cache); per instruction the ring, the hardware-loop test at LB0/LB1, emu_time, emu_insns, events, interrupts, the 65536 boundary and the page's count of writes, as before; the hook and boot-ROM tests at a block's start, where they can be met | ×1.30 |
| Specialized handlers (`tools/gen_fast.py` writes `core/bfin-fast-gen.c`) | each instruction of a block gets a handler: dce_exec's steps for its length and its decoder, with the decoder's own switch bits fixed. A handler is chosen only for words w with (w & MASK) == VALUE and passes the decoder (w & ~MASK) \| VALUE, which is w itself; the compiler folds the decoder's tests of those bits. The decoders are GDB's, unchanged (15 marked always_inline). `--self-test fast`: every specialized 16-bit word and 200,000 random 32-bit words through their handler and through dce_exec from the same random state: whole core state, CEC, clock and 1 MiB of memory the same, 0 differences in 488,000 runs | ×1.57 |
| Multi-issue handlers | the same for 8-byte instructions: slot 0's decoder fixed (MNOP, dsp32mac, dsp32alu, the 32-bit multiply, dsp32mult, dsp32shift, dsp32shiftimm), the two slots' decoders chosen when the block is made (specialized as above); `--self-test fast` with 200,000 random multi-issue forms more: 0 differences in 888,000 runs | no gain measured (tape ×1.46 against ×1.49), kept |
| The loops' test hoisted out of a block's middle (neither LB0 nor LB1 in the block; a move or pop into LB0/LB1 ends a block) | | ×1.00: the test was cheap, predictable work |
| **Threaded dispatch** | each handler does its own instruction's epilogue (the next PC, the long way at a loop's last instruction, emu_time, emu_insns; the events, an interrupt, the 65536th instruction and a stop in a slow path; the page's write count; the ring) and tail-calls the next instruction's handler (clang's `musttail`): an indirect jump at the end of every handler instead of one call site for all, which the branch predictor follows per handler. A block's last instruction that can jump runs all of step_once's steps, then the next block's lookup; a sentinel after the last instruction looks up the next block. The 8-byte Blackfin+ forms now run inside blocks as `interp_insn_bfin` (what the plain path calls for them; the jumps and calls among them end a block): the plain path fell from 2.3% of instructions to 0.3%. Profile-guided builds: clang's instrumented build cannot keep `musttail`, so it is built with ordinary calls (`-DTH_NO_MUSTTAIL`); only the profile comes from it | ×1.78 (the phase above ×1.60 in the same rotation) |
| Lean steps | 16-bit decoders that queue no write and do not read DISALGNEXCPT's bit skip n_stores, the flush, that bit and INSN_LEN (INSN_LEN set to 0 after an exception's longjmp, so it is 0 between instructions as before); the self-test now starts from random leftovers of all three: 1,332,000 runs, 0 differ | within the noise of a loaded machine |
| A branch not taken goes on in its block | BRCC no longer ends a block: not taken, its handler goes on as any other; taken, it runs all of step_once's steps and the next block's lookup. Blocks entered: 423 M against 572 M on the tape case (7.1 instructions an entry) | with the lean steps: ×1.064 over threaded dispatch alone (pairwise, steady) |
| Pure epilogue | for decoders that touch neither memory nor a device (the compares, moves and arithmetic, the DSP ALU, shifts, multiplies, LDIMMhalf, a branch not taken) the epilogue leaves out the page-count, interrupt and stop tests: such an instruction cannot change them but by longjmp, and the slow path still tests all | ×1.042 |
| A loop's turn re-enters its own block | when the next PC is the block's own first instruction (a hardware loop's turn, a branch back) and the block still holds (no flush since, its page not written), its first handler at once: half of all block lookups were these | bench ×1.015 |
| dsp32alu, the 32-bit multiply, dsp32shiftimm, LDSTiiFP specialized | dsp32alu by aopcde (its first-test table, a computed goto, rewritten as a switch of gotos to the same labels: a computed goto keeps a function from being inlined), the multiply by P, MM and mmod, the shift by sopcde, LDSTiiFP by W and grp; `reg_read` / `reg_write` inlined, so with the group fixed they fold to a register access | tape ×1.05 |
| Successor chaining | each instruction's entry keeps the block it went on to last; when the PC is that block's start again and the block still holds, its first handler at once. Lookups on the tape case: 19.8 M against 215 M | bench ×1.068, tape ×1.077 |

**Merged with USB MIDI** (2026-11-26 evening, `emulator-usbmidi-applied.diff` installed in `stable/`): that patch, then this one, apply cleanly to a copy of the baseline (this patch's Makefile change stays out of the USB MIDI hunk's context); the merged build is the candidate. The new stable (link off) gives all 9 suite cases byte for byte as the old one; the merged candidate gives all 9 the same and all 6 checkpoint streams the same as the baseline's, and with the link on the door answers hello and lists every pack with its SHA-256.

**Speed of the candidate** (side by side with stable, from an agent's shell, niced, a loaded Mac: ratios, steady to 0.5% between rounds): the bench **×2.157** (96.6 → 208 M instructions a second there), the tape playing **×2.083**, keys.txt **×2.098**. The live view's speeds in batch (the TE pulse once in 1, 2, 4; the unit's seconds per host CPU second): idle tape screen at 60 / 30 / 15 fps 1.44 / 1.97 / 2.43 (stable 0.68 / 0.97 / 1.24); the tape playing at 60 / 30 / 15 fps **1.13** / 1.48 / 1.76 (stable 0.54 / 0.73 / 0.89). In live mode itself, the tape playing with every frame drawn: stable 0.547× of real time, the candidate 1.000× (it keeps pace and sleeps), 60 of the unit's frames a second. The live view's own work is within the noise (stable 0.547× live, 0.543× in batch), so moving it off the emulation thread was not done. From the owner's Terminal every absolute figure is about 1.5 times these.

**The candidate** (`emulator-perf/candidate/op1emu`, SHA-256 `c5fdefc5…`: the baseline, the USB MIDI patch, this work's `PATCH.diff`; `candidate/VERIFY.md` says how to rebuild it and what was checked): the 9 suite cases byte for byte as stable's; the 6 checkpoint streams line for line the baseline's (17,838 checkpoints, 281 hashes of all memory); **a long differential run of 19.2 minutes of the unit's time** (140 G instructions; the pack-heavy disk, the guitar on line in, the tape, meter's page, the amp slot with notes, drum, mixer, the tempo screen, in a 60 s cycle ten times over) with 133,515 checkpoints (2,087 hashing all memory) and all 805 files the same; the handlers' self-test (888,000 runs, 0 differ); the link on, the door's hello and list answered (the list the same as the new stable's); `--no-fast` the same as well.

**What the block engine assumes** (so a later patch keeps it true): nothing that runs inside a block's instruction writes guest memory without bumping the page's count (`emu_code_write`: the bus, `mem_write*`, `mem_write_buf`, `emu_code_write_range`); hooks are added with `hook_add` (it flushes every block); a device or HLE path that moves `emu_time` from inside an instruction does it through `emu_advance` (it keeps the lazy CYCLES right); code that reads CYCLES, CYCLES2 or SYSCFG outside `reg_read` does it inside a hook (the run loop brings the counter to now before every hook).

**What is left** (2026-11-26):

- **A JIT (tier 3) was not started.** It would have to give, form by form, everything the decoders give: the ASTAT flags, saturation, the 40- and 72-bit accumulators, the multi-issue instruction's queued writes, a CPLB fault in mid-block with the state exact at the faulting instruction (emu_insns, the ring, the PC, the registers written back), events and interrupts at their exact instruction. A design that would hold: the same blocks; ARM64 code (MAP_JIT, `pthread_jit_write_protect_np`, `sys_icache_invalidate`) only for the hottest 20-30 forms (CCflag, LDST, BRCC, REGMV, COMP3op, COMPI2op, LDSTii, dspLDST, MNOP with two loads, dsp32alu's add and subtract, the multiplies), the D and P registers and the clock in host registers inside a block, a call to the threaded handler (state written back) for every other form; a block run only when no event falls inside it, else the threaded path; checked by the same checkpoints and a per-form self-test against the decoders. Days of work and the largest risk to fidelity: the bookkeeping it would remove is now a minority of the time.
- **The live view off the emulation thread (tier 4)**: measured below; not done.
- More specialization (LDSTidxI by sz/Z/W, LDIMMhalf by grp/S/H/Z: built and self-tested as t3j, not in the candidate); the 8-byte Blackfin+ forms still run through `interp_insn_bfin` (0.3% of instructions); the plain path keeps the hooks' addresses, an instruction past 0xff8 in its page, pages the CPLBs make the core check.
- `--rom-compare` and the self-tests run the plain path (`emu_call`, `emu_step_one`): no faster.

### Tested (2026-11-26; `emulator-usbmidi/candidate/VERIFY.md`)

- **Link off, byte for byte against `stable/op1emu`**: the speed bench (invented disk, meter-page script, no sound, 2.2 G instructions), the owner's disk with sound (meter-page, `--audio-raw`, 1.5 G), the owner's disk with the tape playing (`play.txt`, `--audio-raw`): `boot.log`, `frame.raw`, every frame, every shot and every block of sound the same.
- **Link on, the socket, base 42 (door build 8)**: the door's hello; `scripts/unit_packs.mjs --socket` (11 files, every SHA-256 computed by the emulated unit equal to the host's file); `scripts/save_logs.mjs --socket` (3 starts, 786,951 bytes); zprobe's hello, log and a shot; **the install page's whole change** (`tools/usbmidi_door.mjs install`: recstart 14 sent, checked, commit 01, the confirm page, T1 from the input script, the apply, the restart through the controller's 0x51, the loader placing recstart 14, the page's own check after the restart: "installed, byte for byte"); soaks of 248 and 303 s with 6 restarts asked in the middle of the talk each, every one back, the files' SHA-256 the same throughout.
- **CoreMIDI** (`--usb-midi-port OPF-EMU`, about 30 s): the port listed by this Mac while it ran, `unit_packs.mjs --port OPF-EMU` through it, gone after; names like the unit's refused before the first instruction.
- Seen on the way: USB channel messages reach the MIDI-in dispatcher in the key thread ("Keyhandler"), the door's SysEx in the main thread; the unit sends MIDI clock from the start (the owner's settings); the firmware answers the identity request and logs "got identity request from: host".
- Not tried: the live view with the link, the install page in Chrome over `OPF-EMU`, anything on the unit.

## The line input (2026-11-24 night)

`--line-in FILE.wav` (built into `emulator/out-linein/op1emu` and installed as `emulator/stable/op1emu` on 2026-11-24 night: a boot of 600 M instructions without `--line-in` gave the same boot log, frames and output as the stable build before it, at the same speed; the one before is `stable-previous/`; `emulator/out-linein/README.txt`): the receive side of SPORT0 carries a WAV as line in, looped. Each block the next 64 frames go into slots 2 and 3 of the buffer the receive DMA is on, and its ADDRSTART (`0x2007e004`) moves to the other buffer: the firmware's SPORT thread (`0x8d4e61b0`) hands its handler the buffer the DMA is not filling, so without that move half the blocks were never read. A mono file is the left only (a TS cable). The cable goes into the line jack at 5 s (key 58 with the value 1, and `0x8c0e11f8(1)`, as the key thread does on "Event: line jack inserted"); TE then switches the input source to line in by itself (`--line-in-jack MS`, 0 for none; `jack in|out` in a script). `--line-in-start MS` starts the file at a known time. Without the options nothing changes. Proved with a tone through TE's amp sound and with the guitar packs (research/guitar-engine/design.md, section 14). Facts: research/knowledge/os/audio.md, "The line input in the emulator".

## Fidelity against the unit (2026-11-24)

The capture of 2026-11-24 (research/unit-capture.md; `capture/2026-11-24/` the ROM, `capture/2026-11-24-run2/` L1, scratch, L2, DDR, a shot and 1,187 log lines, taken on the tape screen with the tape stopped at the unit's 79.8 s, zcap in zprobe's place) against the emulator. Everything of the unit stays in `unit/`; the emulator reads it from there.

### The boot ROM's own code (`--rom FILE`)

```bash
cd emulator && ./op1emu --rom ../capture/2026-11-24/memory/rom.bin --syms syms.txt --disk out/disk ../firmware/open-field-os.ldr
```

- `--rom FILE` maps the owner's capture of the ROM (512 KiB at `0x04000000`, as the firmware's CPLBs map it) and runs its code for every call into it: src/rom.c is not used, but the OTP calls (they drive the OTP controller, not modelled; the serial stays made up). Without `--rom` src/rom.c answers, as before: the default, and the only way for anyone without their own capture (the ROM is Analog Devices'; it is in no file of the emulator). `tools/live_server.py --rom FILE` passes it on.
- The boot and the meter-page script run the same with it: the same frames in the same order, the same shots, the boot log the same but for the counts of cycles (the ROM's functions now take instructions). Speed: 98.8 M instructions a second against 95.9 for rom.c on the same script.
- **rom.c against the ROM**: `op1emu --rom-compare ROM [N [ADDR]]` calls each rom.c function and the ROM's own code on the same registers and memory (N random inputs a function, 2,000 by default here, plus edge cases: zeros of both signs, denormals, the smallest normal, Infs, quiet and signalling NaNs, the largest float, 2^23, 2^31, 2^32, INT_MIN, divisions by 0, overlapping buffers) and lists what differs; `--rom-call ROM ADDR R0..R3` makes one call (memory from `MEM=hex`, P0 from `P0=`). The comparison reads the user's own ROM file and keeps none of it.
- **Before: 20 of the 55 functions compared were bit-exact on every input tried; after: 39.** Wrong guesses found and fixed (each measured, not guessed): `0x04022340` is a 64-bit shift **left** (the clock calls it with 0 on the unit, so it did no harm); `0x040217d0` is greater **or equal**; `0x0402101c` converts the **magnitude** (-1.5 gives 1; above 2^24 its shift count wraps as the core's register shifts do: 5e9 gives 5e9 - 2^32, 2^64 gives 1); `0x04021bdc` takes a signed 32-bit value with 15 fraction bits (the guess took only the low 16 bits); `0x0401d8e4` is tan(x) of a Q31 x in radians, 0 beyond pi/4 (the guess was tan(pi x / 2): a filter's coefficient at `0x8f00635a` was wrong); **`0x040230c4` is a forward copy of R2 bytes** (taken for an 8-byte atomic store: with the firmware's 5 it wrote 3 bytes past each of 459 copies in 12 s); `0x040201c4` copies forward a byte at a time (overlapping buffers differ from a memmove; `0x04020218` is the memmove); strncmp answers -1/0/1. The ROM's own rules now in rom.c: the NaN an invalid operation makes (`0xffffffff`), which NaN operand comes back (add: the larger in magnitude, opposite signs of one magnitude invalid; multiply: with the product's sign, against a zero or a NaN invalid), the divide's denormals (taken as (1 + m 2^-23) 2^-127, a quotient of 2^-126 or less flushed, x / +-1 the dividend), NaN to int, fract16, fract32 saturating by sign, floorf's NaN (+-2^31) and -0, frexpf on the bits, modff's NaN, float to double's NaN, _FDtest's -2 for a denormal, the libm functions' edges (a log of anything negative -Inf, of +Inf the log of the largest float; exp of a NaN, results below the normal range 0; sqrt of a denormal a signed zero, of a negative number 0xffffff00 | its exponent; asin outside [-1, 1] 0; sin and cos of an Inf or NaN 0).
- Left, and why: the eight integer divisions differ only when dividing by 0 (the ROM's routine leaves its own pattern, e.g. 0x12345678 / 0 gives 0x16e5d4c3); logf, log10f, expf, sqrtf, asinf, atan2f are within 1 ulp (asinf 3) in 15 to 40 % of ordinary inputs; sinf and cosf also beyond a few hundred radians (another range reduction), fmodf when the quotient is past 2^24, tan within about 16 of the Q31 result. Matching them bit for bit needs their algorithms; with `--rom` they are the ROM's.

### Three faults of the core

| Fault | Effect before | Evidence | Fix |
| --- | --- | --- | --- |
| The mixed 32-bit multiply shifted left | divisions by constants doubled: the tape browser (shift + tape) stopped the firmware (`op1_heap_bf[41]: op1_heap_malloc error`, then `exception caught`) | the reference, "MAC Operation" and the (M) option (above) | no shift when mixed; `--self-test mult` |
| An unsigned fraction from A1:0 saturated as signed; `Rpair = (A1:0 op= R * R)` wrote one register; A1:0 not saturated | none seen | the reference's M32MMOD tables, Mac32WithMv; the self-test | saturated to 0.32; both registers; A1:0 to 72 bits in its format |
| **LSETUP with an immediate count of 0 ran its body once** | the firmware's 860 "loop until a jump leaves" (220 ran in a boot) went on as software loops (a jump back after the bottom: right results, a jump more a turn); the CPLB install has no jump back, so **only the first data and instruction CPLB were installed** | the reference's uimm10: range 1..0x3ff and 0xffffffff, "iencode 0xffffffff:0"; LoopSetup: "a constant loop count of -1 ... loads the counter with the value 0xffffffff" | LC = 0xffffffff |
| LSETUPLEZ (LOP 10 in the second word) skipped only at 0; the halved forms (`LC = P >> 1`) ignored LOP | a negative count would have looped about 2^32 times (42 such loops in the image) | the reference's LoopSetup table (LOP 01 LSETUPZ, 10 LSETUPLEZ) | skipped at a count <= 0 (signed) for LEZ, in both forms |

With these the boot log, every frame and every shot of the speed bench's script (`input/meter-page.txt`, `--no-sport`) are the same as the stable build's but for: the counts of cycles and ms (the loop fix saves a jump a turn: the boot is faster, `[init screens (16)]` 1,752 ms against 1,903), one heap allocation 16 bytes larger (the OS heap's top chunk `8ce02868` -> `8ce02878`, fx train's and meter's documents 16 bytes on: a size computed with a mixed multiply), and the drum samples' load lines in another order (threads' timing). The frames are the same pictures in the same order, some a 100 ms step earlier.

### CPLBs: installed and checked as on the unit

- **The tables** (the firmware's start-up, `0x11a08b80`, two passes over each table, locked entries first): data `0x8491b6c0`, instructions `0x8491b720`. After boot (`cplb:` lines at the end of `emu.log`; before the loop fix only D0 and I0 were there):

| | Pages | Properties |
| --- | --- | --- |
| D0, I0 | L2 `0x08000000`, 256 KiB | `0x0004109d` / `0x00041005`: valid, user read/write, supervisor write, dirty, write-back cacheable |
| D1-D2, I1-I2 | ROM `0x04000000`, `0x04040000`, 256 KiB each | the same |
| D3-D6, I3-I6 | DDR `0x80000000`..`0x8fffffff`, four 64 MiB pages | `0x0008109d` / `0x00081005` |
| D7, D10 | `0x70000000` (the display's bus), `0x38000000`, 4 KiB each, not cacheable | `0x0001009d` |
| D8-D9, I7-I8 | `0x40000000`..`0x47ffffff`, two 64 MiB pages | `0x0008109d` / `0x00081005` |

  Defaults: data `0x00000f00` (L1: no fault on a miss, all access; system memory: a miss faults), instructions `0x00000300` (L1 only). DMEM_CONTROL and IMEM_CONTROL `0x207` (bit 1: CPLBs on). No entry is locked (the unit's `[0x11906208]`, the end of the locked pass, is `0x1fc00100` as in the emulator).
- **What the unit says**: zcap reads only memory a valid data CPLB covers, and on the unit it read 256 KiB of L2 (D0's size, of L2's 1 MiB), all 512 KiB of the ROM (D1, D2) and all of DDR (D3-D6): the unit had at least these seven installed, the emulator had one. The core MMRs were not captured.
- **The model** (`src/emu.c`, "CPLBs"): the core's reads, writes and fetches go through tables of pages for the present mode (user or supervisor), rebuilt when a CPLB register is written; a page goes through at once when one whole entry, or the default, allows the access for the whole page; anything else is checked access by access and raises what the hardware raises (EXCAUSE 0x26 data miss, 0x23 protection, 0x27 multiple hit; 0x2c, 0x2b, 0x2d for fetches), with DCPLB_STATUS / FAULT_ADDR set, through the firmware's own exception handler. MMR space is not checked (the tables cover none of it and the firmware reads it all along). rom.c's memory functions check their ranges too, as the ROM's code would. `--no-cplb` turns it off. A pack that reads past the end of DDR, into L2 above 256 KiB or into unmapped space now faults in the emulator as on the unit. In the boot and the scripts so far: 0 faults.
- **Tested** (`op1emu --self-test cplb`): entries installed through the registers, then loads, stores and a fetch in user and supervisor mode: a user store to a read-only page and a store to a page without DIRTY raise 0x23, a load with no entry 0x26, a load in two entries 0x27, a fetch with no entry 0x2c, each at the vector with RETX, the fault address and the status bits right; the allowed ones go through, an MMR is not checked: 10 of 10.
- Not modelled: the user/supervisor split of instruction fetches through the decoded-instruction cache (every instruction entry allows user reads, so it does not matter for this firmware), cacheability.

### The memory at the capture's moment, page by page

```bash
cd emulator && ./op1emu --syms syms.txt --disk DISK --dump-at 79800 DUMPDIR --max 11500000000 ../firmware/open-field-os.ldr
```

```bash
cd emulator && python3 -I tools/capture_diff.py ../capture/2026-11-24-run2 DUMPDIR --regions REGIONS
```

`--dump-at MS DIR` writes the capture's regions in its formats (`memory/l1a.bin`, `l1b.bin`, `scratch.bin`, `l2.bin`, `ddr.bin`, `ddr-hashes.bin`, `partition-table.bin`, `shots/tape.raw`, `info.txt` with the tasks). `tools/capture_diff.py` compares a capture with a dump (no data of the unit in it). The disk: the unit's copy of the morning (`dump/2026-11-24`) with the packs the unit ran at the capture (found in its log and its DDR): deck 17 (the dump's), meter 8, beignet 2, zcap 2, no zprobe; sound on; the dump at 79.8 s like the capture's memory step.

| DDR, 65,536 pages of 4 KiB | Pages | Why |
| --- | --- | --- |
| The same | 17,748 (69 MiB): 12,546 both zeros, 427 both the image's bytes, 4,775 the same other data | |
| The unit's never written since power-on, the emulator's zeros | 35,459 (139 MiB) | the DRAM cells' own pattern (many `0x55`, `0xaa`), all in memory nothing uses: expected |
| The bootloader's copy of the firmware file at `0x8a000000` | 514 | te-boot leaves `open-field-os.ldr` there byte for byte: **now put there by the emulator too** |
| Other data on the unit where the emulator has zeros, outside the image | 5,848 | in unused memory below `0x84000000` and between the image's parts; not looked at page by page: likely older data from before the last start (DDR keeps its contents across a restart) or the power-up pattern too faint for the test; the base's and packs' working memory also sits about 549 KB further on the unit (below) |
| The OS heap (`0x8c0e4234`, 20 MiB) | 3,231 | its contents and layout depend on the tape and effects loaded (below) |
| heap0 (`0x8d518598`, 27.5 MiB), the tape cache (`0x8f021280`, 12 MiB) | 827, 1,463 | the tape: the unit was on tape 7, the emulator's disk on tape 6 |
| The frames (`0x88000000`, `0x8c000000`) | 120 | the screens (below) |
| The image's data and bss | about 150 | USB structures (the unit was on USB, the capture's MIDI; not modelled), sixteen 16 KiB ring buffers' counts, the FM radio's state, the eMMC partition table's open flags (tape 7), timing |

- **The disk copy is older than the capture**, and that explains most of what differs: the unit was on **tape 7 at 3:58:07, 76.1 BPM, SPD +8** (the shot), the morning's copy boots tape 6 at 0:22:19; the unit had **beignet as its master effect** (its log: `memory: beignet for the master is given 1408 bytes`, 4,118 calls a period), which the copy has not. So the base's working memory differs by about 549 KB (deck's at `0x800dd3c0` on the unit, `0x80057180` here; zcap's at `0x801ba000` and `0x80134000`), the audio load (`aud 16.7%` against 9.9 %), and the OS heap's top (`8ce84198` on the unit, `8ce84858` here: 1,728 bytes, against 0.5 MiB with the stock disk). For a closer comparison, the next capture should come with a copy of `user/*.json` taken the same day.
- **L1 and L2**: L1 data A 17 % of 16 KiB differ (the kernel's and interrupts' stacks, the running task), L1 data B 18 % of 32 KiB (the SPORT buffers at `0x119005a0`: different sound; the tape's state at `0x11905a..`), scratch 1.4 % (descriptors, stacks), L2 5 % of 256 KiB (the RTC's struct tm at `0x08014440`, buffers).
- **The screen**: the unit's shot and the emulator's frame differ in 36,998 of 103,680 pixels, all of it the other tape (the header's tape, time, BPM, speed, loop, the lanes). Real ROM and rom.c give the same frame.
- **The log**: the unit's 379 lines from 8.6 to 70 s and the emulator's: the same tags and kinds of lines; the unit's have beignet's effect lines (the master effect, above), 22 lines `save_mod: the values written into the tape` that the emulator's run has not (not looked into), and a minute's `rtc` line (now the emulator's too, below).

### The tapes' audio: one block off, fixed

The deck agent saw deck's waveforms in the emulator play the chunk before (a lone block: silence). The firmware's own reads settle it: the tape engine reads map value b at the partition's byte offset b << 17 ("The eMMC's raw partitions and the tapes' audio", above, has the evidence); `tools/make_tapes.py` wrote it one 128 KiB block later. Fixed, `disk/.emmc.img` made again (7,990 blocks, the same audio one block earlier); with it all 58 cache buffers the engine filled in a run held exactly the export's frames of their own segment (the old image: 52 the segment before).

### Speed

The speed bench (`input/meter-page.txt`, `--no-sport`, 2.2 G instructions, the invented disk), the stable build and this one side by side, the order swapped each time: in instructions a second the new build is 2.4 to 4 % behind (about 2.5 % is the CPLB checking, which `--no-cplb` gives back; the rest is the loop fix: the instructions it took away were cheap jumps, so each one left does more); in what the live view shows, the unit's time a second of the host's, it is level (−0.2 % to +1.6 %): the same 2.2 G instructions now carry the unit to 27.60 s instead of 26.52 s. Looked for and not found: the CPLB slow path (2.1 M calls in 1 G instructions, all MMR accesses that were slow already), rom.c's range checks (no cost measured), separate page tables (now one, `emu_page` itself, when every mode has the same access).

### The real-time clock

The firmware reads the time from one word, RTC0's clock at `0x200d1280` (its ADI driver `0x8fcc9f16`), packed: seconds 5:0, minutes 11:6, hours 16:12, days since 1970-01-01 from bit 17 (the unpacking `0x8fcc9e26`, its base date at `0x8491c270`). The unit keeps local time ("RTC: 24/11 2026 13:51:00" at 13:51 on this Mac). The firmware's reading of the day count skips 2000-12-30 and -31: the day after 2000-12-29 reads as 2001-01-01 and every later day two days on (measured by setting the word: the same with the ROM's code and with rom.c), so the unit's word for today is the plain count less two, and the emulator writes it so (the live view's first line: "RTC: 24/11 2026 15:09:13"). The day field has 15 bits: the firmware's clock ends in 2059. `--rtc host` reads the Mac's local time at every read (the live view passes it), `--rtc now` or `--rtc YYYY-MM-DDTHH:MM:SS` starts there and runs on the unit's time; without `--rtc` the word reads 0 (1970) as before, so batch runs stay repeatable. A write sets it.

### The keyboard controller's requests (not answered yet)

Request 0x33, every turn of the main loop (`0x8c0dcd2a`), belongs to `UsbControl.cpp`: its answer lands at `0x0801b120`, byte 4 must be 0 and byte 5 × 10 is a current in mA, logged as "not enumerated within 3 seconds. set charger iLim %dmA" below 500: the charger's current limit while USB enumerates. 0x05, 0x73, 0x4c at the start are not read yet. The volume knob is not among them: the owner's word, and nothing in the firmware reads one (the page's knob now sets the browser's level).

### For the owner: what to try

- `emulator/live.sh` as before (rom.c). To run the ROM's own code: `python3 -I tools/live_server.py --rom ../capture/2026-11-24/memory/rom.bin` (stop the other server first).
- Shift + tape: TE's tape browser, as on the unit.
- The clock: the log's `rtc` line reads the Mac's date and time (on the minute; the first at the start).
- The volume knob on the page: wheel or drag, the level of the browser's sound.
- The tapes' audio now plays the right chunk: deck's waveforms and what is heard follow the owner's export.

## Checkpoint log

Times are the night's clock (started about 23:15).

1. 23:40 — LDR parsed, every record loaded at its address; entry `0x11a00000`.
2. 23:50 — GDB's bfin-sim.c runs the first instructions after the Blackfin+ forms were added.
3. 00:00 — The boot ROM's library (functions the firmware calls in ROM) done in HLE as far as the boot needs.
4. 00:05 — **FreeRTOS starts its tasks; the firmware's own log lines come out** (`main[303]: Start the scheduler`, `[cdc init (0)]`, `[nordic init (1)]`, `[init rtc (2)]`, `rsi[204]: Setting clockdiv…`). Stopped at the eMMC controller.
5. 00:25 — The disk in HLE (yaffs2's functions answered from a host folder). **open-field's loader loads all 11 packs** from `user/pk` and joins them; its lines match the unit's.
6. 00:40 — The start screen in the emulator's frame buffer: `1.7.3 - open-field 0.14`.
7. 00:50 — The firmware's own DSP self-test (`fract_test.cpp`) passes after two fixes it pointed at; `[init dsp (9)]`, `create_screens()`, the base's `cards:` lines and `[init op1 (10)]` run. The boot stops at the first file of the factory content we do not have (`user/synth_slots.json`).
8. 01:20 — Stand-in factory content (invented: `emulator/tools/standin_content.py`), the I2C transfers and the keyboard controller's key map in HLE: `[load patches (11)]` .. `[master params (13)]`.
9. 01:40 — Box2D (the tombola's physics) asserted until the Blackfin+ loop form `LSETUP .. LC = Pn` with bits 10-11 of its second word set was read as a loop of no trips when Pn is 0. Then `[create controllers (14)]` .. `[init screens (16)]`, `mfi init`, `codec init`, `audio init`, `usb init`: the emulated log reaches the unit's 4.30 s.
10. 02:10 — The codec answers (id `0x6360`, its ready bits), the display's TE pulse (PINT2) paces the display thread: **the main loop runs**, the base's first frame, `folders`, `door`, `effects`, `engines`, deck, markers, meter and the others' start lines; TE's tape screen, then deck's.
11. 02:30 — **Keys and knobs from a script**: meter's page opens with shift and the metronome key, the blue knob sets 7/4, the page closes.
12. 02:50 — Yaffs's background worker no longer spins (the unit's idle task runs again); five more ROM functions named.
13. 03:20 — **Frames are cleared as on the unit** (CRC0 in fill mode with its DMA): the stock tempo screen and meter's page now draw on black, and meter's page matches the simulator's preview of it.
14. 04:00 — Frames at 60 a second, as on the unit (unanswered keyboard-controller requests no longer busy-wait their timeout); log tags in small letters as the unit writes them; a profiler.

## The emulator, part by part

### The core: GDB's bfin-sim.c, with the Blackfin+ forms

`emulator/core/bfin-sim.c` is GDB 14.2's Blackfin instruction semantics (GPL-3), compiled outside GDB against a small stand-in for GDB's sim framework (`core/sim-main.h`, `core/emu_bus.h`). Memory goes through flat 4 KiB pages. Changes to it, each marked `open-field emulator` in the source:

| Change | Evidence |
| --- | --- |
| The 8-byte forms `DAxx imm32 0000` (any register by its group and number = imm32), `D800 imm32 flags` (absolute load/store), `DE00`/`DC00` (CALL/JUMP to imm32) | `tools/bfin_sweep.py` documents three; a census of the code records (`emulator/tools/census.py`, `census_d800.py`) found every `w3` of D800 in use and the register indexes of DA. The width field of D800 was settled from known variables: `0x11905a4d` (a byte) is stored with width 2, `0x84c62228` (signed 16-bit varispeed) is loaded with width 1 and bit 6, and width 3 is a half register (a high half loaded, then read as the high half by the next instruction) |
| These 8-byte forms are not multi-issue | GDB ran the "slots" at +4 and +6 of every 8-byte instruction |
| LSETUP with an immediate count (`E0Cx`/`E0Dx`): start at PC+4, count = `(w0 & 0xF) << 6 | w1 >> 10` | `bfin_sweep.py` |
| LSETUP with its count from a P register and bits 10-11 of the second word set (`E0Ax` with `10` there): **a loop of no trips when the count is 0** (it jumps past the loop's bottom); with any other count a normal loop | Box2D's broad phase asserted (`b2BroadPhase.cpp:218`) with a count of 0 run once; with the count read as n+1 the start failed earlier. `--loop-mode N` keeps the other readings for tests. Not proved on the unit |
| A P-register access in the third slot of a multi-issue instruction, and every other combination the old rules refuse, is run | The firmware is valid Blackfin+ code (a load and a store through two P registers in one instruction at `0x11a09de8`) |
| **A slot's half-register load keeps the other half as the instruction leaves it** (the newest value queued for the register: slot 0's result or the other slot's load), 2026-11-28 | GDB's half loads queue the whole register, the other half read from the register: with slot 0's write queued, slot 0's half was lost. Box2D's pipelined loops (`Rn.H = Rn.L + Rm.L (NS) \|\| W[P ++ P] = Rn.H \|\| Rn.L = W[P ++ P]`) kept wrong stabbing counts and the tombola asserted; `--self-test slots`; "The tombola's assert" below |
| **Register writes inside a multi-issue instruction are queued to its end** (`_SET_CORE32REG_IDX` and `reg_write`) | GDB wrote slot 0's result at once; FreeRTOS's heap init (`0x8c04ec94`) must store the old R0, and rapidxml's scanner loads through a P register in the same instruction that sets it |
| The 32-bit multiplies (dsp32mult with op1 = 1): `R = R * R (mode)`, `(R1:0) = R * R`, `(A1:0) op= R * R` with extraction; a 72-bit accumulator with no saturation; convergent rounding when RND_MOD is clear | The toolchain's own `bfin-elf-objdump` (2.29.51, from open-xy) prints them; the bit fields were read off 15 such forms. The firmware's DSP self-test (`fract_test.cpp:628, 641, 642`) asserted until the accumulator and the rounding were right |
| `Rn = !CC` (CC2dreg op 2) | `bfin_sweep.py` names it; used at `0x8c05024e` |
| Add and subtract with carry (dsp32alu aopcde 25) | The high words of a 64-bit difference of cycle counts, `0x8c053ae2` |
| IDLE waits for the next event: the emulator jumps its clock (and CYCLES) | |
| `DMEM_CONTROL`/`IMEM_CONTROL` read with bit 0 set | the base logs `control 0x00000207` on the unit; it read `0x206` before |

`./op1emu --decode-test` over all 3996 distinct 32-bit forms the disassembler prints refuses only `CMUL` and two artefacts.

### A fault found: the mixed 32-bit multiply was shifted (2026-11-24, while testing meter; fixed 15:00)

**What the owner saw.** In the live session `out/live/s-81110` (stable `op1emu` of 13:32, meter v7), shift held and then the tape key, with the tape playing and meter's page open, stopped the firmware at 26.245 s: `op1_heap_bf[41]: op1_heap_malloc error`, `exception caught … ADI_EXC_0`, call stack `0x8fcc557a`, `0x8fcc503c`, `0x8d4e63c4` (operator new, `0x8d4e63bc` → `op1_heap_malloc` `0x8d4e42a4`), `0x8c03e3c8` (a `std::string` growing its room), `0x8c03efac`, `0x8c086148`, `0x8c086288` (copying records of 28 bytes), `0x8c0d7490` (`tape_browser_controller.cpp`: its vector of tapes grown). The unit does nothing of the kind (the owner, meter v8 on the unit: "no crashes when pressing tape"; no `op1_heap_malloc error` in any of the unit's logs). (The live view's shift had stayed down from 22.011 s: the tape key was shift + tape, which opens TE's tape browser.)

**Not meter's.** Batch runs of the same stable build (`--input`, niced): shift + tape with the tape playing opens the tape browser (it reads `user/tape01..03.json`) and stops the firmware **with meter v7's page open and also on the plain tape screen with no page opened** (there in a free: `0x8d4e43d6` ← `0x8d4e63d4` ← `0x8c085aee` ← `0x8c0d74dc` ← `0x8c0d76a8` ← `0x8c0bceaa`). The tape key alone, in tape mode, does nothing in either case.

**The cause.** The browser works out how many records its vector holds, (end − begin) / 28, as `R3 = R2 * R3 (M,T)` with R3 = `0x92492493`, then `R3 >>>= 4` (`0x8c0d73de`, again at `0x8c0d74c2`). That gives n / 28 only if the mixed (signed × unsigned) fractional multiply-high is **not** shifted left: 0x92492493 = ⌈2^36 / 28⌉. `decode_bfplus_mult32` (`core/bfin-sim.c`) shifted every signed fractional product left by one, mixed ones too (`if (!integer && is_signed)`). `./op1emu --exec-test c331 20d3 0 0 8c 92492493` (five records, 140 bytes) answered R3 = `0xa0`, so 10 records; the hardware's answer is `0x50`, 5. The vector then copied twice the records it holds, and the copies read strings of garbage: a huge `new` (the owner's stack) or a free of something never allocated. GDB's own 16-bit multiplies shift only when the multiply is not mixed (`decode_multfunc`: `if (!MM && …)`), and the compiler relies on that.

**The fix** (one condition), built and tried in a copy of the emulator (in the session's scratch folder; `emulator/` not touched):

```c
-  if (!integer && is_signed)
+  if (!integer && is_signed && !mixed)
```

(in `decode_bfplus_mult32`, where `prod` is shifted; the accumulator path uses the same `prod`). With it: `--exec-test` gives `0x50`, `0x10`, `0xa0`, `0xfffffff6` for 140, 28, 280 and −16 bytes (5, 1, 10 and 0 records after `>>> 4` and the sign step); the boot's DSP self-test (`fract_test.cpp`, `[init dsp (9)]: done`) still passes; shift + tape with the tape playing opens TE's tape browser (STUDIO 4-TRACK, REELS, the unit's eight tapes by their labels in `user/tape_index.json`) and nothing stops, both from the plain tape screen and with meter v8's page open.

**Fixed in `emulator/`** (2026-11-24, with the reference's word for it: the ADSP-BF70x Blackfin+ Programming Reference, "MAC Operation": "Unsigned fractional, integer, and mixed modes do not perform a shift for sign bit correction"; its (M) option: "a signed fractional operand by an unsigned fractional operand with no left-shift correction"). The 32-bit multiplies are now tested form by form against a model written from the reference (`op1emu --self-test mult`, below): 7,372,800 cases, 0 mismatches; the old shift gives 899,673. The test found two more faults, both fixed: an unsigned fraction (FU, TFU) taken out of A1:0 was saturated as a signed one, and `Rpair = (A1:0 op= R * R)` wrote one register. Shift + tape with the tape playing opens the tape browser (the unit's eight tapes by their labels, tape 6 selected) with nothing stopping, the tape key, play and stop after it.

**How far it reaches.** About 62 instructions of the image have exactly this form (`0xc331 …`, mixed, truncated, 32-bit); the ones read are divisions by constants (vector sizes of records that are not a power of two). Any list in the emulator sized that way was wrong until the fix: worth re-checking what was seen of lists (browsers, menus) before it.

### The memory map

L1 data A `0x11800000` (32 KiB), L1 data B `0x11900000` (32 KiB), L1 code `0x11a00000` (64 KiB), L1 scratch `0x11b00000` (16 KiB), L2 `0x08000000` (1 MiB), DDR `0x80000000` (256 MiB). Core MMRs are at **`0x1fc00000`** on this core (not `0xffe00000`). System MMRs are at `0x2000xxxx`. Misaligned word accesses work, also across a page (the firmware does them). Boot ROM data the firmware reads (the C library's ctype tables, float constants) is mapped at `0x04023000..0x04025000` with values the emulator writes.

### The state at entry

As after a core reset: IPEND = RST | IRPTEN, IMASK = 0x1f, SYSCFG = 0x30. Assumed, not read: te-boot is taken to start the OS through a core reset with the software vector, which the OS itself sets (`RCU0_SVECT0` at `0x20000020` = `0x11a00000`). The OS's start-up (RAISE 15, RTI out of the reset level) is written for that state.

### Interrupts

The core event controller is GDB's logic, ported (`emu.c`). Blackfin+ additions: `CEC_SID` at `0x1fc02118` holds the system interrupt being served. All system interrupts reach the core as IVG11: the firmware sets EVT11 to `0x11a09ef8`, which reads `CEC_SID`, calls the handler from a table at `0x11905d48` (indexed through the bytes at `0x1190623c`) and writes the number to `SEC0_END`. Every system source goes through the same wrapper `0x11a090a0` with the driver's object as its argument.

**SYSCFG bit 6** lets user mode use the supervisor's instructions. The FreeRTOS port sets it (`0x8c04f09c`) right before it starts the first task with an RTI to user mode, and the tasks then enter critical sections with `CLI`.

The sources the firmware enables, as the emulator's `sec:` lines show: 1, 22 (PINT2: the display's TE, modelled), 35, 45-47 (one driver, its object `{45, 46, 47, 8}`), 49 and 52 (the two UARTs), 59, 61, 77, 78. Only 22 is raised by the emulator.

### The boot ROM's library (HLE)

The firmware calls 59 functions in the BF707's boot ROM (`0x0401xxxx`-`0x0402xxxx`), which is not in the firmware file. `emulator/tools/rom_calls.py` lists them with their call counts and first callers. 57 are done in C (`emulator/src/rom.c`), each named from its call sites; the evidence is next to each one in `rom.c`.

| ROM address | What | How it was named |
| --- | --- | --- |
| `0x040218e2`, `0x040218e0`, `0x04021ac0`, `0x040219e4` | float add, sub, mul, div | `x * 1024.0`, `+ 0.5` before `float_to_int`; sub is two bytes before add |
| `0x04021854`, `0x040218a0` | int and unsigned to float | an int loop index, a `W[..] (Z)` |
| `0x04020fd8`, `0x0402101c` | float to int; float to unsigned **of the magnitude** (measured on the ROM: -1.5 gives 1, a 6-bit shift count above 2^24) | `(x + 0.5)` then stored as an int; a float stored as an unsigned 16-bit in Box2D |
| `0x04021310`, `0x040212cc`, `0x04021bdc` | float to fract16, float to fract32, **a signed 32-bit value with 15 fraction bits to float** (measured: magnitude saturated, truncated to 24 bits) | results PACKed as halves; `>>> 4` of a Q31 |
| `0x040217d0`, `0x040217fc` | float compare **greater or equal** (measured), less: CC | the branch right after |
| `0x04015188`, `0x0401cfb8`, `0x04010d54` | cosf, sinf, asinf | a 2×2 rotation built at `0x8c06c0a8`; Box2D's polygon check (`b2PolygonShape.cpp:195`) asserted with acosf |
| `0x0401a450`, `0x0401a76c`, `0x04016a40` | log10f, logf, expf | `3986.3 * log10(f / 440)` (cents); `exp(log(x) * y)` |
| `0x0401d7e0`, `0x04017760`, `0x0401adec` | sqrtf (GUESS), fmodf (GUESS), modff | |
| `0x040175a4`, `0x04011354`, `0x04017868` | floorf, atan2f, frexpf (GUESSES) | the tempo screen; a phase divided by 2π; an int out-parameter compared with 0x4000 |
| `0x0401d8e4` | **tan(x) of a Q31 x in radians**, for \|x\| up to pi/4 (then 0x7fffffff), 0 beyond (measured; the guess was tan(pi/2 x)) | |
| `0x0402058c`, `0x04020610`, `0x0402279c`, `0x0402287c` | int div, uint div, int mod, uint mod (signs GUESSED) | ring-buffer index wrap; `0x20000000 / x` |
| `0x04020a70`, `0x04020b84` | divmod: quotient in R0, remainder in R1 | `x % 10 + '0'` read from R1 in number printing |
| `0x04020b22`, `0x04020c02`, `0x040224a2`, `0x04022340` | int64 and uint64 division, int64 multiply, **uint64 shift left** (measured; the guess was right: harmless, the clock calls it with 0) | 64-bit operands in R1:R0 and R3:R2; years × 31,536,000 in the RTC code; the firmware's clock (a division by 0 there stopped the clock) |
| `0x04020f84`, `0x0402173c` | float to double, uint64 to float (GUESSES) | scanf's `L` case; a 64-bit count |
| `0x04020218`, `0x040201c4`, `0x04022ea8`, `0x04023048`, `0x04023068` | memmove (overlap handled), memcpy (forward a byte at a time: measured with overlapping buffers), memset, memchr, memcmp | `0x040201c4` was first taken for a cache operation: the firmware version read as an empty string until it copied |
| string functions | strcmp, strncmp, strcpy, strncpy, strchr, strrchr, strcat, strstr, strpbrk | |
| `0x04022a84` | the compiler's `switch`: N, N values, the default target, N targets | printf's tables of flag and length letters |
| `0x04022e6c`, `0x04023434`, `0x04023564` | Dinkumware `_FDtest`, `_FDscale`, `_FDnorm` | the C library's float classification in printf |
| `0x040230c4` | **memcpy of R2 bytes, forward** (measured; the guess, an 8-byte atomic store, wrote 3 bytes past each 5-byte copy) | |
| `0x04000054`, `0x04000048` | the ROM's OTP init and read | the firmware reads its serial number from OTP: the emulator gives `EMULATOR0000000000` |

Not done yet: `0x040204ec` (one call, in yaffs, not reached) and `0x04020860` (in the audio driver). A ROM function not in the table stops the emulator with its address and caller (with `--rom`, the ROM's own code runs them). Every function has been measured against the ROM's own code since 2026-11-24 ("Fidelity against the unit"): the basic float operations, conversions, string and memory functions match it bit for bit, NaNs and denormals included; libm differs by an ulp in a fraction of cases.

### Peripherals, as register models

| Block | Address | Model | Evidence |
| --- | --- | --- | --- |
| Core timer | `0x1fc03000` | GDB's model; IVG6 | FreeRTOS's tick: TPERIOD 400,000 at 400 MHz (`0x8c04f00c`) |
| SEC0 | `0x20004000` | per source SCTL (enable, priority) and pending; one source at a time to the core as IVG11 with CEC_SID; END finishes it | the IVG11 handler above |
| CGU0 | `0x20002000` | registers stored; STAT (+8) says PLL on and locked | the firmware waits for bit 2 of +8 at `0x8fcc8f0a` |
| PINT2 | `0x20041200` | ADI's pin interrupt layout; pin 7 pulsed 60 times a second: the display's TE line | SEC source 22's driver object holds `0x20041200`; the display driver (`boe_239.cpp`) registers its handler for mask `0x80` (`0x8c0de3ce`); that handler hands the display thread its next frame |
| CRC0, CRC1 in fill mode, and their DMA channels | `0x200b0000`, `0x200b1000`; DMA `0x200a1000`, `0x200a3000` | when the CRC's CTL is started in fill mode, the emulator writes the fill value over the DMA's 2D region at once and reads the DMA as idle; a region outside memory (the display's bus at `0x70000000`) is skipped | the frame clear `0x8c0e4110`, called at the start of each full redraw: count 480 × 224 / 2 words, fill value 0, the DMA's 28 × 16 bytes of each 512-byte column. Without it every screen was drawn over the last (a watch on one pixel showed no CPU write of 0) |
| everything else | | a store that keeps what was written and returns 0 at first; the first read and write of every address is logged in `out/emu.log` | |

### Devices answered at a function (HLE)

| Function | What the emulator does | Evidence |
| --- | --- | --- |
| The disk: yaffs2's functions at `0x8c0a2900..0x8c0a57d4` | open, close, read, write, lseek, stat, unlink, rename, mkdir, rmdir, opendir/readdir, free space and the rest answered from `out/disk` on the host (`src/hle_fs.c`); mount, sync, unmount, background collection and the device's write-back do nothing | the names from the firmware's own strings (`yaffs_te_drv.c`, `yaffsfs.c`) and the arguments at the call sites in TE's file layer (`0x8c051b58..0x8c052080`) |
| eMMC init `0x8d5014b4` | returns 0 | the disk is above it |
| SPI flash read `0x8c055fb4` | fails | the unit's metadata (serial, calibration) is in the flash: the firmware logs "failed to read metadata from spi" and goes on |
| I2C transfer `0x8c0e3684` | the codec (`0x1a`) as a register file: id 0 = `0x6360`, bit 7 of `0x1880` and `0x1980` set (the start waits for them), the rest as written; the class-D (`0x38`) answers its id `0x42` (as the unit's log: "chip id ok (42)"); the touch/other device `0x10` answers 13; everything else reads 0 | `Codec.cpp`'s "Invalid device ID, expected 0x6360"; the waits at `0x8c0db1b0`, `0x8c0db1c6`; `class_d.cpp`'s range check `0x8c0dee64` |
| Keyboard controller request `0x8c0567f0` | the key map request (0x41) gets the answer 0x42 with 8 bytes, no key down, after the 2,158,616 cycles the unit's answer took; **every other request fails at once** (0x05, 0x73, 0x4c at the start; 0x33 every turn of the main loop) | the loader's own line on the unit: `keys at the start 00000000 00000000 (answer 0x42, 8 bytes, 2158616 cycles)`; the real function waits out its timeout (100 ms) in a busy loop when no answer comes |
| The log `0x8c053a20`, asserts `0x8c053a50` | printed as the unit prints them (`%4u.%03u.%03u: L tag[line]: text`) | `docs/firmware-interfaces.md` |
| FreeRTOS's context switch `0x8c04f1ac` | watched: each task's switches, saved PC and frames go to `out/stderr.txt` at the stop | |
| Keys and knobs (`--input`) | from a hook in the main thread's loop (`0x8c0b2ee6`, right before its 8 ms sleep) the emulator calls the key thread's post function `0x8c0b2794` with the record the keyboard's message handler would make ({key, 127 or 0, the clock}) and its wake function `0x8c0b2530`; a turn adds 2 a step to the knob's counter at `0x8497d808` and wakes the key thread | the keyboard message handler `0x8fca5436` does exactly these two calls for each changed key; the key thread's loop takes the counters' even part, 1024 a step |

### The disk (`emulator/disk/`, made by `tools/make_disk.py`)

- The folders of the unit's listing (`unit/listing-after.json`).
- `content/display/*.svg` and `content/kerntable.json`: the unit's own pictures from `display/`.
- `user/pk/*.pack`: the pack files that match the unit's log by name, version and length. deck and meter: the unit runs deck 2 and meter 4, whose files were not found; the newest local builds are used (deck 17, meter 7). `disk/manifest.json` says where each file came from.
- **Invented** (`tools/standin_content.py`, every shape found by logging which JSON members the firmware asks for, `--json-keys`): `content/op1_factory.json` (synth, fx, lfo and drum types), synth and drum slots, presets, `content/op1.json`, `user/op1.json` (sequencer settings, the master's volumes, pans, EQ, effect and tricks), `user/tape_index.json`, `user/tapeNN.json` (8 empty tapes), `firmware.version`, `user/init_complete`. Values are plausible, not the unit's.
- `seed/user/empty_tape_map.bin`: a tape's block map as the firmware itself wrote it in an earlier run.

## The boot log against the unit's

The unit's log of the same image: `<a boot log of your unit>`.

```bash
cd emulator && python3 -I tools/logdiff.py out/boot.log <a boot log of your unit>
```

`emulator/tools/logmatch.py` takes each line of the unit's log up to a given line and looks for it in the emulated log. The kept run (`emulator/results/meter-page/`), up to `smx_usb[668]: usb device driver init done`:

```bash
cd emulator && python3 -I tools/logmatch.py results/meter-page/boot.log <a boot log of your unit> "smx_usb[668]"
```

**Of the unit's 149 lines to there: 72 are the same, 67 are the same line (tag and number) with other text, 10 are not in the emulated log** (`emulator/results/meter-page/logmatch-boot.txt`). What differs, and why:

| Lines | Why |
| --- | --- |
| The loader's `version`, `places of its own moved`, `is placed at`, `its sum as linked`, the cards' `version` for deck and meter | deck 17 and meter 7 in place of the unit's deck 2 and meter 4; every pack after deck is placed 11,840 bytes further, so their sums as linked differ too. The other packs' lines (bytes, checksums, places moved, names joined) are the unit's |
| Every count of cycles and ms (`read in … cycles`, `checksum … ok in …`, `[init dsp (9)]: done 4 ms`, the pictures' `in … cycles`) | **The emulator is not cycle-accurate**: one cycle an instruction, no cache misses, no DDR latency, no flash. The same work counts 1.7 to 7 times fewer cycles (the pictures: 5×, the loader's checksums: 1.7×); disk reads take no time |
| `keys at the start … (2159182 cycles)` | the unit's 2,158,616 cycles are waited out, plus the request's own instructions |
| fx train's `chain file` and `chain reconcile` lines, `guidescreen … (0 chapters)` | the stand-in content (no chain file, the defaults); the unit's chains and user guide are its own |
| `i2c[225]: twi.irq addr: 0x10, error: 6`, `i2c[173]: Error: 13` (10 lines) | the unit's device 0x10 fails and the I2C driver logs it; the emulator answers 13 at the driver's entry, so the driver's own lines are not written |

Lines the unit writes and the emulator writes too, word for word, include: every `[init … (n)]` heading, `firmware version 1.7.3`, the start screen's line, `control 0x00000207`, all of loopback's and fx train's `op1f_tape_art` lines but the cycles, `codec init`, `CS43131 init`, `audio init`, `usb init`, `usb device driver init done`. After `usb init` the emulator goes on with the lines the unit writes next (`EnableMicBias MIC_INTERNAL`, `SetMicBias`, `Enable CP2`, `enable line in input`, `enable silabs i2s`, `enable nordic i2s`, `create task jack_task`, `fm_radio`, the base's `m2 measure alive`, `folders`, `door`, `effects`, `engines` …); what the unit writes about its own tapes, samples and the nordic is not there.

The emulator also writes lines the unit does not: the stand-in content's gaps (`knobs not found`, `Invalid synth`, `validation failed`: about 200 lines), `failed to read metadata from spi`, `fm_radio[688]: tune frq: 8750` (the unit 8980: its own setting).

**Frames come at the unit's pace**: the base's cost line says `a frame every 16682/16682/16682` us (least, mean, most) on the idle tape screen; the unit's log has 13-17-34 ms while playing. Before 04:00 it said 6.5/68/118 ms: the emulator's profiler (`--profile MS`) showed the main thread spinning 90% of the time in a busy-wait delay (`0x11a002ec`, reading the clock `0x8c053ab0`) while it waited out the 100 ms timeout of keyboard-controller request 0x33, which it sends every turn of its loop (from `0x8c0dcd2e`). Unanswered requests now fail at once.

## Screens

All 480 × 216, from the frame the firmware handed to the display. The kept run: `emulator/results/meter-page/` (its script `meter-page.txt`, its log, `logmatch-boot.txt`).

| Shot | What |
| --- | --- |
| `emulator/out-run-0145/shots/01-start-screen-tape-assert.png` | The start screen, `1.7.3 - open-field 0.14` (first boot that reached it, 00:40) |
| `emulator/results/meter-page/01-tape.png` | deck 17's tape screen, an empty tape, stopped (5.5 s) |
| `emulator/results/meter-page/02-tempo.png` | TE's own tempo screen after the metronome key: SONG BPM 120, LINK, TAPE SPEED, FREE, 38 CMS, 15 IPS |
| `emulator/results/meter-page/03-tape-after-tempo.png` | back with the tape key |
| `emulator/results/meter-page/04-meter-page.png` | **meter 7's page** after shift and the metronome key: 4/4, four dots, SIMPLE, BEATS 4, NOTE 4 |
| `emulator/results/meter-page/05-meter-page-blue-3.png` | the blue knob three steps: **7/4, seven dots, ODD, BEATS 7** |
| `emulator/results/meter-page/06-tape-again.png` | the page closed with shift and the metronome key |
| `emulator/results/tempo-control/02-tempo.png` | the same tempo screen before the frame clear was modelled: drawn over the tape screen (kept as the evidence for the clear) |

The meter page in the emulator is the page as the firmware itself draws it from meter's document, and it matches the simulator's preview of v5's page (`unit/compare/meter-v5/meter-v5-4-4.png`) element for element. No shot of the unit's tape screen can be compared yet: `unit/shots/` show deck 2.

## What the emulator says about the packs

- **meter 7's page** opens with shift and the metronome key, takes the blue knob (4/4 to 7/4, SIMPLE to ODD, four dots to seven), writes the meter into the tape (`keeps: 'meter_sig' of 'meter' written into the tape (29 bytes)`), and closes. Its page as the firmware draws it matches the simulator's preview. This is the first time meter's page (v5 and later) has run on the unit's firmware: it has not been tried on the unit.
- Before the frame clear was modelled, the page was drawn over the tape screen. The stock tempo screen was drawn the same way (`results/tempo-control/02-tempo.png`), which showed the fault was the emulator's, not meter's.
- All packs' start lines match the unit's where the pack files are the same; nothing else of the packs' behaviour was compared yet.

## What is invented and not the unit's

- The state at entry; the CGU's starting values (VCO 800 MHz, CCLK 400 MHz).
- Every ROM function's behaviour is ours, from its call sites; the ones marked GUESS above could be wrong.
- The disk's factory content and tapes (above); deck and meter are not the unit's versions.
- The answers of the codec, the class-D, the keyboard controller (and its silence on every other request, where the unit answers), the SPI flash (none) and the OTP serial.
- The display's TE at exactly 60 Hz; the CRC fill done at once (on the unit it takes time while the CPU waits).
- No interrupt but the core timer and the TE: no SPORT (sound), UART (keyboard, nordic), USB, eMMC, timers. (USB: since 2026-11-26 the candidate's opt-in USB MIDI link raises SEC 77 for TE's MIDI events, "USB MIDI" above.) The firmware's real-time clock reads 1970 (its log files are named `log_1970-…`).
- Keys go in above the keyboard controller: the controller's own record of which keys are down (`+0x823c` of its object) never changes, so code that reads it (the base's door confirm page) sees no key. Since 2026-11-26 (candidate `emulator-usbmidi/`): `--kb-handler`, on with the USB MIDI link, gives keys 0..63 to the controller's own handler and the record follows ("USB MIDI" above).

## What's left, next steps

1. **The unit's disk, read only.** Copy `content/` and `user/*.json` from the unit (its disk mode, the owner's step) into `emulator/disk/` in place of the stand-ins; then the boot runs on the unit's own factory content and tapes. `make_disk.py` would take a folder of them.
2. **deck 2 and meter 4**: the unit's versions, from their sources' history, so the screens can be compared with `unit/shots/` (the shots there show deck 2's tape screen).
3. **Sound**: model SPORT0 (`0x2007e000/0x2007f000`, DMA `0x2004e000/0x2004e080`) with its DMA interrupt at the unit's rate, so the audio thread runs; write its output to a WAV. Then the audio-thread parts of packs (fx train, amps, cedar) can be heard and measured.
4. **The UARTs** (`0x2005f000/0x2005f400`, RX DMA in `0x20087000/0x20089000`): feed the keyboard controller's real messages instead of the post function, and let the nordic's greeting in.
5. **A real-time clock** and the eMMC's absence lines: small.
6. **The keyboard controller's other requests** (0x33 every turn of the main loop, 0x05, 0x73, 0x4c at the start): their answers are not known; the unit's would say what they are for.
7. **Speed**: about 40 M instructions a second, 40 times slower than the unit while it is busy. Decoding each instruction once (a cache of decoded forms) would be the next step if it matters.
8. Compare more of the log (the unit's lines after `usb init` depend on the unit's content).
9. **Cycles**: the emulator counts one cycle an instruction, so every cost the packs log (frame costs, cycles a block, the loader's timings) reads 1.7 to 7 times lower than on the unit. Use the emulator for what happens, the unit for how long it takes, until caches and DDR latency are modelled. **2026-11-26 night: `--timing unit` (section "Timing") models them; most targets within ±10-20%.**

## Time spent

From about 23:15 to 04:15.

| Stage | Time |
| --- | --- |
| LDR, memory map, the core running (milestones 1-2) | 35 min |
| Boot ROM library, FreeRTOS, the log (checkpoints 3-4) | 15 min |
| Disk in HLE, the loader's packs, the start screen (5-6) | 35 min |
| DSP self-test fixes, stand-in content, I2C, the keyboard's key map (7-8) | 40 min |
| Box2D's loop form, the rest of the start (9) | 20 min |
| Codec, the display's TE, the main loop, deck's screen (10) | 30 min |
| Keys and knobs from a script, meter's page (11) | 20 min |
| Yaffs's worker, ROM functions, the frame clear (12-13) | 50 min |
| Frame pace, profiler, the log comparison (14) | 40 min |
| The write-up and the knowledge base (along the way, and a last pass) | 15 min |

- **The eMMC's CMD6 is not modelled** (2026-11-26, speedlock): `partition_sync` (`0x8d500f94`) calls the RSI driver's cache flush (`0x8c060cf8`: CMD6, argument 0x03200100, EXT_CSD FLUSH_CACHE), which the emulator does not hook: the firmware logs `E rsi[362]: command 6, 0x3200100 failed, r: ADI_RSI_CRC_ERROR` at every call and goes on. Writes reach the image at once, so nothing is lost; a model would answer the command as done (a hook at `0x8c060cf8` answering 0, not added).

### Installed 2026-11-26 evening: USB MIDI in stable/

The usbmidi agent's work (emulator-usbmidi/, with its Makefile and README changes, which its own PATCH.diff had left out) was applied to `emulator/` from the baseline `emulator-base-2026-11-26/` (the applied patch: `emulator-usbmidi-applied.diff` at the folder's top), built with `make op1emu`, and installed as `stable/op1emu` (sha 49a03f94…); the build before it is `stable-previous/` (0b2c96dc…). With the link off it gave the same boot.log, frames and 1.5 G instructions of `--audio-raw` sound as the stable build before it, at the same speed (21.3 / 21.5 s). The perf agent's patch is against the same baseline and touches the core; merge it on top.

### Installed 2026-11-26 night: the fast engine in stable/

The perf agent's patch (`emulator-perf/candidate/PATCH.diff`, kept as `emulator-perf-applied.diff` at the folder's top) applied on top of the USB MIDI patch with no fuzz; its profile (`emulator-perf/candidate/op1emu.profdata`) replaced `pgo/op1emu.profdata` (the one before kept as `pgo/op1emu.profdata.before-perf`); `make op1emu`; installed as `stable/op1emu` (sha bd4afe26…; the agent's own build c5fdefc5… differs only in embedded paths). Checked here before installing: the owner's disk, N2, 3 G instructions with sound: boot.log, frames and 22.7 MB of `--audio-raw` the same as the USB MIDI stable before it, 34.0 s → 16.5 s (×2.06). `stable-previous/` is the USB MIDI build (49a03f94…). `--no-fast` turns the engine off; `--checkpoint` and `--fixed-file-times` are the differential tools (section "Speed, part 2").

## Timing (2026-11-26 night, emulator-timing)

Realistic timing, **off unless asked for** (`--timing unit`; `--timing dev` or `cpu` for one half; `--tp NAME=VALUE` for a parameter, every one listed with its meaning in emu.log; `--timing-log` for every device wait; the live view: `tools/live_server.py --timing unit`). Built in `emulator-timing/work/` from the baseline `emulator-base-2026-11-26b/` (= stable `bd4afe26…`); the candidate, its patch and its checks are in `emulator-timing/candidate/` (VERIFY.md). Off, every output is the stable build's, byte for byte (below).

### Why

- **Waits the emulator could not show.** The emulator answers the disk at yaffs's functions and the tapes at the RSI driver's block functions, at once: no thread ever waited on storage. On the unit speedlock 1's switch pass waited 114 ms on the eMMC, the GUI thread ran inside it, and its handshake broke (os/tape.md, "speedlock 2"). The emulator never showed it.
- **Costs that read wrong.** GDB's model counts about one cycle an instruction (5 for a jump, call or return, 9 for a wrong guess), no cache, no DDR, and rom.c's functions (soft float, memcpy...) cost nothing.

### 1. Devices (`src/timing.c`)

The answer is still made at once (the data moves when the hook runs); then **the calling thread waits as long as the unit's would**:

- **How a thread waits.** The RSI driver submits a transfer and takes the semaphore its interrupt gives (`0x8c05f3ac` → `0x8c04eb1c (semaphore, -1)`): the thread blocks and the others run. The emulator makes the thread call FreeRTOS's own `vTaskDelay` (`0x8c051478`) for the ticks that come nearest the wait (it wakes at the n-th 1 ms tick: the core timer's next fire is known), keeping the answer (R0, R1) and the caller's return address in a 32-byte frame on the thread's own stack, given back at a return address in unused boot ROM space (`0x0400ffb0`). The tick's rounding is carried per thread (the next sleep is that much shorter or longer), and a sleep is skipped when the thread's overshoot so far makes "now" the nearest wake. A wait under 250 us, or one asked where a task cannot sleep (no task running, `uxSchedulerSuspended` `[0x11802f4c]` not 0, interrupts masked), spins in the firmware's own busy-wait `0x11a002ec (us)` (interrupts taken meanwhile), or, with interrupts masked, stalls the core.
- **One request at a time on the eMMC.** A request waits for the ones before it (raw and yaffs alike): two threads on the disk serialise as on yaffs's lock and the RSI driver's.
- **The eMMC.** Read 48 ns a byte + 60 us a command (8 tracks on the unit: 6,152-6,795 us a 128 KiB chunk, 18.8-20.1 MB/s, `ext io` lines); write 80 ns a byte + 60 us + 300 us busy; CMD6 (`0x8c060c28 (index, value)`, hooked only with timing): answered done (no more `command 6 ... ADI_RSI_CRC_ERROR`), FLUSH_CACHE 3 ms, another switch 0.5 ms.
- **yaffs, by call** (hle_fs.c's hooks wrapped only with timing): a read 142 us a 2 KiB chunk (the loader's reads on the unit: 352,588 bytes in 9.84 M cycles; 19 files fit 32.2 cycles a byte); an open 105 us, any call 25 us; object headers written (a chunk write each) by an open that creates or truncates, the close of a written file, a rename (2), an unlink, a mkdir; a readdir of a name over 15 characters reads its header (yaffs keeps only short names in RAM: TE's scan of presets, 405 readdirs, took 166 ms on the unit); yaffs_sync 2 ms.
- **I2C**: 60 us + 22.5 us a byte (400 kHz), one transfer at a time.
- **The display's TE pulse** every 17,067 us (the unit's: the median of the base's `a frame every` means over 171 periods of 128 frames with none missed, p10 17,056, p90 17,088; 58.6 a second), not 1/60 s.

### 2. The cycle model (`src/timing_cpu.c`)

Each instruction costs GDB's cycles but for the forms below (a table `bfin_dly` in core/bfin-sim.c: GDB's values without timing), plus the stalls of a BF707 core. Everything the firmware measures follows: CYCLES, the core timer, the base's and the packs' cost lines.

- **Branches.** The BF70x has a dynamic branch predictor (EE-373: a 16-kbit table, 2 ways by 64-bit fetch line; a correctly predicted taken branch costs nothing more: a 3-instruction loop ran 3 cycles a turn). The firmware switches it on at its first instruction (`BP_CFG` `0x1fc0a000` = `0x02778001`, emu.log). Modelled: 128 lines x 2 ways of (branch, target, 2-bit direction); a hit with the right direction and target costs 0; a branch not in the table follows the static rule (a taken one 4 more, a wrong guess 8 more: GDB's 5 and 9); a jump or return to another target than predicted 4 more.
- **32-bit multiply** (R *= R) 1 cycle (Blackfin+; GDB 3). **Push/pop of n registers**: n cycles (GDB a fixed 14 and 11).
- **Pointer registers.** A P or I register loaded from memory may serve an address 4 cycles after the load issues; one moved in from a data register, 6 cycles after (GCC says 5; the CRC loop says 6); pointer arithmetic (`P2 = P5 + (P2 << 2)`, `P0 += 4`) counts as a use. As GCC's own bfin scheduler models (bfin_adjust_cost: +3 and +4). The loader's CRC loop (`0x8d4c439c..0x8d4c43ab`, 8 instructions a byte: `P2 = R0` then a use two instructions on) is the test case.
- **Memory.** L1 costs nothing. L2, the boot ROM and DDR go through the L1 caches as the firmware's CPLBs say (every one of their entries cacheable, bit 12, and write-back): a 16 KiB 4-way instruction cache, a 16 KiB 2-way data cache (bank A: bank B's upper half holds firmware data, e.g. the loop flag `0x11905a4d`), 32-byte lines, LRU; a read or write miss fills its line (DDR: the first word after 40 cycles, the port held 54; fitted to the loader's CRC loop with the pointer move at 6, then checked on the guitar engine, the stage profiler and the tape screen's draw, which DDR 76 made 1.2-1.4x too slow); a dirty victim goes out through an 8-entry write buffer; L2/ROM fills 9 cycles; a system register read 28, a core register read 2. FLUSH, FLUSHINV, IFLUSH and PREFETCH act on the tags; SSYNC/CSYNC wait for the write buffer. The model holds tags only.
- **rom.c's functions** cost what the ROM's own code costs under the model: measured with `--rom` (the owner's capture), by function, from call to return, with a fit a + b x R2 for the length-driven ones (memcpy, memset, memchr, memcmp, strncmp, strstr...): `src/timing_rom.h`, made by `emulator-timing/bin/rom_costs.py`. (`fmul` 59 cycles, `fdiv` 242, `fadd` 71, `expf` 1,514, `logf` 1,511, `sinf` 438, the 64-bit shift the firmware's clock calls 11.)

### Calibration: the unit against the emulator

Two of the owner's starts, the emulator on the same pack files (placed at the same addresses: the loader's lines match) and the same disk content where it matters:

- **The 19:28 start** (`unit/logs/door-2026-11-26_19-48-52/log_2026-11-26_19.28.27_0.txt`): 19 packs (the set `vlock/packs/U2`), synth 3 on the guitar engine (sound value and knob words `28016 16896 16547 0 0 0 0 0` copied into a disk clone, `emulator-timing/disk-guitar/`), silence in, the tape screen, nothing pressed. Runtime figures from 13 to 40 s.
- **The 17:51 start** (`log_2026-11-26_17.51.30_0.txt`): the set `U1` (speedlock 1), for the boot.

`emulator-timing/bin/calib.py UNIT_LOG EMU_LOG...` prints every target both logs have. "Before": the stable build (GDB's counts, rom.c free, the disk instant). "Now": the candidate with `--timing unit`. Ratio = emulator / unit.

| Target | Unit | Before | Ratio | Now | Ratio |
| --- | ---: | ---: | ---: | ---: | ---: |
| The loader's checksum, cycles a byte (19 files) | 13.37 | 8.00 | 0.60 | 13.39 | **1.00** |
| The loader's reads, cycles a byte (19 files) | 32.2 | 0.01 | 0.00 | 34.3 | **1.07** |
| The loader's read of base.pack (352,588 bytes), cycles | 9.84 M | 1,340 | 0.00 | 11.56 M | 1.17 |
| The loader, start to done, cycles | 119.6 M | 53.2 M | 0.44 | 114.6 M | **0.96** |
| `[init dsp (9)]` (the DSP self-test: soft float), ms | 32 | 4 | 0.12 | 38 | 1.19 |
| `[init op1 (10)]`, ms | 131 | 63 | 0.48 | 101 | 0.77 |
| `[load patches (11)]`, ms | 98 | 116 | 1.18 | 93 | **0.95** |
| `[create controllers (14)]`, ms | 103 | 82 | 0.80 | 101 | **0.98** |
| `[init screens (16)]`, ms | 2,551 | 1,807 | 0.71 | 2,375 | **0.93** |
| The boot: `[init screens (16)]` done, ms after `[init filesystem (3)]` | 3,544 | 2,304 | 0.65 | 3,112 | 0.88 |
| `[db init (4)]` (the loader and the content database), ms | 441 | 187 | 0.42 | 336 | 0.76 |
| `[scan presets (5)]` (405 readdirs), ms | 166 | 31 | 0.19 | 49 | 0.30 |
| 29 pictures put together at the start (`artwork ... in N cycles`), median ratio | | | 0.24 | | **0.88** |
| The guitar engine, cycles a block, average | 40,851 | 44,350 | 1.09 | 44,057 | **1.08** |
| The guitar engine, cycles a block, most (mean of the one-second lines) | 46,625 | 45,778 | 0.98 | 47,003 | **1.01** |
| `aud %` (the audio thread's share) | 16.0 | 13.0 | 0.81 | 17.4 | **1.09** |
| `pk %` (its longest block) | 19.4 | 13.3 | 0.69 | 19.45 | **1.00** |
| Stock's stage profiler, the whole block, average cycles | 80,998 | 71,490 | 0.88 | 92,434 | 1.14 |
| stage `organ_clock`, average cycles | 834 | 266 | 0.32 | 980 | 1.18 |
| stage `train-before`, average cycles | 514 | 77 | 0.15 | 503 | **0.98** |
| train's chain, synth section, average cycles | 943 | 323 | 0.34 | 1,507 | 1.60 |
| The tape screen (27): the firmware's draw, mean us | 5,663 | 3,878 | 0.68 | 6,210 | **1.10** |
| The tape screen: a frame every, mean us | 17,068 | 16,682 | 0.98 | 17,083 | **1.00** |
| The tape screen: frames on time (of 128) | 128 | 128 | 1.00 | 128 | 1.00 |
| The tape screen: the whole frame's work, mean us | 9,075 | 5,527 | 0.61 | 11,960 | 1.32 |
| train's frame call, us a frame | 243 | 91 | 0.37 | 206 | 0.85 |
| deck's frame call, us a frame | 3,407 | 1,457 | 0.43 | 4,744 | 1.39 |
| deck: cycles a frame | 919 k | 500 k | 0.54 | 1,458 k | 1.59 |
| markers: cycles a frame | 150 k | 6.4 k | 0.04 | 21.8 k | 0.15 |
| 8 tracks: us a 128 KiB chunk read | 6,152 | 2 | 0.00 | 9,131 | 1.48 |
| 8 tracks: us a slot reload | 21,565 | 413 | 0.02 | 33,676 | 1.56 |
| `keys at the start` (the PSoC's answer, a fixed stall), cycles | 2.04-2.20 M | 2.16 M | 0.98-1.06 | 2.16 M | 0.98-1.06 |

**The stated error.** Of the 21 targets above that measure the firmware's own work (the loader, the boot steps but the two disk-bound ones, the pictures, the guitar engine, the audio share, the stage profiler and two stages, the tape screen's draw and pace, train's frame), **13 are within ±10% of the unit and 20 within ±20%** (`[init op1 (10)]`, 0.77, the exception); before, 3 were within ±10%. The figures that stay off: deck's frame (1.4-1.6x: its own work, which the model makes too dear, or the GUI thread's share; not found), markers' frame (0.15x: markers spends 150 k cycles a frame on the unit on something the emulator does not make slow; not found), 8 tracks' chunk reads (1.5x: the eMMC queue and the tick rounding of the tape service's thread), the content database and the presets' scan at the start (0.3-0.8x: yaffs's directory work on the unit costs more than the model's), train's chain (1.6x, small numbers). Before the model, every figure but the guitar engine's read 1.7 to 25 times low.

**Two findings on the way.** (1) The guitar engine's "61 k in the emulator against 41 k on the unit" compared another preset (body 75, air 30, warm 25, space 30 wide) with GuitarSet on the input against the unit's sound with silence in. On the unit's own sound and silence, stable's GDB counts read 44.3 k: 9% high, not 50%. (2) The firmware's TE pulse is 58.6 a second, not 60.

### speedlock's race, in the emulator

The owner's 19 packs with speedlock 1 (`vlock/packs/U1`) or 2 (`U2`), tape 1 locked at +3, then TE's undo, redo, undo (hold tape + `<<`, `>>`, `<<`; `emulator-timing/input-f_undo.txt`):

| | The unit (speedlock 1, tape 8) | stable | `--timing dev` | `--timing unit`, speedlock 1 | `--timing unit`, speedlock 2 |
| --- | --- | --- | --- | --- | --- |
| journal lines before `locked` | 2 (102 ms apart) | 1 | 2 (66 ms apart) | 2 (69 ms apart) | 1 |
| the snapshot to `locked` | 114 ms | 26 ms | 73 ms | 88 ms | 65 ms |
| `follow(s)` after undo, redo, undo | 0 (the fault) | 3 | 0 | **0** | **3** |
| ms a chunk rendered | 105 (tape 8) | 80 | - | 99 | 99 |

With the device waits the main thread's switch pass sleeps on the eMMC (speedlock's journal is written, TE's snapshot taken, 8 tracks', save mod's and deck's files written in the same pass), the GUI thread runs speedlock 1's frame inside the pass, the frame writes the journal a second time and the handshake breaks: TE's undo then restores the old audio and speedlock 1 leaves the lock's tempo and speed on it (shots: the tape at 118.9 BPM with no SPD over the undone audio, where stable shows 100 BPM SPD +3). speedlock 2, built for exactly this, writes one journal and follows every undo and redo. The race needs only `--timing dev`; the cycle model brings the render's pace (99 ms a chunk against the unit's 105) and the pass's length (88 against 114 ms) near the unit's.

### Speed

Measured on this Mac with other agents' emulators running (load 8-9 on 10 cores), every run niced: the ratios are what to go by. Unit seconds per host CPU second, and M instructions per host second:

| Case | Timing off (the candidate = stable) | `--timing unit` | Slower by |
| --- | --- | --- | --- |
| The owner's disk, the tape screen standing (10-19 s, 60 fps) | 0.70x, 87 M/s | 0.21x, 33 M/s | 3.3x |
| The owner's disk, the tape playing (25-44 s, 60 fps) | 0.48x, 72 M/s | 0.23x, 34 M/s | 2.1x |
| The owner's 19 packs, the guitar engine on, the tape screen (20-40 s, 60 fps) | 1.04x, 131 M/s | 0.43x, 53 M/s | 2.4x |
| The bench, side by side with stable (timing off) | 0.993x the stable's speed | | |

Timing off costs nothing (the bench, two rounds side by side). Timing on runs 2-3 times slower: every data access outside L1 (40% of instructions: the stacks and heaps are in DDR) goes through the model on the bus's slow path, and every instruction through the model's quick check. The live view with `--timing unit` will therefore leave frames out (it already drops to 30/20/15 a second when behind) and play below real time while the tape plays; for checking a race or a cost it is meant for batch runs (`run.sh ... --timing unit`). A cheaper data path (the hit test inline in the bus, or a sampled data cache) would win most of it back.

### Verified

- **Off: the stable emulator, byte for byte.** The fast engine's suite (emulator-perf's 9 cases, references made here with `emulator/stable/op1emu`): all 9 the same, every file. The checkpoint streams of the 6 firmware cases (`--checkpoint`, with `--fixed-file-times`) against the stable build's: line for line the same (17,838 checkpoints, 281 hashes of all memory). The block engine's self-test: 3,552,000 runs, 0 differ. Speed off: 0.993x the stable's, side by side.
- **On: the race** (above), **the calibration** (above), and **no fault**: every timing run ended at its limit, no assert, no exception stop (speedlock 1 and 2 to 160 s each, `--timing dev` to 306 / 312 s, the guitar session to 40 s, eleven boots to 15-22 s with and without `--rom`; and the long run: 150 s of the unit's time on the pack-heavy disk (base 42, deck, meter, markers, recstart, loopback, guitar), the guitar on the line input, emulator-perf's long input two and a half times over (the tape playing and stopped, meter's page and its knob, the synth on the guitar's slot with T1 and notes, drum, mixer, the tempo screen): stopped at its limit, no assert, 132 events done, 34,226 device waits (5,111 sleeps), the eMMC busy 11.9 s for 7,441 requests, the tape playing at 0.34-0.44x real time).
- The patch applies to a fresh copy of the baseline and rebuilds to the candidate's code. `emulator-timing/candidate/VERIFY.md` has the details.

### Not done, and what is taken without a document

- *(Corrected 2026-11-30.)* Analog Devices' site refuses automated downloads, so at first the BF70x Programming Reference's latency tables were not read and only EE-373 (the branch predictor) was. Since 2026-11-28/30 the owner fetched them by hand and they are read: the ADSP-BF70x Blackfin+ Programming Reference (rev 1.0), the BF70x Hardware Reference, the BF70x anomaly list (Rev H, the newest), the data sheet (Rev D), EE-376 and EE-394, and ADI's FAQs on cache enhancements, the crossbar and cache monitoring ("Since the references (2026-11-28 to 11-30)" below). What they settled: **a store miss in write-back mode fills the line** (PRM 7-42: the Fill/Victim buffer; the firmware's DCPLBs have bit 15, allocate on write, clear, so the open question is how a cleared bit-15 store miss behaves: research/knowledge/os/cpu.md); the stall rule for two accesses in one instruction (same bank, half-bank, sub-bank and alignment: cpu.md). Still taken from reasoning and fitted to the unit, because no ADI document gives them: the predictor's size (128 x 2), the data cache's 16 KiB (bank B's upper half holds firmware data), the store, fill and victim buffers' depths, the DDR latency (40 cycles to a line's first word, fitted), a system register read (28).
- Not modelled: the eMMC's start and yaffs's mount (`[init filesystem (3)]` 134-144 ms on the unit, 4 here); the 0.55 s before the unit's first logged line; the PSoC's requests (but the key map's fixed stall), USB, nordic and the SPI flash (answered at once); DMA's share of DDR; L1 bank conflicts; interrupts' own entry cost is a guess (6 cycles).
- Still off: deck's and markers' frame costs, 8 tracks' chunk reads, the start's directory work (above).
- The ROM functions' costs were measured with the earlier DDR latency (76); they are mostly the ROM's own code from L2 and change little with it.

### A boot ROM call's time can be interrupted (2026-12-02)

The cycle model gives each boot ROM function the emulator answers in C (`src/rom.c`) a cost from `src/timing_rom.h` (a + b x R2). Until 2026-12-02 that cost was added to the clock in one step, so no event or interrupt came in while a long memcpy or memset "ran". The render loop's put-back of the static picture (245,760 bytes, 3.16 ms in the model, every other TE pulse) then held SPORT0's block event off: the firmware logged `sport[403]: Warning: late audio IRQ` 1,000-2,000 times in 10 minutes of the owner's set, with a step in the sound at each, while the unit never logs it. Now a call dearer than `rom_slice_us` (default 2; `--tp rom_slice_us=0` is the old way) returns with its answer and the thread burns the cost at an unused boot ROM address (`0x0400ffa0`), a step to the next event at a time, with events run and latched interrupts let in between, as on the unit, where the ROM's code is ordinary code. `--self-test romslice [US]` checks it (an event due 10 us into a 670 us memset must run on time and its interrupt be entered). Without `--timing` nothing changes, byte for byte. The evidence and the before/after soak: research/emulator-timing-calibration.md, section H.

### Installed 2026-11-26 night: realistic timing (opt-in) in stable/

The timing agent's patch (`emulator-timing/candidate/PATCH.diff`, kept as `emulator-timing-applied.diff`) applied to `emulator/` (which matched baseline `emulator-base-2026-11-26b`); its profile replaced `pgo/op1emu.profdata` (the one before: `pgo/op1emu.profdata.before-timing`); `make op1emu`; installed as `stable/op1emu` (sha 0cc12b5f…), `stable-previous/` = the fast engine + USB MIDI (bd4afe26…). Checked here: with timing off, the owner's disk, N2, 3 G instructions with sound gave the same boot.log, frames and audio as stable before it, 21.03 s / 21.04 s. `--timing dev` (device latency: eMMC, I2C, the TE pulse at 17,067 µs), `--timing cpu` (the cycle model), `--timing unit` (both): 2-3x slower, for batch runs; it shows speedlock 1's race by itself; 13 of 21 cost targets within ±10% of the unit's (the agent's table: research/reports/2026-11-26-night/emulator-timing.md and the section "Timing").

## JIT (2026-11-27 night, emulator-jit) — INSTALLED in stable 2026-11-27 ~20:55 (j14, d0a4f7ce…)

A JIT under the block engine: hot blocks' runs of instructions become ARM64 code on this M1. Built in `emulator-jit/` (`work/` a copy of the baseline `emulator-base-2026-11-27/` = stable `0cc12b5f…`; `emulator/` untouched); the step log with every measurement: `emulator-jit/JIT-LOG.md`.

**State (2026-11-27, 20:45): candidate j14** (`emulator-jit/candidate/op1emu`, `d0a4f7ce…`; `candidate/PATCH.diff` against the baseline; `candidate/VERIFY.md` has every check and number). On by default; **`--no-jit` turns it off** (and it is off with `--timing cpu` / `--timing unit` and `--watch`). Byte for byte stable's results: the JIT's self-test 0 differ (part 1: 550,976 runs; part 2: 1.1 M random programs in 11 seeds and knob sets; 33 given regression programs); the 9 suite cases, the 6 checkpoint streams (17,838 checkpoints), `--no-jit`, `--timing unit` and `--timing dev`, the door's pack list; a 46.5-minute soak of the unit's time (seeded QA-style fuzz on the owner's 23 packs, base 43, the guitar on line in: 1,263 files, the eMMC image and 343,323 checkpoints the same). Speed (A/B/A on a second Mac, CPU medians): bench ×1.640, tape ×1.537, idle ×1.487, a busy sound ×1.616, the soak's mix ×1.713. The live view, every frame drawn: the tape playing 1.000× both; with a busy sound (the tape and a six-note chord) stable 0.66× / 0.63×, the JIT 1.00× / 0.92×. Not yet run on it: the live view's own tests in a browser (`tools/live_test.mjs`, `page_test.mjs`), the install through the door, CoreMIDI. Installing into `emulator/stable` is the coordinator's step.

### The design (core/bfin-jit.c, included by core/bfin-fast.c; `--no-jit` turns it off)

- **Regions.** A block (the block engine's: a straight run in one page) is counted at its first instruction (`th_count` in place of its handler); at 16 entries its runs of translatable instructions become regions: maximal runs with at least two translated instructions, ending at an instruction no region takes (one that can jump or wait: RTS, RTI, IDLE, an indirect jump, LSETUP...), or after a branch the region takes itself (JUMP.S, CALL / JUMP.L; a conditional branch is in the middle of a region: not taken, on; taken, out). A region's code takes the place of its first instruction's threaded handler (`struct fins .h`): whoever would call that handler (the previous instruction's epilogue, th_again, the successor cache, th_dispatch) calls the region. Everything else stays the block engine's.
- **The state stays where the interpreter keeps it**: guest registers and flags in `bfin_cpu_state`, the clock and the count in their globals. Native code loads and stores them as each decoder does, in the decoder's order (so an exception in a memory access leaves what the decoder would leave: an access before the register writes, a post-modify after; LINK's two stores; dspLDST's new I queued before its access). In host registers across a region only: x19 emu_time and x20 emu_insns at the region's entry (carried across links and loop turns), x21 the ring's place, x22 "leave after this instruction", x23-x25 the bus's tables (`emu_page_r`, `emu_page_w`, `emu_code_page`) and x26 event_next, reloaded after any C call that can change them.
- **What the run loop does between instructions is done once a region, where it gives the same result.** At its entry a region checks that nothing of it can happen inside: no event due before its last instruction ends (emu_time + its cycles < event_next), no 65536th instruction and the ring not wrapping ((emu_insns & 4095) + n < 4096), LB0 and LB1 as compiled (one 64-bit compare; the full test, cold, when they moved). Else it hands its first instruction to that instruction's own handler (the "bail"). A region entered from C also bails when an interrupt is latched (cec_pending): stable's own handler then runs as it would (entered with one latched, as after a hook or an exception, the block engine does not look at it after a pure first instruction, TH_MID_PURE, so the interrupt waits for the next instruction that tests it; a first try that sent that instruction down the run loop's plain path took the interrupt earlier than stable: found by a review, never shipped). A link or a loop turn needs no such test: inside region code only a C call can latch one, and every C call is followed by the region's look. stop_flag is 0 at any handler's entry (the run loop's while and every epilogue test it).
- **The ring of PCs** (hashed by the checkpoints, printed at a stop): the entries of a region's instructions are copied from a table of its pcs before anything can look (any C call) and at every exit, never beyond the instruction done.
- **Memory**: the bus's fast path inline (the core's page table, the access inside the page; a store first tests the page's "holds decoded code" byte). Anything else goes to the bus's own C path out of line (`jit_slow_rd32` ... through `bus_read32` ...) with the state made exact first (the ring, PCREG, emu_time, emu_insns). After it the region looks whether what it assumed still holds (the clock, event_next against its cycles, cec_pending, stop_flag, the arena's epoch, its own page's count of writes: self-modifying code); if not, it leaves after the instruction by th_slow's steps (`jit_resume`).
- **Instructions not translated** in a region's middle run through their own plain handler (`fh_pick`: the specialized handler the block engine has, dce_exec's steps) from C (`jit_slow_call`), with the state exact first; their cycles are checked against the region's count (else it leaves with CYCLE_DELAY), and for a decoder that may touch memory or a device the same look as after a slow access.
- **Exits**: a branch taken (TH_LAST's steps: `jit_last`), the handover to the next instruction's handler (TH_MID's), a loop to the region's own start (a hardware loop's turn or a branch back, when no event is due and it is not the 65536th instruction: the entry's checks again), and **links**: an exit to a static target (a branch, the block's end) jumps straight to the target block's first region once a link slot holds it (filled by `jit_last_link` the first time; another page's target is checked against its page's count of writes). The exit makes the target's event and ring checks from the slot (its cycles and length are kept there) and enters it past them, at its LB check. RTS has one dynamic slot: the pc and its page's count of writes it was filled for, compared at each exit.
- **Hardware loops**: an instruction at LB0 or LB1 when the region is compiled becomes a loop end (th_mid_lb's steps natively: LC > 1, PCREG = LT and LC - 1, then the loop back or TH_LAST's steps; else on, LC - 1 when not 0); the region then requires LB there. When LT was the region's start too, the region requires that as well and a turn goes straight back to the body without writing PCREG or reading LT (about 23 host instructions a turn: the clock, the event, 65536th and ring checks, the ring's entries). A write of LT (a register move or a pop: it does not end a block) keeps the region on the general turn; a write of LB ends a block (fb_ends), so no region holds one.
- **Dead flag stores** are left out: a backward pass over a region finds the flags (AZ, AN, AC0, V, VS, CC...) that a later instruction of the region writes for sure before anything reads them or anything outside could see them (a memory access, a call, an exit); only those stores go. `OP1EMU_JIT_NODSE=1` keeps them all (to bisect). Also `OP1EMU_JIT_NOLINK`, `OP1EMU_JIT_NODIRECT` (every handler through C), `OP1EMU_JIT_NOLOOPFAST`.
- **Translated forms** (each mirrors its decoder in core/bfin-sim.c, the fields taken with the decoder's own macros at compile time): CCflag (compares, not the accumulators'), BRCC, JUMP.S, CALL / JUMP.L, REGMV between D, P, I, M, B, L, COMP3op, COMPI2opD/P, LOGI2op's bit operations, ALU2op's extends, negate, not and multiply, PTR2op (not bit-reversed add), LDST, LDSTii, LDSTiiFP, dspLDST (with I's circular buffer: the sum when L is 0, else the decoder's own arithmetic, `dagadd_val`), CC2dreg, ccMV, PushPopReg (D, P, I, M, B, L, RETS), LDIMMhalf, LDSTidxI, LINK / UNLINK, the 8-byte `DAxx` (D, P, I, M, B, L = imm32) and `D800` (absolute loads and stores), the 32-bit DSP forms dsp32alu add / subtract (saturating or not) and max / min, the 32-bit multiply `R = R * R` in modes T and IS NS, and multi-issue instructions of MNOP or those DSP forms with LDST, LDSTii, LDSTiiFP, dspLDST slots (their register writes queued to the instruction's end, as bfin-sim.h queues them; any register written twice: not translated).
- **Off**: `--no-jit`; with the cycle model (`--timing cpu`, `--timing unit`: the blocks then carry th_tm, so no block is counted: the JIT does not cover timing runs); with a watch (`--watch`); with the debugging options the block engine is off for.
- **macOS**: one `mmap (MAP_JIT)` region of 256 MiB near the binary (so ADRP reaches its globals), written with `pthread_jit_write_protect_np (0)` ... `(1)` around each compile and link, then `sys_icache_invalidate`. A command-line tool without the hardened runtime needs no entitlement for MAP_JIT (Apple, "Porting just-in-time compilers to Apple silicon").

### How it is checked

- `op1emu --self-test jit [N]`: programs run twice from one state through the whole engine, the JIT off then on (every block compiled at its first entry), until IDLE stops the emulator (every other word of the code pages is IDLE, and so is every event vector) or the 65536th instruction returns to the run loop; exceptions taken as the run loop takes them. Compared: the whole `bfin_cpu_state` up to its scratch, the CEC, emu_time, emu_insns, the lazy CYCLES' base, the ring, 256 KiB of sandbox memory and the 16 KiB of code pages, the MMR store, the stop. Part 1: every 16-bit word the JIT takes (translated or run through its handler), alone, from random states (pointers into the sandbox, across a page's end, into the code itself, into a page no CPLB covers: an exception), and random words of every 32-bit, 8-byte and multi-issue form. Part 2: random programs (4-64 instructions, all the translated forms and untranslated ones between, conditional branches back and on, JUMP.S, hardware loops over parts of them, circular buffers, an interrupt at a random instruction, sometimes across a page). A deliberately wrong condition (signed <= taken as <) is found at once.
- `op1emu --self-test jitdump W0 W1 ...`: one block compiled from the given words at the sandbox's pc, nothing run, its code written to `jitdump.bin` for `llvm-mc --disassemble -triple=aarch64`. Used to read the generated code (it found a link that would have branched to a page address) and to count host instructions a piece. An estimate on the firmware's own hot code (the 400 hottest straight runs of the per-PC profiles, rebuilt outside the repository and compiled one by one): 85% (bench) and 81% (packs) of executed instructions are in those runs, 96% / 91% of them in regions, about 23-25 host instructions a guest instruction for a whole pass through a region from its C entry (regions are about 5 instructions; a link's entry is about 10 host instructions instead of 37).
- The suite and the checkpoint differential of emulator-perf (`emulator-jit/bin/suite.py`): see JIT-LOG.md.
- **What the self-test had really run (found 2026-11-27 afternoon).** Until j11 only part 1's 16-bit words had run: part 1's 32-bit pass spun in its LINK search (bit 11 outside the search's mask) and part 2 spun at its first pick of an ALU2op, PTR2op, LOGI2op, COMP3op or COMPI2op word (`jst_rand () & 0xbfff` clears bit 14). So no random program had ever been run through both engines; what covered regions of several instructions, links, loop turns and dead flag stores was the firmware's suite and checkpoints alone. The 32-bit pass, once it ran (j10), found 3,139 differing forms: `dsp32shiftimm` sopcde 2 with HLs not 0, an illegal instruction to the interpreter, shifted by the JIT (fixed in j11). The generators are now bounded and fail loudly; the saturating dsp32alu add / subtract is generated (its `s` bit was never set).
- **Fable's review** (`emulator-jit/FABLE-REVIEW-2026-11-27.md`, j10's source, read-only) found three more breaks of "the interpreter's results", none known to be reachable by the firmware: a loop's LT written from a multi-issue slot under the fast loop turn; the translated 8-byte forms not fetched again (a fetch fault after an instruction CPLB change skipped; the compile's own IFETCH could fault at the block's start); the ring entry at a block's end written before the checks. All three fixed in j12, with Fable's generator knobs (`OP1EMU_JST_SEED`, `_THRESH`, `_LB`, `_RTI`, `_MMR`, `_SLOTMV`, `_PROG`) ported onto the self-test, and `OP1EMU_JST_WORDS` (given words alone, 64 random states).
- **The test's own fault, found by replaying (j12):** between its two passes it put back only the 256 KiB sandbox and the code pages, while one data CPLB covered 64 MiB of DDR and L1 was open, so a pointer that walked out (I += M in a loop, SP below the sandbox) left the interpreter's writes for the JIT's pass to read: nearly every part-2 difference of j12 (the interpreter's register 0, the JIT's a value, the clocks the same; gone as the case was made smaller). Now the data CPLBs cover exactly the snapshotted memory, P4 / P5 stay out of the MMR space, the CPLB tables are made again and the core timer stopped in every pass, and the test fails when nothing was compiled. Tools for the next difference: `OP1EMU_JST_DUMP=DIR` (a differing case's whole start), `OP1EMU_JST_REPLAY=FILE`, `OP1EMU_JST_MIN=1` (each instruction made NOPs while it still differs).
- **The one real fault part 2 found (j8-j12):** a loop turning to LB + len (`R7 = …; LT0 = R7` just after LB0) before the plain path: the interpreter's turn (th_mid_lb, then th_slow) goes on in its block and writes the ring's next entry; the region's exit went to th_again and th_dispatch, which leaves it out at the plain path. Fixed (j13: a loop end's exit takes th_slow's steps; j14 the same in jit_last_link).
- The checks' scripts (`emulator-jit/bin/`): `stbatch-d.sh` (the self-test: given cases, part 1, part 2 in 11 sets), `verify1.sh`, `soak.py` (`soak30`: 34 minutes of seeded fuzz.py input, 360 G instructions, the eMMC image hashed; `run` and `cmp`), `speed-remote.py` (the A/B/A on a second Mac), `remote-st.sh` and `remote-live.sh` (a self-test or the live view on a second Mac over ssh, inside a slot of its guard).

### Sources read for the design (2026-11-27)

- Apple, "Porting just-in-time compilers to Apple silicon" (MAP_JIT; the allow-jit entitlement only with the hardened runtime; `sys_icache_invalidate` before running new code: the instruction caches are not coherent with the data caches; write and execute never at once for a thread).
- The Arm Architecture Reference Manual (DDI 0487), A64 encodings: the emitter (`core/bfin-jit-a64.h`) is written from it by hand; its logical immediates are encoded by search and checked against the manual's DecodeBitMasks.
- qemu-devel, "Blackfin port" review (2011-02): on the hardware a load or store that faults in a multi-issue instruction leaves the other slots' register writes undone; GDB's sim and QEMU did not model it. The JIT must equal this emulator's interpreter, not the hardware: it keeps the queued writes in host registers to the instruction's end, so a fault discards them as the interpreter's longjmp does, while slot 0's flags and accumulators, written at once there, are written at once here.
- melonDS's "A tour through melonDS's JIT recompiler" (cycles counted at compile time and events checked between blocks; a block entered at its start and left at its end), tiboyce's "Recompiler design" (registers consistent between emulated instructions so a block can be left between any two; a write just ahead of the PC ends the block), dynarmic's "Return Stack Buffer Optimization" (block linking: jumping straight to the next block's code instead of the dispatcher). The regions here follow them: checked at entry, left between any two instructions with the state exact, linked through slots.

## The tombola's assert: a slot's half-register load (2026-11-28, emulator-tombola) — INSTALLED in stable 2026-11-28 08:13 (3407d35f…)

**What was seen.** Picking TOMBOLA in TE's sequencer list (shift + the sequencer key, then the blue knob to the last row) stopped the firmware in every configuration of the emulator: `ASSERT: ../ext/Box2D/Source/Collision/b2BroadPhase.cpp:218 i >= 0 (from 8c065bac)`, then TE's exception screen. A start with tombola as the saved synth sequencer stopped at 0.567 s with no input. Stock or with packs, the JIT on or off, the pre-JIT binary, the plain interpreter, the boot ROM's own code: all the same (research/reports/2026-11-28/integration-soak.md).

**The cause: the emulator's core, one rule of the multi-issue instruction.** Box2D's broad phase keeps, for every bound of every axis, a "stabbing count": how many proxies reach over it. Making and destroying a proxy adds or subtracts one over a range of bounds. TE's compiler writes those two loops (`0x8c06609a` in CreateProxy, `0x8c065d44` in DestroyProxy) as one multi-issue instruction a bound, pipelined: slot 0 computes this bound's count into the high half of a register from the low half (`Rn.H = Rn.L + Rm.L (NS)`), slot 1 stores the high half as it was before the instruction (the last bound's result), and slot 2 loads the next bound's count into the low half (`Rn.L = W[P ++ P]`). That works only if every part reads the registers as before the instruction **and each part writes just the bits it names**. Since 2026-11-24 register writes inside a multi-issue instruction are queued to its end (the first half of that rule). But GDB's code for a half-register load queues the whole register: the loaded half with the other half as read from the register. With slot 0's write only queued, that read gave the old high half, and the load's entry, written last, put it back: **slot 0's result was lost**. Every count of a range became a copy of the first one. Query's walk down the bounds then ran past index 0 with overlaps still owed: the assert.

How it was found: a hook at DestroyProxy dumped the bounds and the proxies; a script checked Box2D's invariant (a bound's stabbing count = the proxies whose lower index <= it < upper index). It was already broken at the first DestroyProxy of the start, in all 25 dumps. `./op1emu --exec-test cc22 0005 8c28 8229 00050009 0 0 0 0 ffffffff` (the instruction alone) answered R0 = `00050005`: the high half unchanged. The two forms the emulator notes as ones "the older cores refuse" near there (`0x8c0637f8`, `0x8c063dac`) are only `I0 += M0` in the third slot: harmless.

**The rule's evidence.**

- The compiler's loop itself: with any other reading it stores one value over the whole range, which no compiler means. With this one the invariant holds at all 34 DestroyProxy calls of a start with tombola saved, and the tombola runs.
- The ADSP-BF70x Blackfin+ Programming Reference (rev 1.0), "Issuing Parallel Instructions" (8-351 to 8-358): the half-register loads are among the 16-bit instructions a slot may hold (LdStPmod and DspLdSt forms of "Load High / Low Half Register"); its examples load a register in a slot that the 32-bit instruction reads (`A1+=R0.L*R2.H, A0+=R0.L*R2.L || R2.L=W[I2++] || R0=[I1--]`). It says nothing about two parts writing one register.
- GDB's simulator (`<sim-bfin>/`), which writes slot 0's result at once, ends with the same register: `R3.H = R3.L + R6.L (NS) || R3.L = W[I1++]` from R3 = `0xaaaa0009`, R6.L = -1 and a loaded `0x1234` gives `0x00081234` (the old emulator: `0xaaaa1234`). GDB differs from the unit only in what slot 1 stores (the new half: lessons.md), so the same pipelined loop comes out one place off there. The emulator now has both halves of the rule.
- The toolchain's assembler (bfin-elf-as 2.29.51) takes the form. ADI's test of illegal combinations for the older cores (GDB's `se_illegalcombination.S`) refuses only two slots loading the same register.
- Not proved on a unit. Nothing says a unit asserts: this code is in every Field.

**The fix** (`core/bfin-sim.h`, `core/bfin-sim.c`; marked `open-field emulator (2026-11-28)`): the ten half-load forms (LDSTpmod `Rn.L/H = W[P]`, `W[P ++ P]`; dspLDST `Rn.L/H = W[I++]`, `W[I--]`, `W[I]`) take the register's other half from the newest value queued for it in this instruction (`DREG_NEWEST`: slot 0's result, or the other slot's load of the other half), or from the register when nothing is queued. Outside a multi-issue instruction nothing changed. The block engine's handlers call the same decoders. **The JIT needed no change**: it never translates a multi-issue instruction that writes one register twice (`jt_mi_ok`); those run in the interpreter's handler.

**Its reach.** `tools/census_slots.py` finds about 29 such instructions among the image's 36,760 multi-issue ones: Box2D's two, one in L1 (`0x11a02668`), two at `0x8d50....`, 22 in an engine's code at `0x8f014e4a..0x8f016afe`, and two in the string engine (`0x8f01a012`, and `0x8f019ff2`, which loads the two halves of a register in its two slots; before the fix only the second load took). `OP1EMU_SLOT_NOTES=1` makes a run name each such slot it executes: in the six reference runs, the busy sound, the idle run and two 150 s soaks with the owner's packs **only Box2D's two ran, at the start** (the tombola's world is built at every start, whatever the sequencer). **TE's string engine runs two more** (`0x8f019ff2`, `0x8f01a012`) for every note of a `string` sound: the old reading gave another sound there (over a second of the same notes, RMS 0.0161 of full scale against 0.0122, the difference 0.0047), so the emulator's string engine was wrong until today. The other 22 (nine functions of an engine linked between DrumSampler.cpp and Fm.cpp, not named) have not been seen running.

**Tests.**

- `./op1emu --self-test slots` (new, `src/selftest.c`): part 1, each of the ten forms, alone and in a multi-issue instruction (slot 0 MNOP or an add into the other half; the load in slot 1 or 2; the other slot NOP, a store of the old half, or a load of the other half), through the plain decoder and the decoded cache, against a model of the rule; part 2, a loop of the firmware's kind (subtract one from a field of each of n records; a zero-trip `LSETUPZ`) through the plain decoder, the decoded cache, the block engine and the JIT, against C. **Before the fix: 6,400 of 11,520 and 1,140 of 1,184 wrong. After: 0 of 360,000 and 0 of 32,160** (`slots 2000`).
- The tombola (`unit/compare/emulator-tombola/tombola-play.png`; input `emulator-tombola/input/tombola-play.txt`): stable j14 asserts at the 20th detent from ENDLESS; the fixed build picks TOMBOLA, shows its page, drops seven notes in, turns the four knobs and plays to 50 s with no assert: stock and with the owner's 23 packs, the JIT on, `--no-jit`, `--no-jit --no-fast`, `--rom`, `--timing unit`, and a start with tombola saved. The shots and the sound of the JIT, `--no-jit` and the plain interpreter are the same bytes.
- `--self-test mult`, `--self-test cplb`, `--rom-compare`: the same output as stable's. `--self-test fast`: 3,552,000 runs, 0 differ. `--self-test jit`, part 2: 500,000 random programs in five seeds and knob sets, 0 differ; a sweep of 576 multi-issue words at the fix's boundary (slot 0 a kind the JIT translates, a slot loading half of its register or of the next), 0 differ. Part 1 was cut short (hours under the slot guard's priority).
- Three 300 s soaks of seeded input with the tombola playing on the owner's 23 packs (the JIT, `--no-jit`, `--timing unit`): no assert.

**The reference runs all change, by the time Box2D's start takes.** The tombola's world is built at every start (0.51 s on the invented disk), and the right loops do more work there: 18,678 instructions and 34,098 cycles (85 µs) more up to `0x8fc99ad4`, the first instruction after the sequencers are made (20,244 / 36,060 with `--rom`). Everything after is that much later against the interrupts, so the logs' times, and in places a frame or a block of sound, differ from the references of 2026-11-27. Shown to be that and nothing else:

1. The six checkpoint streams are the references' up to the checkpoint before Box2D's first loop (the first difference at instruction 128,974,848 of bench, 152,043,520 of tape, keys and n1, 155,189,248 of packs, 174,063,616 of rom).
2. Only Box2D's two slots are named by `OP1EMU_SLOT_NOTES` in any of the runs: no other instruction's result can have changed.
3. **The old core, given that time, does exactly what the fixed core does.** A debug build of the fixed core with a switch back to the old reading ran each case with the difference let pass at `0x8fc99ad4` (that many instructions and cycles, interrupts served at their time): every file is then the fixed build's, byte for byte (logs, frames, shots, sound, the disk), but for emu.log's counts of ROM calls at the stop (fmul +12, sqrtf +12, memset +6: Box2D's own). `emulator-tombola/bin/padcheck2.py`; the table is in the report.

With `--timing unit` the cycle model's caches and branch predictor also keep a trace of Box2D's different path, so times stay a few cycles apart after it: those two references differ in times only by more than the pad explains (the report).

**New references**, made with the fixed build: `emulator-tombola/refout/` and `emulator-tombola/ckref/` (the suite: `emulator-tombola/bin/suite.py`, emulator-jit's with its own folders). emulator-jit's references are stable j14's and stay as they are.

**Installed 2026-11-28 08:13:** `stable/op1emu` = the fixed build (`3407d35f…`), `stable-previous/op1emu` = j14 (`d0a4f7ce…`), the pre-JIT build in `archive/emulator-stable-previous-2026-11-28/`; `emulator-tombola/candidate/PATCH.diff` applied to `emulator/` (the sources before: `archive/emulator-src-before-tombola-2026-11-28.tgz`). **Runs from before and after do not compare byte for byte.**

The report with every number: research/reports/2026-11-28/emulator-tombola.md.

## Runs on a second Mac (2026-11-27)

The owner's second M1 Max (macOS 27.2) runs emulator jobs for this Mac: `scripts/emu_remote.sh`, and `scripts/emu_slot.sh` overflows there by itself when no local slot is free (the machine and the folder: research/knowledge/unit-access.md "a second Mac: compute"; the scripts, the checks and the speed: research/reports/2026-11-27/remote-compute.md).

- **The same binary runs there:** `stable/op1emu` needs only libSystem (minimum macOS 15.0). Inputs go by sha256 into a store there; the job's disk goes as a delta against a copy of `emulator/disk`; stdout and stderr stream back; out/ is mirrored back every 3 s and fetched at the end by checksum; the disk comes back with the eMMC image as a patch of changed blocks; op1emu's printed paths (emu.log, stderr) are given back as the local command line wrote them.
- **Same results, one caveat.** Two runs there are byte-identical (stdout, boot.log, emu.log, shots, frames, the disk, a 100 MB `--audio-raw` of synth, drum, tape and mixer). Against this Mac: see the report. The caveat is src/rom.c: the boot ROM's libm is answered with the host's `logf`, `cosf`, `sinf`, `expf`, `log10f`, `asinf`, `atan2f`, `fmodf`, `tan`, `log10`, and macOS 27.2 differs from 15.7 in `logf` (1 ulp on about 1 input in 10,000) and `cosf` (only |x| >= 64). The others are identical. So a run there can differ in the last bit from the same run here wherever the firmware takes a logarithm of an affected value; an A/B that must be bit-exact runs both sides on one machine.
- **Proposed (not done):** answer `logf` and `cosf` (and the rest) in rom.c with one fixed implementation compiled into op1emu instead of the host's libm, e.g. CORE-MATH's correctly rounded binary32 functions (MIT licence): every host then gives the same bits. The unit's ROM differs from both by an ulp in a fraction of cases ("Fidelity against the unit"), so the choice does not move the emulator away from the unit.

## An exact A/B of two pack sets (2026-11-28, beignet-ab)

- `--line-in` is fed by SPORT's receive block, not by time: file frame 64 k goes into block k (`src/devices.c`, `line_in_block`). So two runs whose boots differ in length (another pack file) get the same input at the same block.
- With the line input as the only source and every key in a silence at the file's start, `--audio-raw`'s slots 0/1 compare sample for sample from the first block, with no alignment.
- wagons 18, 1801 and 1802 came out identical in every case, and a value change showed at once (research/reports/2026-11-28/beignet-ab.md; scripts in `op1f-packs/wagons/test/ab/`).
- What still differs between builds:
  - keys, which go in at the main loop's turns: 1 to 17 ms apart between two builds, so PLAY and notes land in other blocks;
  - the screens visited before the music: the line input reaches the master 7.2 dB lower on the start's tape screen than after the synth key.
- `--watch` writes `t=` as the instruction count, not the time: time a watch by what it watches (BEIGNET's state: four chunk writes a block).

## Parity modes (2026-11-28, emulator-parity) — in stable since 2026-11-30, with the fidelity models below

`src/parity.c` and small hooks (first a build beside `emulator/`, `emulator-parity/work/`; with no new option a run is the earlier stable build's, byte for byte) add optional checks and models for what silicon does and the emulator did not: `--hazards` (ADI's anomalies 19000010/45/47/54/58, the ABI between pack code and the firmware, circular addressing by the book), `--anomaly-sti`, `--sec-nest` (provisional), `--irq-jitter`, `--cache-model`, `--l1-parity`, `--ram-garbage`, `--freeze-stop`, `--fatal-stop`, and the test inputs `--inject-nmi`, `--inject-exc`, `--late-irq`, `--poke-audio`, `--mem-out`. `op1emu --self-test parity` runs 32 planted cases. What they found, and what is still not modelled: `research/reports/2026-11-28/emulator-parity.md`; the firmware facts: os/cpu.md's section of the same date.

## The eMMC host, the write buffers and the event controller by the book (2026-11-30, emulator-fidelity and its merge) — INSTALLED in stable 2026-11-30 (fc6b7683…), all off unless asked for

Three models from the fidelity work of the night of 2026-11-30 (`research/reports/2026-11-30/emulator-fidelity.md`, with `emulator-fidelity/wbuf-notes.md` and `sec-notes.md`), merged into `emulator/` with the parity modes of 2026-11-28 they stand on (`src/parity.c`). The merge's report, with every run: `research/reports/2026-11-30/emulator-msi-merge.md`; its soak: `research/qa/2026-11-30-emulator-msi.md`.

### What each is

- **`--msi raw|yaffs` (`src/msi.c`, `src/msi_sync.c`).** The eMMC host (MSI0, Synopsys's DesignWare block) at register level and a card behind it (JEDEC's eMMC states and commands). With `raw` TE's driver runs: the card's start, every read and write of the tapes' raw partitions, the interrupt (system source 72, a level). With `yaffs` TE's yaffs runs on the card too and no file hook is left; it needs `--rom FILE` (yaffs calls the boot ROM function at `0x040204ec`, which the stand-ins lack). The host folder is laid onto the card by the firmware's own yaffs calls, right behind its mount (`--msi-sync-only` does only that and unmounts); a manifest beside the card's file says what the card holds, so a later run moves only what changed in the folder.
- **`--wbuf` (`src/wbuf.c`).** Stores leaving the core (uncached stores, dirty lines replaced or flushed, system-register writes) go through a Read/Write buffer and a Fill/Victim buffer that drain at the timing model's costs (`--timing unit` or `cpu`). It counts the stores pending at each interrupt's entry by source, at the scheduler's restore, at every SSYNC and CSYNC by address, and inside the eMMC's transfers. `--wbuf-observe` counts and changes no time.
- **`--sec-book`, `--sec-nest` (`src/sec2.c`).** The system event controller, the trigger unit, the watchdog, the reset unit and the chip's id word, written from ADI's hardware reference: a source is pending until the core's acknowledge (the write of CEC_SID), then active until the end register is written; level sources; the fault side with both delays; the watchdog's expiry to the core as an NMI through trigger master 37 and slave 18, and the reset behind it. `--sec-nest` also hands a pending source of higher priority to the core while another's handler runs, as the book says and the unit does. `--msi` and `--sec-nest` turn the book's controller on.

### Off means the earlier build, byte for byte

The fidelity tree had replaced the event controller for every run: with no option its registers already read otherwise (the watchdog pack's line of the reset unit's registers; SEQSTAT's start value; the controller's reset bits) and `emu.log` had other lines. For the stable build the earlier controller is kept word for word (`src/devices.c`, `sec_book` 0) and the book's is chosen at the start by its options. With none of the new options:

- **The suite** (`emulator-parity/merge/v2/bin/suite.py`, the JIT job's nine cases, relative paths; `emulator-parity/merge/VERIFY-suite.log`): bench, tape, keys, packs, rom, n1, the two self-tests and rom-compare ALL SAME against the stable build `3407d35f…`, every output file (184 to 778 files a case, 11 to 85 s of CPU a run). The six checkpoint streams the same: 17,838 checkpoints, 281 of them with the hash of all memory. `--no-jit` (bench, tape), `--timing unit` (bench, tape, keys, packs: 693 to 745 files, 57 to 134 s of CPU) and `--timing dev` (bench, tape) the same.
- **A soak pair with the owner's 24 packs of the day** (base 49, cedar 13, watchdog 22; three segments of ten minutes with restarts, 88 G instructions each, a checkpoint every 2^20): under `--timing unit` 1,930 s of the unit's time, 251,772 checkpoints; plain (the JIT on) 1,729 s, 251,772 checkpoints. Every file of every segment the same (the log, the frames and shots, the audio, the disk's files, the eMMC image), and every checkpoint's registers, events and system registers. A strict pair on this Mac with relative paths (two segments, 1,196 s): the memory hashes too.
- The suite fails a run that did not happen (status 126/127, no CPU time, no stop line), and every run above is RUN-OK by `scripts/emu_verdict.py`.
- The speed is the stable build's within the noise of a busy Mac (the suite's CPU seconds: 0.78 to 1.23 times, timing runs 0.98 to 1.03).

One thing shows between any two runs on two copies of a disk, in the stable build too, and is not the merge's: a directory entry's number in the scratch memory of the directory handles (`0x83f00010`, 3 bytes) is a hash of the host's path of the disk (`src/hle_fs.c`, `h_readdir`; `h_stat` hashes the firmware's path). So the memory hash of two runs compares only when both name the disk by the same relative path, as the suite does.

### What is from the books, from the unit, and guessed

- **From the books:** every register of MSI0 the driver touches, its resets, command-done and the timeouts, the IDMAC's chained descriptors, the level interrupt; the event controller's flow, its prioritizer, the fault interface, the trigger unit's 102 slave registers, the watchdog's three registers, the reset unit's bits; the store buffers' rules (a store is complete for the core when it executes; reads may go before queued writes; CSYNC waits for the core's own buffer, SSYNC also for the system's acknowledgement; an interrupt does not wait).
- **From the unit:** the card's size (30,375,936 sectors), the 50 MHz clock, erased sectors read 00, a read's 48 ns a byte and 60 us before the first block (fitted to the unit's mount times), SEC0_CCTL0 reading `0x10001`, the fault's delay counting the 100 MHz clock, the id word `0x2280a0cb`, nesting (the most handlers at once 3).
- **Guessed:** a write's 80 ns a byte and 300 us busy (the unit seems to need about 1.3 ms for a 4 KiB write), a switch's 20 us, a flush's 3 ms, an erase's 2 ms; the card's identity (CID, EXT_CSD: invented); both buffer depths (8 and 2), four posted register writes, SSYNC's 8-cycle acknowledgement, a core write taking twice as long while the eMMC's DMA runs, every `--wbuf-stall` condition; that a level source is pending again at its end when its line still stands.
- **Known wrong:** the reset unit's values a few seconds after a start. The model reads `RCU0 MSG 10000 STAT 21 CTL 300 BCODE 0`; the unit reads `MSG 0 STAT 2100 CTL 100 BCODE 10` (watchdog 22's line, three starts of 2026-11-30). `os/contradictions.md` has the row.
- **Coarser than silicon:** the eMMC's data moves a 512-byte block at a time.

### The soak (2026-11-30)

`research/qa/2026-11-30-emulator-msi.md` has every number. The owner's exact pack set (`tools/unit_parity.py` on a fresh copy of the disk: 24 packs, the unit's start log of 11:42), segments of 490 s of the unit's time, each next one booting the disk the one before left (the end may fall mid-action: a take, a reel load), the integration soak's seeded input (fuzz profiles, reel switches, takes, drumchop's lift and drop, guitar on the line input, sounds saved).

| Options | Unit time | Result |
| --- | --- | --- |
| `--timing unit --msi yaffs --sec-nest` | 32.7 min, 4 segments in two chains | clean; source 72 raised 688,588 times; 3,743 nestings (72 into the audio's handler 2,500 times), at most 3 handlers at once; a restart after an unclean stop mounts in 1,273 ms with yaffs's scan (the unit: 1.24 to 1.35 s) |
| `--msi yaffs --sec-nest` (the JIT on) | 32.7 min, 4 segments | clean |
| `--timing unit --msi yaffs --sec-nest --wbuf` | 16.3 min, 2 segments | clean; a main-memory store waiting at 20 percent of source 72's entries |
| `--timing unit --msi raw` | 24.5 min, 3 segments | clean; 59,785 data commands |
| `--timing unit --sec-nest` | 32.7 min, 4 segments | clean; 964 nestings, all the audio's source into the display's |
| `--timing unit --wbuf` | 16.3 min, 2 segments | clean |
| `--timing unit --sec-book` | 16.3 min, 2 segments | clean |

Clean: no fault, assert or exception, 24 packs run and none left out in every start, no switch-off, no refusal, no guard line, the same kinds of error lines as the stable build on the same input (late audio blocks under `--timing unit`, 3 to 12 a segment in both; the FM radio's and the class-D's lines).

**The sound** (`tools/audio_ab`, the generated line input through an amp sound and the master, 37 to 41 s): `--msi raw`, `--sec-nest`, `--sec-book` and `--wbuf` against a run without them: IDENTICAL, every sample. On the card, `--sec-nest` and `--sec-nest --wbuf` against the card alone: IDENTICAL. **The card against the host folder: DIFFERENT by rounding** (the first frame of the signal on; at most 1,966 of 2^31, -120.8 dBFS; the null residual -107.5 dB; every figure the same to 0.00 dB). Not explained: a later start alone (`--timing dev`) leaves the sound identical. With TE's yaffs running, the firmware's heap is laid out otherwise; what in the amp's path reads that is not found.

**Found and fixed by the soak:** the sync left every file with a dot first off the card, the base's `user/pf/.sounds`, `.options`, `.engines` and `.seq` among them, so a start on the card had no ride and no option (and the fidelity night's "cedar 10 set on the card" never rendered cedar: the correction is at the top of that report). Test: `emulator-parity/merge/soak/bin/dotfiles_test.sh` fails on the build before (0 bytes of options, no ride) and passes after.

### Limits

- `--msi` is for batch runs: the live view (`hle_fs_rebase`), the door's file writes from the host side and `--json-keys` assume the host folder.
- Files the firmware writes on the card are not copied back to the host folder.
- A freshly written card is cleaned for the first 150 s or so (source 72 at 300 to 440 a second); the unit's 95 to 165 a second are reached after that.
- `--freeze-stop` needs 15 s or more with `--timing unit` (some sets draw 30 frames a second there, and the 256-frame report lines are 8.5 s apart).

## The Windows build carried back (2026-11-30, op1emu PR #1 by Faust) — INSTALLED in stable 2026-11-30 (5a56026d…; since the evening `emulator/stable-previous/`, the stable build being bbbab8ec… with the gaps options on top)

Faust's PR #1 on the public repo (merged as `eea9608`) adds a native Windows build. Its parts: `win/` (`build.ps1`, `live.ps1`, `win_compat.c/.h` and two small headers), `src/sock.h` (one set of socket calls for both hosts; an address is a Unix socket's path or `tcp:PORT` on 127.0.0.1), `core/bfin-jit-none.c` (no JIT off ARM64), and a live view with no `fork` on Windows (`--live-spare`, one emulator a session, a spare kept booted). On a Mac nothing a run computes changes. The review is research/reports/2026-11-30/op1emu-pr1-review.md.

- **Carried into `emulator/`** as a patch on top of the eMMC merge (not a copy). `emu.c`, `hle_dev.c`, `usbmidi.c`, `bfin-fast.c` and the two USB MIDI tools are now the same as public `c367e00`. `live_server.py` keeps our docstring. The old files are in `archive/emulator-before-pr1-2026-11-30/`.
- **Follow-ups** (public PR #3, open): `src/sock.h` is in the Makefile's `HDR`. `flush_out` no longer calls `emu_stop` once `live_end` has set "stopped", so a session's real stop reason survives a dead connection. Two unused helpers are `static inline`. Two notes: the `--bin` name, and a path being safer than TCP. All of these are in `emulator/` too.
- **Checked here:** the pairs before and after the PR (`modes.txt`, `play.txt`), stable `fc6b7683` against the candidate (`play.txt`), and the candidate against the follow-ups (`modes.txt`). Each pair has the same `boot.log`, frames, shots and `--audio-raw`, and every run is RUN-OK. The self-tests mult, slots, cplb and fast 1 give the same output on every build. `live_test.mjs` passed 24 of 24 and `page_test.mjs` 7 of 7. Runs are in `emulator-parity/pr1/`.
- **The live view's emulator name:** it is now `out/live/<--bin's file name>`, so `op1emu` for `stable/op1emu`.
- **Not done:** nothing ran on Windows or on a unit. `op1f-packs/tests/zcap_emulator/emulator-edits.diff` already fails 3 hunks before the PR (it is stale from 2026-11-24), and fails the same 3 after.

## Since the references (2026-11-28 to 11-30)

The owner fetched ADI's documents by hand (their site refuses automated reads). What changed in the emulator's understanding, and where the emulator still differs from the unit. The list of every known difference is `docs/GAPS.md` in the shared repository.

### Read and used

- **ADSP-BF70x Blackfin+ Programming Reference (rev 1.0):** the store buffer and the Fill/Victim buffer of cached main memory (7-35 to 7-42), CSYNC against SSYNC (a CSYNC empties the core's store buffer; an SSYNC also waits for the system's acknowledgement; a NOP does neither), FLUSH is a cache instruction, not a synchronising one, and is not ordered behind earlier stores (7-12), the performance monitor's events (the fill buffer's and write buffer's stalls, line fills, misses).
- **BF70x Hardware Reference:** the event controller (SEC) and the trigger routing unit (TRU) by the book: the watchdog's expiry can reach the core as an NMI through the TRU (proven on the unit with watchdog 17's self-test), the fault control, the reset unit (RCU0_MSG and its bits; a system reset), the DDR controller's and the crossbar's registers.
- **BF70x anomaly list, Rev H** (still the newest): no anomaly on the data cache, write-back mode, the write buffers, SSYNC, the crossbar or the eMMC's DMA. 19000058 (a system register read that never ends) is the nearest; every MMR read of TE's eMMC driver is padded as ADI asks. 19000054 (the branch predictor) is silicon 1.0 only; **the unit is silicon 1.1** (its id word 0x20048000 reads 2280a0cb).
- **EE-376** (BF70x system optimisation): QoS arbitration per master at each crossbar level; the IBx clock-crossing sync modes (ASYNC slowest, SYNC 1:1 fastest). The unit runs IB4 to IB7 ASYNC and gives the core and the eMMC host equal QoS (watchdog 22 read them).
- **EE-394** (BF70x optimisation): general; nothing on buffer depths or hangs.
- **ADI FAQs:** the Blackfin+ cache changes (no instruction-cache way locking; direct access to the caches through ENX); the crossbar's QoS and sync-mode registers; cache monitoring (event codes 0x81/0x82 instruction hit/miss, 0x98 fill completed, 0x99 line replaced, 0x9a hit, 0x9b miss; the counters count up).

### Found on the unit that the emulator does not do (yet)

- **The cedar 10 freeze** (a whole-core stop within a millisecond of an eMMC interrupt returning into a hand-written DSP loop, cured by one CSYNC, SSYNC or even a FLUSH behind the loop): **not reproducible in the emulator**, which has no data cache, store or fill buffers in its default model. A pack that runs clean in the emulator can still freeze a unit. `docs/FREEZE-ADVISORY.md` has the evidence and the fix.
- **L1 does not live through the hardware watchdog's reset on the unit** (two resets, watchdog 21's marks "not kept"); main memory does (watchdog's records at 0x84f80000.. and cedar pinM's at 0x84f84000). The emulator lays L1 anew at a reset, which happens to agree.
- **Main memory at power-on** holds a checkerboard pattern (aaaaaaaa / 55555555, one cell off was seen).
- **Registers the emulator does not model:** the performance monitor (reads 0), DMC0, SCB0 and most of RCU0/CGU0 (read 0); a pack that reads them sees zeros here and real values on the unit (watchdog 22's start lines give the unit's).

### Changed in the emulator

- **Keys and knobs** (2026-11-30): one input step is one detent of two counts, as TE's encoder reader (`0x8fc8b5c0`) hands them; **TE's lists move one row per four detents** (their own divisor, not an emulator fault); **shift + knob reaches a screen as knob + 4** (in TE's sound list shift + blue walks the sounds column). The live page's latched keys now let go after one action and show as latched (a stuck shift made blue seem to drive the wrong list).
- **The pack set:** `tools/unit_parity.py` (this workspace) gives the emulator exactly the packs a unit's newest start log names, matched by the loader's checksum in each pack's header (byte 36).
- **In the stable build since 2026-11-30, off unless asked for:** `--msi` (TE's own eMMC driver and yaffs on an emulated card at register level), `--wbuf` (a store/fill buffer model with guessed depths), the event controller by the book (`--sec-book`, and `--sec-nest` for nesting), the parity modes. The section above has the soak and what is still a guess.
- **A directory entry's number depends on the host's path of the disk** (`src/hle_fs.c`: `h_readdir` hashes the host path, `h_stat` the firmware's path, so the two numbers of one file differ, and two runs on two folders differ in 3 bytes of the directory handles' scratch memory at `0x83f00010`). Nothing reads it to any effect: logs, frames, sound and files are the same. Left as it is, so the default path stays the earlier build's.


## The second fit and the controller's bytes (2026-11-30, emulator-gaps) — INSTALLED in stable 2026-11-30 evening (bbbab8ec…), both off unless asked for

**Installed by the merge job** on top of the Windows carry-back (`5a56026d…`, now `emulator/stable-previous/`): `emulator-parity/gaps.patch` applied to `emulator/` as it stood, the `fv_depth` text corrected. With neither option the build is the stable build's, byte for byte: the suite's nine cases and 17,838 checkpoints, `--no-jit`, `--timing unit`, `--timing dev` ALL SAME, and soak pairs with the day's 24 packs (plain 3 segments, `--timing unit` 2). Soaked with both on: `--timing unit --tp fit=2 --kb-uart` 32.7 min in 4 segments, the same on the card with nesting 16.3 min, `--kb-uart` plain 16.3 min, all clean; the sound with either option is the sound without, sample for sample. `research/reports/2026-11-30/emulator-msi-merge.md`, "The follow-on". What follows is the gaps job's own text, written when the work was in its own tree.

Two of the gaps the shared repository's `docs/GAPS.md` names first for pack authors, closed behind options in `emulator-parity/gaps/` (a copy of the fidelity tree with this work; the patch against it: `emulator-parity/gaps.patch`). With neither option the build's outputs are the copy's before, byte for byte (`emulator-parity/bin/gaps_verify.sh`). The report with every table: `research/reports/2026-11-30/emulator-gaps-closed.md`. The firmware facts: os/keys-input.md ("The controller's link, read whole"), os/cpu.md ("What the unit's performance monitor counted on the idle tape screen").

### The second fit of the cycle model (`--timing unit --tp fit=2`)

`--timing unit` alone is the model of 2026-11-26, unchanged. `--tp fit=2` changes what the unit's own performance monitor (watchdog 22's lines, the idle tape screen with the owner's packs) and ADI's Programming Reference showed to be wrong:

- **A store that misses does not hold the core.** Its line is filled behind it in the fill and victim buffer (PRM 7-42: the store's bytes merge with the fill); a load from that line before it is in waits for it. A miss with no entry of the buffer free waits (`fv_depth` 4: the model then waits about as often as the unit's event 145 counts).
- **A dirty victim is written behind the fill**, not before it, and holds the port 16 cycles (`ddr_wb2`): a fill and a victim's write together take 70, the rate of the unit's busiest millisecond (5,700 lines filled and replaced).
- **Round-robin replacement** (`repl` 1): the Blackfin+ goes round a set's ways; least recently used is the legacy Blackfin's (PRM, glossary).
- **An instruction line holds the port 44 cycles** (`i_line2`; a data line 54 as before).
- **A CSYNC or SSYNC costs 45 cycles** (`sync`; the unit: 38 to 55).
- **The frame clear takes its time**: CRC0's fill DMA says it runs for 3 ns a byte (`fill_ns`; 0.65 ms a clear) and the firmware's own wait loop waits (src/devices.c).

Why: the first fit charged 70 stall cycles a data miss on the idle tape screen where the unit's monitor counts 49 a fill; a pack that paints the whole frame (deck: 7,000 store misses a frame) read 1.5 times the unit; TE's draw under deck (mostly the clear) 0.66.

The figures, the unit against the first and the second fit, in the matched state (the unit's packs, tape 8, mother on the master; `gap-f1`, `gap-f4`) and in the first calibration's (`gap-g1`, `gap-g5`): the report's two tables. In short: matched state, the tape screen standing still: deck's frame 1.50 → 0.95 of the unit, TE's draw 0.66 → 0.99, all packs' frame calls 1.42 → 0.96, the whole frame's work 1.12 → 0.97, the audio thread's share 1.12 → 1.02, the data side's stall cycles 64,200 → 40,900 a ms (the unit: 41,900); 13 of 16 targets within 15% (7 before). The first calibration's 21 targets: 15 within 10% (13 before), 18 within 20% (20 before); deck there 1.59 → 1.06; train's stage and frame call moved out (0.79, 0.73).

**A cost depends on the state.** markers' "0.15 times" and part of deck's "1.4 to 1.6 times" in the table of 2026-11-26 above were another tape and other sounds, not the model: calibrate with `emulator-parity/bin/prep_unit.py` (the unit's tape, master and engines) and `tools/unit_parity.py` (its pack files).

Diagnostics, with either fit: `--tp win=S` prints the model's counters a millisecond every S seconds (instructions, fetch and data misses, the stalls by kind, waits for a fill buffer, syncs, interrupts), in the form of the unit's performance monitor lines (`emulator-parity/bin/win_median.py` gives a run's medians); `--tp prof=S` lists cycles, stalls and misses by 4 KiB page of code from second S on. `emulator-parity/bin/calib_gaps.py` makes the idle-screen table of a unit log against runs.

Open: the unit counts twice the model's instruction cache misses (event 130) and 1.6 times its address register stalls (event 16); event 13 ("committed instructions") reads an eighth of what the emulator executes in the same state, so it is not a count of every instruction. The targets that read low in both fits (train's frame call, the pictures put together at the start, `[init op1 (10)]`) are code that runs cold: if the unit does miss its instruction cache twice as often, that is where the cycles are.

### Keys as the keyboard controller's own bytes (`--kb-uart`)

On the unit a key does not come from "the controller's thread": the controller's bytes come into a ring by its UART's circular DMA, **the audio thread polls the link every block** (`0x8fca56e4` → `0x11a0109c` → `0x11a00900` → the parser `0x8c057a50`), the key map (message 0x42) is handled at once on the audio thread and its records posted to the key thread from there, and the knobs' counts (message 0x45) are added by SeqThread, which the audio side wakes each block. A knob's switch is the controller's key 54..57; the key thread makes of it the press (61..64) and, with no turn between, the click (54..57).

With `--kb-uart` (`src/hle_input.c`) a scripted or live key or turn becomes the controller's frame (COBS between 0 bytes: the address, a byte, the kind, the length, the bytes, a CRC-8 from the firmware's own table), its bytes arrive 10 us apart from the script's time on, the receive DMA channel's STAT says it runs and XCNT_CUR follows the bytes. Nothing of the firmware is called: its own poll finds the bytes. A script's keys 61..64 go as the controller's 54..57; scripted shots are taken at their own time. `--kb-uart-delay US` adds the controller's scan time (not known; 0). `--key-log` writes every record the firmware posts and every count it adds, with the task.

Measured with one script of 16 events (`emulator-parity/inputs/gaps-keys.txt`): from the script's time to the firmware's post **1.07 to 50.4 ms (median 10.3) through the main loop's turn, 0.22 to 1.65 ms (median 0.81) with `--kb-uart`**; under `--timing unit` the old path left three events undelivered 1.4 s after their time (the main loop was loading the synth's screen: a note held that no unit would hold), `--kb-uart` delivered all within 1.47 ms. The records are posted by SportThread and the counts by SeqThread, as on the unit. A knob's press now makes its click (`unit/compare/emulator-kb-uart/sheet-kb-uart.png`).

Not modelled: the two bytes in front of a message's kind as a real controller sends them (no capture exists; the firmware reads only the first's low four bits), the controller's scan time, the key map's longer form with a velocity, the controller's requests on the line (still answered at the request function), the jack's events (still at the main loop's turn).

## -fwrapv, Linux support and four small fixes (2026-11-30, emulator-linux; from hooligan333's op1emu PR #2)

- **-fwrapv on every build.** GDB's decoder tests some sums' signs after adds that can overflow (decode_dsp32alu_0). Without the flag the compiler may fold the tests. New `--self-test rnd` (src/selftest.c): the five rounding forms (RND12 +/-, RND20 +/-, RND) at their overflow edges, alone and as slot 0 of a multi-issue instruction, through plain, cached, block engine and JIT, against a model in unsigned arithmetic (GDB's code, not the hardware). Results without the flag: **Apple clang 17 -O3 (our stable build until now) and clang 18 (Linux): `Rn.L = Ra (RND)` wrong in every engine for Ra 0x7fff8000..0x7fffffff: 0x8000 with V clear instead of 0x7fff with V and VS set** (`--exec-test c40c c00a deadbeef 7fffffff`: stable printed dead8000). gcc 13.3 ARM64: RND12 subtract wrong for Rb 0x80000000, Ra 0x7ffff801..0x7fffffff (hooligan333's gcc 12 finding). With the flag: 0 wrong of 584,000 everywhere. The firmware runs of the A/B below did not meet the RND case (byte for byte the same), but a pack's DSP at full scale could.
- **Linux**: Makefile by `uname -s` (-march=native, -fno-strict-aliasing, -ffp-contract=off, -lm; gcc: -DTH_NO_MUSTTAIL -flto=auto; CC from the environment, clang by default; PGO on macOS only); src/live.c clonefile on macOS only, else `cp -a --reflink=auto --sparse=always`; src/hle_dev.c restart on Linux by argv kept in main + execv("/proc/self/exe"); tools/live_server.py GNU cp off macOS. Tried in Ubuntu 24.04 containers (podman, this Mac): gcc 13.3 and clang 18.1, ARM64 native and x86-64 under Rosetta. A 3 G-instruction boot (play.txt, emulator/disk) on all four builds: every output byte for byte the Mac's (bar emu.log's image path line), audio included. live_test.mjs (5 restarts) passes on ARM64 and x86-64; the door's restart through /proc/self/exe works; make_disk.py --dump works. Runs: emulator-parity/runs/linux-*.
- **Fixes**: run.sh works under dash and makes out/; rom.c's signed divides answer divisor -1 with 0 - n and remainder 0 (ARM64's answer; x86-64 trapped); the live view's booted emulator ends when getppid() is no longer the pid it saw at the start (under a subreaper the old `== 1` test left it running: shown in a container).
- **A/B** (emulator-parity/fwrapv/, runs in emulator-parity/runs/fwrapv-{before,after}): the build before (current source, no flag) against the build after: play, modes, self-tests mult, slots, cplb, fast, parity, msi, wbuf, rom-compare, jit part 2. See the report for the verdict.
- **Also folded in (the coordinator, from the watchdog-24 job's emulator-parity/w24.patch):** the restart puts `--restarted K` right after argv[0] (it went before the last argument, taken for the image; with the disk's folder last the second start read it as the image: "read: Is a directory"), and `--tp bp_follow=1` (off by default: the predictor only while SYSCFG.BPEN). Not taken: w24's L1-scratch keep and `w24_nmi`. New `emulator/tools/restart_test.sh BIN LDR DISK OUT`: two restarts through the door with the image not last; the build before FAILS, the new one PASSES, on the Mac (runs/restart2-*) and on Linux ARM64.
- **Verdict of the A/B** (before = current source without the flag; after2 = everything above, the build installed): play, modes, mult, slots, cplb, parity, msi, wbuf, fast (3,552,000 runs), rom-compare, and the JIT's part 2 (20,000 programs) the same byte for byte; play with `--timing unit` the same but for emu.log's one added line that lists the new parameter `bp_follow = 0`. `--self-test rnd`: after2 0 wrong; the source built without the flag 800 wrong (RND). **INSTALLED 2026-11-30 late: stable/op1emu = e0450bb2…, stable-previous = 95a3c5fc… (the gaps build), the one before archived in archive/emulator-stable-previous-bf708f77-2026-11-30/.**

## `--frame-every MS` (2026-11-30, for scripts/emu_wall.py) — INSTALLED in stable 2026-11-30 23:24 (5bd4efd2…), off unless asked for

op1emu writes the screen to `out/frame-now.raw` at most every MS of wall time while it changes (`OP1EMU_FRAME_EVERY=MS` from the environment; `scripts/emu_slot.sh` sets 1000 unless it is set) and removes it at the end, so results and finished `out/` folders are byte for byte the same. The checks, the install and the wall itself: research/emulator-cpu.md, "A wall of the running emulators". stable-previous = 197e6166….
