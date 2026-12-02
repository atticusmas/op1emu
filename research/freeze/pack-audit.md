# Auditing a pack for the freeze risk

This page says how to check a pack's code for the pattern behind the OP-1 Field's whole-unit freeze, what a read of about 110 packs found on 2026-11-30, and how a base-side sync (a CSYNC behind each of the base's calls of a pack's audio function) was tried. It was written on 2026-12-01, after the cause was proven: wrong-path loads into device pages that the firmware's data CPLBs map as ordinary memory (mechanism.md). With the base's CPLB change (cplb-fix.md) that cause is closed for every pack at once. This page stays useful for older bases, and for the related fault that the CPLB change does not cover.

Condensed from open-field research reports (private notes of atticusmas); firmware listings left out.

See also: mechanism.md, cplb-fix.md, ab-test.md, web-research.md, ../../docs/FREEZE-ADVISORY.md.

**A note on names.** Packs are named below as examples of what to look for. A pack with a wrong-path site in its code is not at fault: the hazard comes from how the core and the firmware's CPLBs behave, and no author could have known. Only one pack (a development build of our own) has a freeze on record; one more has a fault on record.

## What to look for, now that the cause is known

The freeze needs three things at once:

1. **A load whose address register can hold a data value**, not a pointer. DSP loops do this: a register that is a pointer in one branch holds a sample, a gain or a phase in another, or holds a partial sum before the adds that make it an address.
2. **A point where the core runs ahead on a wrong path**: a conditional branch, a hardware loop's end, a return, or an interrupt's return into the code.
3. **An address that lands in a device page with a valid, ordinary CPLB**: `0x38000000` (OTP), `0x40000000..0x47FFFFFF` (SPI2's window), `0x70000000` (SMC bank 0). In Q31 these are values from 0.4375 to 0.5625, and 0.875. Ordinary audio values.

The same first two points, with an address that has **no** CPLB at all, give the second fault: a data CPLB miss, which TE's firmware treats as fatal. The lanes pack's display loop did this once, at address 5. The CPLB change does not cover this fault.

So, when reading a pack:

- Find the loops on the audio thread, and in the display frame if they run every frame.
- In each loop, look at the loads near branches and at the loop's end. Ask: could the address register hold something other than a valid pointer on the path not taken?
- Look for a sync (CSYNC or SSYNC) behind the loop or before the return. A sync is a point that wrong-path loads do not cross (PRM 7-29). A NOP is not.
- Hand-written assembly is the likeliest place, because it reuses pointer registers freely. Compiled code is not exempt: the lanes fault was compiled C.

## How the audit of 2026-11-30 was done

The audit was made before the cause was known, while the leading idea was a store-buffer effect. Its criteria were shaped by that idea, so read its severities as "this code has a dense DSP loop with no sync", not as a measure of the wrong-path risk.

- **Sources read** at each listed pack's commit, for every pack the install page offered, plus the owner's own packs and the open-field base.
- **Built files scanned** (70 from the listing, 19 from the unit, 13 more): a script disassembled each pack's code, cut it at the end of the code, and counted for each loop the stores in multi-issue slots, the words loaded and stored in one turn, the syncs, TESTSET, interrupt-mask instructions, and register addresses held in pointer registers.
- **`tools/stub_calls.py`** (open-field's checker) was run on the builds that could be made, to check that every call from hand-written assembly gives the callee its 12-byte call area and keeps RETS.
- Other known pain points were checked at the same time: system register reads in loops (BF70x anomaly 19000058), the save-registry race, firmware functions called from the wrong thread, stack and hook hygiene, unchecked pointers.

Lessons about the scan: pictures and tables behind the code disassemble as CLI, STI, TESTSET and CSYNC, so cut the code first; the compiler keeps large constants in pointer registers, which look like register addresses; the scanner missed loops longer than 200 bytes that end in a jump.

## What it found

### Hand-written DSP assembly on the audio thread

Six groups of packs, out of about 110: our own engines and effects (cedar, the BEIGNET routines of a wagons build, amps, guitar, choir, father), oud (inline assembly string loops), loopback (and our fork of it), 8 tracks (one FIR routine), and master mod (routines placed inside the firmware's master compressor loops). Every other `.s` file was an entry stub, a generated table, a card or pictures.

### Syncs

Only two packs had a sync behind their loops: cedar 13 (an SSYNC behind each of its four frame loops, the cure from the freeze hunt) and meadow 2. The base had none behind a pack's audio call.

### The densest loops, by the old criteria

| Pack | What is there | On record |
| --- | --- | --- |
| cedar 10 (ours, development) | Hand assembly, state loaded and stored every frame, no sync | **The freeze.** The test case of the whole hunt. cedar 13 adds the syncs |
| lanes 104 (DECK view) | A compiled bit loop on the display thread, about 470 calls a second | **One data CPLB miss** (lanes 105, same loop). Later versions removed the loop and added CSYNCs |
| a wagons build with BEIGNET assembly (ours) | Hand assembly of cedar 10's form, no sync | None. A version with three CSYNCs keeps the sound bit for bit |
| oud 6 | Inline-assembly string loops, state on the stack, no sync. They also rely on L0 to L3 being 0 | None |
| master mod 1 | Six routines inside the master compressor's two 63-turn loops, every block | None in 210+ minutes on the unit |
| 8 tracks 14 | Sixteen gain words loaded and stored every sample, compiled | None in weeks of use |
| organ, pong, wave, bark, sidechain, lfo, the `pluck` example | Compiled loops that keep voice or filter state in memory, loaded and stored every turn | None |

A finding worth keeping: the compiler keeps a loop's state in registers only when no store in the loop could point at it. A voice struct behind a pointer, a static array, a volatile word, or a loop that runs out of registers stays in memory. So "compiled C is not concerned" was too broad. The `pluck` example, which authors copy, has this shape. `analogbeast` is a good model: it copies the voice to locals and stores once behind the loop.

Another: the firmware's own master compressor, in L1, has the same dense store-and-load pattern with no sync. That fits the settled cause: the pattern alone does nothing; what matters is a stale data value meeting a device page on a wrong path.

### Other pain points found (not the freeze)

- No pack reads a system register in a loop, and none uses TESTSET.
- One listed save pack had a known crash in an older version (fixed in a later one).
- One effect pack calls a firmware clipboard import from the display frame; its own notes say an older version hung a unit twice.
- Several packs trigger long firmware saves on a gesture (the save-registry race, open-field issue #115).
- One pack takes up to 16 MB of the firmware's heap.
- Some stub calls give no 12-byte call area. No hazard in the builds checked, but a change of the callee could make one.

## A sync in the base: the base-csync idea

Before the cause was known, the cheapest cure for every pack looked like one CSYNC in the base, right behind each call of a pack's audio function:

| Base source | The call |
| --- | --- |
| `module/build_r6d_engines.cpp` | an engine's `render` |
| `module/build_r6d_effects.cpp` | an effect's `process` |
| `module/build_r5_stages.cpp` | a stage's `process` |
| `module/build_r11_lfos.cpp` | an LFO's `wave` |

The change was `asm volatile("csync;" : : : "memory");` behind each call: 8 bytes of code.

What was shown:

- **Harmless in the emulator.** Through effects and stages the sound was bit-identical to the stock base. An engine's sound was bit-identical for 52,353 renders, until a key's timing moved across a block edge. A 30.7-minute QA soak and an idle hour ran clean.
- **Cheap.** About 45 stall cycles a sync on the unit. Six voices, two effects and four stages make twelve syncs a block: about 540 of 580,500 cycles, under 0.1 %.
- **It starts on a unit.** The candidate base was installed and started with 26 packs and none left out.
- **Not shown to cure.** Its unit run was stopped after 25 seconds for the CPLB test, which then proved the cause. The emulator cannot show a cure (it has no wrong path).
- **Not covered by it:** a sequencer's tick, a card's input function, and packs that run from their own places in the firmware's code (such as 8 tracks' mixer hook and lfo's exchange loop).

### How it stands now

- **The CPLB change replaces it.** Marking DCPLBs 7 to 10 as I/O device space stops speculative reads of the device pages for all code: every pack, every thread, compiled and assembly, and the firmware's own code. A sync behind the call covers only what runs just before it, and a sync placed one instruction after the pack's return was never tested on the unit. The base PR for the CPLB change ([open-field #127](https://github.com/LaP0573/open-field/pull/127)) was sent in place of the base-csync PR.
- **A sync in a pack is still a valid mitigation**, at the symptom level. It helps on a base without the CPLB change. It also narrows the window for the data CPLB miss, which the CPLB change does not cover. Best placed directly behind the DSP loop, inside the pack's function.
- **Do not lean on the development watchdog builds** while testing. Builds 26e and 25a write the stock CPLB words back when disarmed, which undoes the fix until the next restart (watchdog.md).

## A checklist for pack authors

1. On a base with the CPLB change, the freeze from device pages is closed for your pack. Check the start log for the base's line, such as "cplb: 4 of 4 device pages are I/O device space".
2. Still keep data values out of pointer registers where a branch or a loop end could run a load through them. That avoids the fatal data CPLB miss.
3. If your pack has a dense DSP loop on the audio thread, one CSYNC behind the loop costs about 45 cycles and closes wrong-path loads past that point.
4. Keep loop state in locals and store once behind the loop. It is faster, and it keeps fewer live pointers around.
5. Run `tools/stub_calls.py` on hand-written assembly.
