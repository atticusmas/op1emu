# The freeze hunt, day by day (2026-11-28 to 2026-12-01)

What this is: the story of how the OP-1 Field's whole-unit freeze was hunted down on one owner's unit, from the first freeze on the morning of 2026-11-28 to the interleaved A/B test of 2026-12-01 that showed the cure. Each step gives the idea being tested, what ran on the unit, what came out, and what that ruled out. Many ideas along the way were wrong. They are kept here as history, with one line each saying what later work showed. For the cause and the fix in short, read ../../docs/FREEZE-ADVISORY.md first.

Condensed from open-field research reports (private notes of atticusmas); firmware listings left out.

## The answer, in brief

- **Symptom.** The whole unit freezes. The screen stands, audio repeats its last buffer as a buzz, USB stays listed but says nothing, and no log line is written. Only a power cycle (or a hardware watchdog) ends it.
- **Cause.** The firmware's data CPLBs map four device pages as ordinary memory: SMC bank 0 (0x70000000), SPI2's memory-mapped window (0x40000000 and 0x44000000) and OTP (0x38000000). A speculative or wrong-path read into one of them is never answered. FLUSH and SSYNC then never retire, and the core's road to memory waits for good. This has the same shape as ADI's SC58x anomaly 20000018 ("Speculative Read Accesses May Lead to System Hang"). ADI does not list it for the BF70x.
- **Cure.** Mark DCPLBs 7-10 as I/O device space (0x0001009D to 0x0001409D, 0x0008109D to 0x0008409D). Interleaved A/B on the unit: no fix, 3 freezes in 11.5 min; fix, 0 in 95.0 min; p = 0.0013. See ab-test.md and cplb-fix.md.

The details of each step are in the sibling pages: mechanism.md, watchdog.md, layout.md, emulator-model.md, pack-audit.md, web-research.md, adi-posts.md, late-logs.md and soaks.md.

## How the tests ran

- **The trigger.** cedar 10, a synth engine with hand-written DSP loops, played by a script of chords (1 to 4 keys, 80-600 ms). It froze the unit within seconds to about 15 minutes. Other packs' assembly and TE's own engines did not freeze it in the same time.
- **A round.** One pass of the chord script, about one minute. "30 rounds" is about 32 minutes. A set counted as clean only after about 30 minutes, because freezes came as late as 14-15 min.
- **The recorder.** A development pack, `watchdog`, built in many versions (see watchdog.md). From version 4 it armed the chip's hardware watchdog, so a freeze ended in a reset. Its records lived in kept memory and were printed at the next start.

## 2026-11-28: from "BEIGNET on the master" to "cedar's fast render"

**Morning: the first freezes.** At 09:43 the unit froze while the owner pushed a chain with TE's mother then BEIGNET (a pack effect) on the master. Two more freezes followed under a chord script by 10:33. No fault text, no overload (audio thread at 36-46%).

| Idea | Test on the unit | Result | Ruled out |
| --- | --- | --- | --- |
| BEIGNET's hand assembly | hasis's own BEIGNET build (C, no assembly) | froze | our BEIGNET assembly |
| USB traffic | played by hand, cable out | froze at 31 s and 28 s | USB |
| A pack effect on the master | mother alone on fx train (test E) | froze at ~2 min | BEIGNET and wagons altogether |
| Our base changes (a knob guard, a kept verdict) | stock base 0.28 (test G) | froze at ~6.4 min | every base change |
| fx train's master path | plain mother, train unused (F2) | froze at ~2.5 min | the train ride |
| train's stub inside mother | train removed (H) | froze at ~14 min | train |
| Something below the packs | TE's sampler, no pack engine (I) | 18 min clean | - |
| cedar's speed-ups (v8-v10) | cedar 7, no assembly (J) | 23 min clean | - |

So the trigger was cedar 8-10. The time to a freeze grew as packs came off, so "clean" needed 30 min from then on.

**Midday: inside cedar.** cedar 11 (no circular buffers) froze at 4.5 min. cedar 8 (the first with hand assembly) froze at 3 min. BEIGNET's assembly beside cedar 7 ran 20 min clean. The bisect then removed one class of instruction at a time: 12m (no accumulator, no I/B/L registers) froze at 5 min, 12d (no saturating shifts) at 2.3 min, 12s (no shift with store) at 3.5 min. **No instruction class was needed.**

**Early watchdogs.** watchdog 1 (a task above the audio thread) saw every task stop at once: not a stuck loop. watchdog 2 and 3 hooked TE's three silent fatal-stop routines; none was reached, and the system tick died too. watchdog 4 proved that the hardware watchdog resets this chip and that kept memory survives the reset.

**The first catch (15:29).** watchdog 5 reset the unit and kept its record. The display-pulse interrupt handler stood forever at a system sync in the panel's command routine, with the tick still running. A second freeze gave the same record.

**Timing, not instructions.** Slow cedars (cedar 7 at ~26k cycles a render, TE's sampler) stayed clean; every fast one (14-17k cycles) froze. cedar 10 with a burned delay of ~4,200 cycles after each render (10P) ran 27 min clean. *Later work showed the burn changed timing, not the cause.*

**The display-panel idea.** The panel's pins might be taken while a transfer was unsettled. panelfix A (a 50 µs settle) still froze at 2.5 min, and the record changed: the tick itself stopped. panelfix B found 0 of 16,856 pin switches with a DMA channel running, and froze at 11 min. **Ruled out.**

**The eMMC interrupt.** From watchdog 8 on, every record ended the same way: the last system interrupt was source 72, the eMMC host. It cut into cedar's code, returned normally, and the core died within a millisecond. This held for 5 of 5 records. *Later work showed the eMMC interrupt was a bystander: it is simply the most frequent interrupt (95-165 a second). On 2026-12-01 a freeze came with the last interrupt landing in the base's code, not cedar's.*

**Evening: the sync cures it (17:30-22:40).** Chords went in as USB MIDI notes from here on; cedar 10 froze 4 of 4 within 6.5 min.

| Variant of cedar | What changed | Result |
| --- | --- | --- |
| 10S | an SSYNC after each render | 17 + 33 min clean |
| 13S | the same, on cedar 13 | 33 min clean; became the owner's playing cedar |
| 10Y | a CSYNC instead of the SSYNC | 33 min clean |
| 13SB | 13S plus a deliberate hardware loop | 34 min clean |
| 10C, 10D, 10R, 10L | interrupts masked over loops; a short delay; mask over a render; no hardware loops | 17 min clean each (too short) |
| 13C | interrupts masked over the loops | froze at 2.3 min |
| 10N | the loop's tail moved | froze at 11 min |
| 10 + watchdog 13 | an SSYNC at every interrupt's entry | froze at 1.3 min |

Ideas ruled out that evening:

- **An eMMC interrupt returning into a live hardware loop.** 13SB took 27,703 such returns harmlessly.
- **Stores pending when a handler runs.** watchdog 13's SSYNC at entry did not help.
- **A pack MIDI hook mishandling notes during a start.** An audit found none.
- **The system bus stops answering.** watchdog 14 did a padded register read after every eMMC handler and in every tick. Every read came back, right up to the freeze (test B, froze at 3 min).

**23:30, the NOP control.** cedar 10Z put a NOP in exactly the place where 10Y has its CSYNC, with the same layout. It froze in about a minute. So **the serializing instruction itself protects, not layout or timing.**

Work paused at 23:45: the usage limit ran out. The unit stayed on the playing set (cedar 13S).

## 2026-11-29: a pause

No freeze tests are recorded for this day. The owner fetched ADI's BF70x manuals and anomaly list by hand where automated downloads were blocked.

## 2026-11-30: the core is alive, its road to memory is not

**Night, base 49 (00:14-03:16).** A new upstream base went on. The playing set with cedar 13S ran 62 rounds clean on it; cedar 10 froze 9 s into its first run. **The freeze is not tied to a base version.**

| Run | What it tested | Result |
| --- | --- | --- |
| W16-C10 | rewriting the loop registers and a CSYNC at every event exit | froze at 2.4 min |
| W17-C10 (×2) | the watchdog's expiry routed to the core's NMI, after a self-test | 57 min clean |
| W15-C10 | 17 without the NMI road | froze at ~6 min |
| W19, W20 | each half of 17's arming writes | both froze in round 0 |
| W17-C10-3 | 17 from a plain start | froze in seconds |
| W17-C10-4 | a start after a hardware-watchdog reset | froze at ~2 min |

**17's 57 clean minutes were chance.** The chip's id word read silicon revision 1.1, so anomaly 19000054 (silicon 1.0 only) does not apply. watchdog 16's record put the core's death inside the scheduler's restore of the audio thread. That placed the stop in no single piece of code.

**Morning (08:14-11:42): where the sync must stand.**

| Variant | Where | Result |
| --- | --- | --- |
| W21-C10 | (control) | froze in round 1, ~75 s |
| 10T | an SSYNC at the start of each frame function | 30 rounds clean |
| pinB | a CSYNC right behind the loop | 30 rounds clean |
| pinC (×2) | a CSYNC before each return | 20 + 30 rounds clean |
| pinM2 (×2) | a store and a FLUSH, no sync | 30 + 30 rounds clean, ~11 M renders |
| W22-C10 | (control, with performance counters) | froze at ~2 min |

Every sync or FLUSH between the end of cedar's loop and the next render cured it. The NOP did not. watchdog 22's performance counters showed the last 64 ms before a freeze were ordinary: the write buffer never filled, and the DDR controller was idle (DMC0_STAT showed no backlog). **A sudden stop, with no build-up. Congestion was ruled out.**

Also learned: L1 does not survive a hardware-watchdog reset, so records must go to kept DDR (later versions found a part of L1 scratch that does survive).

**Afternoon.** The playing set (cedar 13S, BEIGNET live on the master) ran 30 rounds clean. Two wagons builds, BEIGNET with and without CSYNCs, each ran 30 rounds clean. **BEIGNET's assembly does not trigger the freeze in practice.** Base 50 went on. A freeze advisory was drafted, recommending a CSYNC before RTS in every pack's DSP loop. *That is a valid mitigation, but at the symptom level: see below.*

At 17:10 a different stop came: lanes 105 faulted while idle, on a DCPLB miss at address 5. A wrong-path load through a stale register had gone to an address no CPLB covers. It was the first direct sign that **this core issues wrong-path loads that software never asked for.**

**22:14, the first record with the NMI in L1 (watchdog 24).** The NMI was taken and code in L1 ran. Its first access to main memory never completed. That changed the picture. The core was not dead: its road to main memory was. ADI's SC58x anomaly 20000018 came out of the web research the same evening (web-research.md). It describes the whole system stalling for good after a speculative read to memory that cannot answer. The unit's data CPLBs left three such regions open. See mechanism.md.

**Overnight (22:44 to 05:31).** The test was to mark the device pages as I/O space while the watchdog was armed.

| Build | What it is | Result |
| --- | --- | --- |
| 24c | control, device pages left as the firmware sets them | froze 2.7, 15, 1.9 min |
| 25a | DCPLBs 7-10 as I/O device space while armed | 3 × 30 rounds clean (96 min) |
| 25b | 24c plus an SPI2 status read (MMRE witness) | 30 clean, then froze at 10 min |
| 2500 | 25a byte for byte, CPLB step off (layout control) | 2 × 30 rounds clean (64 min) |
| 24c re-control | the original control again | 2 × 30 rounds clean |
| 2405 | 24c padded to 25's size | froze at ~8 min |
| 26c | reads the cache tag array at every tick | froze at 31 min |

The 01:36 conclusion ("the CPLB change cures it") was confounded by layout: 25a was 5.6 KB bigger, and the layout control 2500 also ran clean. Then 24c itself ran clean twice. **The freeze rate fell over the night**: 3 freezes in the first 20 minutes of playing, then about 1 in 5 hours. No logged factor separated the clean runs from the freezes (load, eMMC rate, uptime, log rotation). The unit logs no temperature. Two-run tests could not separate builds at that rate. See layout.md.

What the night's records did fix: every freeze record was the same. The NMI was taken, the core stood at the watchdog tick's FLUSH of its breadcrumb line in DDR, and the NMI's own first main-memory access never ran. 26c's tag reads showed the line was valid in the cache, with no fill pending, just before the FLUSH. **The FLUSH's write-back never completed.** 25b's SPI2 witness never saw a memory-mapped read error flag set. That bit may not record a cancelled read.

## 2026-12-01: the A/B that settles it

The owner asked for an interleaved A/B in the high-rate period. Both arms ran the same set: stock base 50, cedar 10 chords, the master effect off, and the hardware watchdog armed. Each attempt began from a fresh start. A was watchdog 26c (no CPLB step); B was 26e (26c plus the DCPLB 7-10 step).

| Attempt | Arm | Minutes | Result |
| --- | --- | ---: | --- |
| A1 | 26c | 1.2 | froze, round 1 |
| B1 | 26e | 31.8 | clean, 30 rounds |
| A2 | 26c | 9.1 | froze, round 8 |
| B2 | 26e | 31.9 | clean, 30 rounds |
| A3 | 26c | 1.2 | froze, round 1 |
| B3 | 26e | 31.3 | clean, 30 rounds |

A: 3 freezes in 11.5 min. B: 0 in 95.0 min. If both arms froze at the same rate, the chance that all three freezes fall in A's 11.5 of 106.5 minutes is (11.5/106.5)^3 = 0.0013. **The device-page CPLB setting cures the freeze.** The details are in ab-test.md.

Then the fix went into the base itself. The candidate base (release text 0.32cplb) with the plain 26c watchdog ran 2 × 30 rounds of cedar 10 chords clean (62.8 min). At its arming, 26e read DCPLBs 7-10 already as 0x1409D / 0x8409D: proof that the base had set them. The owner kept that base on the unit. It went upstream as https://github.com/LaP0573/open-field/pull/127 (cplb-fix.md).

**Warning:** watchdog builds 25a and 26e write the stock CPLB words back when disarmed. That undoes the fix until the next restart. Do not use them with the fixed base.

## What the hunt ruled out, in one table

| Idea | Ruled out by |
| --- | --- |
| BEIGNET or any pack effect | mother alone froze; hasis's C build froze |
| USB traffic | froze with the cable out |
| open-field's base changes; one base version | stock 0.28, base 49 and base 50 all froze |
| A class of cedar's instructions | 12m, 12d, 12s froze |
| Circular buffers in cedar | cedar 11 froze |
| Display panel pin timing | panelfix B: 0 of 16,856 conflicts; froze |
| eMMC returns into live loops | 13SB: 27,703 harmless returns |
| Stores pending at handler entry | watchdog 13 froze |
| The system bus stops answering MMR reads | watchdog 14: every read came back |
| Layout or timing alone (as the cure) | 10Z, a NOP in the CSYNC's place, froze |
| Loop registers corrupted at a task switch | watchdog 16 froze; 21's record had no switch |
| DDR controller congestion | watchdog 22: counters ordinary, DMC idle |
| Silicon 1.0 anomaly 19000054 | chip id reads revision 1.1 |
| The eMMC interrupt as the cause | a freeze whose last interrupt was in the base (2405) |

## Why a sync in the pack helped

A CSYNC or SSYNC behind a DSP loop stops speculative loads from being issued past it, so a wrong-path read near the loop's end never starts. A FLUSH has a similar ordering effect. That is why 10S, 13S, 10Y, pinB, pinC and pinM2 were clean and 10Z was not. It is a valid pack-side mitigation, but it treats the symptom in one pack. The CPLB setting removes the cause for every pack and for compiled code.
