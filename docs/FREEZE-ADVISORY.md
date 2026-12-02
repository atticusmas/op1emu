# Advisory: the OP-1 Field freeze with the sound held, its cause and its fix

**Updated 2026-12-01.** First published 2026-11-30 as "a hand-written DSP loop can freeze the unit, one CSYNC cures it". That cure is real, but it treats a symptom; the cause is below. For owners of an OP-1 Field running open-field packs, and for pack authors. OS 1.7.3, ADSP-BF707, silicon revision 1.1 by the chip's own id word. Found and tested on atticusmas's unit; nobody else has reproduced it yet. The whole investigation, condensed: [research/freeze/](../research/freeze/README.md).

## In short

- **Symptom.** The whole unit freezes. The screen stands, the audio output repeats its last buffer as a buzz, USB stays listed but answers nothing, and there is no crash text and no line in the log. Only a power cycle (or a hardware watchdog) ends it.
- **Cause (proven on one unit).** The firmware's data CPLBs (the core's page table for data) cover four device pages as ordinary memory: SMC bank 0 at `0x70000000`, SPI2's memory-mapped window at `0x40000000` and `0x44000000`, and the OTP at `0x38000000`. The core starts loads ahead of branches, loop ends and interrupts. A load on a path it then abandons (a wrong-path, or speculative, load) still goes out to memory when a valid CPLB covers its address. In a DSP loop the pointer registers often hold data values just before or after the loop, and some data values are addresses in those pages (a Q31 value from 0.5 up to 0.5625 is an address in SPI2's 128 MiB window, `0x40000000..0x47ffffff`; values very near 0.4375 or 0.875 hit the 4 KiB OTP and SMC pages). Those devices never answer such a read. The core's road to memory then waits for good: the next `FLUSH` or `SSYNC` that needs main memory never completes. ADI documents this shape for its SC58x parts as anomaly 20000018, "Speculative Read Accesses May Lead to System Hang". ADI lists nothing like it for the BF70x.
- **Fix.** Mark those four data CPLBs (7 to 10 on this firmware) as I/O device space: CPROPS 4, so `0x0001009D` becomes `0x0001409D` and `0x0008109D` becomes `0x0008409D`. By ADI's Blackfin+ Programming Reference, reads from I/O device space are never executed speculatively. This is a change to open-field's shared base: [LaP0573/open-field#127](https://github.com/LaP0573/open-field/pull/127). It covers every pack and the firmware's own code at once. Details: [research/freeze/cplb-fix.md](../research/freeze/cplb-fix.md).
- **Evidence.** An interleaved A/B on the unit, with one difference between the arms: without the change, 3 freezes in 11.5 minutes; with it, 0 freezes in 95.0 minutes (p = 0.0013). The base with the change built in: 62.8 minutes clean under the same load.
- **The old cure still works.** One `CSYNC` (or `SSYNC`) behind a DSP loop, in the same function, cured the freeze in every test. It works because a sync stops the core from running loads ahead past it. It is a valid pack-side mitigation and costs nothing measurable. Keep it if your pack has it: it protects your pack on a base without the fix.

## Who is affected

- **Any unit running packs on a base without the fix.** The trigger is a wrong-path load whose address happens to fall in one of the four pages. That can come from any code, compiled or hand-written, but it needs a pointer register that holds a data value near a loop's end, a branch or an interrupt. Hand-written DSP loops on the audio thread hit it most. It was found with a synth engine whose render is in assembly (cedar 10), which froze the unit within seconds to 15 minutes under chords.
- **How often depends on layout.** The rate changed when packs moved in memory (other packs added, a watchdog placed elsewhere), with no change to the trigger's code. A set that ran clean for an hour can freeze after an unrelated install. See [research/freeze/layout.md](../research/freeze/layout.md).
- **Not proven elsewhere.** One unit, one silicon revision. Reports from other units are welcome either way.

## What to do

**As an owner:** use a base with the fix once it is released (watch #127). Until then, a pack that freezes your unit while you play is worth reporting to its author with a link to this page.

**As a pack author:**

1. Leave the four data CPLB words alone. A pack that writes them and later puts the firmware's words back undoes the fix until the next restart. (Our own development watchdog did this when disarmed: [research/freeze/watchdog.md](../research/freeze/watchdog.md).)
2. Put one `CSYNC` behind each hand-written loop on the audio thread, before the function returns. It changes no register and no memory, so the sound stays bit for bit.
3. Look for pointer registers that hold data (not addresses) at a loop's end, before a branch, or while an interrupt can cut in, and for loads through a register that is stale on some path. The fix does not cover a wrong-path load to an address with **no** CPLB: that is a data CPLB miss, which the firmware treats as fatal. Such a site needs a code change in the pack.

```
    LSETUP (.Ltop, .Lend) LC0 = P1;
.Ltop:
    ...                 /* the frames */
.Lend:
    [P5 + 56] = R7;     /* the state's last stores */
    CSYNC;              /* here: no load runs ahead past it */
    RETS = [SP++];
    (R7:4, P5:3) = [SP++];
    RTS;
```

What did not help in our tests: a `NOP` in place of the sync (the same layout; it froze), a sync at every system interrupt's entry or exit, and masking interrupts over the loop (the freeze then came from a compiled loop next to it).

## How to check

**On a unit:** the base with the fix logs one line a page at its first frame, and a check 12 s later:

```
cplb: the page 70000000 (data CPLB 7): 1009d before, 1409d now: changed
cplb: again, 12 s after the base's first frame: 4 of 4 device pages are I/O device space (...)
```

The later line also shows a pack that put a page back. A start's log file can begin several seconds late, so the first-frame lines may be missing; the later line is kept. Why: [research/freeze/late-logs.md](../research/freeze/late-logs.md). [LaP0573/open-field#125](https://github.com/LaP0573/open-field/pull/125) keeps those first lines.

**In the emulator:** op1emu does not freeze the way the unit does, but it can count a pack's wrong-path loads into device pages. Add `--timing unit --spec-count` to a run with your pack playing. `emu.log`'s `spec:` lines give the loads by region, the first one's address, the instruction address that issued it and where the path was flushed. `--spec-hang` stops the run at the first such load. It is a model, not the silicon: at the pipeline depth ADI's reference gives, it did not reproduce cedar 10's freeze. Use it to find sites, not to prove a pack safe. See [GAPS.md](GAPS.md), A12, and [research/freeze/emulator-model.md](../research/freeze/emulator-model.md).

**By reading:** list your assembly (`.s` files and inline `asm`). For each loop on the audio thread, look at what the pointer and index registers hold on the last pass and just after it. Search the function for `CSYNC` or `SSYNC`. [research/freeze/pack-audit.md](../research/freeze/pack-audit.md) has the method.

## The evidence

All runs on one unit. The load: cedar 10 playing a fixed set of 22 chord files over USB MIDI, 30 rounds (about 32 minutes) an attempt, the master effect off, each attempt from a fresh start, a hardware watchdog armed so that a freeze leaves a record.

**The A/B** ([research/freeze/ab-test.md](../research/freeze/ab-test.md)). Arm A: a watchdog build. Arm B: the same build, which also sets the four CPLB words to I/O device space while armed. Alternated A, B, A, B, A, B:

| Attempt | Arm | Minutes | Result |
| --- | --- | ---: | --- |
| A1 | no change | 1.2 | froze, round 1 |
| B1 | the four words | 31.8 | clean |
| A2 | no change | 9.1 | froze, round 8 |
| B2 | the four words | 31.9 | clean |
| A3 | no change | 1.2 | froze, round 1 |
| B3 | the four words | 31.3 | clean |
| **Total** | A | **11.5** | **3 freezes** |
| | B | **95.0** | **0 freezes** |

With freezes as a Poisson process of one rate in both arms, the chance that all three fall in A is (11.5 / 106.5)^3 = 0.0013. All three A records have the same shape: the watchdog's NMI was taken, the core stood on the 1 ms tick handler's first `FLUSH` of a main-memory line, and the NMI's own routine in main memory never ran. Every freeze of this kind recorded since the day before has that shape. An earlier night's runs of the same four words in another watchdog build agree: 0 freezes in 110 minutes.

**The base.** The same change built into the base, with a watchdog build that does not touch the CPLBs: 2 × 30 rounds, 62.8 minutes, clean. In the next start a watchdog read the four words back as `1409d 8409d 8409d 1409d`: the base had set them.

**The sync, earlier** (the first version of this advisory): with one `CSYNC` or `SSYNC` behind cedar's loop, more than 210 minutes clean over seven runs. Without it, a freeze in nearly every run, usually within three minutes. A `NOP` in the same bytes froze in about a minute. Every place tried between the loop's end and the next render cured it, and so did a store plus a `FLUSH` of one line seven times a render. Each of these stops or drains loads that run ahead. The full history: [research/freeze/timeline.md](../research/freeze/timeline.md).

**What the freeze records say.** Most end with the eMMC host's interrupt (source 72, 95 to 165 a second) returning into the pack's code. That fits the cause: an interrupt is one of the points where the core abandons a path it had started, and the eMMC interrupt is the most frequent one cutting into a render. It is not the cause by itself. The core's performance counters are ordinary to the last millisecond, no exception is raised, and the DDR controller is not clogged. The earlier readings (a stalled store buffer, main memory stopping) and how they stand now: [research/freeze/mechanism.md](../research/freeze/mechanism.md).

## How to reproduce

It takes a unit, a pack that triggers it, and up to half an hour a run.

1. **The load.** A synth sound of the engine under test, and chords: one to four keys at once, full velocity, 80 to 600 ms apart, sent as USB MIDI notes for 30 minutes. Hands on the keys do it too. Count a run as clean only after 30 minutes.
2. **A way back.** Without help the unit needs a power cycle. A watchdog pack that arms the chip's hardware watchdog turns a freeze into a reset after a few seconds, and can keep a record in memory that lives through it ([research/freeze/watchdog.md](../research/freeze/watchdog.md)). It is published as a debugging aid, not a fix: [atticusmas/open-field-watchdog](https://github.com/atticusmas/open-field-watchdog). It writes no CPLB word.
3. **The control.** Alternate the two builds you compare, each from a fresh start, so that both meet the same unit, the same day and the same layout. Layout matters: see above.
4. **Do not trust an emulator alone for this.** op1emu runs the same code for hours with no freeze. Its `--spec-hang` model helps to find sites; it is not a reproduction.

Stop sending notes the moment the unit goes quiet. Do not talk to the unit over USB (log saves, installs) while chords play: that caused a separate hang once.

## What is still open

- **ADI has not confirmed it.** A question with the records is on ADI's EngineerZone BF70x forum, with two follow-ups ([research/freeze/adi-posts.md](../research/freeze/adi-posts.md)). Whether the BF707 shares the SC58x anomaly, and how deep the core's wrong path really goes, are ADI's to say.
- **Which register and which instruction** made the fatal load in each freeze is inferred, not seen: the core leaves no trace of a wrong-path load.
- **Other packs.** The emulator's model, run deeper than ADI's figure, flagged a few sites in other packs too (for example one in a markers pack, where an interrupt's flush meets a register holding a data value). These are examples of what to look for, not reports of freezes; see [research/freeze/pack-audit.md](../research/freeze/pack-audit.md) and [research/freeze/emulator-model.md](../research/freeze/emulator-model.md).
- **Other units and silicon revisions:** untested.
- **The instruction CPLBs** over SPI2's window stay as they are: there is no I/O property for fetches. No freeze has been tied to them.

## Credit and contact

The unit and every run: atticusmas. The test builds are one source with one change each, and each was held to the same output bit for bit in a simulator before it ran. Reports of a freeze like this on another unit, or of a pack with such a loop that never freezes, are both welcome: either would narrow the cause.
