# Why a start's log file begins late

With many packs installed, an OP-1 Field start's log file in `logs/` no longer begins at about 0.9 s. It begins 5 to 12 s in, halfway through a line, and the loader's lines and the first lines of every pack are missing. This page says why, what it means for anyone reading freeze logs, and the fix offered upstream. Found and measured on 2026-12-01, in the emulator and in the unit's saved logs.

Condensed from open-field research reports (private notes of atticusmas); firmware listings left out.

## The cause

- The firmware keeps its log in a **64 KiB ring** in memory (16-bit read and write indices).
- Its **background worker** (BgWorker, priority 1, the task that does file jobs) writes the ring into `logs/` only when it wakes and finds **no other job waiting**.
- At every start its queue holds the loads of the eight drum kits (about 0.4 s each) and then about 2 s more of work. So the start's **first write comes about 10 s in** (10.29 to 10.33 s in every emulator run, whatever the amount logged).
- The ring has **no overflow check**. When more than 64 KiB is logged before that first write, the write index laps the read index. The first write then holds only (bytes logged) mod 65,536. Whole laps are lost, the loader's lines first.
- The log file itself is opened at the mount, every start. Only the writes come late.
- The worker is not starved of CPU: the idle task had 40 to 50 % from 5.5 s on. It is busy with its own queue.

The unit's set grew past the budget:

| Set | Logged in the first 10 s | First file |
| --- | ---: | --- |
| 11 packs (2026-11-23) | about 31 KB | kept |
| 24 packs (2026-11-28) | about 49 KB | kept |
| 27 packs (2026-12-01, 05:33) | 64,100 B | kept, by 1.4 KB |
| 30 packs with the watchdog pack | about 79 KB | lapped |

In one emulator run of the 30-pack set, 79,268 bytes were logged before the first write at 10.33 s. The write held 13,667 bytes (79,268 mod 65,536 = 13,732; the small difference is lines the emulator formats itself). Of the 79 KB: the base's own lines 35 KB, the loader 22 KB, packs' lines 17 KB (the watchdog pack's start report alone 4.9 KB), the firmware's own 5 KB. No single pack floods; it is the volume of the whole start.

## How it was found

1. **The saved logs.** A good start's first file begins at 0.90 s (power-on) or 2.0 s (a restart). Bad ones begin mid-line at 5.6 to 11.7 s. They began on 2026-11-28 with a watchdog build that printed 150 lines at its first frame, then came and went as packs were added.
2. **The code**, read with open-field's tools from the file system's write upward: the disk log's object (handle, ring, indices), its flush (writes read to write, rotates a file at 512 KiB written), and the worker's loop, which calls the flush only from its "queue empty" branch. The addresses are in the atlas (`os/log.md`).
3. **The emulator reproduces it.** With the unit's timing model, the unit's 30-pack set gives a first file that begins at 5.69 s halfway through a line, as on the unit. Without the timing model the drum loads end early and the file begins at 0.23 s.
4. **A trace build** printed every write into `logs/` with its time and task. Holding the base's own lines back past 12 s kept the whole head: the file began at 0.39 s with the loader's `loader: done: 30 pack(s) run, 0 left out`.

Ruled out: file rotation (it happens at 512 KiB, unchanged), the log folder filling (about 2 GB free at every start).

## What it means for reading freeze logs

- **A start's first seconds may be missing from its log file.** Anything a pack logs in its first frame (about 4 to 7 s in) can fall into the lost lap. This cost the freeze hunt real data: the watchdog pack's report of the start before (its "THE START BEFORE" lines and cache-tag snapshots at about 6.7 s) was lost in all three frozen runs of the A/B on 2026-12-01 ([ab-test.md](ab-test.md)).
- **A live log sink does not help for the first frame.** A pack that adds a sink with the firmware's `log_add_sink` gets only lines logged after it is added. zprobe adds its sink in its own first frame (6.80 s in that start). Cards are called in file-name order, so `watchdog`'s report came before `zprobe`'s sink was on. The two losses had near-equal times by coincidence.
- **So report important lines late, or twice.** A record of the start before should be logged again later in the start (15 to 25 s in), as the watchdog builds from 24b on do with their survival line.
- **A file that begins mid-line is lapped, not corrupt.** The start itself is fine. Count the bytes from the file's first line to 10 s: under about 56 KB leaves a margin.

## The fix upstream

**https://github.com/LaP0573/open-field/pull/125**, "base: keep a start's first log lines when many packs are installed" (open at the time of writing).

- A new base unit takes over `op1f_log` and the base's own log lines. Each line is formatted with the firmware's own formatter.
- While the ring holds under 40 KiB unwritten, a line goes to the firmware's logger at once, as before. Otherwise it is held, in order, in a 64 KiB buffer.
- From the frame function, held lines go out oldest first while the ring has room, at most 16 a frame. One line then says how many were held.
- It reads the disk log's object (handle and ring places); no place of the firmware is changed. If the object does not look right, nothing is held.
- The loader's and the firmware's own lines are not held. Their order relative to held lines changes; nothing is lost. Lines held when the unit switches off in the first ~10 s are not written.

Tested in the emulator only, with the unit's timing model: three boots in a row with the unit's 30 packs, each start's file began at 0.39 s with the loader's `done` line, and 221 to 246 lines (about 22 KB) were held until about 10.6 s. With the released base 51 all three began mid-line. A 30-minute QA soak in three segments passed with late audio blocks and heap figures matching the base before. **Not yet run on a unit.**

The PR also offers an alternative: copy the ring's unwritten part at the base's first frame (about 4 s, still all in the ring) and offer it as a file of its own when the first write shows a lap.

Until a base with the fix is installed, pack authors can help by logging less before about 12 s. Our own packs' lines (9.8 KB) were not enough on their own; the base's share is the large one.
