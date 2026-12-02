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
# clang's on macOS and gcc's on Linux (make CC=gcc pgo, below); a clang build on Linux takes none.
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
PGOGCC = pgo/gcc
endif
endif
SRC = src/emu.c src/devices.c src/hle.c src/rom.c src/hle_fs.c src/hle_dev.c src/hle_input.c src/live.c src/selftest.c src/usbmidi.c src/timing.c src/timing_cpu.c src/parity.c src/wbuf.c src/msi.c src/msi_sync.c src/spec.c core/bfin-sim.c
HDR = src/emu.h core/bfin-sim.h core/sim-main.h core/emu_bus.h src/timing_rom.h src/sec2.c src/sock.h
PROF = pgo/op1emu.profdata
PGOFLAGS = $(if $(and $(filter Darwin,$(UNAME)),$(wildcard $(PROF))),-fprofile-instr-use=$(PROF) -Wno-profile-instr-out-of-date -Wno-profile-instr-unprofiled,)
ifdef PGOGCC
# gcc's profile: pgo/gcc/*.gcda, found by the -dumpdir both builds give. A function changed since: no profile for it.
PGOGCCUSE = -fprofile-use -fprofile-correction -Wno-coverage-mismatch -dumpdir $(PGOGCC)/
PGOFLAGS = $(if $(wildcard $(PGOGCC)/*.gcda),$(PGOGCCUSE),)
endif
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
ifdef PGOGCC
# gcc on Linux (make CC=gcc pgo): the instrumented build has the release flags (a profile fits the flags it was made
# with) and writes pgo/gcc/*.gcda; its calls nest deep, so the training runs with ulimit -s unlimited. A training
# that fails (the image not found, say) has still written .gcda, so pgo/gcc/ is removed with it. The last build
# runs without -w and fails when gcc says it found no profile (another -dumpdir, a training that wrote nothing): with
# -w a lost profile is silent. A later `make CC=gcc` uses pgo/gcc/ while it is there (delete it to build without).
# Code the training never ran gets slower than in a plain build: --self-test fast 1 takes about 2.5 times as long.
.PHONY: pgo
pgo: $(SRC) $(HDR)
	rm -rf $(PGOGCC) pgo/run pgo/use.log && mkdir -p $(PGOGCC) pgo/run && cp -R $(DISK)/. pgo/run/disk
	$(CC) $(CFLAGS) -fprofile-generate -dumpdir $(PGOGCC)/ -o pgo/op1emu-gen $(SRC) $(LDLIBS)
	ulimit -s unlimited && $(PGORUN) ./pgo/op1emu-gen --syms syms.txt --disk pgo/run/disk --out pgo/run \
	  $(PGOARGS) $(LDR) > pgo/run/stdout.txt 2> pgo/run/stderr.txt || \
	  { tail -n 5 pgo/run/stderr.txt; rm -rf $(PGOGCC); echo "make pgo: the training failed" >&2; exit 1; }
	rm -rf pgo/run pgo/op1emu-gen
	rm -f op1emu && $(CC) $(filter-out -w,$(CFLAGS)) $(PGOGCCUSE) -Wmissing-profile -o op1emu $(SRC) $(LDLIBS) \
	  2> pgo/use.log || { tail -n 20 pgo/use.log; exit 1; }
	@n=$$(grep -c -e 'profile count data file not found' -e 'not found in profile data' pgo/use.log); [ $$n = 0 ] || \
	  { rm -rf op1emu $(PGOGCC); echo "make pgo: the profile was not used ($$n warnings in pgo/use.log)" >&2; exit 1; }
else ifneq ($(UNAME),Darwin)
.PHONY: pgo
pgo:
	@echo "make pgo: on Linux with gcc only (make CC=gcc pgo); a clang build here takes no profile" >&2; exit 1
else
pgo: $(SRC) $(HDR)
	$(CC) -O2 -g -w -fwrapv -I core -I src -fprofile-instr-generate -DTH_NO_MUSTTAIL -o pgo/op1emu-gen $(SRC)
	rm -rf pgo/run && mkdir -p pgo/run && cp -c -R $(DISK)/ pgo/run/disk
	LLVM_PROFILE_FILE=pgo/run/op1emu.profraw $(PGORUN) ./pgo/op1emu-gen --syms syms.txt --disk pgo/run/disk --out pgo/run \
	  $(PGOARGS) $(LDR) > pgo/run/stdout.txt 2> pgo/run/stderr.txt
	xcrun llvm-profdata merge -o $(PROF) pgo/run/op1emu.profraw
	rm -rf pgo/run pgo/op1emu-gen pgo/op1emu-gen.dSYM
	rm -f op1emu && $(MAKE) op1emu
endif

clean:
	rm -f op1emu
