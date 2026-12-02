# open-field emulator of the OP-1 Field. `make` builds ./op1emu.
# Speed: -O3 for this Mac's core, link-time optimisation, and the profile of a boot (pgo/op1emu.profdata, made by
# `make pgo`: an instrumented build boots the unit's image for 1.5 G instructions). None of it changes what the
# emulator computes: the boot log, frames and shots of a run are byte for byte the same (research/emulator.md).
# -fwrapv: signed overflow wraps, as the Blackfin's arithmetic does. GDB's decoder (core/bfin-sim.c) tests some sums'
# signs after an add that can overflow (in decode_dsp32alu_0); without the flag the compiler may fold that test away:
# gcc does in RND12 (docs/PORTING.md, "Linux, x86-64 with gcc"), clang in RND (Rn.L = Ra (RND) gave 0x8000 for Ra
# 0x7fff8000 to 0x7fffffff, not 0x7fff with V). --self-test rnd checks the five rounding forms in every engine.
# CC: clang unless the environment names another (CC=gcc make). Linux (x86-64 or ARM64): -march=native and -lm; gcc
# before 15 has no musttail, so a gcc build takes -DTH_NO_MUSTTAIL (core/bfin-fast.c). The profile (PGOFLAGS) is
# clang's on macOS only.
UNAME := $(shell uname -s)
ifeq ($(origin CC),default)
CC = clang
endif
ifeq ($(UNAME),Darwin)
CFLAGS = -O3 -mcpu=apple-m1 -flto -g -w -fwrapv -I core -I src
LDLIBS =
else
CFLAGS = -O3 -march=native -flto -g -w -fwrapv -fno-strict-aliasing -ffp-contract=off -I core -I src
LDLIBS = -lm
ifneq ($(findstring gcc,$(shell $(CC) --version 2>/dev/null | head -n 1)$(CC)),)
CFLAGS += -DTH_NO_MUSTTAIL -flto=auto
endif
endif
SRC = src/emu.c src/devices.c src/hle.c src/rom.c src/hle_fs.c src/hle_dev.c src/hle_input.c src/live.c src/selftest.c src/usbmidi.c src/timing.c src/timing_cpu.c src/parity.c src/wbuf.c src/msi.c src/msi_sync.c src/spec.c core/bfin-sim.c
HDR = src/emu.h core/bfin-sim.h core/sim-main.h core/emu_bus.h src/timing_rom.h src/sec2.c src/sock.h
PROF = pgo/op1emu.profdata
PGOFLAGS = $(if $(and $(filter Darwin,$(UNAME)),$(wildcard $(PROF))),-fprofile-instr-use=$(PROF) -Wno-profile-instr-out-of-date -Wno-profile-instr-unprofiled,)
# emulator-perf: the block engine (included by core/bfin-sim.c; core/bfin-fast-gen.c is made by tools/gen_fast.py)
HDR += core/bfin-fast.c core/bfin-fast-gen.c
# emulator-jit: the JIT (included by core/bfin-fast.c)
HDR += core/bfin-jit.c core/bfin-jit-a64.h
# the profile's run (make pgo): the disk, the image, what it runs, and a command to run it under (empty: as is)
DISK = disk
LDR = ../unit/install-folder/open-field-os.ldr
PGOARGS = --input input/play.txt --max 2000000000
PGORUN =

op1emu: $(SRC) $(HDR)
	$(CC) $(CFLAGS) $(PGOFLAGS) -o $@ $(SRC) $(LDLIBS)

# the profile: build an instrumented emulator, boot the image from a fresh copy of disk/ and play the tape (2 G
# instructions). The instrumented build cannot keep the block engine's guaranteed tail calls (TH_NO_MUSTTAIL,
# core/bfin-fast.c); only the profile it writes comes from it.
pgo: $(SRC) $(HDR)
	$(CC) -O2 -g -w -fwrapv -I core -I src -fprofile-instr-generate -DTH_NO_MUSTTAIL -o pgo/op1emu-gen $(SRC)
	rm -rf pgo/run && mkdir -p pgo/run && cp -c -R $(DISK)/ pgo/run/disk
	LLVM_PROFILE_FILE=pgo/run/op1emu.profraw $(PGORUN) ./pgo/op1emu-gen --syms syms.txt --disk pgo/run/disk --out pgo/run \
	  $(PGOARGS) $(LDR) > pgo/run/stdout.txt 2> pgo/run/stderr.txt
	xcrun llvm-profdata merge -o $(PROF) pgo/run/op1emu.profraw
	rm -rf pgo/run pgo/op1emu-gen pgo/op1emu-gen.dSYM
	rm -f op1emu && $(MAKE) op1emu

# the self-tests that need no firmware and two instructions with known answers (docs/emulator.md), about a minute;
# CONTRIBUTING.md has the long ones. A self-test passes when it exits 0 and its last line is the one given.
T = t () { o=$$(./op1emu $$1 2>&1); r=$$?; l=$$(printf '%s\n' "$$o" | tail -1); echo "$$l"; \
  [ $$r = 0 ] && printf '%s\n' "$$l" | grep -qx "$$2" || { printf '%s\n' "$$o" | tail -20; echo "check: $$1: FAILED"; exit 1; }; }; t
X = x () { l=$$(./op1emu --exec-test $$1 2>/dev/null | grep '^R0='); echo "exec-test $$1: $$l"; \
  printf '%s\n' "$$l" | grep -q " $$2 \|^$$2 " || { echo "check: exec-test $$1: FAILED, expected $$2"; exit 1; }; }; x
.PHONY: check
check: op1emu
	@$(T) "--self-test mult" "mult32: [0-9]* cases, 0 mismatches"
	@$(T) "--self-test cplb" "cplb: 0 failure(s)"
	@$(T) "--self-test slots" "slots: all right"
	@$(T) "--self-test rnd" "rnd: [0-9]* cases .*, 0 wrong .*"
	@$(T) "--self-test fast 1" "fast: [0-9]* forms, .*, 0 differ"
	@$(T) "--self-test parity" "76 checks, 0 failed"
	@$(T) "--self-test msi" "25 checks, 0 failed"
	@$(T) "--self-test wbuf" "29 checks, 0 failed"
	@$(X) "c331 20d3 0 0 8c 92492493" "R3=00000050"
	@$(X) "cc22 0005 8c28 8229 00050009 0 0 0 0 ffffffff" "R0=00080005"

clean:
	rm -f op1emu
