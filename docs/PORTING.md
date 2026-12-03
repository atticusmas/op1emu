# Porting op1emu to another OS or CPU

op1emu was written on macOS on Apple silicon (M1 Max; macOS 15 and later). A native Windows build is written up under "Windows, native" below, and Linux under "Linux": hooligan333's first build (x86-64, gcc) and the support that came from it, which `make` now builds as it stands. This page lists everything in the code that is specific to macOS or to an ARM64 Mac, found by reading the sources, and what a port to Linux or Windows needs. If you port it, add what you learn here, and tell [GAPS.md](GAPS.md) if your port's results differ from a Mac's.

## The short version

- **The emulator itself** (`src/`, `core/`) is C for a POSIX system: Unix sockets, `fork`, `poll`, `clock_gettime`, `dirent`. It builds with clang, and with gcc on Linux. Two pieces are Mac-only: the JIT (`core/bfin-jit.c`, built on an ARM64 Mac only) and the CoreMIDI port (`src/usbmidi.c`, loaded only on request). The live view's disk copy and the unit's restart have a Linux form.
- **Linux, ARM64 or x86-64:** `make` (clang) or `make CC=gcc`; no JIT. See "Linux" below.
- **Windows:** a native build exists (`win/build.ps1`, "Windows, native" below): the batch emulator and the live view (`win/live.ps1`), no JIT. The USB MIDI link works over TCP (`--usb-midi-socket tcp:PORT`).

## The emulator (C)

| Where | What is Mac-specific | What a port needs |
| --- | --- | --- |
| `Makefile` | `CFLAGS` has `-mcpu=apple-m1` on macOS. | Handled: the Makefile asks `uname -s`, and on Linux builds with `-march=native` (and `-fno-strict-aliasing -ffp-contract=off`, the first Linux build's precautions). Another target: its own `-mcpu`. |
| `Makefile` | No `-l` flags: macOS has the maths functions in libSystem. | Handled: on Linux the Makefile adds `-lm` after the sources. Nothing more on glibc 2.35 and later: `dlopen` is in glibc itself since 2.34 (`-ldl` before that), and the emulator starts no thread. |
| `Makefile` | `CC` is clang unless the environment names another (`make CC=gcc`). The block engine (`core/bfin-fast.c`) uses `__attribute__((musttail))` for its guaranteed tail calls. | clang on any OS. GCC 15 also has `musttail`; older GCC does not. Without it, `-DTH_NO_MUSTTAIL` builds ordinary calls (the `make pgo` build uses it: slower, still correct). On x86-64, GCC 11.4 and 12.3 turn every one of those calls back into a jump at `-O2` and above (seen in the disassembly and under a 64 KiB stack), so the stack stays flat there; GCC does not promise it. Below `-O2` (the sanitizer builds here were `-O1`) or with `-fprofile-generate` they stay calls and nest up to 65,536 deep: run such a build with `ulimit -s unlimited` or with `--no-fast`. Handled: a gcc build gets `-DTH_NO_MUSTTAIL` (and `-flto=auto`) from the Makefile by itself, and every build has `-fwrapv` (below). |
| `Makefile`, `make pgo` | The profile step uses `xcrun llvm-profdata` and `cp -c -R` (an APFS clone). The Makefile uses the profile on macOS only. | `llvm-profdata` from the LLVM install, and `cp -R`. The profile (`pgo/op1emu.profdata`) is optional: the build skips it when it is not there, and on Linux always. With GCC (11.4 and 12.3 tried) the flags are `-fprofile-generate` and `-fprofile-use`. Give both builds the same `-dumpdir`: otherwise the second build does not find the profile, and with `-w` it says nothing. Run the training with `ulimit -s unlimited` (the row above). |
| `core/bfin-jit.c`, `core/bfin-jit-a64.h` | **The JIT emits ARM64 code** and uses macOS's JIT interface: `mmap` with `MAP_JIT`, `pthread_jit_write_protect_np` around every write of code, `sys_icache_invalidate` from `<libkern/OSCacheControl.h>`. It maps its 256 MiB region near the binary so ADRP reaches the emulator's globals. It is included unconditionally at the end of `core/bfin-fast.c`. | Handled: `core/bfin-fast.c` includes it only on an ARM64 Mac, and `core/bfin-jit-none.c` (the same names, never on) everywhere else. On Linux ARM64 a port keeps the emitter and replaces the three calls: `mmap` with `PROT_READ \| PROT_WRITE \| PROT_EXEC` (or a double mapping where the kernel refuses RWX), no write protect toggle, and `__builtin___clear_cache` for the instruction cache. The ADRP reach still needs the region within 4 GiB of the globals. On x86-64 the JIT cannot run; the interpreter, the decoded-instruction cache and the block engine give results identical to the JIT's, about 1.5 to 1.7 times slower. |
| `src/live.c` | `#include <sys/clonefile.h>` and `clonefile()`: every live session gets an instant APFS copy of the booted disk. | Handled: on macOS only. Elsewhere the session copies the disk with `cp -a --reflink=auto --sparse=always` (a reflink on Btrfs or XFS, holes kept). |
| `src/live.c` | `fork()`: the booted emulator stays frozen and forks a session for every connection. | Works on Linux. Windows has none: there an emulator is one session, and the server keeps a second one booted and waiting ("Windows, native" below). |
| `src/live.c`, `src/usbmidi.c` | Unix domain sockets (`AF_UNIX`). macOS limits a socket path to 103 bytes; the code checks it. | Linux allows 107. Both files make their sockets through `src/sock.h`, which also takes `tcp:PORT` in place of a path (`--live tcp:PORT`, `--usb-midi-socket tcp:PORT`): it listens on 127.0.0.1 only, on every host (the only form on Windows, which takes no path). Where the host has Unix sockets, a path is the safer form: its file is guarded by the folder it lies in, while a port on 127.0.0.1 is open to every process of every user on the machine (and a web page can send bytes blind to it), which for `--usb-midi-socket` means bytes to the emulated unit's door. |
| `src/usbmidi.c` | `--usb-midi-port NAME` makes a CoreMIDI virtual port, loaded with `dlopen` from `/System/Library/Frameworks/` only when the option is given. `--usb-midi-socket` is plain POSIX, or `tcp:PORT` anywhere. On other hosts `--usb-midi-port` stops with a line that says so. | Linux: an ALSA sequencer virtual port (`snd_seq`) in place of CoreMIDI. Windows: a virtual MIDI driver (teVirtualMIDI, as loopMIDI uses). Until then, use `--usb-midi-socket`: the door's scripts and zprobe's tools talk to the socket. |
| `src/rom.c` | The boot ROM's libm stand-ins call the host's `logf`, `cosf`, `sinf`, `expf`, `log10f`, `asinf`, `atan2f`, `fmodf`, `tan`, `log10`. Results already differ in the last bit between macOS versions. | glibc, musl and MSVC will differ more. Runs on another OS are not bit-exact against a Mac's. Planned fix: one correctly rounded implementation compiled in (CORE-MATH, MIT), [GAPS.md](GAPS.md) H3. `--rom` with your own ROM capture avoids rom.c's libm entirely. |
| `src/hle_dev.c` | The unit's restart (`--restart`) finds its own arguments and path with `_NSGetArgv`, `_NSGetArgc` (`<crt_externs.h>`) and `_NSGetExecutablePath` (`<mach-o/dyld.h>`) on macOS. | Handled: on Linux `main` keeps `argc` and `argv`, and the restart calls `execv("/proc/self/exe", ...)`. Other Unix hosts still stop with "restart: not on this host yet". |
| `core/emu_bus.h`, `src/emu.c` | Memory is read as `*(uint32_t *)` at any alignment. | A little-endian host that allows unaligned loads (ARM64 and x86-64 do). |
| `src/hle_fs.c` | The emulated disk is a host folder. macOS's APFS is case-insensitive by default; Linux file systems are case-sensitive; yaffs on the unit is case-sensitive. | Not checked: a firmware or pack open with another case than the file's name could find the file on a Mac and not on Linux, or the reverse. Report any difference. |

## Windows, native (x64, clang)

`win/build.ps1` builds `op1emu.exe` with clang for Windows (the MSVC target). The clang that Visual Studio's "C++ Clang tools" component installs will do; no MSYS, Cygwin or WSL is needed.

```powershell
powershell -ExecutionPolicy Bypass -File win/build.ps1
```

What it is today: the batch emulator (`--input`, `--frames`, shots, `--timing`, the self-tests) and the live view. The USB MIDI link is there, over TCP on 127.0.0.1: `--usb-midi-socket tcp:PORT` (a Unix socket's path is refused), and so is the unit's restart (`--restart`: the emulator starts itself again as a child, waits for it and ends with its exit code; the child dies if the waiting one is killed). Not in it yet: the live view's own USB MIDI link (`live_server.py --usb-midi` stops with a line that says so). `--usb-midi-port` (CoreMIDI) is macOS only.

The live view, with your own image:

```powershell
powershell -ExecutionPolicy Bypass -File win/live.ps1 -Ldr <your os.ldr> -Open
```

`win/live.ps1` builds `op1emu.exe` when there is none, runs `tools/live_server.py` and, with `-Open`, opens http://localhost:8020/ in the browser. `-Disk DIR` names a disk folder other than `disk/`, `-Port N` another port. Ctrl-C stops it. The page, its keys and its sound are the Mac's.

How it is built:

- The sources are compiled as they are, with `-fwrapv` as on every host. `win/win_compat.h` is included before each of them (`-include`), `win/include/` stands in for `<unistd.h>` and `<dirent.h>`, and `win/win_compat.c` holds the POSIX calls the sources use, over Win32 and the C runtime.
- No JIT: `core/bfin-fast.c` includes `core/bfin-jit.c` only on an ARM64 Mac, and `core/bfin-jit-none.c` elsewhere (the same names, never on). A Linux or x86-64 build can use the same file.
- `src/live.c` and `src/usbmidi.c` are in: they call the sockets through `src/sock.h` (Winsock here). `live.c`'s fork and `usbmidi.c`'s CoreMIDI part are compiled on the other hosts only.
- The restart cannot replace the process as `execv` does: the emulator starts itself again as a child (in a job object, so it dies with its parent), waits for it and ends with its exit code. A log that is open cannot be renamed, so the old logs are copied to their `-before-K` names instead; and before the child runs, the waiting process closes every file it holds, so the new run can rename and delete on the disk what the old one had open. A child here inherits every open file unless told otherwise, so the files are first marked as not to be handed down: the new run holds none of the old run's.

The live view with no `fork`:

- An emulator is one session. Started with `--live tcp:PORT`, it waits for the server's connection, shows the boot, and at `--live-fork-ms` runs on as the session, on the same connection, on the disk and in the folder it was started with (`--disk`, `--out`). Nothing is cloned or opened again.
- The server starts a second emulator with `--live-spare`: it boots unseen and then waits, frozen at the booted moment and using no processor time, for the one connection it will serve. The page's restart ends the session and connects to that spare, which runs on at once; the next spare boots behind it. A restart that comes before the spare has booted waits for it.
- Each emulator has its own copy of the disk in `out/live/s-N/` (N counts the starts). The copy is real bytes: 880 MB and about 2 s here, for a disk with a unit's samples. An ended session loses its copy of the disk; the newest two keep their logs and sound.
- A waiting spare ends by itself when the server is gone, as the booted emulator does on the other hosts (there it asks `getppid`, here it holds the parent's handle). A session ends when its connection does. (One that found its connection gone while writing ran on unseen, on every host: it stops now, as one that finds it gone while reading always did.)
- `win/live.ps1` starts a session at 8000 ms of the unit's time, not the server's 6000 (`-ForkMs`). The firmware works flat out for its first 7 s or so. With no JIT that stretch runs at about 0.6 of real time here, and a session started at 6000 showed it as two slow seconds after every restart.

What Windows needed, for whoever ports more:

- `long` and the C runtime's `off_t` are 32 bits. The compat header makes `off_t`, `lseek`, `stat` and `fstat` 64 bits (the eMMC image passes 4 GB).
- Files open in text mode by default, which writes `\r\n` for `\n`. A constructor sets binary mode for every file and for stdout and stderr, so the outputs are the Mac's bytes.
- The C runtime stops the program on arguments POSIX allows: `open` with a mode such as 0644 (only its read and write bits are passed on), `setvbuf` with `_IOLBF` and a size of 0 (the stream is left unbuffered instead).
- `rename` does not replace an existing file (the compat one does). A file that is open cannot be deleted or renamed: `--self-test msi` deletes its card's image at its end, so there the image is closed first (a line under `_WIN32` in `src/msi.c`); no boot or run below met it.
- A file has no holes unless it is marked sparse. The eMMC image (`.emmc.img`) is written many GiB in with nothing before: the first tape recording made a file of 14.5 GB, and the unit stood still while it grew. Marked sparse, the same recording takes 1.5 MB. `src/msi.c` opens the image itself for `--msi` and marks it the same way: a note recorded under `--msi raw` left an image of 14.5 GB in length and 1.4 MB on the disk.
- There is no `/dev/null` and no `/tmp`. Every compat call that takes a path (`open`, `fopen`, `stat`, `opendir`, `mkdir`, `rmdir`, `unlink`, `remove`, `rename`, `mkdtemp` and the restart's copy of a log) reads `/dev/null` as `NUL` and `/tmp` as the user's temporary folder, as Git for Windows' shell does, so a path under `/tmp` is one place for all of them. The self-tests msi, parity and wbuf write their log to `/dev/null`, and msi makes its card's folder under `/tmp`.
- There is no `SIGHUP`, and `signal()` refuses a number it does not know: Ctrl-Break (`SIGBREAK`) stands in, so `--frame-every` removes its file on it as it does on a hangup elsewhere. `setenv` is `_putenv_s` underneath, and `mkdtemp` is the compat file's.
- `Sleep` and a socket wait's timeout move in steps of 15.6 ms unless the program asks for finer ones. The live view asks for 1 ms (`timeBeginPeriod`): it keeps pace with the clock in waits of a millisecond or two.
- `WSAPoll` returns at once when it is given no socket, where `poll` waits out its timeout: `sock_wait` sleeps then.
- A connection to a port nobody listens on fails only after about 2 s, not at once: the server gives each try a quarter of a second.
- Git for Windows checks text files out with CRLF unless told otherwise: `.gitattributes` keeps LF, for the shell scripts and the input scripts.
- NTFS is case-insensitive, as APFS is by default.

Checked on Windows 11, x86-64 (a Ryzen 9 9950X3D), clang 19.1.5, Python 3.13, Node 24, in the emulator only:

- `--self-test mult`, `slots`, `fast` and `cplb` pass.
- A boot of the OS 1.7.3 image with open-field's second loader and eight packs, on a copy of a unit's disk, reaches the tape screen ("8 pack(s) run, 0 left out").
- Four runs side by side with `input/modes.txt`, each on its own `--disk` and `--out`, wrote the same `boot.log`, shots and last frame, byte for byte. The same run with the build before the live view and with this one: the same three, byte for byte.
- Speed with the block engine alone: about 300 M instructions a second while booting, 120 to 140 M a second over a run (44 s of the unit's time in 35 s).
- The USB MIDI link on `tcp:PORT`: the unit answers a MIDI identity request, and a second client is refused. The door's whole change through a client of our own (a pack sent and checked, the unit's restart, the new start checked), about ten times: every restart came back on the same port 6 to 7 s later, with the logs before kept. After a restart the new run holds one handle on each of its own files (before the mark above: two on its log, on the emulator's notes and on the eMMC image, one of each the old run's).
- A client that connects in the first seconds, before the unit's USB is set up, has its bytes dropped, as on every host (`src/usbmidi.c`): a client does well to wait for an answer to an identity request before it sends anything else. A connection that follows another client's leaving at once can be refused once; try again.
- The live view in a Chromium browser: the tape screen, keys by click, a knob by the wheel, restart, and the page's sound (44,100 frames a second reach it; a held synth note at -19 dBFS). Idle on the tape screen the unit keeps real time: speed 0.98 to 1.01, 60 frames a second, about 90 M instructions a second. While the tape plays it leaves every second frame out to keep real time. A held note being recorded onto the tape runs at 0.9 to 1.0, the second after the stop at 0.5 to 0.8.
- The page's restart: the new session's first frame came 7 to 22 ms after the click when the spare was booted. The spare is booted about 14 s after a restart (2 s the copy of the disk, the rest the boot to 8000 ms); a restart 1.5 s after another waited 12.5 s for it. A waiting spare took 0.000 s of processor time in 3 s.
- `tools/live_test.mjs` with five restarts: every check passes but the two that need a tape with sound (the playing tape sounds, the mixer's meters move). The disk had no export of the tapes' audio (`tools/make_tapes.py`), so its tapes play silence. A note recorded onto the tape in the emulator does play back (-10 dBFS).
- The server stopped with Ctrl-C: it and its two emulators were gone at once. The server killed: its session and its spare ended by themselves within a second, six times of six.
- `tools/page_test.mjs` was not run: it starts Chrome from its macOS path and plays a pack this disk does not have.

Not compared with a Mac's run yet. A disk whose `.emmc.img` holds a tape recording is not served well yet: Python's copy of a folder writes a sparse file's holes out (a 2 GiB file with 1 MiB of data took 2 GiB as a copy here, Python 3.13), so each emulator's copy of such a disk would take the image's whole length, 14.5 GB for the recording above. The server needs a copy that keeps the holes.

**Built on Windows again (2026-12-01):** main at `86a5080`, which brought Linux support, the eMMC at register level, `--frame-every` and `-fwrapv`, and with them the four sources that came after the first port (`src/parity.c`, `src/wbuf.c`, `src/msi.c`, `src/msi_sync.c`). It needed the compat lines above (`/dev/null` and `/tmp`, `SIGHUP`, `setenv`, `mkdtemp`), two lines under `_WIN32` in `src/msi.c`, and `-fwrapv` in `win/build.ps1`: built without it here, `--self-test rnd` gets 800 of its 584,000 cases wrong (`Rn.L = Ra (RND)` gives `0x8000` for Ra near `0x7fffffff`, 200 in each of the four engines it names), as clang does on the other hosts. On the machine above, with the same image and disk, in the emulator only:

- `--self-test mult`, `slots`, `cplb`, `rnd`, `fast`, `fast 1`, `parity`, `msi` and `wbuf` pass (rnd: 0 wrong; fast: 3,552,000 runs, 0 differ; parity, msi and wbuf: 76, 25 and 29 checks, 0 failed). msi leaves no folder behind.
- `input/modes.txt` to 17 s with `--frames 100` and `--audio-raw`, twice: the same `boot.log`, frames, shots, sound and last frame, byte for byte, and the same as the first port's build (`15f1247`). With `--frame-every 200`, with `--sec-nest` and with `--hazards`: those same bytes again, and no `frame-now.raw` left behind. With the disk, the output and the sound given under `/tmp`: the same bytes, all of it in the user's temporary folder, and `frame-now.raw` there while the run went.
- `--wbuf --timing unit` and `--msi raw` boot to the tape screen with the eight packs, and each gave the same bytes in two runs. Their results were not compared with a Mac's.
- `tools/live_test.mjs` with five restarts: as above, every check but the two that need tape audio. The server killed: no emulator left.
- The unit's restart, with `--restarted K` now right after the program's name: two restarts through the door with a client of our own (a pack sent each time, the new start checked), the logs before kept as `boot-before-1.log` and `boot-before-2.log`.

Not run on Windows: `--msi yaffs` (it needs a ROM capture), the other parity modes, `tools/restart_test.sh` (it waits for a Unix socket's file) and `tools/page_test.mjs`.

## Scripts and tools

| File | What is Mac-specific | What a port needs |
| --- | --- | --- |
| `live.sh` | Runs `/opt/homebrew/bin/python3.12` for `tools/make_disk.py` and `tools/sync_packs.py` when it is there, else `python3` from the `PATH`; uses `lsof` to see whether port 8020 is taken. | `python3` from the `PATH`; `ss -ltn` or `fuser` on Linux. On Windows `win/live.ps1` stands in for it (it makes no disk and syncs no packs). |
| `live.command` | A Finder double-click file. Uses `lsof -t` to stop a view already on 8020 and `open URL` to open the browser. It exists because macOS runs processes started from background tools in a lower priority band (the live view ran at half speed); started from Terminal it gets the fast cores. | Not needed elsewhere. `xdg-open` on Linux, `start` on Windows. |
| `iter.sh`, `tools/ctx.sh` | `/opt/homebrew/bin/python3.12`. `ctx.sh` also calls open-field's `tools/bfin_sweep.py` from the layout below. | `python3` from the `PATH`. |
| `run.sh` | Plain `cp -R`, `sleep`, `kill`; `mkdir -p out`, and a `shift` only when there is an argument (dash ended the script on an empty `shift`). | Portable: tried under bash and dash. |
| `tools/live_server.py` | Copies the disk with `cp -c -R` (an APFS clone) on macOS, and with GNU `cp -a --reflink=auto --sparse=always` elsewhere (holes kept); `shutil.copytree` only when that fails. Uses `start_new_session`, `os.killpg` and `asyncio`'s `add_signal_handler`. | Portable on Linux as is. On Windows it takes another way for each (a plain copy, no process group, `signal.signal`) and keeps a spare emulator in place of the fork (`SpareEmulator`, "Windows, native" below). `--ldr FILE` and `--disk DIR` name the image and the disk when the layout below is not yours. |
| `tools/page_test.mjs` | Starts Chrome from `/Applications/Google Chrome.app/Contents/MacOS/Google Chrome`; makes its profile in `/tmp`. | The Chrome or Chromium path of your system; `os.tmpdir()`. |
| `tools/usbmidi_door.mjs` | Imports `../../install-page/builder/door.mjs` (open-field's install page client). | The open-field layout below, on any OS. |
| `tools/make_disk.py`, `tools/sync_packs.py`, `tools/make_tapes.py` | Assume the open-field layout (`../unit/`, `../install-page/`, `../scripts/.venv/`). `make_tapes.py` needs numpy and soundfile; `frame_png.py` and `frames_png.py` need Pillow. | The same layout and packages on any OS. |
| README commands | Name `/opt/homebrew/bin/python3.12` and `../scripts/.venv/bin/python`. | Any Python 3.10+ with the packages above. |

## The folder layout the scripts expect

The scripts come from a checkout where this repository was `open-field/emulator/`, beside the owner's `unit/` folder (your firmware file, your disk copy, your ROM capture) and open-field's `install-page/` and `scripts/`. The easiest layout on any OS: clone open-field, put this repository in it as `emulator/`, and keep your own unit's files in `unit/` ([SETUP.md](../SETUP.md)). Making the paths configurable would help every port.

## Linux

`make` builds on Linux as it stands, with clang or gcc (`make CC=gcc`), on ARM64 and x86-64. This support comes from hooligan333's first build ("Linux, x86-64 with gcc" below): its changes, in the form below, are in the sources.

- **The Makefile** asks `uname -s`. On Linux: `-march=native`, `-fno-strict-aliasing -ffp-contract=off`, `-lm` after the sources, no profile. A gcc build also gets `-DTH_NO_MUSTTAIL` and `-flto=auto`. Every build, macOS too, has `-fwrapv`.
- **No JIT**: `core/bfin-jit-none.c` stands in for it, as on Windows.
- **The unit's restart** (`--restart`, `src/hle_dev.c`): `main` keeps `argc` and `argv`, and the restart calls `execv("/proc/self/exe", ...)`. On every host the new start gets `--restarted K` right after the program's name: it was put before the last argument, taken for the image's path, and with the options in another order (the disk's folder last) the second start read that folder as the image ("read: Is a directory"). `tools/restart_test.sh BIN LDR DISK OUT` restarts the unit twice through the door with the image not last.
- **The live view** (`src/live.c`): `clonefile` on macOS only; elsewhere a session copies the booted disk with `cp -a --reflink=auto --sparse=always`. `tools/live_server.py` copies the disk the same way. The booted emulator ends when its parent is no longer the process that started it (it kept that pid), not when its parent is 1: on Linux an orphan goes to the nearest subreaper, which need not be process 1.
- **`run.sh`** works under dash and makes `out/`; **`src/rom.c`**'s signed divides answer a divisor of -1 without dividing (below).

What was run, in the emulator only, on 2026-11-30: Ubuntu 24.04.5 in a container (podman's Fedora CoreOS VM, 5 virtual cores, 2 GiB) on an M1 Max, with gcc 13.3.0 and clang 18.1.3. ARM64 ran natively; x86-64 ran under Rosetta 2 inside the VM (the CPU shows as "VirtualApple"), so its speeds are not a real x86-64 machine's. The firmware: OS 1.7.3 with open-field's second loader; the disk: a copy of a unit's disk with 23 packs, mounted read-only.

- **Builds:** `make` and `make CC=gcc` on both, with no change to the sources: about 20 s (clang) and 40 s (gcc) on ARM64.
- **Self-tests:** `mult`, `cplb`, `slots` and `rnd` pass with every compiler on both CPUs. `fast` at its default passes on ARM64 with both compilers (3,552,000 runs, 0 differ, the Mac's counts; about 40 minutes there), and `fast 1` with both compilers on both CPUs (444,000 runs, 0 differ). Without `-fwrapv`, `rnd` fails: gcc 13.3 in RND12's subtract, clang 18 in RND ("Linux, x86-64 with gcc" below).
- **A batch boot** (`input/play.txt`, the tape playing, `--frames 100 --audio-raw`, 3 G instructions, 24 s of the unit's time), each build: `boot.log`, `stdout.txt`, the frames, the shots, the last frame and `audio.raw` are the Mac's byte for byte (Apple clang 17, macOS 15.7, the same disk and image). Only `emu.log`'s first line differs: it names the image's path. That includes rom.c's libm on glibc for this run; other runs can still meet a last-bit difference (H3 in [GAPS.md](GAPS.md)). About 19.5 s on ARM64; 33 to 35 s for x86-64 under Rosetta.
- **`--timing unit`**: the same boot on ARM64 (clang) runs clean to the instruction limit (50 s). Not compared with a Mac's.
- **The live view** (`tools/live_server.py`, then `node tools/live_test.mjs ws://localhost:8020/ws out/live-test 5 --fresh`): every check passes on ARM64 (clang) and on x86-64 (gcc), five restarts included, at a speed of 0.95 to 1.06. `live_test.mjs` needs Node 22 or later (Ubuntu 24.04's Node 18 has no `WebSocket`). The server killed: the booted emulator and its session ended within 3 s, also under a subreaper (`prctl(PR_SET_CHILD_SUBREAPER)`, as a `systemd --user` would be), where the earlier test of `getppid() == 1` left the booted emulator running.
- **`tools/restart_test.sh`** (two restarts through the door, the image not the last argument): PASS on ARM64 (clang), three starts; the build before the argument fix FAILS it (its second start ran no instruction). The same on macOS: PASS, and the build before fails with "read: Is a directory". Windows shares the code but was not run.
- **The unit's restart**: a run with `--usb-midi-socket`, `--restart 1`, `--kb-handler` and an input line that presses T1 at the confirm page; `node tools/usbmidi_door.mjs SOCKET restart`: the unit started again through `/proc/self/exe` on the same disk, its logs before kept as `boot-before-1.log`, and the door answered again 9.6 s after the request (ARM64, clang).
- **`tools/make_disk.py --dump`** with a copy of a unit's disk (ARM64): the disk was made (635 files, 11 packs), and `run.sh` booted it to "11 pack(s) run, 0 left out".
- **`run.sh`** with no argument under dash (Ubuntu's `/bin/sh`) and with arguments under bash, in a folder with no `out/`: both booted.
- **`--rom-call FILE 0402058c 80000000 ffffffff`** on x86-64 (524,288 zero bytes as FILE): rom.c answers `80000000`, with no trap. The three other signed divides at the same edge answer as ARM64 does.

Not tried on Linux: a real x86-64 machine, another distribution, `live.sh` (it uses `lsof`), `tools/page_test.mjs`, the USB MIDI link from the live view, `--msi`, `--wbuf`, `--sec-nest`, the parity modes, `--rom` (no ROM capture in the container) and a long soak.

## Linux, x86-64 with gcc

A first build, made on 2026-11-30 from `2a52ddd`: Linux Mint 21.3 (Ubuntu 22.04's packages: glibc 2.35, gcc 11.4 and gcc 12.3), a Ryzen 7 3700X. No clang was at hand, so the clang path is untried. What ran, ran in the emulator only, nothing on a unit; what was only compiled or only read says so. The source changes it needed are not in `2a52ddd`; they are in the sources now, in the form "Linux" above describes.

What it needed:

- **The JIT left out.** The `#include "bfin-jit.c"` at the end of `core/bfin-fast.c` goes under `#if defined(__aarch64__) && defined(__APPLE__)`, with the seven stubs of the table above for every other host. (`__aarch64__` alone would pull the JIT's file into an ARM64 Linux build, where its three macOS calls do not compile yet.)
- **The restart in `src/hle_dev.c`.** `<crt_externs.h>`, `<mach-o/dyld.h>`, `_NSGetArgv`, `_NSGetArgc` and `_NSGetExecutablePath` are macOS's: the fourth Mac-only piece of the short version. The build here keeps `argc` and `argv` in `main` and calls `execv("/proc/self/exe", ...)`. That compiles and links; no restart was run.
- **`src/live.c`.** `<sys/clonefile.h>` and the `clonefile()` call under `#ifdef __APPLE__`. The `cp -R` behind it is already there. Compiled only: the live view was not run.
- **The build line**, the Makefile's one command with gcc's flags (`SRC` as in the Makefile):

```bash
gcc -O3 -march=native -flto=auto -g -w -DTH_NO_MUSTTAIL -fwrapv -fno-strict-aliasing -ffp-contract=off -I core -I src -o op1emu $SRC -lm
```

`-fno-strict-aliasing` and `-ffp-contract=off` are precautions, not findings: guest memory is read through cast pointers (`core/emu_bus.h`), and gcc with `-march=native` may otherwise fuse a multiply and an add into one instruction. Every build here had both and none was made without them, so whether gcc needs them is not known.

**Build with `-fwrapv` under gcc.** GDB's decoder of `Rn.L = Ra - Rb (RND12)` (in `decode_dsp32alu_0`, `core/bfin-sim.c`) adds two signed 32-bit values and then tests the sum's sign for overflow. Without the flag that overflow is undefined in C, and gcc folds part of the test away where Rb is `0x80000000` (the code then adds the constant `0x7fffffff`). Tried with a test program of our own: 17,020 edge cases of the five rounding forms (RND12 and RND20, add and subtract; RND), alone and in a multi-issue instruction, through each engine. "Differs" means: from what every build with `-fwrapv` gives (for `0x7fffffff - 0x80000000`: `7fff`, V set). The hardware's answer was not checked.

- gcc 11.4 at `-O3` without the flag: the block engine's handlers differ for Rb = `0x80000000` and Ra from `0x77fff801` to `0x7fffffff` (18 of the 17,020). The decoded cache and the plain decoder do not. At `-O2` nothing differs.
- gcc 12.3 without the flag, at `-O2` and at `-O3`: all three engines differ, for Ra from `0x7ffff801` to `0x7fffffff` (6 of the 17,020). `./op1emu --exec-test c405 400a deadbeef 7fffffff 80000000` prints `R0=dead0000` there; a build with the flag prints `R0=dead7fff`.
- The documented self-tests do not show it: `--self-test fast` compares the engines of one build from random states, which do not land on `0x80000000`. The gcc 11.4 `-O3` build without the flag prints `0 differ`, and its boot of 2 G instructions is the same byte for byte. The gcc 12.3 `-O2` build without the flag prints `0 differ` in `--self-test fast 1` too, its engines being wrong alike; it was not booted.
- With `-fwrapv`, every build and engine gave the same answers in all 17,020 cases. Whether clang needs the flag is not known: it was not tried.
- **Since then (2026-11-30): clang needs it too, and the Makefile has it on every host.** `--self-test rnd` (in `src/selftest.c`) runs the five forms at these edges through the four engines (plain, decoded cache, block engine, JIT where it builds; elsewhere the block engine twice) against a model written in unsigned arithmetic, which follows GDB's code. Without `-fwrapv`, Apple clang 17 at `-O3` (the Mac's own build until then) and clang 18 on Linux give `Rn.L = Ra (RND)` wrong in every engine for Ra from `0x7fff8000` to `0x7fffffff`: `0x8000` with V clear, where the code means `0x7fff` with V set (`./op1emu --exec-test c40c c00a deadbeef 7fffffff` prints `R0=dead8000` there, `dead7fff` with the flag). gcc 13.3 on ARM64 without the flag gives RND12's subtract wrong for Rb `0x80000000` and Ra from `0x7ffff801` to `0x7fffffff`, as gcc 12.3 does above. With the flag every build gives 0 wrong.

What was checked:

- `--self-test mult`, `cplb`, `slots 2000` and `fast` pass with the counts `research/emulator.md` gives (7,372,800 cases; 10 of 10; 360,000 and 32,160; 3,552,000 runs, 0 differ). Part 2 of `slots` names four engines; with the stubs the fourth is the block engine again.
- A boot of the OS 1.7.3 image with open-field's second loader, on a stand-in disk (`tools/make_disk.py --invented`), where the base pack alone runs: every step of the boot, the tape screen, frames and sound. 12 G instructions with `input/keys.txt` end at the instruction limit.
- The three engines (the default, `--no-fast`, `--no-fast --no-dcache`) wrote the same `--checkpoint` stream, `boot.log`, `emu.log`, frames, shots, `--audio-raw` and disk files, byte for byte, with `input/meter-page.txt` and with a script that makes sound. (Each run from inside its own folder, with relative `--disk` and `--out` and with `--fixed-file-times`: the checkpoint's memory hash takes in the path.) So did gcc 11 at `-O2` and gcc 12 at `-O2`, against the build above, and six profile-guided builds on a third script (record to tape, then play). Two runs of one build are the same. All of this on the stand-in disk, on one machine.
- The tail calls: in the disassembly every threaded handler leaves by a jump or never returns, and the build runs with `ulimit -s 64`. Built at `-O1` with a sanitizer, the same sources overflow an 8 MiB stack in the block engine.
- Speed with the block engine alone, on a quiet machine: 114 M instructions a second on the write-up's bench (`--no-sport --input input/meter-page.txt --max 2200000000`, the invented disk); profile-guided 127 M with gcc 11 and 130 to 131 M with gcc 12; `--no-fast` 55 M, `--no-fast --no-dcache` 48 M. With a desktop in use the first figure was 101 to 105 M. In batch runs with sound (not the live view), on the stand-in disk, the build above kept 1.47 of real time idle, 1.01 with an empty tape playing and 0.60 while recording, at 60 frames a second. A disk with more packs asks more.
- File names: a boot with `-v` on ext4 logged one failed open, for a file the stand-in disk lacks, and none that failed by letter case. That is the stand-in disk with the base pack only; failed `stat` and `access` calls are not logged.

Notes on the tables above, from this build:

- **`run.sh`** (fixed since) under dash, which is `/bin/sh` on Debian and Ubuntu: a `shift` with nothing to shift ends the script, so `./run.sh` with no argument stops there (bash goes on). And nothing makes `out/`: in a fresh clone the copy of the disk and the redirections fail. That is not a Linux matter by the look of the script, but it was seen on Linux only. `S=${1:-30}; [ $# -gt 0 ] && shift; mkdir -p out` mends both (tried under dash and bash).
- **`tools/live_server.py`** (fixed since): GNU `cp` has no `-c`, so every start takes the `shutil.copytree` fallback, and that writes a sparse file's holes out: a disk whose `.emmc.img` holds tape audio is copied at its whole length. `cp -a --reflink=auto --sparse=always`, as `tools/audio_ab/runner.py` has it, keeps the holes. (Tried with `cp` and Python; the live view itself was not run.)
- **A `disk` that is a symbolic link** is copied as a link by GNU `cp -R disk out/disk`: with an absolute link the run then writes into the one disk, and a relative link no longer leads anywhere from `out/`. `cp -R disk/. out/disk` copies the folder either way (GNU cp; not tried with macOS's).
- **`src/rom.c` on x86-64** (fixed since: the guard below is in the sources). The signed divides (`r_sdiv`, `r_smod`, `r_sdivmod`, `r_sdiv64`) test for a divisor of 0; `INT_MIN / -1` is the other case C leaves undefined, and x86-64 ends the process on it (SIGFPE). `./op1emu --rom-call FILE 0402058c 80000000 ffffffff` dies in rom.c's stand-in (tried with 524,288 zero bytes as FILE), and `--rom-compare`'s edge cases hold that input (not run: no ROM capture). A build without a guard booted 1 G instructions without meeting it. ARM64's divide gives the dividend back and does not trap (by the instruction's definition; not run here), so a guard for the divisor -1 (quotient `0 - n`, remainder 0) keeps the Mac's answer. The builds here have it.
- **`src/live.c`** (fixed since: the pid kept at the start): the waiting emulator ended when `getppid()` was 1. On Linux an orphan goes to the nearest subreaper among its ancestors (a `systemd --user`, for what a desktop session started), which need not be process 1. From a terminal on this machine it was 1. The parent's pid kept at the start and compared with `getppid()` would do on every host. (By reading and a test program; the live view was not run.)

Not done: the live view, the unit's restart (`--restart`), the USB MIDI link, `--rom` and `--rom-compare` (no ROM capture at hand), a unit's own disk, packs beyond the base, any comparison with a Mac's run or with a unit, clang, ARM64. All of it is from one machine.

## How to check a port

Run the self-tests and compare a batch run with a Mac's:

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
./op1emu --self-test jit 100000
```

(the last only where the JIT builds), and the rounding forms at their overflow edges, which the random states of `fast` do not reach:

```bash
./op1emu --self-test rnd
```

Then boot your firmware with the same disk and input script on the port and on a Mac (`run.sh 300 --frames 100 --input input/meter-page.txt`) and compare `out/boot.log`, `out/frames/` and `out/shots/`. Without `--rtc` and with the same disk the runs should match byte for byte, except where rom.c's libm differs (H3 in [GAPS.md](GAPS.md)); run with `--rom` to rule that out.

`--self-test rnd` holds the known answers of "Linux, x86-64 with gcc" above, through every engine: `./op1emu --exec-test c405 400a deadbeef 7fffffff 80000000` (`R0=dead7fff`) and `./op1emu --exec-test c40c c00a deadbeef 7fffffff` (`R0=dead7fff`) try one case each in the plain decoder only. A build without `-fwrapv` can pass both and still differ in the block engine (gcc 11.4 at `-O3`).
