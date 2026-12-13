# Contributing to op1emu

op1emu is shared by the people who write open-field packs for the OP-1 Field. Pull requests are welcome: fixes to the core, new device models, ports to other systems, tools and docs.

## The one hard rule: bring your own firmware

This repository holds code only. **Never commit anything of Teenage Engineering's or of a unit:**

- no firmware image (`.ldr`) or part of one, no boot ROM capture, no bytes of either written as hex or data;
- no copy of a unit's disk, no tape audio, no unit logs, no memory dumps;
- no TE font, pictures, glyphs or sounds (`web/te_glyphs.json` is made locally from your own unit);
- no listing of the firmware's code. Comments may name an address and say in your own words what stands there; they never quote its instructions.

`.gitignore` keeps the usual files out (`disk/`, `tapes/`, `out*/`, `results/`, `pgo/`, `*.ldr`, `*.bin`, `*.wav`). Check `git status` before every commit anyway. Screenshots of the emulator's screen are fine in a pull request's description.

Also keep personal data out: no names, home folder paths, host names, serial numbers or emails in files or commit messages.

## Before you send a pull request

1. Build: `make`.
2. Run the self-tests:

   ```bash
   ./op1emu --self-test mult
   ```

   ```bash
   ./op1emu --self-test slots
   ```

   ```bash
   ./op1emu --self-test fast
   ```

   ```bash
   ./op1emu --self-test cplb
   ```

   ```bash
   ./op1emu --self-test isa
   ```

   ```bash
   ./op1emu --self-test jit 100000
   ```

   With your own ROM capture, also `./op1emu --rom-compare <your rom.bin> 2000`.
3. A change that is not meant to change results (speed, tooling, a port): boot your firmware with the same disk and input before and after, and show that `out/boot.log`, `out/frames/`, `out/shots/` and the audio (`--audio-raw`) are byte for byte the same.
4. A change that is meant to change results (a fix, a new model): put it behind an option when it can be, so runs without it stay as they were. Say which reference runs change and why.
5. If you touched the live view, run `tools/live_test.mjs` and `tools/page_test.mjs` (README).

## Say what was tested

In the description, say plainly:

- what you built, and on which OS and CPU;
- what ran **in the emulator only**;
- what ran **on a unit**, if anything, and how.

A run in the emulator is not proof that a unit behaves the same. [docs/GAPS.md](docs/GAPS.md) lists where they differ.

## Keep the gaps list current

If your change finds a new difference from a real unit, or closes one, update [docs/GAPS.md](docs/GAPS.md) in the same pull request. A port that gives different results from a Mac's goes there too, and its build notes go in [docs/PORTING.md](docs/PORTING.md).

## Never

- Never touch a unit's bootloader, and never suggest a step that does.
- Never use or ask for the maker's keys, or get around a check of the device.
- Never weaken a self-test to make it pass.

## Licence

op1emu is GPL-3.0 (`LICENSE`): `core/bfin-sim.c` is GDB's Blackfin simulator. By sending a pull request you agree that your contribution is licensed under GPL-3.0. Not affiliated with Teenage Engineering.
