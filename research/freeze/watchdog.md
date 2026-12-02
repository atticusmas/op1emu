# The development watchdog pack

`watchdog` is the open-field pack that recorded the OP-1 Field freezes from 2026-11-28 to 2026-12-01. It arms the chip's hardware watchdog, so a frozen unit resets itself, and it leaves a record that the next start reads and logs: where the core stood, what ran last, and whether memory still answered. This page describes its design, how its records were read, and its versions in brief.

Condensed from open-field research reports (private notes of atticusmas); firmware listings left out.

**It is a development tool, not a listed pack.** It is not on the install page and is not meant for everyday use. It is far over the size budget of a normal pack (about 92 KB of room in the 25 and 26 builds), it hooks the firmware's interrupt, tick and scheduler paths, and it writes system registers when armed.

**A public build: [atticusmas/open-field-watchdog](https://github.com/atticusmas/open-field-watchdog)** (watchdog 27). It is 24c with every experiment-only step taken out, and it writes no CPLB word, so it is safe beside a base with the fix. It is a debugging aid, not a fix.

> **WARNING: builds 25a and 26e undo the CPLB fix when disarmed.** These builds mark data CPLBs 7 to 10 as I/O device space while armed, and write the stock words (`0x0001009D`, `0x0008109D`) back when disarmed. With a base that carries the fix (https://github.com/LaP0573/open-field/pull/127), they find the pages already changed (`held ours already`), and then their disarming puts the stock words back: `DISARMED 1: DCPLB 7 … 1009d now, 1009d wanted: PUT BACK`. Seen on the unit on 2026-12-01. **The device pages are then open to speculative reads again until the next restart, and the freeze can come back.** Do not use 25a, 25b, 25c, 2406 or 26e with the fixed base. Use 24c or 26c (no CPLB step). See [cplb-fix.md](cplb-fix.md).

## The design

### Arming

The owner arms it from the pack's page (HW WATCHDOG on). The pack then:

- starts the chip's hardware watchdog and kicks it from the 1 ms core tick. If the tick stops, the watchdog expires.
- routes the expiry to the core as an **NMI** first: the expiry is a fault of the event controller (SEC); the fault's trigger output feeds the trigger unit (TRU), whose target 18 is the core's NMI. Registers written: TRU0_SSR18 (`0x20001048`) = 37, the TRU on (`0x200017f4`), the fault's delay before the reset (`0x20004020`, first 1 ms, from build 24 100 ms), the fault control (`0x20004010`) = `0x2061`. Disarming writes all of them back.
- sets the reset code's NOMEMINIT bit (RCU_BCODE bit 4), so the boot ROM does not clear L1 at the watchdog's reset.
- clears SEQSTAT bit 19 (NSPECABT). This proved useless as a witness: on this chip the bit reads 1 again within seconds of ordinary running.

A **self-test** (SELF TEST on the page) starves the watchdog on purpose. The next start must say `SELF-TEST PASSED` and count one NMI. It proved the whole road on the unit on 2026-11-30, and read the chip's ID word (`0x20048000` = `0x2280A0CB`: silicon 1.1).

### Breadcrumbs in main memory

Every millisecond the tick writes a 32-byte line into a ring of 64 in a kept stretch of DDR (`0x84f81040..0x84f8181f`) and FLUSHes it, so the line reaches DDR even if the core then dies. Other marks, all kept lines with a FLUSH:

- **every system interrupt** goes through the pack's wrapper: the source, entered and returned, the counts, how many handlers were under way at the end (the firmware lets handlers nest);
- **every task restore** by the scheduler: the task, the address it returns to, the loop registers of its frame, and whether it got past the loads of the loop registers;
- **exceptions and NMIs**: the core's vectors 3 and 2 go through the pack, which writes a kept line and goes on into the firmware's entry with every register unchanged;
- from build 14, a **bus probe**: a padded system register read (the load on a multiple of 8 with three NOPs after, as ADI's anomaly 19000058 asks) every tick and behind every eMMC handler, with a stage word before and after. It showed system registers still answered at the end;
- from build 22, the **core's performance monitor**: two counters read and cleared every tick, sixteen event pairs in turn, the last 64 ms kept over the reset.

The next start copies the kept stretch into `last.bin` in the pack's folder and logs the summary.

### The NMI record in L1

Up to build 21 the NMI routine ran from DDR. If the road to DDR is what died, that routine never runs, so "no NMI line" said nothing. Build 24 fixed this:

- **Code in L1.** L1 instruction memory is full. But the pack had already put a jump at the start of each of the firmware's three silent stop routines, so the bytes behind those jumps are run by nothing. That gave 64 bytes (20 + 24 + 20) at three places, enough for a routine that stores ten registers. The pack writes it at the first arming, after checking each place against a sum, and reads it back. The NMI vector then points at it.
- **A record in L1 that survives the reset.** The bootloader lays down all of L1 data banks A and B again, so nothing there survives (build 21's L1 marks were lost this way). Both images' L1 scratch records end at `0x11b01f00`; the firmware keeps a restart note for the bootloader at `0x11b01f00` and the rest of the last 256 bytes are unused. The record goes at `0x11b01f40`, a mark at `0x11b01f80`, and from 24c the stage words of the tick, the interrupts and the restore at `0x11b01fa0..`. Proven on the unit: the record lived through the watchdog's reset.
- **What it stores:** SEQSTAT, RETN, RETI, RETX, RETS, both loop counters and bottoms, USP. Then, still in the NMI, the main-memory part runs: it writes a word to DDR and reads it back. Its **stage** (0, 1 or 2) says whether main memory answered.

The next start says one of three ways: an NMI taken and a read broken off (way 1; not usable on this chip, as the bit lies), an NMI taken with no read under way (way 2), or no NMI at all (way 3). Every real freeze was way 2 with **stage 0**: the core alive, taking an NMI and running L1 code, but DDR never answering.

### What the records looked like

Every freeze record from 2026-11-30 22:14 on had the same shape. A frozen run of the A/B on 2026-12-01, in the log of the start after:

```
NMI TAKEN, SEQSTAT 80400, RETN 85259e5e, RETI 8525a4a0, RETS 11a08a74
main memory stage 0; L1 STAGES restore 1, last event 10
110,812 system interrupts, every one returned, the last source 72 (eMMC)
```

How it was read:

- **Place the pack.** The loader's lines give the address where each pack was put. RETN minus the watchdog's place is an offset into its own code; the pack's own build gives the symbol. RETN was always `wd_tick + 0xbc`, the tick's FLUSH of its breadcrumb line. RETI was `wd_switch + 0x58`, the first FLUSH in the restore mark, which the tick had interrupted. So the core had stopped at a FLUSH before the tick came, and the tick stopped at its own FLUSH.
- **Stage 0**: the NMI's own DDR write never completed.
- **Last event 10, last interrupt the eMMC's**: the eMMC interrupt was always the last system interrupt, and it had returned. That made it look like the cause for two days. It was the most frequent interrupt, not the trigger.
- **`last.bin`** was fetched and decoded on a computer to read the 64 ms of breadcrumbs and monitor counts. They looked ordinary up to the last millisecond: no build-up.
- Build 26c added **cache-tag snapshots**: the tick read the tag of its breadcrumb line in both ways through L1's extended access mode, into L1, before its stores and before its FLUSH. In a hang the line was valid with no fill pending, and its contents were complete in DDR after the reset. Data still moved; what never finished was any instruction that waits for completion. That pointed to one unanswered transaction, the shape of [mechanism.md](mechanism.md).

Caution: the next start's report came at about 6.7 s and was often lost from the log file by the ring's lap ([late-logs.md](late-logs.md)). From 24b the line that says whether the L1 record survived is repeated about 22 s into the start; 26c's tag lines were not, and were lost in all three frozen A/B runs.

### Safety

- Every firmware place the pack changes is held to a checksum by the loader; a wrong one leaves the pack out.
- Nothing is hooked until the first frame's report is done (5 s, or 15 s after a reset). Every vector and handler slot is taken only if it holds the firmware's known value.
- Build 7 hung at the start on the unit: it read its places in L1 code as data, which faults on this chip unless a bit of the data memory control is set. Build 8 reads no L1 code; the emulator got the same rule (`L1CODE_FAULT`).
- Build 22's register reads used a latch file: before a step's first try the pack writes "tried", and "proven" once the unit lives on. A start that finds "tried" but not "proven" leaves that step out for good.
- The CPLB step (25a, 26e) follows the Programming Reference: interrupts off, SSYNC, ENCPLB off, CSYNC, the writes, CSYNC, ENCPLB on, CSYNC, SSYNC. A page is found by its start address and changed only from the firmware's word.

## The versions in brief

| Builds | Date | What they added or tested | What the unit said |
| --- | --- | --- | --- |
| 1 to 5 | to 11-28 | Breadcrumbs without a flush | Build 5 saw the tick alive and a display handler stuck on its first SSYNC |
| 6 | 11-28 | Every breadcrumb FLUSHed to DDR | From here every freeze shows "the tick dead" |
| 7, 8 | 11-28 | Interrupt marks; 7 read L1 code as data | 7 hung at the start; 8 fixed it |
| 9, 10 | 11-28 | The record; 10 resets after a late wake instead of switching off | 9's 150-line report was lost from the log |
| 11 to 13 | 11-28 | Counts of eMMC returns into live loops; 13 an SSYNC at every interrupt entry | 13 froze at 1.3 min: not pending stores |
| 14 | 11-28 | The bus probe | System registers answered to the end |
| 15 to 20 | 11-30 | Exception, NMI, nesting and restore marks; 16 a loop-register fix; 17 the expiry as NMI; 18 predictor off in handlers; 19, 20 split 17 | 16 froze inside a task restore; 17's self-test passed (silicon 1.1, so 18 moot); a clean 57 min under 17 was chance |
| 21 | 11-30 | Stage words in L1 | Lost: the bootloader lays L1 A and B again |
| 22, 23 | 11-30 | Performance monitor ring; DMC, CGU, SCB, RCU read once | Counts ordinary to the end |
| 24, 24b, 24c | 11-30 | NMI routine in L1 code, record in L1 scratch; 100 ms to the reset; short log lines | First record: NMI taken, stage 0. ADI follow-up 1 |
| 2401, 2402 | 11-30 | Branch predictor off, globally or in handlers | Costs measured in the emulator only |
| 25a | 12-01 | DCPLB 7 to 10 as I/O device space while armed | 3 runs, 96 min, clean; 24c froze 3 of 3 |
| 25b, 25c | 12-01 | SPI2 status witness; L2 write-through | 25b froze (MMRE never set); 25c not needed |
| 2500, 2405, 2406 | 12-01 | Layout controls for 25a | Rate fell over the night; not decisive |
| 26a, 26c, 26d, 26e | 12-01 | 26a layout test; 26c cache-tag snapshots; 26d probes after death; 26e = 26c + CPLB step | A/B 26c vs 26e: 3 freezes vs 0 ([ab-test.md](ab-test.md)) |

The A/B of 26c against 26e is what settled the cause; the fix now lives in the base ([cplb-fix.md](cplb-fix.md)), and the watchdog is no longer needed for it.

## What the emulator could and could not show

Every build ran in op1emu before the unit, with a reset model and the chip's rule on reading L1 code. The emulator proved the pack's own code: arming, the NMI road as read from the manuals, the record, the next start's lines, the CPLB writes and their restore (0 CPLB faults in 30-minute soaks). It could not show the freeze itself, speculation, the trigger unit or the real performance counters: those came only from the unit. See [emulator-model.md](emulator-model.md).
