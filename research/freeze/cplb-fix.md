# The fix: the device pages' data CPLBs as I/O device space

**What this is.** The change that ends the OP-1 Field freeze (the unit stops, the screen stands, the audio repeats its last buffer, USB answers nothing, no log line), as written for open-field's base on 2026-12-01: what it changes, how the change is made safely, what it touches, what it does not cover, and how to check on a unit that it is in place. The evidence that it works is in [ab-test.md](ab-test.md); the mechanism in [mechanism.md](mechanism.md). Owners: [../../docs/FREEZE-ADVISORY.md](../../docs/FREEZE-ADVISORY.md).

Condensed from open-field research reports (private notes of atticusmas); firmware listings left out.

**Pull requests:**

- https://github.com/LaP0573/open-field/pull/127 — base: mark the device pages' data CPLBs as I/O device space.
- https://github.com/LaP0573/open-field/pull/125 — base: keep a start's first log lines when many packs are installed (so the fix's first-frame lines are not lost to the log ring's lap). Independent of #127, but the two touch `packs/base.json` side by side.

## The four pages

At its start the firmware installs data CPLBs (the Blackfin+ core's memory protection and cache descriptors) that cover three device regions as ordinary memory:

| DCPLB | Page | What is there | Firmware's word | After the fix |
| ---: | --- | --- | --- | --- |
| 7 | `0x70000000`, 4 KiB | SMC bank 0 (the panel's bus) | `0x0001009D` (not cacheable) | `0x0001409D` |
| 8 | `0x40000000`, 64 MiB | SPI2's memory-mapped window | `0x0008109D` (cacheable, write-back) | `0x0008409D` |
| 9 | `0x44000000`, 64 MiB | SPI2's memory-mapped window | `0x0008109D` | `0x0008409D` |
| 10 | `0x38000000`, 4 KiB | OTP | `0x0001009D` | `0x0001409D` |

The change sets CPROPS (bits 14:12 of the data word) to 4, **I/O device space** (PRM Table 7-21). Every other bit stays: valid, user read and write, supervisor write, dirty, page size. The instruction CPLBs are not touched.

Why it works: by the Blackfin+ Programming Reference (7-30), reads from I/O device space "are never executed speculatively". A wrong-path load whose address lands in one of these pages is then never issued, so it cannot leave the core's road to memory waiting for an answer that never comes. A CSYNC behind a DSP loop works for the same reason, in one place: after a sync no load is fetched early (PRM 7-29). The base change covers every pack and all compiled code at once, with no sync in the audio path.

On the unit, slots 11-13 hold stale addresses (`0x40000000`, `0x44000000`, `0x38000000`) with data 0, not valid. A page must be found among the valid entries only.

## How the change is written by the book

The PRM (7-17): "Before loading new descriptor data into any CPLBs, the corresponding group of sixteen CPLBs must be disabled by clearing the ENCPLB bit." The base's assembly routine does, in order:

1. interrupts off, SSYNC;
2. ENCPLB cleared in L1DM_DCTL, CSYNC;
3. the stores to the data words;
4. CSYNC, ENCPLB set again, CSYNC, SSYNC;
5. interrupts on.

While ENCPLB is off nothing is cached and the routine touches no memory outside the core's registers: every value is in a register before ENCPLB goes off, and the stack is used only outside that window. A dry pass with no change runs first, so the window's instructions are already in the instruction cache.

No cache work is needed. Nothing writes into SPI2's window, so no line of it can be dirty, and the other two pages were not cacheable.

## The guard

- A page is found by its start address among the valid entries, never by its index alone.
- It is changed only when its word is the firmware's.
- A word that is already I/O device space counts as done.
- Anything else (an unknown word, two valid entries with one address) is left alone and logged.

## When

Once, at the base's first frame (about 4 s into a start), before any card's frame function and before any pack's sound is called. It is never put back: the base runs for the whole start. The loader would cover the first seconds too, but a loader change needs a new install on every unit, and no freeze of this kind is known before a pack's DSP runs.

## The log lines

At the first frame, one line a page, then a summary:

```
cplb: the page 70000000 (data CPLB 7): 1009d before, 1409d now: changed
cplb: 4 of 4 device pages are I/O device space …
```

Then once more, 12 s after the base's first frame, the four words are read again:

```
cplb: again, 12 s after the base's first frame: 4 of 4 device pages are I/O device space (4 at the first frame; the data words now 1409d 8409d 8409d 1409d)
```

The later line exists because, with many packs, the firmware's 64 KiB log ring laps before its first write to disk (about 10 s into a start), and the first-frame lines are lost from the log file ([late-logs.md](late-logs.md)). It also shows a pack that put a page back.

## How to check on a unit that it is in place

- Read the newest start's log file (in the unit's log folder) for the `cplb: again, 12 s after …` line. It must say `4 of 4` and list `1409d 8409d 8409d 1409d`.
- If PR #125 is in your base too, the first-frame `changed` lines and `4 of 4` are kept as well.
- Fewer than 4, or the stock words (`1009d`, `8109d`), mean something wrote them back. On the development unit that was a watchdog build (below).

## What else it touches

A real (not speculative) load from these pages is now uncached and non-interruptible, may not share an instruction with another access, and must be aligned. Who loads from them through the core:

- **The firmware.** A search of its code for the high halves and 32-bit immediates of `0x7000xxxx`, `0x3800xxxx` and `0x4000xxxx`..`0x47ffxxxx` finds none. The word `0x40000000` appears only as data (float 2.0).
- **The panel** is written by DMA, which the core's CPLBs do not govern.
- **The flash on SPI2** is driven through SPI2's registers (`0x20057000`, MMSE 0), not its memory-mapped window.
- **The OTP** is reached through the boot ROM's calls and the OTP controller's registers (inferred: no constant for the window).
- **Packs.** A grep of open-field's base, the owner's packs and Faust's packs for the four values finds only numeric constants (thresholds, float 2.0, Q-format halves) and the watchdog's own CPLB code.
- **In the emulator,** every architectural load or store into these pages is logged: 0 in 588 runs on disk and in every run with the fix ([emulator-model.md](emulator-model.md)).

If a load we did not find exists, it still works, only not speculatively. A paired or misaligned one would raise an exception at once, visible in the log. The base grows by about 2.2 KB. Costs in the emulator stayed within 1 %.

A per-pack CSYNC behind a render, the earlier cure, can stay: harmless with this change, a few cycles, and still protects that pack on a base without it.

## A pack that rewrites these words undoes the fix

Development watchdog builds 25a and 26e write these four words themselves while armed and **write the firmware's words back when disarmed**. On a fixed base that leaves the pages speculative-readable again for the rest of that start (seen on the unit: `DISARMED 1: DCPLB 7 … 1009d now … PUT BACK`). Do not use them with the fixed base ([watchdog.md](watchdog.md)). Any pack should leave these words alone.

## What it does not cover

- **A wrong-path load through a stale register to an address with no CPLB.** That is a data CPLB miss, and TE's firmware treats it as fatal: it stopped a unit once (lanes 105, address 5, at a hardware loop's end). I/O device space changes nothing there, since no CPLB covers the address. It needs a change in the pack's code so the register holds memory on both paths (lanes 107 did that). The same emulator model counts these ([emulator-model.md](emulator-model.md)); one effect pack's site makes millions of them in 15 minutes, almost all cancelled by the core.
- **Instruction fetches.** Instruction CPLBs 7-8 also cover SPI2's window (cacheable). A fetch has no I/O property. A wrong-path fetch there needs a predicted branch into that range (inferred unlikely).
- **Which of the four pages** was the target. SPI2's MMRE flag was clear 75 ms before one freeze; not decided. The fix covers all four.

## Tested

- **On a unit:** the interleaved A/B with the four words set by a watchdog pack (0 freezes in 95.0 min against 3 in 11.5 min, p = 0.0013), and the base-50 build of this change, 62.8 minutes clean ([ab-test.md](ab-test.md)). The base-51 build in PR #127 (with the 12 s line) has not run on a unit.
- **In the emulator:** starts with the four `changed` lines and `4 of 4`; soaks of the owner's sets and the listed packs up to 65 minutes, restarts, `--hazards`: no fault, costs within 1 %. The emulator models neither speculation nor the I/O-space rules, so this checks only that nothing breaks.
- **Not tested:** other synth engines and effects as triggers, loader v1.
- ADI was asked on its EngineerZone BF70x forum whether 20000018 applies to the BF707 ([adi-posts.md](adi-posts.md)). No answer confirming it yet.
