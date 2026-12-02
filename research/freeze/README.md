# The OP-1 Field freeze: the investigation

How the freeze with the sound held was found, proven and fixed, 2026-11-28 to 2026-12-01, on one OP-1 Field (OS 1.7.3, ADSP-BF707 silicon revision 1.1). Start with the advisory: [docs/FREEZE-ADVISORY.md](../../docs/FREEZE-ADVISORY.md). These pages are condensed from the private research notes of atticusmas. Firmware listings, unit logs and local paths were left out; what the device printed is quoted only where it helps.

**The short version.** Wrong-path (speculative) data loads that reach device pages the firmware's data CPLBs map as ordinary memory (SMC bank 0, SPI2's memory-mapped window, OTP) are never answered, and the core's road to memory stays waiting. Marking those four data CPLBs as I/O device space ends it: 0 freezes in 95.0 minutes against 3 in 11.5 in an interleaved A/B on the unit (p = 0.0013). The fix is open-field PR [#127](https://github.com/LaP0573/open-field/pull/127). A `CSYNC` behind a DSP loop stops loads from running ahead past it, and remains a valid pack-side mitigation.

## Read in this order

| Page | What it holds |
| --- | --- |
| [timeline.md](timeline.md) | The hunt day by day: each hypothesis, what ran on the unit, what it ruled out |
| [mechanism.md](mechanism.md) | What the core does when a wrong-path load meets a page that never answers; why a sync cured it and a `NOP` did not; why the eMMC interrupt shows in the records; the earlier readings and how they stand |
| [ab-test.md](ab-test.md) | The interleaved A/B that proved the cause, every attempt, the records, the statistics; the base candidate's runs |
| [cplb-fix.md](cplb-fix.md) | The fix: the four pages, the words before and after, how the change is written, its guard and log lines, what else it touches and what it does not cover |
| [layout.md](layout.md) | Why the freeze rate moved with the packs' layout in memory |
| [emulator-model.md](emulator-model.md) | op1emu's `--spec-count` / `--spec-hang` model of wrong-path loads: how to use it on a pack, what it does and does not reproduce |
| [pack-audit.md](pack-audit.md) | How to audit a pack for the risk, and what an audit of listed packs found |
| [watchdog.md](watchdog.md) | The development watchdog pack that turned freezes into records; a warning about its CPLB step |
| [late-logs.md](late-logs.md) | Why a start's log file begins seconds late, and what that means for reading freeze logs |
| [soaks.md](soaks.md) | Long runs of sets without the trigger, and the emulator's regression runs |
| [web-research.md](web-research.md) | ADI's documents, anomaly lists and forum threads, and what each settles |
| [adi-posts.md](adi-posts.md) | The question and follow-ups posted to ADI's EngineerZone forum |

## Where things stand (2026-12-01)

- **Proven on one unit:** the cause and the cure, by the A/B. The base with the fix ran 62.8 minutes clean.
- **Sent:** open-field PR [#127](https://github.com/LaP0573/open-field/pull/127) (the fix in the shared base) and [#125](https://github.com/LaP0573/open-field/pull/125) (keep a start's first log lines). Both open.
- **Open:** ADI's confirmation; other units and silicon revisions; which register made the fatal load in each freeze (inferred, not seen).

Reports of a freeze like this on another unit are welcome as issues on this repository.
