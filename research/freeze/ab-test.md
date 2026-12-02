# The A/B on the unit: does the device-page CPLB change cure the freeze?

**What this is.** The controlled test on one OP-1 Field that showed the cure, run on 2026-12-01 from 10:46 to 14:06, with the earlier runs of the night of 2026-11-30 to 12-01 that led to it (watchdog 24c, 25a, 25b, 2500, 2405). The freeze: the whole unit stops, the screen stands, the audio repeats its last buffer, USB stays listed and answers nothing, no log line; only a power cycle or a hardware watchdog ends it. The cause and the cure are in [mechanism.md](mechanism.md) and [cplb-fix.md](cplb-fix.md); the advisory for owners is [../../docs/FREEZE-ADVISORY.md](../../docs/FREEZE-ADVISORY.md).

Condensed from open-field research reports (private notes of atticusmas); firmware listings left out.

## The result in one table

| Arm | What | Minutes | Freezes |
| --- | --- | ---: | ---: |
| A | watchdog 26c: the stock CPLB words | 11.5 | 3 |
| B | watchdog 26e: 26c plus DCPLB 7-10 set to I/O device space while armed | 95.0 | 0 |
| base candidate | base 50 with the same change built in, plain 26c | 62.8 | 0 |

p = 0.0013 that all three freezes fall in A by chance (below).

## The set (the same in both arms)

- OS 1.7.3, stock open-field base 50, 30 pack files on the unit.
- cedar 10, a synth engine pack whose render is in assembly. It froze this unit in minutes under chords.
- A fixed set of 22 chord files played over USB MIDI on channel 4, 30 rounds (about 32 minutes) an attempt.
- The master effect off (the log read `chain master runs: 0` throughout, so no effect pack ran on the master).
- The hardware watchdog armed by keys in every attempt. Its NMI routine runs from L1 and writes its record into L1, so a freeze leaves a record that the next start prints.
- Each attempt from a fresh start: the install's restart, or the watchdog's reset after a freeze.

The two watchdog builds:

- **A = watchdog 26c** (version 2603). The development watchdog with a cache-tag instrument (it reads the core's tag array for the breadcrumb line's set at every tick; see [layout.md](layout.md)). It changes no CPLB.
- **B = watchdog 26e** (version 2605). 26c plus one step: while armed, the data CPLB words of the four device pages go to CPROPS 4, I/O device space. `0x0001009D` becomes `0x0001409D` (SMC bank 0 at `0x70000000`, OTP at `0x38000000`), `0x0008109D` becomes `0x0008409D` (SPI2's memory-mapped window at `0x40000000` and `0x44000000`).
- 26e keeps 26c's layout: every data object of 26c sits a multiple of 8 KiB from its 26c place, so every line falls in the same data-cache set. The CPLB step is the only difference that matters.

Minutes count from the first chord to the moment the driver heard the unit go quiet (two missed hellos, 3 s apart).

## Every attempt

| Attempt | Arm | Start | End | Minutes | Result |
| --- | --- | --- | --- | ---: | --- |
| A1 | A (26c) | 10:52:30 | 10:53:41 | 1.2 | **froze**, round 1 |
| B1 | B (26e) | 10:56:04 | 11:27:54 | 31.8 | clean, 30 rounds |
| A2 | A | 11:30:04 | 11:39:10 | 9.1 | **froze**, round 8 |
| B2 | B | 11:42:36 | 12:14:31 | 31.9 | clean, 30 rounds |
| A3 | A | 12:16:42 | 12:17:55 | 1.2 | **froze**, round 1 |
| B3 | B | 12:20:11 | 12:51:27 | 31.3 | clean, 30 rounds |
| **Total A** | | | | **11.5** | **3 freezes** |
| **Total B** | | | | **95.0** | **0 freezes** |

At every B arming the watchdog logged the change, page by page, for example `DCPLB 7 (page 70000000): 1009d before, 1409d after … CHANGED`, and the same for DCPLB 8, 9 and 10. The battery sensor read 27-28 C in every attempt.

## The p-value

Take the freezes as a Poisson process with one rate in both arms. Given that k freezes happened in total, each falls in A with probability T_A / (T_A + T_B), independently. So the chance that all k fall in A is

p = (T_A / (T_A + T_B))^k = (11.5 / 106.5)^3 = 0.0013.

It grew as the pairs came in: 0.036 after pair 1, 0.060 after A2, 0.019 after pair 2, 0.0036 after A3, 0.0013 at the end. The plan's stop rule was p < 0.01 with B at 0. The runs alternated, each from a fresh start, with the same files and keys, so the time of day cannot explain it: A froze in every one of its three attempts while B, between them, ran 95 minutes clean.

## What the NMI records showed

All three A records have one shape, the same as every freeze of this kind on the unit since 2026-11-30:

| Field | A1, A2, A3 |
| --- | --- |
| NMI | taken, SEQSTAT `0x80400` |
| RETN | `0x85259e5e`, the watchdog's 1 ms tick handler at its first FLUSH of a DDR line (the breadcrumb) |
| RETI | `0x8525a4a0`, the watchdog's task-switch hook at its first FLUSH (so the stop had already begun there, before the tick) |
| main-memory stage | 0: the NMI's routine in DDR never ran |
| L1 stage words | the restore at stage 1 (begun, lines not out), the last event 10 (tick in) |
| system interrupts | every one entered had returned; the last was the eMMC's (source 72), which returned into cedar 10's code |
| DMC0_STAT | `0x3402004`: the DDR controller idle, its read phase the same as in clean minutes |

RETN and RETI are our own watchdog's code, not the firmware's. They are 0x642 apart in every record, the same pair as the night before, with the watchdog placed 0x11de0 later that day (four packs added that morning sort before it).

Read (inferred, strong): the core stood waiting for a memory transfer to complete. Something earlier left the core's road to memory waiting; the tick's FLUSH is just the first instruction that needs DDR after that. The record names the victim, not the cause. The cause was found by closing the candidate targets ([mechanism.md](mechanism.md)).

26c's cache-tag snapshot of the fatal tick was lost each time. Its lines come at about 6.7 s into the next start, and the start's log file begins at about 7 s, because the firmware's 64 KiB log ring laps before the first write to disk ([late-logs.md](late-logs.md); open-field PR #125 keeps those lines).

One counter differed between arms. "Fill pending before the FLUSH" (the tick reached its FLUSH while the line's fill was still on its way) ran at 4.5 % of ticks under 26c and about 12 % under 26e that day, against 0.35 % under 26c the night before. These are harmless (the fatal tick was never one of them). The watchdog's new place moved the breadcrumb line's set among other occupants.

## The base candidate: 62.8 minutes clean

The same four-word change built into base 50 (release text `0.32cplb`), written once at the base's first frame, with plain 26c (no CPLB step of its own), cedar 10, the hardware watchdog armed:

| Run | Start | End | Minutes | Result |
| --- | --- | --- | ---: | --- |
| 1 | 12:56:59 | 13:28:25 | 31.4 | clean, 30 rounds |
| 2 | 13:29:51 | 14:01:15 | 31.4 | clean, 30 rounds |
| **Total** | | | **62.8** | **0 freezes** |

The base's own `cplb:` lines come at about 3.9 s and were lost to the log ring's lap. The proof that the base made the change came from 26e, installed for a minute afterwards: its arming read all four words as already ours (`1409d`, `8409d`, `8409d`, `1409d`, "held ours already").

**A warning found there.** 26e's disarming then wrote the stock words back (`DISARMED 1: DCPLB 7 … 1009d now … PUT BACK`), undoing the base's fix for the rest of that start. Development watchdog builds 26e and 25a must not be used with the fixed base ([watchdog.md](watchdog.md)). The next restart put the base's words back.

## The earlier runs (the night of 2026-11-30 to 12-01)

The same set (stock base 50, cedar 10 chords, master off, hardware watchdog armed). Times are when each run started.

| When | Build | CPLB change | Result |
| --- | --- | --- | --- |
| 22:44-23:11 | 24c | no | froze at 2.7 and 15 min |
| 23:50, 00:23, 00:58 | **25a** | yes (DCPLB 7-10 while armed) | **clean 3 of 3, 96 min** (with an earlier 14 min, about 110 min in all) |
| about 01:34 | 24c | no | froze at 1.9 min |
| after 01:36 | 25b (SPI2 status witness, no CPLB change) | no | clean, 30 rounds |
| about 02:15 | 25b | no | froze in round 9 (about 10 min) |
| 02:32-03:36 | 2500 (25a byte for byte with the CPLB step off) | no | clean 2 of 2, 64 min |
| 03:38-04:09 | 24c re-control | no | clean, 30 rounds |
| about 04:45 | 2405 (24c plus 4,228 bytes of padding) | no | froze in round 7 (about 8 min) |
| 05:00-05:31 | 26c (the tag instrument) | no | froze in round 29 (about 31 min) |

What these said at the time, and what the A/B settled:

- 25a 3 of 3 clean against 24c 3 of 3 frozen looked like the cure at 01:36. Then 25b (no CPLB change) ran clean once, and 2500 (25a's exact layout, CPLB step off) ran clean twice. That made the layout a confound: the 25 builds are about 5.6 KB larger and move the packs after the watchdog.
- The 24c re-control then ran clean too. The best reading became **a freeze rate that fell over the night** (3 freezes in the first 20 minutes of playing, about 1 in 5 hours after), not a layout effect ([layout.md](layout.md)).
- Re-read with the rate in mind: the builds without the CPLB step froze 6 times in about 196 minutes of the night; 25a ran 0 in about 110 minutes, all inside the high-rate period. p was about 0.04-0.07, not enough.
- The interleaved A/B removes both confounds at once: the same layout in both arms (26c and 26e), and the arms alternated within one morning. It settled the question: **the CPLB change cures the freeze.**

25b's SPI2 witness saw MMRE (SPI2's memory-mapped read error flag) clear 75 ms before its freeze. Which of the four pages is the one is still not known. The fix covers all four.
