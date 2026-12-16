# op1emu: an emulator of the OP-1 Field

[![Ko-fi: tips welcome](https://img.shields.io/badge/Ko--fi-tips%20welcome-FF5E5B?logo=ko-fi&logoColor=white)](https://ko-fi.com/antinomicus)

op1emu runs your OP-1 Field's own firmware (OS 1.7.3 with open-field's loader) on a computer. It emulates the ADSP-BF707's Blackfin+ core, its memory and interrupts, and the parts of the unit the firmware needs. You can play the unit in a browser (the live view) or script it in batch runs, with your own packs on it.

**It holds code only.** No firmware, no copy of a unit's disk, no tapes, no TE font or pictures: you bring your own, from your own unit. GPL-3.0 (`core/bfin-sim.c` is GDB's Blackfin simulator). Not affiliated with Teenage Engineering.

https://github.com/user-attachments/assets/80c95a90-4d30-42ba-b2d9-668b8a619b4e

## Read first

- **[docs/GAPS.md](docs/GAPS.md): where the emulator is not a real unit.** What to trust, what to check on a unit, and every known hole.
- **[docs/FREEZE-ADVISORY.md](docs/FREEZE-ADVISORY.md): the OP-1 Field freeze with the sound held.** Wrong-path loads into device pages the firmware maps as ordinary memory hang the core; marking those pages as I/O device space fixes it (open-field PR #127), and a `CSYNC` behind a DSP loop is a pack-side mitigation. The whole investigation: [research/freeze/](research/freeze/README.md).
- **[docs/PORTING.md](docs/PORTING.md):** what is specific to each platform, and what a new port needs.
- **[CONTRIBUTING.md](CONTRIBUTING.md):** how to send a pull request.

## Which platforms

| | macOS (Apple silicon) | Windows 10/11 (x64) | Linux (ARM64, x86-64) |
| --- | --- | --- | --- |
| Batch runs, self-tests, `--timing unit` | yes | yes | yes |
| Live view in the browser | yes | yes | yes (ARM64 tried) |
| JIT (about 1.5x faster) | yes | no (the block engine alone) | no (the block engine alone) |
| USB MIDI link to the emulated unit | Unix socket, `tcp:PORT`, or a CoreMIDI port | `tcp:PORT` only | Unix socket or `tcp:PORT` |
| The unit's restart (`--restart`) | yes | yes | yes (ARM64 tried) |
| `--msi`, `--wbuf`, `--sec-nest`, parity modes | yes | built, not yet tried | built, not yet tried |

Linux support comes from hooligan333's port ([docs/PORTING.md](docs/PORTING.md), "Linux"). An Intel Mac should build without the JIT, untested.

## Step 1 (every platform): the folder layout and your own files

The scripts expect op1emu inside a checkout of [open-field](https://github.com/LaP0573/open-field), named `emulator/`, with your unit's files in `unit/` beside it:

```
open-field/                     a clone of open-field (its tools/ are used to read packs)
  emulator/                     this repository, cloned under that name
  unit/
    install-folder/
      open-field-os.ldr         your firmware image: OS 1.7.3 with open-field's loader (open-field's builder makes it)
      listing-after.json        optional: the unit's file listing (only for a disk made without a copy of your unit)
    dump/<date>/storage-1/      a copy of your unit's disk, taken in drive mode (all its files and folders)
```

1. Clone open-field, then clone this repository into it as `emulator`:
   ```
   git clone https://github.com/LaP0573/open-field.git
   cd open-field
   git clone https://github.com/atticusmas/op1emu.git emulator
   ```
2. Put your firmware image at `unit/install-folder/open-field-os.ldr`. It is the same file open-field's install page puts on your unit.
3. Put your unit in drive mode and copy everything on it into `unit/dump/<today's date>/storage-1/`. Then switch the unit back to normal.

Optional extras: your tapes' audio (`emulator/tapes/`, then `tools/make_tapes.py`), a capture of the boot ROM (`--rom FILE`; `src/rom.c` is used otherwise).

## Step 2a: macOS (Apple silicon)

**You need:** Xcode's command line tools (`xcode-select --install`), Python 3 (`live.sh` uses Homebrew's `/opt/homebrew/bin/python3.12` when it is there, else the `python3` on your `PATH`; what `live.sh` runs needs only Python's own library), and Node.js only for the tests.

All commands run in `open-field/emulator/`.

1. Build the emulator:
   ```bash
   make
   ```
2. Make the emulator's disk from your copy:
   ```bash
   python3 -I tools/make_disk.py --dump ../unit/dump/<date>/storage-1
   ```
3. Start the live view: double-click `live.command` in Finder, or run:
   ```bash
   ./live.sh
   ```
4. Open http://localhost:8020/ (`live.command` opens it for you). Stop the live view with Ctrl-C in its Terminal window.

Starting from Finder (`live.command`) or Terminal matters on a busy Mac: a start from a background tool's shell runs at a lower priority and gets the slow cores (60 against 92 M instructions a second).

## Step 2b: Windows 10/11 (x64)

**You need:**
- clang: Visual Studio's "C++ Clang tools for Windows" component (the build finds it), or any clang on PATH. No MSYS, Cygwin or WSL.
- Python 3 on PATH (`python` or `py`).
- Git for Windows. This repository's `.gitattributes` keeps the scripts' line endings right; clone it, don't download a zip.
- Node.js only for the tests.

All commands run in PowerShell, in `open-field\emulator\`.

1. Build `op1emu.exe`:
   ```powershell
   powershell -ExecutionPolicy Bypass -File win/build.ps1
   ```
   `-Native` builds for your own CPU; `-NoLto` builds faster.
2. Make the emulator's disk from your copy:
   ```powershell
   python -I tools/make_disk.py --dump ..\unit\dump\<date>\storage-1
   ```
3. Start the live view and open the page:
   ```powershell
   powershell -ExecutionPolicy Bypass -File win/live.ps1 -Ldr ..\unit\install-folder\open-field-os.ldr -Open
   ```
   `-Disk DIR` names another disk folder, `-Port N` another port. Stop it with Ctrl-C.

Without the JIT the first seconds after each start run slower than real time, so a live session starts at 8 s of the unit's time instead of 6. Everything specific to Windows: [docs/PORTING.md](docs/PORTING.md), "Windows, native".

## Step 2c: Linux (ARM64 and x86-64)

**You need:** clang or gcc, `make`, Python 3, and GNU `cp` (any distribution's). Node.js 22 or later only for the tests (`live_test.mjs` needs its built-in WebSocket). On Debian or Ubuntu:

```bash
sudo apt install clang make python3
```

All commands run in `open-field/emulator/`.

1. Build the emulator (clang; `make CC=gcc` for gcc):
   ```bash
   make
   ```
   The Makefile sees Linux by itself: `-march=native`, `-lm`, no JIT, and for gcc the block engine's ordinary calls (`-DTH_NO_MUSTTAIL`; gcc turns them back into jumps at `-O2` and above). Every build has `-fwrapv`, which the instruction decoder needs.
2. Make the emulator's disk from your copy:
   ```bash
   python3 -I tools/make_disk.py --dump ../unit/dump/<date>/storage-1
   ```
3. Start the live view:
   ```bash
   python3 -I tools/live_server.py
   ```
4. Open http://localhost:8020/. Stop the live view with Ctrl-C.

Each session copies the disk with `cp --reflink=auto --sparse=always`: instant on Btrfs or XFS, and on any file system the eMMC image's holes stay holes.

What was tried, in the emulator only (2026-11-30): Ubuntu 24.04 in a container on an Apple silicon Mac, with gcc 13.3 and clang 18.1 on ARM64 (native) and on x86-64 (emulated). Your distribution, a real x86-64 machine, and your own firmware's runs may differ: [docs/PORTING.md](docs/PORTING.md), "Linux", has what ran and what did not.

## Using the live view (every platform)

The page at http://localhost:8020/ draws the whole OP-1 Field (an original drawing, not TE's) with the unit's screen live in it.

- **Keys:** click a key to press it. Right-click to hold it (shift, then another key); right-click again to let go. The computer's keyboard plays too: `?` on the page lists the keys.
- **Encoders:** wheel or drag to turn, click to press.
- **sound** plays the unit's output in the browser. **wav** downloads its last 30 seconds. **restart** gives a fresh unit at once.
- **The status line** shows the unit's time, its speed against real time, its frames a second (15 to 60: it drops frames when the computer falls behind), the output level, and the last key with whether the unit took it.

The server boots your image once (about 15 s), keeps the booted emulator, and starts each session from it. Each session works in `out/live/s-N/`, with its own copy of the disk and its logs (`boot.log`, `emu.log`, `audio.wav`). Its options: `tools/live_server.py --help` (`--ldr`, `--disk`, `--port`, `--usb-midi`, `--bin FILE` to run another build).

Tests of the live view (Node.js; the second needs Chrome and runs on macOS):

```bash
node tools/live_test.mjs ws://localhost:8020/ws out/live-test 5 --fresh
node tools/page_test.mjs http://localhost:8020/ results/live-view
```

## Batch runs

A batch run boots your image with no browser, plays an input script, and writes the unit's log, screenshots and sound to `out/`. On macOS and Linux:

```bash
./run.sh 300 --max 40000000000 --frames 100 --input input/meter-page.txt
python3 tools/frames_png.py out/shots out/shots    # the shots as PNGs (needs Pillow)
```

On Windows, run the binary directly with your own `--disk` and `--out` folders (a copy of `disk/`):

```powershell
.\op1emu.exe --disk out\disk --out out --frames 100 --input input\meter-page.txt ..\unit\install-folder\open-field-os.ldr
```

`run.sh SECONDS [options]` copies `disk/` to `out/disk` and boots. The outputs:

| File | What |
| --- | --- |
| `out/stdout.txt`, `out/boot.log` | the firmware's own log lines |
| `out/emu.log` | the emulator's notes |
| `out/stderr.txt` | the registers and FreeRTOS's tasks at the stop |
| `out/frame.raw`, `out/frames/` | the screen at the end; every 100 ms of the unit's time when it changed |
| `out/shots/` | the input script's `shot` lines |

Self-tests, which need no firmware: `./op1emu --self-test mult`, `slots`, `cplb`, `fast`, `rnd`, `romslice` (and `jit` on a Mac).

### Reference: input scripts, options, self-tests

`run.sh` empties nothing but `out/disk`: copy a run worth keeping to `results/` before the next one.

**`--kb-uart` (off unless asked for)** sends a script's or the live view's keys and turns as the keyboard controller's own bytes on its serial line: the firmware finds them at its next audio block (0.2 to 1.6 ms after their time, posted by the audio thread as on the unit) and not at the main loop's turn (1 to 50 ms, and never while the main loop works). With it a knob's press (`down 61..64`, `up 61..64`) makes its click. `--kb-uart-delay US` adds a scan time; `--key-log` writes a line for every key the firmware posts, in either mode.

The input script (`--input FILE`, `input/*.txt`): one event a line, `TIME_MS down|up|press KEY`, `TIME_MS turn KNOB STEPS`, `TIME_MS shot NAME`, `TIME_MS jack in|out` (a cable into or out of the line jack). A key's strike velocity: `TIME_MS down KEY vel V` (or `v=V`; also `press KEY vel V` and in `when` lines), V 1..127; `raw W` gives the keyboard controller's own strike word W (0..65535) instead. The key goes in as the controller's long key map (the 64 bits and a 16-bit strike word) and the firmware's own curve makes the velocity: the emulator picks the word that curve turns into V, from the curve's numbers the firmware holds at that moment (they follow the shift + tempo velocity setting; with it off the firmware plays 127, as the unit does). A script with any velocity sends its keys through the controller's handler (as `--kb-handler`) unless `--kb-uart` is on; keys without one are 127 as before. Key numbers: 0 help, 1 metronome, 2..5 synth drum tape mixer, 6..9 the keys under the screen, 38 shift, 54..57 the knobs' clicks; knobs 0 blue, 1 ochre, 2 grey, 3 orange.

```bash
cd . && /opt/homebrew/bin/python3.12 -I tools/logdiff.py out/boot.log ../unit/logs/2026-11-23_22-45-29/log_2026-11-23_22.43.52_0.txt
```

Options of `op1emu`: `--live SOCKET`, `--live-fork-ms MS`, `--live-spare` and `--live-frames auto|full` (the live view; SOCKET is a Unix socket's path or `tcp:PORT`; a spare boots without waiting for the server; auto leaves display frames out when the host falls behind), `--no-dcache` (decode every instruction each time, as before the cache), `--no-sport` (no sound: the audio thread never runs, as before 2026-11-24), `--sport-sid N`, `--audio-raw FILE` (every block SPORT0 sends, 8 slots of 32 bits a frame), `--line-in FILE.wav` (the WAV as the line input, looped: receive slots 2/3, a mono file the left only; a cable goes into the line jack at 5 s, which switches the source to line in as on the unit; `--line-in-start MS`, `--line-in-jack MS` (0 no cable); script lines `TIME jack in|out`; `out-linein/README.txt`), `--max N` instructions, `--break PC`, `--trap LO:HI` (stop when the PC enters a range), `--trace-from N`, `--watch LO[:HI]` (log writes into a range), `--mmr-all`, `--disk DIR`, `--frames MS`, `--input FILE`, `--json-keys` (log the JSON members the firmware asks for), `--log-call ADDR`, `--rom-trace ADDR`, `--loop-mode N`, `-v`, `--rom FILE` (the boot ROM's own code from your capture, `../unit/capture/<date>/memory/rom.bin`, in place of `src/rom.c`; rom.c stays the default), `--no-cplb` (the CPLBs not checked), `--rtc host|now|YYYY-MM-DDTHH:MM:SS` (the unit's clock: the Mac's local time at every read, or from a start; without it 1970, repeatable), `--dump-at MS DIR` (at MS of the unit's time, the capture's memory regions and screen in its formats, for `tools/capture_diff.py`). `--usb-midi-socket PATH`, `--usb-midi-port NAME` (the USB MIDI link, above), `--usb-host PATH` (the USB controller and a host, above), `--kb-handler` (keys through the keyboard controller's handler), `--restart N` (the unit's restart boots it again, N times at most). `--frame-every MS` (or `OP1EMU_FRAME_EVERY=MS`; off unless given): while it runs, the screen goes to `out/frame-now.raw` (as `frame.raw`) at most every MS of wall time and only when it changed, written to a temporary file and renamed; the file is removed when the run ends, and nothing else the run writes changes (for a viewer of running emulators). `--spec-count`, `--spec-hang`, `--spec-fault`, `--spec-depth N`, `--spec-target N`, `--spec-dead LIST` (with `--timing unit`; off unless given): a model of wrong-path (speculative) loads, counted in `emu.log`, and optionally the hang ADI describes for the SC58x when one reaches memory that never answers (docs/GAPS.md A12). `./op1emu --decode-test FILE` runs each instruction form of FILE once and lists the ones the core refuses.

Self-tests (research/emulator.md, "Fidelity against the unit"):

```bash
cd . && ./op1emu --self-test mult
```

```bash
cd . && ./op1emu --rom-compare ../unit/capture/2026-11-24/memory/rom.bin 2000
```

The first runs every 32-bit multiply form through the core against a model written from the Blackfin+ Programming Reference; the second calls each function of `src/rom.c` and the ROM's own code on the same inputs and lists what differs (`--rom-call ROM ADDR R0 R1 R2 R3` makes one call).

```bash
cd . && ./op1emu --self-test slots
```

It tests a slot's load of half a data register (`Rn.L = W[..]`, `Rn.H = W[..]`) inside a multi-issue instruction whose other parts write the same register: the ten load forms, in each slot, beside an add into the other half, a store of the old half and a load of the other half, against a model of the rule (every part reads the registers as they were before the instruction, and writes the bits it names). Then the firmware's kind of pipelined loop built on it runs through the plain decoder, the decoded cache, the block engine and the JIT, against C. Until 2026-11-28 the load put the register's other half back as it was before the instruction; Box2D's broad phase then kept wrong counts, and TE's tombola stopped on `b2BroadPhase.cpp:218` (`research/emulator.md`, "The tombola's assert").

- `OP1EMU_SLOT_NOTES=1` makes a run name, once each in `emu.log`, the slots where that rule decides a result (the slot's address: the instruction's + 4 or + 6).
- `tools/census_slots.py LDR [-v]` lists such instructions in an image (about 29 in the unit's image).

## The JIT (macOS on Apple silicon; on unless `--no-jit`)

Hot blocks' runs of instructions run as ARM64 code (`core/bfin-jit.c`; `research/emulator.md`, "JIT"). The results are the interpreter's, exactly, about 1.5 to 1.7 times faster: the suite, the checkpoint streams and a 46-minute soak with a set of 23 packs are byte for byte the same (`../emulator-jit/candidate/VERIFY.md`).

- **Off:** `--no-jit` turns it off. It is also off with `--timing cpu` or `--timing unit` (the cycle model runs the block engine), with `--watch`, and with the debugging options that turn the block engine off.
- **Counts:** `OP1EMU_FAST_STATS=1` prints the block engine's and the JIT's counts at the stop. With `OP1EMU_JIT_PROF=1` it also prints what the regions ran (the generated code counts it, so it runs a little slower).

Its own test runs each form it translates against the interpreter, then random programs through the whole engine, JIT off and on, and compares everything:

```bash
cd . && ./op1emu --self-test jit 100000
```

The test's options are environment variables:

- `OP1EMU_JST_SEED=N`: another seed.
- `OP1EMU_JST_THRESH=16`: compile at a block's 16th entry, as a real run does.
- `OP1EMU_JST_LB=1`: both loops at one instruction, and long counts.
- `OP1EMU_JST_RTI=1`: interrupts that return.
- `OP1EMU_JST_MMR=1`: pointers at the core timer and the CEC.
- `OP1EMU_JST_SLOTMV=1`: loop-register moves in multi-issue slots.
- `OP1EMU_JST_ALONE=0`: part 2 only.
- `OP1EMU_JST_PROG="W ..."`: one given program, with `_BASE`, `_LB0`, `_LT0`, `_LC0` and the like.
- `OP1EMU_JST_WORDS="W ..."`: given words alone.
- `OP1EMU_JST_DUMP=DIR`: a differing program's whole start goes to DIR. `OP1EMU_JST_REPLAY=FILE` runs it again, and with `OP1EMU_JST_MIN=1` also makes it smaller.

`--self-test jitdump W0 W1 ...` compiles one block and writes its code to `jitdump.bin`, for `llvm-mc --disassemble -triple=aarch64`.

## Realistic timing (`--timing unit`, off unless asked for)

Without it the emulator answers the disk at once and counts GDB's cycles (about one an instruction): what happens is the unit's, how long it takes is not. With `--timing unit` (`src/timing.c`, `src/timing_cpu.c`; `research/emulator.md`, "Timing"):

- **Devices take the unit's time.** A yaffs call, a raw eMMC read or write (the tapes), a CMD6 (answered done, no RSI CRC error), an I2C transfer: the answer is made at once, then the calling thread sleeps in FreeRTOS's own `vTaskDelay` for the nearest ticks (short waits spin in the firmware's busy-wait), so the other threads run meanwhile, as on the unit. One request at a time on the eMMC. The display's TE pulse comes every 17,067 us (the unit's), not 16,667.
- **The core counts Blackfin+ cycles.** The dynamic branch predictor, the pointer registers' load and move latencies, push and pop a cycle a register, the L1 caches (16 KiB 4-way instructions, 16 KiB 2-way data, 32-byte lines, write-back) in front of L2, the boot ROM and DDR, system register reads. CYCLES, the core timer and every time the firmware measures follow. rom.c's functions cost what the ROM's own code costs under the model (`src/timing_rom.h`, measured with `--rom`).
- `--timing dev` or `--timing cpu` turns on one half; `--tp NAME=VALUE` sets a parameter (emu.log lists them all with their meaning); `--timing-log` logs every device wait.
- **`--tp fit=2` is the second fit of the cycle model** (2026-11-30), made from a unit's own performance monitor: a store that misses is merged with its line's fill, victims go out behind it, the caches replace round-robin, a CSYNC or SSYNC costs 45 cycles, the frame clear takes its 0.65 ms. Use it for a pack's frame cost: on a unit's own tape and packs deck's frame reads 0.95 of the unit (1.50 with the first fit). `--timing unit` alone stays the first fit, unchanged. `--tp win=S` and `--tp prof=S` print the model's counters. `research/emulator.md`, "The second fit and the controller's bytes".
- **A boot ROM call's time can be interrupted** (2026-12-02): under `--timing unit` or `--timing cpu`, a ROM call (memcpy, memset ...) dearer than `--tp rom_slice_us` (default 2) burns its modelled cost in steps that events and interrupts enter between, as the chip's ROM code is interrupted anywhere. Before, its whole cost was charged in one step: a 3 ms copy held SPORT0's interrupt off and the firmware logged `late audio IRQ` (with a step in the sound) 1,000-2,000 times in 10 minutes of a heavy pack set. `--tp rom_slice_us=0` is the old way; `./op1emu --self-test romslice` checks it. Without `--timing`, nothing changes. `research/emulator.md`, "A boot ROM call's time can be interrupted".
- **`--tp bp_follow=1`** (off unless asked for): the model's branch predictor works only while SYSCFG's bit 8 (BPEN) is set, as on the core; nothing is looked up or learned while it is clear. Off, the predictor is always on, as before.

It changes how threads interleave, so outputs differ from a run without it: that is the point (speedlock 1's race shows only with it). It runs two to three times slower than without it (meant for batch runs; the live view drops frames).

```bash
cd . && ./run.sh 300 --timing unit --frames 100 --input input/play.txt
```

## The eMMC at register level, the write buffers, the event controller by the book (off unless asked for)

Three models of what the silicon does and the emulator's default does not. Each is off unless its option is given: without them a run is the earlier build's, byte for byte (the suite, the checkpoint streams and a soak with a real pack set; `research/emulator.md`, "The eMMC host, the write buffers and the event controller"). They are for batch runs: the live view, the door's file writes from the host side and `--json-keys` assume the host folder and know nothing of `--msi`.

| Option | What it does |
| --- | --- |
| `--msi raw` | The eMMC host's registers (MSI0) and a card are modelled, and TE's own driver runs: the card's start, every read and write of the tapes' raw partitions, with the eMMC's interrupt (system source 72). yaffs stays the host folder. |
| `--msi yaffs` | TE's own yaffs runs too, on the card: no file hook is left. Needs `--rom FILE` (yaffs calls a boot ROM function the stand-ins lack) and a card that holds the files: the first run lays the host folder onto the card with the firmware's own yaffs calls, a later run moves only what changed in the folder. |
| `--msi-sync-only` | With `--msi yaffs`: lay the folder's changed files onto the card, unmount (the card then holds yaffs's checkpoint, as after a clean power-off) and stop. Do it once, then run on clones of that disk. |
| `--msi-erased 00\|ff`, `--msi-log N` | What an erased sector reads as (00, the only value TE's yaffs works with); log the first N commands. |
| `MSI_P="name=value,..."` | The card's times: `nac_us`, `rd_ns_b`, `wr_ns_b`, `wr_busy_us`, `switch_us`, `flush_us`, `erase_us`, `ocr_ms`, `clk_hz`. `emu.log` lists them and says which are guesses. |
| `--sec-book` | The system event controller, the trigger unit, the watchdog, the reset unit and the chip's id word by ADI's hardware reference (`src/sec2.c`), one source at a time. `--sec-nest` and `--msi` turn it on. |
| `--sec-nest` | The same, and system interrupts nest as the book says and the unit does: a pending source of higher priority is handed to the core while another's handler runs. |
| `--wbuf`, `--wbuf-observe` | A model of the store and fill buffers between the core and memory (with `--timing unit` or `cpu`): stores wait and drain at the timing model's costs, a full buffer and SSYNC cost their wait; `--wbuf-observe` only counts. `emu.log` gets the counts: stores pending at each interrupt's entry, at the scheduler's restore, at every sync. |
| `--wbuf-p NAME=VALUE`, `--wbuf-stall COND` | A parameter of that model; the experiment switch (a guess: the books describe no hang). |
| `--seconds S` | Stop after S seconds of the unit's time. |

What is from the books, from the unit and guessed is in `research/emulator.md` and at the top of `src/msi.c`, `src/wbuf.c` and `src/sec2.c`. The guesses that matter: a write's time on the card (80 ns a byte and 300 us busy), the card's identity, both buffer depths (8 and 2), SSYNC's acknowledgement (8 cycles).

Files the firmware writes on the card stay on the card (`DISK/.emmc.img`): they are not copied back to the host folder. The firmware's log lines still reach `out/stdout.txt`.

```bash
cd . && ./op1emu --self-test msi
```

```bash
cd . && ./op1emu --self-test wbuf
```

```bash
cd . && ./op1emu --self-test parity
```

25, 29 and 76 planted cases (the last also covers the parity modes below).

### The parity modes (off unless asked for)

Checks and test inputs for what silicon does (`src/parity.c`; open-field `research/reports/2026-11-28/emulator-parity.md`): `--hazards` (ADI's anomalies 19000010/45/47/54/58, the ABI between pack code and the firmware, circular addressing by the book), `--anomaly-sti`, `--irq-jitter N`, `--cache-model`, `--l1-parity`, `--ram-garbage`, `--freeze-stop S` (15 or more with `--timing unit`), `--fatal-stop`, and the test inputs `--inject-nmi`, `--inject-exc`, `--late-irq`, `--poke-audio`, `--mem-out`.

## USB MIDI: talk to the emulated unit as to the real one

Off unless asked for. With it, open-field's door (the install page's protocol), our scripts and zprobe reach the emulated unit over its own USB MIDI, the firmware's real path from TE's USB driver up (`src/usbmidi.c`; `research/emulator.md`, "USB MIDI"). The real unit may be plugged into this Mac: nothing here ever opens its port, and the emulator's never has "op-1" in its name.

```bash
cd . && ./run.sh 600 --usb-midi-socket /tmp/op1emu-usbmidi.sock
```

```bash
node ../scripts/unit_packs.mjs --socket /tmp/op1emu-usbmidi.sock
```

```bash
node ../scripts/save_logs.mjs --socket /tmp/op1emu-usbmidi.sock
```

```bash
node ./tools/usbmidi_probe.mjs /tmp/op1emu-usbmidi.sock shot /tmp/emu-shot.png
```

- `--usb-midi-socket PATH`: a Unix socket; one client at a time talks raw MIDI bytes both ways (what an app sends to the unit's port, what the unit sends back). No system-wide port. `%p` in PATH is the process id. The scripts' `--socket PATH` uses it; `save_logs.mjs` then writes into the system's temporary folder (`op1emu-logs/`), never `unit/logs/`.
- `--usb-midi-port NAME`: a CoreMIDI virtual port named NAME for this Mac's apps (Chrome's Web MIDI, the install page with `http://localhost:8010/?port=NAME`, LOCAL ONLY). A name holding "op-1", "op1" or "op 1" is refused. Every app sees it while the emulator runs (Ableton Live too): make it only for a while, and stop the emulator after. The scripts' `--port NAME` takes the port of exactly that name.
- `tools/usbmidi_door.mjs SOCKET hello|list|install FILE [NAME]|restart|soak SECONDS`: the door's whole change (a pack sent, checked, committed, applied after the restart, checked again) and a soak test, with the install page's own client.
- With the link on, keys from a script go in through the keyboard controller's own handler (`--kb-handler`, which the door's confirm page needs: T1 is key 6), and the unit's restart boots it again on the same disk (`--restart N`; the logs before are kept as `boot-before-K.log`). An input script line `when "TEXT" +MS press 6` presses T1 MS after the first log line holding TEXT, e.g. `when "the confirm page is asked for" +1500 press 6`.
- The live view: `python3 -I tools/live_server.py --usb-midi` (the running session's socket at `out/live/usbmidi.sock`) or `--usb-midi-port OPF-EMU`.

## The disk mode over MTP, end to end (`--usb-host`, off unless asked for)

`--usb-host PATH` puts a model of the unit's USB controller (the BF707's USB0, a Mentor MUSB at `0x200d0000` with its DMA) under the firmware, register by register, and a USB host on the other end of the cable, driven over the Unix socket PATH. The firmware's own USB stack runs unchanged: the device driver, the audio + MIDI functions, and in the disk mode the MTP function with the tape folders made on the fly. SETUP packets, bulk and interrupt packets, NAKs, stalls, bus resets and FIFOs are modelled; the bus timing is not (files move about 1.7 times as fast as on a unit).

`tools/usb_host.py` is the computer's side. It enumerates the unit as a host does, and gives open-field's own MTP helper (`builder/open-field-helper.py` in a checkout of [open-field](https://github.com/LaP0573/open-field); give `--helper PATH` or set `OP1EMU_MTP_HELPER` if it is not found beside this folder) the libusb calls it makes, so the helper's own MTP code talks to the emulated unit:

```bash
./op1emu --disk DISK --usb-host /tmp/op1emu-usb.sock --seconds 600 os.ldr &
python3 -I tools/usb_host.py /tmp/op1emu-usb.sock devices        # the descriptors, as a host reads them
python3 -I tools/usb_host.py /tmp/op1emu-usb.sock ls             # shift + COM, T4 on the unit, then the whole tree
python3 -I tools/usb_host.py /tmp/op1emu-usb.sock pull tapes/NAME/track_1.wav out.wav
python3 -I tools/usb_host.py /tmp/op1emu-usb.sock push local.wav synth/user
python3 -I tools/usb_host.py /tmp/op1emu-usb.sock quit           # ends the run
```

The disk mode is entered as on the unit (shift + COM, then T4: the unit leaves the bus and comes back as an MTP device) and left with EJECT (T4); the helper's CloseSession also ends it, as on the unit. The socket also takes keys, screenshots, a wait for a log line and a read of the unit's memory (`UsbHost` in `tools/usb_host.py`). Tested: the whole tree listed, every tape's `track_N.wav` bit for bit against the tape partitions and block maps, `tape.json`, pack files, a WAV sent and removed, a WAV imported onto a tape track and a tape renamed (the firmware's own rewrite of `tape.json` and the 12-letter lowercase name after EJECT), with no fault in the log. `OP1EMU_USB_TRACE=1` logs every controller register access but the FIFOs. Not with the USB MIDI link (`--usb-midi-*`).

## Files

| File | What |
| --- | --- |
| `core/bfin-sim.c`, `core/bfin-sim.h` | GDB 14.2's Blackfin instruction semantics (GPL-3) with the Blackfin+ forms added; every change is marked `open-field emulator` |
| `core/sim-main.h`, `core/emu_bus.h`, `core/defs.h`, `core/ansidecl.h` | The stand-in for GDB's sim framework: the bus, no tracing |
| `src/emu.c` | Memory map, the LDR boot stream, the core event controller, the core timer, events, the MMR store and its log, hooks, the run loop |
| `src/devices.c` | SEC (system interrupts), CGU (clocks), PINT2 (the display's TE pulse, 60 Hz) |
| `src/rom.c` | The BF707 boot ROM's library (soft float, division, libc, libm, the ctype tables) in C |
| `src/hle_fs.c` | The disk: yaffs2's functions answered from `out/disk` |
| `src/hle_dev.c` | Devices answered at a function: the SPI flash, I2C (the codec, the class-D), the keyboard controller's key map |
| `src/hle_input.c` | Keys and knobs from a script, handed to the key thread through the firmware's own functions; screenshots |
| `src/hle.c` | The firmware's log (to stdout), its asserts, FreeRTOS's tasks, `--frames`, `--json-keys` |
| `tools/ldr.py`, `census.py`, `census_d800.py`, `census_slots.py`, `find_abs.py`, `imm_scan.py`, `rom_calls.py`, `api_surface.py`, `strings_in.py`, `ctx.sh` | Reading the firmware: the boot stream, the Blackfin+ forms, constants, calls into the ROM, a module's callers, the texts a stretch of code uses, the code around an address |
| `tools/make_disk.py` | Builds `disk/` from the unit's listing, its pictures and the pack files that match its log |
| `tools/frame_png.py`, `tools/frames_png.py`, `tools/logdiff.py` | The screen as a PNG (one, or a folder of them); the boot log against the unit's |
| `src/selftest.c` | `--self-test mult`, `--self-test slots`, `--self-test isa`, `--rom-compare`, `--rom-call`: the core's 32-bit multiplies against the reference's rules, a slot's half-register load beside another write of the register, some forms of the instruction set (results and ASTAT) against models written from the reference, rom.c against the ROM's own code |
| `core/bfin-fast.c`, `core/bfin-fast-gen.c`, `tools/gen_fast.py` | The block engine: blocks of decoded instructions, threaded handlers (`--no-fast` turns it off; `--self-test fast`) |
| `core/bfin-jit.c`, `core/bfin-jit-a64.h` | The JIT under the block engine: hot runs of instructions as ARM64 code (`--no-jit`; `--self-test jit`); an A64 emitter written from the Arm ARM |
| `tools/capture_diff.py` | A capture of the unit's memory against a `--dump-at` dump: L1, scratch, L2 byte by byte, DDR page by page, classified |
| `src/usbmidi.c`, `tools/usbmidi_door.mjs`, `tools/usbmidi_probe.mjs` | The USB MIDI link (`--usb-midi-socket`, `--usb-midi-port`): TE's USB MIDI events answered and raised as the unit's USB interrupt does; the door's and zprobe's clients over its socket |
| `src/timing.c`, `src/timing_cpu.c`, `src/timing_rom.h` | `--timing unit`: the devices' waits (eMMC, yaffs, CMD6, I2C, the TE pulse) and the Blackfin+ cycle model (predictor, pointer latencies, caches, memory); the boot ROM functions' measured cycles |
| `src/msi.c`, `src/msi_sync.c` | `--msi raw\|yaffs`: the eMMC host (MSI0) at register level and a card, TE's own driver and yaffs on it; the host folder laid onto the card by the firmware's own yaffs calls (`--self-test msi`) |
| `src/wbuf.c` | `--wbuf`: the store and fill buffers between the core and memory, counted at every interrupt, restore and sync (`--self-test wbuf`) |
| `src/sec2.c` | `--sec-book`, `--sec-nest`: the event controller, the trigger unit, the watchdog, the reset unit and the id word by ADI's hardware reference (included by `src/devices.c`, which keeps the earlier controller for every other run) |
| `src/parity.c` | The parity modes (`--hazards`, `--irq-jitter`, `--l1-parity` and the rest; `--self-test parity`) |
| `src/live.c` | `--live SOCKET`: frames, sound and status out, keys in, paced to the wall clock; the booted emulator forks a session per connection |
| `live.sh`, `tools/live_server.py` | The live view: the page and its WebSocket at http://localhost:8020/ |
| `web/` | The page: `index.html`, `app.js`, `style.css`, the device drawing (`make_device.py` writes `device.svg`), `keymap.json` (key numbers), `plain.html` (a plain fallback) |
| `tools/live_test.mjs`, `tools/page_test.mjs` | Tests of the live view: over its WebSocket, and in headless Chrome |
| `tools/make_tapes.py` | The tapes' audio on the emulated eMMC (`disk/.emmc.img`) from your export in `tapes/` |
| `pgo/op1emu.profdata` | The profile the build is optimised with (`make pgo` makes it again) |
| `tapes/` | Your export of the unit's tapes: private, read only |
| `tools/standin_content.py` | The invented factory content and tapes (`make_disk.py` calls it) |
| `input/` | Input scripts |
| `results/` | Runs kept: their logs and screens |
| `seed/` | Files the firmware itself wrote in the emulator, kept to seed the disk (an empty tape block map) |
| `disk/`, `out/` | The disk and the outputs. Of the unit: keep here |
| `tools/audio_ab/` | Audio A/B between pack changes: two boots from fresh disk copies with the same line input, compared sample for sample and by figures, with blind files (`tools/audio_ab/README.md`) |
