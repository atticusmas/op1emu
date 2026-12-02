# op1emu's wrong-path model: `--spec-count` and `--spec-hang`

**What this is.** The model of wrong-path (speculative) loads that op1emu gained on 2026-12-01 while the freeze was being chased, what it reproduces and what it does not, and how a pack author can use it to count a pack's wrong-path loads into the device pages. Also the emulator regression run of the fix (the four device pages as I/O device space) over the owner's sets and the listed packs, the night of 2026-12-01. The model's entry in the gaps list is [../../docs/GAPS.md](../../docs/GAPS.md), A12; the source is `src/spec.c`.

Condensed from open-field research reports (private notes of atticusmas); firmware listings left out.

**In one line:** a useful counter of a pack's exposure, not a freeze predictor. It did not reproduce cedar 10's freeze at the depth ADI's pipeline table gives; made deeper, it hangs at every boot, which the unit does not; and its counts do not follow the pack layout. The freeze itself was settled on the unit ([ab-test.md](ab-test.md)).

## The options

All off by default. With none of them, a run is byte for byte as before (checked against the previous build on every case of the suite).

| Option | What it does |
| --- | --- |
| `--spec-count` | Models the wrong-path loads and counts them by cause and region. Never hangs. |
| `--spec-hang` | The same, and the first load into a region where nothing answers leaves the memory port waiting. The run stops at the next transfer that needs DDR or L2 (a cache miss, an uncached access, a write-back, a FLUSH of a dirty line, a fetch miss, an SSYNC), with `spec-hang: FROZE`. L1, cache hits and MMRs still work until then. |
| `--spec-fault` | A cancelled load to an address with no CPLB raises the data CPLB miss at the instruction that resolved (a branch or a loop end). An interrupt's flush is only counted. |
| `--spec-depth N` | How many wrong-path instructions have issued their loads (default 3, range 1-8). |
| `--spec-target N` | The same after a jump or return to a wrong predicted target (default 0, range 0-8). |
| `--spec-dead LIST` | The regions where nothing answers, any of `spi2`, `smc0`, `otp` (default all three). |

**They need the cycle model:** add `--timing unit` (`--timing cpu` also has it). Without it op1emu exits with "--spec-hang / --spec-count need the cycle model: add --timing unit". The cycle model's branch predictor decides the mispredictions and its caches the hits.

## What is modelled

It follows the Blackfin+ Programming Reference's 10-stage pipeline (IF1 IF2 IF3 DEC AC DF1 DF2 EX1 EX2 WB; a load issues its address in DF1) and ADI's SC58x anomalies 20000018 and 20000083, which ADI does not list for the BF70x.

**Where a wrong path comes from:**

- **A mispredicted conditional branch.** It resolves in EX2, so the instructions behind it on the predicted path stand in EX1, DF2 and DF1: three whose loads have gone out (hence the default depth 3).
- **A hardware loop's last pass.** The loop's top is taken to be in flight behind its bottom.
- **An interrupt, an NMI or an exception.** The instructions from the return address on are flushed.

**How the address is formed:** from the registers as they are at the flush. So a pointer register that still holds data gives that data as an address. Moves into P, I and M registers inside the wrong path, immediates and post-modifies are forwarded to later wrong-path loads (20000083's stale forwarding); compute results are not. The walk follows unconditional jumps and loop wraps. It stops at a conditional branch, a return, an indirect jump and at CSYNC or SSYNC (after a sync no load is fetched early, PRM 7-29).

**What a wrong-path load does, by the data CPLB in force:**

| Target | Result | Region name in `emu.log` |
| --- | --- | --- |
| MMR space | never issued | `mmr (never issued)` |
| a CPLB of I/O device space (CPROPS 4) | never issued | `io-device (never issued)` |
| no CPLB, or a protection fault | cancelled (counted; faults only with `--spec-fault`) | `unmapped (cancelled)`, `protection (cancelled)` |
| L1, DDR, L2, the boot ROM | answers | `l1`, `ddr`, `l2`, `rom` |
| SPI2's window `0x40000000..0x47ffffff` while SPI2_CTL.MMSE is 0 | nothing answers | `spi2-window` |
| SMC bank 0 `0x70000000..0x73ffffff` | nothing answers | `smc0` |
| OTP `0x38000000..0x3fffffff` | nothing answers | `otp` |

## What it reproduced, and what not (2026-12-01)

The test set was the unit's own: cedar 10, master effect off, hardware watchdog armed by keys at 26 s, 30 rounds of the same chords, `--sec-nest --timing unit`.

| Run | Unit time | Loads into the dead regions | Notes |
| --- | ---: | ---: | --- |
| cedar 10, watchdog 24c, depth 3 | 375 s | **0** | 730 M wrong-path loads in all (655 M to DDR, 56 M to L1, 18 M to L2); 1.79 M cancelled, 99 % in the first 64 KiB (null checks) |
| the same with watchdog 2500 (another layout) | 375 s | **0** | every count within 0.1 % of 24c |
| 24c, depth 8, `--spec-target 4` | 400 s | 58 | 41 in a firmware loop at 0.39-0.78 s of every boot, 16 in markers 96 (an interrupt's flush), 1 in base 50. **None in cedar** |
| 2405 (24c plus padding), deep | 214 s | 60 | the same, plus one in the watchdog's own code |
| 25a (the CPLB step), deep | 198 s | 46, all before arming | after arming at 26 s, markers' hits read `io-device (never issued)`: the I/O-space path works as meant |
| 24c, `--spec-hang`, deep | 0.39 s | 1 | **FROZE** 26 cycles after the boot loop's wrong-path load into SPI2's window. The hang works; the deep setting is false, because the unit boots |
| the owner's playing set, 20-minute input, depth 3 | 376 s | **0** | 2.1 M cancelled loads |

- **cedar 10's freeze: not reproduced.** At depth 3 no dead-region load in 6.3 minutes of chords; the unit froze in 1.9, 2.7 and 15 minutes. At depth 8 it hangs at every boot. No setting in between was found that fires in cedar.
- **Layout: no effect.** 24c, 2500 and 2405 give the same counts within 0.1 %. The model's trigger is a register value meeting a CPLB, not a cache set, so it cannot show a layout effect. At the time this was read as pointing away from a wrong-path read, because the unit's rate seemed to follow layout. Later work showed the layout effect was a rate that fell over the night ([layout.md](layout.md)), and the A/B showed the CPLB change cures ([ab-test.md](ab-test.md)). So the miss is the model's: the real core's wrong-path depth, its predictor and which registers hold data at the fatal moment are not what the model has.
- **`--spec-fault`:** cancelled unmapped loads run at about 5,000 a second, nearly all null checks. The unit would stop at once if each faulted, so the real core cancels almost all; lanes 105's one fatal miss in days is an exception the model cannot rate.

## How a pack author uses `--spec-count`

Run your pack's set with the model on, for example a batch run:

```bash
./run.sh 900 --timing unit --spec-count --input input/your-test.txt
```

At the start `out/emu.log` says `spec: the wrong-path model is on (…)`. While it runs it logs up to 1,000 dead-region loads, one line each:

```
spec: wrong-path load of 410e2d0c (spi2-window: nothing answers) by <pc> <symbol>, flushed at <pc> <symbol> (interrupt, depth 3) t=123.396 s
```

and the first 20 cancelled unmapped loads in the same form. At the end a report, all lines beginning `spec:`: loads by cause and region, each region's first load, `dead-region loads N (… a minute), cancelled unmapped loads M (… in the first 64 KiB)`, and the instructions behind them with counts (`spec: risky …` for the dead regions, `spec: cancelled …` for unmapped). To find which pack an instruction belongs to, compare its address with the placements the loader logs in `out/boot.log`.

**Read it so:**

- **Any line in `spi2-window`, `smc0` or `otp`** is the freeze's own class. On a base with the fix (open-field PR #127, [cplb-fix.md](cplb-fix.md)) such loads are never issued. On a base without it, put a CSYNC behind the loop or give the register a value that is memory on both paths.
- **Many `unmapped (cancelled)` loads from one instruction of your pack, away from the first 64 KiB, or just under 0,** are the lanes 105 class: a data CPLB miss if the core ever delivers one, fatal in TE's firmware, and the fix does not help. Give the pointer a value that is memory on both paths, or test it before the branch.
- **0 is not proof.** The model's depth and predictor are not the silicon's.

## The fix in the emulator: the regression run

Question: does anything load or store the four device pages through the core architecturally (not speculatively), so that I/O device space (uncached, non-speculative, unpaired, aligned only) would slow it down or break it?

op1emu has no RAM or device in those four ranges, so every core access there reaches its register file and is logged (`bus: readN of …` for `0x40000000` and up, `mmr first rdN …` below).

- **588 runs already on disk: 0 accesses to the four pages.** They cover the owner's sets of 2026-11-26 to 12-01, the listed packs, plain and `--timing unit`, with `--msi`, `--sec-nest` and `--hazards`.
- **With the fixed base** (it logs `cplb: 4 of 4 device pages are I/O device space` at its first frame, again after every restart): about 17 runs over the 23 listed packs, two hidden sets, the owner's set and the unit's next set (28 packs): 30-minute soaks plain and `--timing unit`, every engine and effect, restarts, two 65-minute idle hours, `--irq-jitter --hazards`. Every one PASS, 0 accesses to the four pages, no fault, costs within 1 % of the same input without the fix, nothing new under `--hazards`.
- **Wrong-path counts, 15 minutes each, with and without the fix:** 0 dead-region loads for the listed packs, the owner's set, the next set and the hidden sets. **One sighting:** with wagons 2102 in the listed set, two loads into SPI2's window (`0x410e2d0c`) at 123.396 s, both from markers 93 on an interrupt's flush, 8 µs apart. That is the freeze's class, which the fix stops. Once in about 75 minutes of modelled wrong paths.
- **The other class, which the fix does not touch:** one effect pack's site (wagons 1802 and 1804, the same offset) made 6-8 million cancelled loads from just under address 0 in 15 minutes, 25 times more than any other pack's code. The unit has run it for days without a crash, so the core suppresses nearly all of them, but it is the lanes 105 shape at a far higher rate. Flagged as a proposed change to that pack ([pack-audit.md](pack-audit.md)).

**Limits:** code the emulator answers at a function (the boot ROM's library, the OTP read, yaffs without `--msi`) does not run, so its accesses are not seen. The SPI flash read fails in the emulator at the start, so what the firmware does after a successful read on the unit never runs. The model is a model: neither the real core's wrong-path depth nor what an unanswered read does on the BF707 is known.
