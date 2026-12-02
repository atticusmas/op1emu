# The freeze: what the core does, and why

This page explains the OP-1 Field's whole-unit freeze at the level of the Blackfin+ core (the ADSP-BF707 at the heart of the unit). It covers what the core does when a wrong-path load reaches a device page that never answers, why FLUSH and SSYNC then never finish, why a CSYNC behind a DSP loop helped and a NOP did not, and why the eMMC's interrupt kept showing up in the records. It also lists the earlier hypotheses and how they stand now. The work ran from 2026-11-28 to 2026-12-01; this page was written on 2026-12-01.

Condensed from open-field research reports (private notes of atticusmas); firmware listings left out.

See also: timeline.md, ab-test.md, cplb-fix.md, layout.md, watchdog.md, emulator-model.md, web-research.md, pack-audit.md and the advisory, ../../docs/FREEZE-ADVISORY.md.

## The short version

- **The symptom.** The whole unit stops. The screen stands, the audio repeats its last buffer, USB stays listed but says nothing, and no log line is written. Only a power cycle, or a hardware watchdog, ends it.
- **The cause (proven on the unit).** The core sometimes runs a load on a path it later throws away (a *wrong-path* or *speculative* load). When that load's address falls in a device page that the firmware's data CPLBs map as ordinary memory, the read goes out on the bus to a device that never answers. The core's road to memory then waits for ever.
- **The pages.** SMC bank 0 at `0x70000000` (DCPLB 7), SPI2's memory-mapped window at `0x40000000` and `0x44000000` (DCPLBs 8 and 9, cacheable write-back), and OTP at `0x38000000` (DCPLB 10).
- **The cure.** Mark those four data CPLBs as *I/O device space* (CPROPS = 4). The core never reads I/O device space speculatively. The CPLB words change from `0x0001009D` to `0x0001409D` (DCPLBs 7 and 10) and from `0x0008109D` to `0x0008409D` (DCPLBs 8 and 9). Details: cplb-fix.md.
- **The evidence.** An interleaved A/B on the unit, where the two builds differed only in that CPLB step: without it, 3 freezes in 11.5 minutes; with it, 0 freezes in 95.0 minutes (p = 0.0013). A base candidate carrying the change then ran 62.8 minutes clean. See ab-test.md.
- **The match.** The shape is ADI's SC58x anomaly 20000018, "Speculative Read Accesses May Lead to System Hang". ADI does not list it for the BF70x. ADI has not confirmed the BF707 case (adi-posts.md).

## 1. Wrong-path loads on this core

The Blackfin+ core fetches and runs instructions ahead of branches it has not resolved yet. That includes loads. When the branch goes the other way, the core must cancel the work it did on the wrong path. ADI's Programming Reference (PRM, pages 4-26 and 7-27 to 7-31) says:

- Loads run ahead of unresolved branches.
- The exception of a cancelled load "will be suppressed".
- Reads from I/O device space and from memory-mapped registers are never speculative. The core waits for the branch first.
- After a CSYNC, "the load is not speculatively fetched from memory". A sync is a point that wrong-path work does not cross.

Two facts from the unit show that wrong-path loads use stale register values as addresses:

- **The lanes fault (2026-11-30).** A compiled DSP routine in the lanes pack took a data CPLB miss at address `5`, on the last instruction of a hardware loop, right behind the inner loop's exit branch. `5` was what a pointer register held *before* the adds that turn it into an address. Only a load on the cancelled path could have used that value. So this core can deliver a cancelled load's exception, which the PRM says it never does. TE's firmware treats a data CPLB miss as fatal, so that fault also stopped the unit. It is a different fault from the freeze (section 6).
- **The freeze itself.** A DSP loop leaves data values (samples, gains, phases) in pointer registers. A wrong-path load through such a register sends a *data value* out as an address. In Q31 fixed point, values from 0.4375 to 0.5625 fall in `0x38000000..0x47FFFFFF` (OTP and the SPI2 window), and 0.875 is `0x70000000` (SMC bank 0). These are ordinary values for audio state.

ADI's SC58x anomaly 20000083 describes the same shape on the SHARC+ core: a stale register value used by a speculatively run pre-modify read at a flush point (a branch, a loop end, an interrupt). See web-research.md.

## 2. What happens when the read reaches a device page

Every other address a wrong-path load can make lands in one of three places:

- **DDR**, which is fully populated, so the read is answered.
- **No CPLB at all**, so the load is suppressed, or faults (the lanes case).
- **One of the four device pages above.** These have valid CPLBs, marked as ordinary memory, so the core is allowed to read them speculatively. The read goes out on the system bus.

The targets may never answer. SPI2 runs in register mode on the unit, not in memory-mapped mode. ADI's sister part hangs on exactly that case (20000018, whose workaround puts SPI2 in memory-mapped mode). SMC bank 0 can wait without limit on its ready signal if the abort is not enabled. What an OTP read does in this state is not documented. Which of the three pages took the fatal read is not known: the fix covers all four CPLBs.

Once a read is outstanding and unanswered, the core's memory port keeps waiting for it. The record of the last freezes (section 4) shows what follows:

- Transfers already under way still move. A line fill completed and a FLUSH wrote its line to DDR *after* the stop had begun.
- But nothing *completes* from the core's point of view. A FLUSH and an SSYNC each wait until every earlier access has finished. The unanswered read never finishes, so they never retire.
- The core goes on running code that hits in L1 and in the cache. It stops at the first instruction that must wait for the memory road: a FLUSH, an SSYNC, or a miss.

## 3. Why FLUSH and SSYNC never retire

- **SSYNC** waits until all of the core's outstanding system accesses are done. One of them is the unanswered read. So it waits for ever.
- **FLUSH** of a dirty line waits for the write-back to be acknowledged and, by its ordering, for earlier accesses. In the records the write-back reached DDR, but the FLUSH still did not retire.
- **The firmware's NMI entry runs an SSYNC** before it calls anything in main memory. That is why the NMI routine of the earlier watchdog builds never left a line: the NMI was taken, but its first SSYNC never finished.

This is a reading of the records and of ADI's texts. It fits every record. It does not show which internal buffer holds the waiting transaction.

## 4. The records that pinned it down

The watchdog development pack (watchdog.md) keeps a small record in L1 memory, which lives through the hardware watchdog's reset.

| Record | What it showed | What it meant |
| --- | --- | --- |
| watchdog 17 and 21 (2026-11-29/30) | No NMI line after a freeze | First read as "the core takes nothing". Later explained: their NMI code needed main memory, behind the firmware's SSYNC |
| watchdog 24, the first NMI routine in L1 (2026-11-30) | The NMI was taken and 64 bytes of L1 code ran. Main memory never answered the NMI's routine. The tick that ran last wrote its breadcrumb and FLUSHed it, then stopped within about 20 instructions | **The core is alive. Its road to main memory has stopped** |
| watchdog 24c, three freezes | The same: the core stood at a FLUSH of the watchdog's own tick | The stall shows in the first code that needs memory, not where it began |
| watchdog 26c, the cache's tag state (2026-12-01) | The stop began in the task switch's first FLUSH. A later line fill completed, a later FLUSH wrote its line to DDR, but that FLUSH never retired. DDR PHY calibration was steady over 31 minutes. DMC0 was idle with no refresh pending | **The road still carries, but nothing completes.** That fits one unanswered outstanding read. It does not fit a dead DDR or full buffers |
| watchdog 25a, then the A/B of 26c and 26e | With DCPLBs 7 to 10 as I/O device space, no freeze | The cause (ab-test.md) |

One caution from the earlier runs: 25a's first clean runs came in a night with a high freeze rate, and 25b (a build without the CPLB change but with 25a's layout) also ran one clean run. That raised the layout question (layout.md). The interleaved A/B settled it: A and B differed only in the CPLB step, alternated run by run, and only A froze.

## 5. Why a CSYNC behind the loop helped, and a NOP did not

Before the cause was known, the cure found on the unit was a sync in the pack's DSP routine. cedar 10 (a synth engine pack with a hand-written assembly render loop) froze within minutes. Variants with one CSYNC, SSYNC or FLUSH in the render function ran 300+ minutes clean over many placements. A variant with a NOP in the same place froze.

The mechanism explains most of this:

- A sync is a point that wrong-path loads do not cross (PRM 7-29). With a sync right behind the loop, the core cannot run ahead from the loop's end, or from the function's return, into loads through registers that still hold sample values.
- A NOP is not such a point. It only shifts timing by a cycle.
- The sync costs about 38 to 50 stall cycles on the unit, once per render call (128 frames). That is cheap.

What it does not explain fully:

- **A sync only at the function's start** (variant 10T) also cured, in one 37-minute run. A sync stops wrong-path work only across itself. One untested idea: the wrong path begins at the previous call's return, mispredicted to the other call site, and the sync at the start cuts that path short.
- **Why a sync at every interrupt's entry or exit did not cure** (two watchdog builds tried it). This fits if the wrong path lies in the pack's code, not in the handler's. It was not shown.

So the sync rule is a valid pack-side mitigation, but symptom-level. It covers the routine it stands in. The CPLB change covers every routine, compiled code included.

## 6. What the CPLB change does not cover

A wrong-path load to an address with **no** CPLB is a data CPLB miss, not a hang. TE's firmware treats it as fatal: the lanes fault stopped the unit too. The CPLB change does not touch that case. The lanes pack's later versions rewrote the loop that made it. A pack author can reduce both risks the same way: keep data values out of pointer registers at a loop's end, or put a sync behind the loop (pack-audit.md).

## 7. Why the eMMC interrupt kept showing up

In 7 of the first 10 freeze records, the last system event was the eMMC controller's interrupt returning into, or near, the pack's loop. By chance it would have been under one. That made the eMMC look like a cause. It is not, by itself:

- **An interrupt is one of the flush points that start wrong-path work.** A return from an interrupt refills the pipeline and restarts branch prediction in the middle of the loop. That is a likely moment for a wrong-path load with a stale register. Inferred, not shown.
- **The eMMC handler does no cache work.** The firmware's eMMC driver writes a transfer's buffer back before the transfer and drops it after a read, on the asking thread (the main thread, proven on the unit), never in the handler. At a fatal eMMC return the write-back is long done and the drop has not begun. So the Linux-Blackfin pattern of bug 6014 (a stall next to a cache invalidate inside the handler) does not carry over. A watchdog record later showed nobody standing in the cache routine at a freeze.
- **The eMMC's part weakened in later records.** In one record its last interrupt returned 160 µs before the stop, into compiled code, not the loop.
- **With the CPLB change, eMMC traffic goes on and nothing freezes.**

More eMMC traffic (for example a pack option that reads tape data every frame) means more interrupt returns, so more chances. It is a rate factor, not the cause.

## 8. The earlier hypotheses, and how they stand

| Hypothesis | The idea | Where it stands |
| --- | --- | --- |
| **Store buffer** (store-then-load) | A store in a multi-issue slot followed by a load of the same word, in the pipeline refilled after an interrupt's return, leaves a fault behind | **Out.** The emulator counted 468 million such pairs in 84 s, 99 % of them in TE's own code, 1,034 eMMC returns into such a pair in TE's code. A rule built on it would stop the stock firmware 20 times a second (emulator-model.md) |
| **"Armed before" / "healed after"** | State builds up over loop runs with no drain, or the eMMC return leaves a fault a later drain heals | Superseded. Nothing is armed or healed: a sync is simply a point wrong-path work cannot cross |
| **DDR stall / memory pipeline wedge** (the advisory's first reading) | The DDR controller or the core's fill and victim buffers stop | **Out.** DMC0 idle, no refresh pending, PHY calibration steady; later fills and write-backs still reached DDR. The road carried; only completion stopped |
| **Write-back held off by DMA** (classic BF54x anomaly 05000220's shape) | A read waits behind a write-back that DMA holds off | Out: writes completed in the records |
| **The data-cache routine / Linux bug 6014** | A stall next to cache maintenance of the eMMC's DMA buffer | Out, by reading (section 7). The firmware has no instruction-cache flush at all, so "an invalidate under the loop buffer" is out too |
| **A held system-register read** (BF70x anomaly 19000058's shape) | A non-speculative register read pends for ever, ended by an NMI | Recast. The packs that froze read no system register. The real shape is a speculative read of a device page |
| **The eMMC interrupt as the cause** | Something in the eMMC's interrupt kills the core | Out as a cause; it is one of the flush points (section 7) |
| **Layout** | The freeze follows where packs land in memory | Raised by 25b's one clean run; settled by the A/B, which kept the layout and changed only the CPLB step |

**A warning:** the watchdog development builds 26e and 25a write the stock CPLB words back when disarmed, undoing the fix until the next restart (watchdog.md).

## 9. What is still open

- Which of the three device regions took the fatal read. A witness exists for SPI2 (the sticky `SPI_STAT.MMRE` bit), but no run has named the region.
- Why a sync at the start of the function cured (one run).
- Whether ADI confirms the 20000018 behaviour on BF707 silicon 1.1 (adi-posts.md).
- The emulator runs one instruction at a time. It has no wrong path, no predictor and no pre-fetch unit, so it cannot show the freeze or the cure (emulator-model.md).
