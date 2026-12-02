# The layout study: did the freeze rate depend on where packs sit in memory?

**What this is.** The work of 2026-12-01 (about 03:00 to 06:10, and the morning after) on one question: during the night of 2026-11-30 to 12-01 the freeze rate seemed to change when the development watchdog grew by a few KB and moved the packs behind it. Was that a cache-layout effect? It covers the data cache's geometry, which lines are hot and in which sets, an emulator census of three layouts, the time-of-night reading, the first freeze record with the cache's tag state (watchdog 26c), and why the pointer registers of a DSP loop matter for the real cause.

Condensed from open-field research reports (private notes of atticusmas); firmware listings left out.

**What later work showed, in one line:** layout was not the cause. The interleaved A/B ([ab-test.md](ab-test.md)) used one layout in both arms and the CPLB change alone separated them (p = 0.0013). The apparent layout effect was a freeze rate that fell over the night. The cause is a wrong-path read into a device page that never answers ([mechanism.md](mechanism.md), [cplb-fix.md](cplb-fix.md)).

## Why layout came up

- watchdog 25a (with the CPLB step) ran clean 3 of 3 while 24c (without) froze 3 of 3. That looked like the cure.
- But every 25 build is about 5.6 KB larger than 24c. The watchdog's own data moved (its tick words by about 0x10e0), and so did the packs placed after it (wagons, wave, zprobe). cedar 10 sits before the watchdog and did not move.
- 25b (no CPLB change, 25a's layout within 160 bytes) ran clean once, and 2500 (25a byte for byte with the CPLB step off) ran clean twice. So the 25 layout looked like it lowered the rate by itself: about 1 freeze in 260 minutes against 24c's 3 in about 20.

## The data cache of this unit

- L1DM_DCTL reads `0x207`: data block A alone is cache. 16 KiB, **2 ways, 256 sets, 32-byte lines**.
- A data address maps to its set by bits 12:5; the tag is bits 31:13. **Two lines 8 KiB apart share a set.**
- The instruction cache is 4 ways by 128 sets (period 4 KiB).
- **The tag array can be read** (Blackfin+ Programming Reference, 7-38, Tables 7-3 and 7-4). With L1DM_DCTL bit 16 (ENX) set, a lone, aligned 32-bit load from DAG0 at `0x11800000 | 0x80000 | 0x3c000 | 0x2000 | set << 4 | way << 3` gives the tag (bits 19:0), valid (20), next victim (21), **fill pending (22)** and priority (23).
- The BF70x has no DTEST_COMMAND/DTEST_DATA; ENX is how this core reads its tags.
- The dirty bits live in a separate array whose address map in the PRM is inconsistent for 256 sets. Not read.

## The hot lines and their sets

| Lines | Sets | Moves with layout? |
| --- | --- | --- |
| cedar 10's stack frames on the audio thread (its 12 hottest lines) | 211..224 | no |
| cedar 10's voices and render state: its most-missing lines | 125..141 | no |
| the watchdog tick's breadcrumb ring, one 32-byte line a tick (`0x84f81040 + (tick & 63) × 32`) | 130..193 | no (fixed DDR) |
| the watchdog's PMU ring, 16 bytes a tick | 130..161 | no |
| the task-switch lines the watchdog FLUSHes at every switch | 86..93 | no |
| the watchdog tick's own words | 24c: 5..16; 25 builds: 130..148 | yes |

So in 24c the tick's words sat where cedar has nothing hot. In the 25 builds they sat **on top of** cedar's voices, the breadcrumb ring and the PMU ring: more lines competing for two ways, not fewer. The collision one would look for ("three hot lines in one set under 24c and not under 2500") is not there. The 25 layout has the extra pile-up, and it was the one that froze less. 2405 (24c plus padding) left all of these where 24c had them and moved only cold lines (wave, zprobe).

## The emulator's census

A patched op1emu counted every data access outside L1 by the code region of its instruction and by set: misses, dirty victims, who evicted whose line, FLUSHes. The unit's cedar 10 set, chords, 200 s of unit time, `--timing unit`:

| Layout | cedar misses | cedar's voice sets 125..141 | cedar's stack sets 211..224 | watchdog misses | all misses, sets 128..148 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 24c | 3,615,723 | 1,938,576 | 829,572 | 6,389,779 | 19,727,862 |
| 2405 | 3,606,167 | 1,940,677 | 815,951 | 6,396,671 | 19,750,205 |
| 2500 | 3,660,681 | 1,952,580 | 823,585 | 6,474,323 | 21,072,369 (+7 %) |

- 24c against 2500: the only change is the predicted one, 7 % more misses in sets 128..148 and 1 % more for cedar.
- 24c against 2405: every region within 1 %. No set changes its occupants.
- The firmware's interrupt and scheduler code dominates evictions; cedar loses its voice lines mostly to it.
- In about 60 % of the watchdog's FLUSHes the set's other way holds someone else's dirty line, in all three layouts alike.
- Limit: this is the emulator's cache model (LRU, tags only), not the silicon's (which has a fill/victim buffer and a next-victim bit). It shows where lines live and who displaces whom, which is geometry and holds. It cannot show timing of fills and victims, and it cannot hang.

The wrong-path model ([emulator-model.md](emulator-model.md)) gave the same counts within 0.1 % for 24c, 2500 and 2405 as well.

## Time, not layout

The 24c re-control (03:38-04:09, original layout) ran clean for 30 rounds. 24c had frozen 3 times between 22:14 and 23:12. Then 2405 (24c's layout for every hot line) froze at about 04:53. The night's numbers read best as a rate that fell: 3 freezes in the first 20 minutes of playing, about 1 in 5 hours after.

What was checked for a slowly changing cause, from every start log of the night:

- **Temperature.** The firmware logs the battery sensor once a start: 27 C at every start from 22:13 to 03:36, freezing and clean alike. The BF707 has no on-die thermal or voltage monitor.
- **eMMC interrupts.** 210-250 a second in the first two minutes of every start, then 100-190, the same pattern in freezing and clean starts.
- **Uptime.** Freezes and clean runs both started 2-3 minutes after their starts. Uptime does not order them.
- **DDR.** DMC0_STAT's read phase read 4 in all 696 readings, freezes included. DLL, PHY and pad control words and the clock dividers never changed.
- **The BF70x anomaly list** has nothing that depends on temperature or voltage. Its DDR items (19000040, 19000051) do not apply: the DDR clock never changes after boot.

Read at the time (inferred): a hazard whose rate drops 10 to 30 times over a night with the same packs and load points at a slowly changing state, not at cache sets. The A/B later showed that, whatever the rate, the CPLB change removes the freeze.

## The first record with the cache's tag state (watchdog 26c, 2026-12-01 05:31)

26c is 24c plus an instrument: at every tick it reads the two tag words of the breadcrumb line's set as the tick comes and again just before its FLUSH, into L1 scratch, touching no main memory. It also logs the DDR PHY's status words every 60 s. 26c was padded so that every one of 24c's data objects lies a multiple of 8 KiB from its 24c place: the same sets.

It froze in round 29 (about 31 minutes). What the record showed:

- **The tag reads work on silicon.** 1,844,876 snapshots; the breadcrumb line was found in a way before every FLUSH. The decoding is proven: the fatal snapshot decodes to exactly that tick's breadcrumb line (set 168).
- As the tick came, the set held an fx train state line (probably clean) as next victim and an early heap line. Just before the FLUSH the breadcrumb had replaced the train's line, **fill complete** (fill pending 0).
- **The breadcrumb line is whole in DDR after the reset.** So the tick's FLUSH did write the line out. The instruction never retired.
- RETI was the watchdog's task-switch hook at its first FLUSH, with the restore at stage 1 (begun, its lines not out). 4 of the 5 cedar freeze records with the NMI in L1 have that RETI. **The stop began before the tick**, in the switch hook's FLUSH; the tick cut into a FLUSH that was already waiting.
- A FLUSH right after an eviction happens at every tick (1.84 M times, harmless). The 6,429 FLUSHes issued while a fill was still in flight (0.35 %) were harmless too, and the fatal one was not among them.
- The DDR PHY's calibration words (STAT3, STAT4) never changed in 31 minutes. STAT0's low code moved between two values: ordinary tracking, not drift.

**What the record says** (inferred, strong at the time, since confirmed by the A/B): the core's memory port waits on the completion of something that never comes, while transfers behind it still move. A read still completed and a write still reached DDR, but no instruction that waits for completion retired. That is the shape of an outstanding transaction that is never answered: a read to a target that never answers, ADI's SC58x anomaly 20000018. It is not the shape of a dead DDR or a full buffer. It also re-opened 25a's claim: its clean runs fell inside the night's high-rate period, while 2500's fell after it.

## Which registers held data values that became addresses

The cause needs a wrong-path load whose address is not a pointer but a data value left in a pointer or index register.

- In a DSP loop the pointer and index registers often hold data, or a value not yet made an address, just before or after the loop. The core starts loads ahead of a branch, a loop's end or an interrupt; a load on a path it then abandons uses those registers as they are.
- **Q31 sample values can be addresses in the device pages.** 0.5 up to 0.5625 is `0x40000000..0x47ffffff`, the whole of SPI2's 128 MiB window. Values within about 2e-6 of 0.4375 and of 0.875 land in the 4 KiB pages at `0x38000000` (OTP) and `0x70000000` (SMC bank 0). A mid-level audio sample left in a pointer register points at a page that never answers a read. The SPI2 window is by far the widest target.
- **Which register it was in cedar 10 is not known.** The reading of 2026-11-30 held that cedar's loops leave data values in pointer registers. An earlier reading of the same source found its pointer registers hold real pointers wherever the source was read, and the emulator's wrong-path model found no data-valued pointer within three instructions of a flush in cedar ([emulator-model.md](emulator-model.md)). No record names the fatal load's register or address; the A/B named only the class of target. What is known: a CSYNC or SSYNC behind cedar's loop cured, because after a sync no load is fetched early (PRM 7-29); a NOP there did not; every placement of a sync or a FLUSH between the loop and the next render cured.
- The same shape, with a different ending, crashed lanes 105: at a hardware loop's end, a pointer register still held the value 5 (its index before the adds that make it an address). The wrong-path load to address 5 hit no CPLB and was delivered as a data CPLB miss, which TE's firmware treats as fatal. That is ADI's SC58x anomaly 20000083's shape (a stale register value forwarded to a speculatively executed read). The device-page fix does not cover it ([cplb-fix.md](cplb-fix.md)).
- The firmware's own wrong-path loads mostly go to small addresses (null pointers and small offsets): the emulator's model counts about 5,000 cancelled ones a second, nearly all under 64 KiB ([emulator-model.md](emulator-model.md)).

## Conclusions of the study (sections 9-11 of the report)

1. The layout change creates no new cache collision. The 25 layout piles more onto cedar's sets, not less, and it froze less.
2. The night's rate fell with the layout unchanged: layout out (inferred, strong), a time-varying state in (not shown).
3. The tag record shows the stop is a transaction that never completes, begun before the tick: the 20000018 shape, so 25a's CPLB claim came back into play.
4. The test that decides it is the CPLB change on 26c's exact layout, interleaved against 26c: watchdog 26e. That test ran the same morning and settled it ([ab-test.md](ab-test.md)).

Two more builds were kept for later: 26a (24c with only the breadcrumb ring moved; never needed) and 26d (after a confirmed stop, probe one memory path a tick and record which never comes back; it worked end to end in the emulator with a forced stuck FLUSH, and has not frozen on a unit).
