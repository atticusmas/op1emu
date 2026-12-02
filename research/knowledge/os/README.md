# The OS atlas: the OP-1 Field's firmware and TE's design (OS 1.7.3+0)

What we know about how the OP-1 Field works inside: its memory, processor, boot, threads, screen, keys, tape, tempo, sound, MIDI and USB, devices, files, log, boot ROM, and TE's design language. Each fact keeps its address or file, its evidence and how sure we are. The goal (the owner's): an intimate, detailed understanding of the inner workings, so a new feature never needs the same deep exploration twice.

**Read the topic file before you explore.** If what you need is not here, explore, then write what you found here, small facts and negative results included (CLAUDE.local.md, the standing rule).

The atlas was first compiled on 2026-11-24 from eight extractions of the sources below and `firmware-facts.md`, merged by topic and address: rows that several sources give carry each source's words, tagged `[source]`. **From now on, edit the files by hand.** Tidy a merged row when you touch it (one clear sentence, the evidence kept).

Everything here is for **OS 1.7.3+0** on the owner's unit (the firmware file `unit/backups/install-2026-11-22/os-1.7.3-yours.ldr`, with open-field's loader in it). An address belongs to that one file.

**Driving the unit by keys? Start with [KEYS.md](KEYS.md)**: what every key does on each screen with the owner's packs, the zprobe commands, recipes and traps (T3 on the mixer's levels page vs the master's train page).

## The files

| File | What it covers | Entries | Open questions |
| --- | --- | ---: | ---: |
| [memory-map.md](memory-map.md) | Regions (L1, L2, DDR, ROM, registers), what the image lays down, heaps, frames, the tape cache, te-boot's copy, CPLBs, what a pack may read | 171 | 10 |
| [cpu.md](cpu.md) | The BF707 core: core registers, interrupts and the SEC, system register blocks, clocks and the time base, safe and unsafe register reads, Blackfin+ instructions, the instruction set as the emulator models it (flags, order of effects, multi-issue queue, loop ends, GDB's cycles, a latched interrupt's timing in the block engine, loop-register writes in a block: what a JIT must match), calling convention, compiler idioms | 157 | 5 |
| [boot.md](boot.md) | te-boot and its menus, the LDR stream, the boot steps and their log headings, the devices at the start, the loader's moment | 161 | 9 |
| [threads.md](threads.md) | FreeRTOS, the tasks with priorities and stacks, what wakes each thread, which thread runs what | 114 | 5 |
| [display.md](display.md) | Frame buffers, the TE pulse, frame clearing, the panel's bus, the renderer (SVG nodes, paints, matrices), labels and text, drawing primitives, frame cost | 177 | 17 |
| [ui-screens.md](ui-screens.md) | Every stock screen and popup: ids, classes, pictures, controllers, what keys and knobs do; the tape, tempo, mixer, synth/drum, LFO, help, settings, sequencer screens | 302 | 24 |
| [KEYS.md](KEYS.md) | **The master key reference**: every key and combination per screen (stock and the owner's packs), zprobe syntax and its silent failures, recipes (master effect on/off, a wagon, settings → PACKS), traps | - | 4 |
| [keys-input.md](keys-input.md) | Every key number with its evidence, the knobs, the keyboard controller and its requests, the key thread, dispatch to controllers, key combinations | 289 | 21 |
| [tape.md](tape.md) | The tape engine: state, loop, varispeed, clips and the clip store, edits, undo and block maps, the tape cache, the eMMC layout, playback, recording, the tape screen's model, the tape's files | 525 | 38 |
| [tempo-sync.md](tempo-sync.md) | Tempo, sync modes, the beat grid (no origin), the metronome's two sounds, the count-in, the clock and the sequencer tick | 159 | 15 |
| [audio.md](audio.md) | SPORT0, blocks and formats, the L1 stages, cycle budgets, inputs, the tape's mix, mixer and master, TE's effects, LFOs, engines and voices, sounds | 421 | 35 |
| [midi-usb.md](midi-usb.md) | MIDI in and out, TE's SysEx, USB ids and modes, MTP and drive mode, USB audio, te-boot over MIDI, open-field's door | 217 | 20 |
| [devices.md](devices.md) | I2C and its devices (codec, class-D, FM radio), flash and metadata, OTP, the PSoC, the RTC, UARTs, eMMC, the device's layout | 109 | 13 |
| [files.md](files.md) | yaffs2, the file functions, JSON in the firmware, every folder and format on the disk, the raw partitions, MTP, open-field's files | 373 | 23 |
| [log.md](log.md) | The logger and its sinks, the line format, every kind of line seen, the source files TE's tags name | 205 | 4 |
| [rom.md](rom.md) | The boot ROM's library: every function the firmware calls, how each behaves, how sure | 77 | 7 |
| [drum-sampler.md](drum-sampler.md) | TE's drum sampler: its page (screen 10, drum2.svg) and gestures, the kit's 24 key records and their file, the sample object, the drum voices, the drop; how a drum engine (base 43) rides it (2026-11-27, drumchop) | 20 | 5 |
| [synth-sampler.md](synth-sampler.md) | TE's synth sampler: its voice and render (a pure resampler, 16 taps), the six voices, the eight words it reads (start, loop in, loop out, end ...), the root note, its page (sampler.svg), and where a pack could change how a voice reads the sample (2026-12-01, key sampler study) | 18 | 4 |
| [sequencers.md](sequencers.md) | The sequencers' controller and ENDLESS in depth: its screen (48), recorder, sequence object (steps, notes, lengths), player, knobs, file; what is free on its screen; how a pack moves the entry point and writes a sequence (2026-11-30, loom) | 60 | 3 |
| [te-design.md](te-design.md) | TE's look: palette and colours, the font and letters, drawing conventions, layouts, icons, every picture (90) and what it is for, the owner's rules for matching stock | 300 | 3 |
| [open-field.md](open-field.md) | open-field at the seam (summary, links to upstream's docs) and **every firmware place each known pack changes** | 287 | 15 |
| [methods.md](methods.md) | How facts are found: the reading tools and their traps, the emulator's watches, proving on the unit, 1.7.0 against 1.7.3 | 26 | 0 |
| [other.md](other.md) | Sequencers, engines, the Field and the OG's R246, OS versions, the other people's repositories already checked | 193 | 0 |
| [functions.md](functions.md) | **The function index**: every code address, its name, signature, callers, how found, and the files that describe it | 868 | |
| [variables.md](variables.md) | **The variable index**: every data address, then every other address the atlas mentions | 588 + 1,009 | |
| [contradictions.md](contradictions.md) | Every disagreement between the sources, by topic, with which is right and how we know | about 90 | |

Entries are table rows, counted on 2026-11-24 (one row per fact; rows that several sources give are merged and carry each source's words, tagged `[source]`).

**For a new feature:** read this page, then the "Start here" of each topic it touches, then search [functions.md](functions.md) and [variables.md](variables.md) for the addresses you meet, and check [contradictions.md](contradictions.md) before relying on a disputed one. Places other packs already take are in [open-field.md](open-field.md).

## Where the atlas is thin (explore next)

- **Which register froze the unit** (zcap's `mmr` step, 2026-11-24). Until it is known, read no register from a pack ([cpu.md](cpu.md)).
- **Keyboard-controller requests 0x05, 0x73, 0x4c** and their answers; the 13th and 20th keyboard keys (F4 = 31 or 51); sound keys 1, 3, 5, 6, 7 and most piano keys rest on one source ([keys-input.md](keys-input.md)).
- **Devices beyond the codec and the amplifier**: nordic (BLE), the battery and charger, the MFi chip (I2C `0x10`, never answers), the accelerometer, LEDs: little or nothing known ([devices.md](devices.md)). The USB MIDI device path was read and run on 2026-11-26 (midi-usb.md, "USB MIDI inside the firmware"; the emulator's opt-in link); still thin: smxUSBD's endpoint 0 and enumeration, USB audio's streaming, host mode, Bluetooth MIDI ([midi-usb.md](midi-usb.md)).
- **The input side of the sound**: the padding (crossfade) blocks, where the 88.2 kHz engine rate is set, which of TE's amp knobs drives which part of its render, **where TE's tuner lives** (not in the render), the round trip's latency ([audio.md](audio.md); the receive slots, the AMP path, the received buffer's choice by ADDRSTART, the line jack as key 58 and TE's render's parts were found 2026-11-24; the emulator has a line input, `--line-in`).
- **Tape details**: where the slide's held clip is kept; copy-on-write during a take; `lift_region`'s argument order; the word pair at `0x848d9ce8` ([tape.md](tape.md)). The tape store's write path (snapshots, the map setter and file, the tape lock, the main loop, undo's reload), the speed table, the speed heard and the resampler and mixer were read for speedlock on 2026-11-26 (tape.md "speedlock"); `0x11905a0c` is the speed in Q27. Not yet read: the tape loader's conversion of `tempobpmdecimal` (`0x8c0c5130`), why TE's save of the tape settings drops a metronome step, the writer of the scrub limit `0x848ce55c`, the doc db's own dirty flag and write timing (seen: about a second).
- **Memory pools** (heap 0 about 32 MiB at `0x80000000` and heap 1 24 MiB at `0x82000000`, with their use, settled 2026-11-26 from the unit's `aud` lines; the three budgets measured on the unit: [../../performance/README.md](../../performance/README.md)): which pool a pack's working memory comes from (`0x800dd3c0` under base 37; from base 41 the spare memory `0x86000000..0x8c000000` first, 2026-11-26); how the three file-function families relate ([memory-map.md](memory-map.md), [files.md](files.md)). The OS heap's use by the pictures' parsed documents and the shapes' rasterizers is now measured by hooligan333 (open-field issue #62; [memory-map.md](memory-map.md), [display.md](display.md)).
- **Base 38-42 and the loader N2** (2026-11-26): the room, the heap, the spare memory, the sample drop, the new limits, and the places of the packs listed that week: [open-field.md](open-field.md), "Base 38 to 42 and the loader N2".
- **1.7.0-only functions** named in Faust's comments (the synth and drum stages, the LFO factories, the tape's JSON read and write) have no checked 1.7.3 address.
- **Tempo**: the sync modes 2..4 in detail, what `temposynctype`, `tape_type`, `temposyncout` mean, tap tempo ([tempo-sync.md](tempo-sync.md)). The count-in (its accent on the last click, its popup, armed waiting for PLAY) was settled in the emulator on 2026-11-26.
- **An engine with 22 pipelined half-register instructions** (`0x8f014e4a..0x8f016afe`, nine functions under the table `0x848cb99c`, linked between DrumSampler.cpp and Fm.cpp): not named and never seen running; the emulator read such instructions wrongly until 2026-11-28 ([cpu.md](cpu.md), "where the image has such instructions"). A run with `OP1EMU_SLOT_NOTES=1` names it the moment it plays.
- Sequencers: ENDLESS has its topic file, [sequencers.md](sequencers.md) (2026-11-30); the other six are still only in [other.md](other.md), [ui-screens.md](ui-screens.md) and [tempo-sync.md](tempo-sync.md). Open there: what picks among ENDLESS's four object copies a side, and its shift + blue mode.

Cheap ways to fill them, with the emulator (no unit needed): `--log-call 8c0b2794` with the running task's name (whose loop the key sites are in); `--watch` on `0x11905a0c` stopped, playing and reversed; `--watch 848d9ce8:848d9cf0` during a lift; the key thread's records for a knob pressed with and without a turn (54..57 against 61..64); `--json-keys` for the tape's settings; a static read of a caller of `0x8fc809fc` (`0x8f00a7d2`) for lift_region's arguments; `bfin_callers` on each 1.7.0 estimate. On the unit (the owner's steps): a zprobe log while pressing F4 and C5; a shot of the tape screen at grid level 0 and in FREE.

## How to add an entry

Put the fact in its topic's table (or start a `## subtopic`). One row per fact, these columns:

| Address / file | Name | What it is and does | Type, units, range | How found | Conf. | Source | Used by | Date |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `0x11905a4d` | loop set | The loop switch as the user sets it; stays set while stopped | u8, 0/1 | read in the firmware (the tape screen's draw tests it); seen on the unit | proven | research/knowledge/firmware-facts.md | deck | 2026-11-23 |

- **Address / file**: a firmware address (lower-case `0x` + 8 hex digits, in backticks), a range, a file on the unit's disk (`user/tape01.json`), a key number, or `-` for a general fact.
- **Name**: TE's name when known (an assert's source file, a log line, a string, another author's symbol), else a short name of ours.
- **What it is and does**: in our own words, complete: arguments, fields and offsets, what calls it, what it changes.
- **Type, units, range**: u8 / int / float / Q15; samples, ms, 1/1024 px; 0..64.
- **How found**: the method (a read with `tools/bfin_sweep.py`, `ldr_xref.py`, `bfin_callers.py`; an emulator run with `--watch` / `--log-call`; a unit log line; a screenshot; another author's pack; the processor's reference).
- **Conf.**, the strongest evidence:
  - **proven**: seen on the real unit (a log, a screenshot, by ear, the owner's report);
  - **seen**: observed running the real firmware in the emulator or the simulator, or in the unit's own files;
  - **read**: read in the firmware's code, statically;
  - **taken**: from another author's pack that works on units (say whose);
  - **inferred**: reasoned or guessed, not checked.
- **Source**: where the fact is written up (a workspace path). Facts from hasis's field-packs (a private repository shared with the owner) say **`hasis field-packs (private)`**, so they can be filtered out of anything shared with others.
- **Used by**: which packs read, call or replace it (ours: deck, meter, zcap, amps, mixbus, zsolo, cedar, tines, reeds; others': 8 tracks, fx train, lfo, sidechain (Faust); markers, lanes, zprobe ... (hasis); the base and the loader (open-field)).
- **Date**: when it was found or last checked.

Also:

- A function goes in its topic's table **and** in [functions.md](functions.md) (address, name, signature, what it does, callers, how found). A variable, table, object or string likewise in [variables.md](variables.md).
- An unknown, an untested guess, or a thing looked for and not there goes under the file's `## Open questions`. Two sources that disagree go under `## Contradictions`, with which is right and how we know.
- Mechanisms (a drawing rule, a state machine, a protocol) get a short paragraph after the table, in our own words.
- When a fact is proved later (the emulator, then the unit), raise its Conf. and add the evidence; keep the old evidence.

## The discipline

These are local notes, but kept so they can be shared:

- **Never copy firmware bytes or code** here: no instruction listings, no disassembly, no hex dumps, no bytes written as data. Never quote an instruction beside its address; say in our own words what stands there ("the load of the selected track's number").
- Addresses, lengths, place checksums, structure layouts, constants' meanings, TE's file names, assert file names, log lines and on-screen text are fine.
- No personal data: no names, serial numbers, Bluetooth addresses, the owner's tape names, or paths of the owner's computer outside the workspace.
- Firmware listings made while reading stay outside every repository (research/ is local; `.git/info/exclude` keeps it out of the checkout).

## How things are found

[methods.md](methods.md) is the method kit: the reading tools, the emulator's watches and call logs, the simulator, the unit's probe and the capture. In short:

- **Read** the firmware with the tools in `tools/` over the records in `research/meter/rec` ([../workflow.md](../workflow.md#reading-the-firmware)); assert texts name TE's source files.
- **Run** it in the emulator (`emulator/`, [../../emulator.md](../../emulator.md)): `--watch LO:HI` prints every write with its PC, `--log-call ADDR` the arguments of every call, `--dump-at` the memory; the stock screens and ours are drawn by the same renderer.
- **Prove** it on the unit: a pack's log line read with the probe, a screenshot ([../unit-access.md](../unit-access.md)). The owner does every step on the unit.

## Sources

The atlas was compiled on 2026-11-24 from:

- `research/knowledge/firmware-facts.md` (the first store of facts; kept for its history);
- `research/emulator.md` and `emulator/` (the emulator's models and sources, `emulator/web/keymap.json`);
- `research/unit-capture.md`, `research/tape-screen.md`, `research/tape-screen-design.md`, `research/master-fx-train.md`, `research/waveforms.md`, `research/hasis-releases-2026-11-24.md`, `research/existing-mods.md`, `research/meter/`, other `research/*.md`;
- our packs: `op1f-packs/` (deck, meter, zcap, amps, mixbus, zsolo), `op1f-synths/` (cedar, tines, reeds), `scripts/tefont.py`;
- open-field's docs and profiles (`docs/`, `profiles/`, `module/`);
- Faust's packs (`third-party/LaP0573_open-field-packs`: 8 tracks, fx train, lfo, sidechain);
- hasis's field-packs (`third-party/hasis_field-packs`, private, `origin/main`);
- other people's mods (`third-party/`);
- the unit's own files (`unit/dump/2026-11-24/`, `unit/display/`, `unit/shots/`, `unit/logs/`, `unit/capture/`).
