# Long soaks: the sets without the trigger, and the emulator's regression (2026-11-30 to 2026-12-01)

What this is: a record of the long runs made while the freeze was hunted, on 2026-11-30 and 2026-12-01. Two kinds of runs are here. Some soaked the owner's playing set, without the trigger (cedar 10), on the unit and in op1emu. The rest checked that the stable emulator build was unchanged after the night's additions. They answer two questions. Does the everyday set freeze or leak on its own? Does the emulator still behave the same? The freeze hunt itself is in timeline.md and the decisive test in ab-test.md.

Condensed from open-field research reports (private notes of atticusmas); firmware listings left out.

## What "the trigger" means here

The freeze needs a speculative read into a device page that the firmware's data CPLBs leave open (see ../../docs/FREEZE-ADVISORY.md and mechanism.md). In practice, cedar 10, an engine with tight hand-written DSP loops and no sync behind them, made it happen within minutes under a chord script. The owner's playing set used cedar 13S instead, with an SSYNC after each render. Every other pack's loops were audited separately (pack-audit.md).

A "round" is one pass of the chord script, about a minute; 30 rounds is about 32 minutes.

## 1. The playing set on the unit (no trigger)

All of these ran with the hardware watchdog armed, so a freeze would have shown as a reset.

| Date, time | Set | Length | Result |
| --- | --- | --- | --- |
| 11-28 20:05 | cedar 13S (a sync after each render), deck 37, watchdog 10 | 32 rounds | clean |
| 11-28 23:13 | cedar 13S + watchdog 14 (a bus probe reading a register ~1,100 times a second) | 10 rounds | clean; 678,994 probe reads all came back |
| 11-30 00:25 | base 49, cedar 13S, watchdog 12 | 30 rounds | clean |
| 11-30 00:58 | the same | 32 rounds | clean (62 rounds in all on base 49) |
| 11-30 13:23 | the owner's full set: cedar 13S, loom 1, meter 13, deck 38, watchdog 22, base 49 | 30 rounds | clean |
| 11-30 14:12 | wagons 1804 (BEIGNET with 3 CSYNCs) live on the master | 30 rounds | clean |
| 11-30 14:47 | base 50; wagons 1802 (BEIGNET, no CSYNC) live on the master | 30 rounds | clean |
| 12-01 12:56 | the fixed base (0.32cplb) with **cedar 10**, the trigger | 2 × 30 rounds | clean, 62.8 min |

One more run froze, at 14:00 on 11-30 (W-1804). It is not counted. BEIGNET was not running then, and the record was unlike every cedar freeze: a USB interrupt handler had not returned. It came while the coordinator was reading logs over USB during the chords. The lesson: do not talk to the unit over USB while a test plays notes. The repeat with no USB traffic (14:12) was clean.

What this says:

- The everyday set did not freeze in over 3 hours of chords on the unit.
- BEIGNET's assembly ran 30 rounds clean with and without CSYNCs, about 4,700 calls a period. Its CSYNCs are insurance; the sound is identical.
- The last row is the fix itself: the trigger, on the base with the CPLB change, ran clean for an hour.

## 2. The overnight cedar 10 runs (2026-11-30 to 12-01)

These ran *with* the trigger, to test watchdog builds. They are listed here because they are the longest unattended runs. timeline.md and layout.md give the reasoning.

| Build | Runs | Clean minutes | Freezes (time to freeze) |
| --- | ---: | ---: | --- |
| 24c (control) | 5 | 64 (two re-controls) | 2.7, 15, 1.9 min |
| 25a (device pages I/O while armed) | 3 + 1 partial | 96 + 14 | none |
| 25b (SPI2 witness) | 2 | 32 | 10 min |
| 2500 (25a's layout, CPLB step off) | 2 | 64 | none |
| 2405 (24c, padded) | 1 | - | 8 min |
| 26c (cache tag reader) | 1 | - | 31 min |

Over the night the freeze rate fell, from 3 freezes in the first 20 minutes of playing to about 1 in 5 hours. That is why two-run tests could not separate builds, and why the A/B of 2026-12-01 was interleaved and run in the evening's high-rate period (ab-test.md).

## 3. Emulator soaks of the owner's sets

All ran in op1emu with `--timing unit` (the unit's speed model). Each run counted only with a RUN-OK verdict. **op1emu does not model speculative reads by default**, so these soaks show logic, memory and timing faults. They cannot show the freeze. A scan of 588 runs on disk found no architectural access at all to the four device pages (emulator-model.md).

### 3a. Idle soak, 2026-11-30

This soak followed a different stop. lanes 105 had faulted while the unit stood idle for 29 minutes. The owner's 26 packs were left alone on four screens, with MOTHER then BEIGNET on the master.

| Run | Screen | Reached |
| --- | --- | --- |
| idle-a | tape, lanes TALL | 23.2 min |
| idle-b | tape, lanes DECK | 26.7 min |
| idle-c | stock tape screen | 24.6 min |
| idle-d | synth, cedar's page | 8.2 min |

- No fault of any kind. No heap leak: the free top was flat while a screen stood, and moved only at screen changes (8,054 KiB on tape, about 7,800 with cedar's page). The firmware's own heap line stayed at 91 kB.
- No frame-call drift. lanes cost 2.2 ms a frame on the stock tape screen and 5.1-5.5 ms in TALL or DECK. cedar's first page draw took 68-70 ms once.
- BEIGNET averaged ~25,000 cycles a block. 37-41 blocks a run went over the declared cost (at most 87,393); nothing was switched off.
- Not done: the 75 minutes asked for. The runs were stopped early when the set changed.

### 3b. The morning set, 2026-12-01

Six candidate packs (regguard 1, drumchop 8, vtape 3, loopend 1, tempo snap 1, lanes 107) were added to the unit's 27, for 30 packs. They took 16.1% of the loader's room.

| Run | Length | Result |
| --- | --- | --- |
| Seeded QA soak, lanes 104 (seeds 4201-4203) | 9 × 10 min | 9/9 RUN-OK |
| The same with lanes 107 | 9 × 10 min | 9/9 RUN-OK |
| Idle, lanes 107 DECK | 65 min | RUN-OK, heap flat at 8,004 KiB |
| Idle, lanes 107 TALL | 65 min | RUN-OK, heap flat |
| Control: the unit's 27 packs as they were | 10 min | RUN-OK |
| Each candidate's own gesture checks | - | all pass |

- No exception, assert, CPLB miss, refusal or pack left out in 3 hours of unit time.
- Late audio blocks: 1-10 per 10-minute segment, at most about 2 ms, the same as the control.
- The heap's one big step (about 2.4 MB) came when pong's page first opened. The control shows the same step, so it is known and not a leak. Nothing carried over across restarts.
- One unexplained frame call of 142.8 ms by tempo snap, once in 3,600 s, with no fault or late block at that time.

### 3c. The unit's new set, 2026-12-01

The set was the 30 files installed that morning, with an 8 tracks build for an upstream fix (PR #16, a lock against undo).

| Run | Length | Result |
| --- | --- | --- |
| PR #16 lock harness | 3 × 10 min, restarts between | 12 locks, 682 chunks moved, 12 undos and 12 redos, 0 misses, 0 faults |
| Seeded QA soak (seeds 4201-4203) | 9 × 10 min | 9/9 RUN-OK, each segment tracking its morning twin |
| Idle, lanes 104 DECK | 65 min | RUN-OK, heap flat at 8,004 KiB, 1 late block |

## 4. The stable emulator's regression, 2026-12-01

The night added three things to the stable op1emu build: `-fwrapv` with the Linux build fixes, `--frame-every` (a live frame for the emulator wall) and `--spec-hang` (a model of the speculative-read hang, off by default). The question was whether the build is unchanged with every new option off. It was compared with the build before those changes.

| Case | Result |
| --- | --- |
| Suite: bench, tape, keys, packs, rom, n1, self-test cases | the same |
| Checkpoint streams (17,838 lines, 281 full-memory hashes) | the same |
| `--no-jit`, `--timing dev` | the same |
| `--timing unit` | the same, apart from one added `bp_follow` parameter line in emu.log (intended) |
| Long runs: 140-180 G instructions, ~1,150-1,235 s of unit time | the same, every file and checkpoint |
| Soak pairs: the owner's 24 packs, 3 × 88 G instructions, plain and unit timing | the same, 83,924 checkpoints per segment with memory hashes |
| Self-tests: rnd, mult, slots, cplb, parity, msi, wbuf, fast | 0 failures |
| `--self-test jit 100000` | 243,872 forms and 100,000 random programs, 0 differ |

**Result:** with the new options off, the new build is byte for byte the old one. No fix was needed. Not done: the new options switched on (emulator-model.md covers `--spec-hang`), and soaks on today's disk rather than the 24-pack soak disk.

## What the soaks do not show

- An emulator soak cannot show the freeze or the lanes 105 fault. Both come from the chip's wrong-path loads, which op1emu leaves out unless `--spec-hang` is asked for.
- The unit soaks of the playing set ran without the CPLB fix. They were clean because cedar 13S has its sync, not because the cause was gone. On a stock base, any pack whose loop meets the right timing could still trigger it. The fix in the base (cplb-fix.md) is what covers every pack.
