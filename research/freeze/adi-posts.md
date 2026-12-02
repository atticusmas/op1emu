# The question to ADI, and its two follow-ups

This is the question about the freeze that was posted on Analog Devices' EngineerZone forum for the BF70x (https://ez.analog.com/dsp/blackfin-processors/bf70x), with the two follow-ups posted under it. The question went up on 2026-11-30. Follow-up 1 came the same evening, after the first hang record from an NMI routine in L1. Follow-up 2 came on 2026-12-01, after a night of tests that pointed at the device CPLBs. The posts were written to name neither the owner, the unit nor the device's maker, and they are kept that way here. They were posted as HTML; this is the same text as markdown, lightly condensed where noted.

Condensed from open-field research reports (private notes of atticusmas); firmware listings left out.

## Where they stand

- **ADI has not confirmed anything yet.** No answer that settles the question had come at the time of writing.
- The question (post 1) was written before the cause was known. Its reading (a fill or victim buffer state that never resolves) was wrong. Later work showed a speculative read into a device page that is never answered: see [mechanism.md](mechanism.md) and [cplb-fix.md](cplb-fix.md).
- Follow-up 1 added the first record from an NMI routine that runs only from L1. It showed the core alive and the road to DDR dead. Its wording "DDR did not answer" was later refined: data transfers to DDR still moved; what never completed was any instruction that waits for completion (follow-up 2).
- Follow-up 2 asks the question that matters now: does the BF707 have the behaviour of SC58x anomaly 20000018? Its "suggestive, not conclusive" result was later confirmed on the unit by an interleaved A/B (no-fix 3 freezes in 11.5 min, fix 0 in 95.0 min, p = 0.0013): see [ab-test.md](ab-test.md).

For bus roles the posts say "bus controller", "initiator" and "target".

---

## Post 1: the question (2026-11-30)

**Title:** BF707 rev 1.1: silent core hang after interrupt return into a store/load-heavy hardware loop. CSYNC or FLUSH cures it, NOP does not

We are chasing a whole-core hang on an ADSP-BF707 and would like to know whether it matches a known silicon behaviour or anomaly. We have a reliable workaround but no explanation, and we would rather not rely on a cure we do not understand.

**Part and setup**

- ADSP-BF707, silicon revision 1.1 (the ID word at 0x20048000 reads 0x2280A0CB). Core clock about 400 MHz.
- An audio product. The firmware is FreeRTOS-based; its code and data run from DDR. The data cache is on in write-back mode for DDR.
- The eMMC host (MSI0) does DMA and raises its interrupt about 95 to 165 times a second, all the time.
- We add our own DSP code to the audio task: a hand-written Blackfin+ loop with a hardware loop (about 128 iterations a call). Its filter state is a 140-byte work block on the task's stack, in cached DDR. Each iteration loads, updates and stores back about 9 state words, mostly in the slots of multi-issue instructions. A store and a load of a word in the same 32-byte line are often only 2 to 4 instructions apart.

**Symptom**

- The whole core stops. No exception: SEQSTAT shows no cause, no handler is active. The RTOS tick never runs again.
- The watchdog is routed to NMI through the TRU and the SEC, and a self-test proved that route. Even so, the NMI handler leaves no trace after a hang. The NMI handler runs from DDR, so we cannot tell "no NMI was taken" from "the NMI handler's fetch or stores never completed".
- In 7 of 10 recorded hangs, the last event is the MSI interrupt returning (RTI) into our loop, with the hardware loop live. The core stops within about 30 µs, and certainly within 1 ms. In the other 3, the core ran on for up to about 160,000 cycles and stopped in the next context switch.
- The core performance monitor (sampled every 1 ms, kept across the reset) looks ordinary up to the last millisecond. DMC0 is not congested.
- Rate: within seconds to about 14 minutes, usually within 3. The same algorithm compiled from C (state kept in registers) ran for hours with no hang.

**Experiments** (one unit, about 30 minutes each; condensed)

| Change to the loop's function | Result |
|---|---|
| None | hang in nearly every run (15+ runs) |
| `NOP` exactly where CSYNC cures | hang, about 1 min |
| No hardware loop and no circular addressing | hang, 1.5 and 4.5 min |
| No MAC, or no saturating shift, or no shift paired with a store | hang, 2 to 5 min each |
| Interrupts masked around the loop | hang, 2.3 min |
| SSYNC at the entry of every system interrupt handler | hang, 1.3 min |
| `CSYNC` or `SSYNC` after the loop and its final stores | clean, more than 210 min over 7 runs |
| `CSYNC` as the last instruction before RTS | clean, 20 + 33 min |
| `SSYNC` at the start of the function only | clean, 37 min |
| No sync, but 7 times a call a store plus `FLUSH` of one DDR line | clean, 33 + 31 min |

Any CSYNC, SSYNC or even a FLUSH between the end of one loop and the next call cures it. A NOP does not. A sync at interrupt level does not either.

**A second observation, possibly related.** Compiled C code took a data CPLB miss at address 0x5. RETX pointed at the last instruction of an outer hardware loop. The value 5 is what a pointer register held three instructions before it became a valid address. So it looks like a load on the squashed path after a misprediction at a loop bottom, whose exception was delivered. If a squashed load can raise its exception, can one whose stale address falls in device space start a read that never ends? That would look like our hang.

Other facts: SYSCFG 0x376, BP_CFG 0x02778001, IVG11 self-nested. SEQSTAT reads 0x80000 (NSPECABT set) at every start.

**Questions**

1. Is there a known anomaly, or an undocumented fill/victim or store buffer state on Blackfin+, that can deadlock the core's memory pipeline when an interrupt returns into such a loop?
2. Does ADI recommend a CSYNC or SSYNC after such loops, for code that runs alongside DMA interrupts?
3. Does the CCES compiler apply a workaround for this? Is there a silicon-revision setting for 1.1 that changes the code?
4. What exactly does the 19000058 family cover? Could a core-side access reach a similar state? Should an NMI always end such a hang?
5. Can a load on a mispredicted path deliver its DCPLB exception on Blackfin+? Is there a BF70x counterpart of 05000245 and 05000426?
6. Is FLUSH a synchronizing instruction on Blackfin+, in the sense that no speculative load is issued past it?
7. Is NSPECABT expected to read 1 after every reset?
8. Is anomaly 19000054 fully fixed on revision 1.1, including for an RTI into a hardware loop?

---

## Follow-up 1: a first hang record from an NMI routine that runs in L1 only (2026-11-30, evening)

We changed our watchdog so that the NMI's first instructions run from L1 instruction memory and write only to L1 data memory, at an address our boot images do not load. The system reset follows 100 ms after the NMI. One record of a real hang:

1. **The NMI was taken.** Our L1 routine stored SEQSTAT, RETI, RETX, RETS, both loop counters and bottoms, and USP. The words survived the watchdog's reset (RCU_BCODE.NOMEMINIT set). Earlier hangs left no NMI trace only because the earlier NMI code needed DDR.
2. **DDR did not answer the NMI path.** After the L1 routine, the NMI entry runs an SSYNC and then a routine in DDR. That routine never ran. In a self-test minutes earlier the same path completed.
3. **Where the core stood.** Inside the 1 ms core timer handler, which had interrupted our DSP loop with the hardware loop live (LC0 = 80 of about 128). The handler's first DDR store and its FLUSH completed. About 20 instructions later (a FLUSH of another DDR line, 8 loads, 8 stores into a third line, a FLUSH of that line) it never came back.
4. **Before that.** The last system interrupt was the MSI's. It returned about 64,000 cycles (160 µs) before the timer interrupt, into C code of the same DSP function. Every system interrupt returned. No exception.
5. **NSPECABT was set at the NMI, but we do not trust it.** We clear it at arming; it reads 1 again within three seconds of ordinary running, with no NMI. In the self-test it was set at an NMI that interrupted a MAC with no memory access.
6. The performance monitor's last milliseconds look ordinary; DMC0_STAT is idle.

So the core itself is alive: it takes an NMI and runs L1 code. What no longer completes is an access that leaves the core towards DDR, for at least 100 ms.

**Questions**

1. Can the core's access path to DDR get into a state where a line fill, a victim write-back or a FLUSH never completes, so that even an NMI handler's SSYNC waits for ever? Is there a status register readable from L1 that would show which stage waits?
2. Is an interrupt taken while a fill or victim write-back is in flight a known way into such a state?
3. Why would one CSYNC, SSYNC or FLUSH per call prevent this, when a NOP does not?
4. Is NSPECABT expected to be set by ordinary interrupts on silicon 1.1?

---

## Follow-up 2: device regions marked I/O device space (2026-12-01)

**Title line:** More hang records, and a suggestive (not yet conclusive) result from marking three device regions as I/O device space. Does ADSP-BF707 silicon 1.1 have the behaviour of SC58x anomaly 20000018?

**The data CPLBs our firmware sets up** cover three device regions as ordinary memory, the same layout the boot ROM uses:

- `0x70000000`, 4 KB: SMC bank 0. `DCPLB_DATA = 0x0001009D` (CPROPS 0, not cacheable).
- `0x40000000` and `0x44000000`, 64 MB each: the SPI2 memory-mapped window. `0x0008109D` (CPROPS 1, write-back cacheable). SPI2 runs in register mode (`MMSE = 0`).
- `0x38000000`, 4 KB: OTP. `0x0001009D`.

**The test.** Same software, input and watchdog setup. One build, while the watchdog is armed, rewrites those four data CPLBs with CPROPS = 4 (I/O device space): `0x0001409D` and `0x0008409D`. The write follows the Programming Reference: ENCPLB cleared, CSYNC, the writes, CSYNC, ENCPLB set, SSYNC. Our software makes no access of its own to these regions.

- Without the change: 6 hangs in about 196 minutes.
- With the change: no hang in about 110 minutes, inside the same period.
- The rate also dropped through the night for every build, so we treat this as suggestive (by chance about 0.04 to 0.07). An interleaved A/B is planned.
- The DSP code's cost was the same (about 15,550 cycles per call). The change does not cure by changing timing.

**All seven hang records have the same shape:** the NMI taken, the L1 routine ran. RETN points at a `FLUSH` of a DDR line in our timer handler; RETI at the first `FLUSH` in the context-switch code the timer interrupted (4 of the 5 valid records). So the core had already stopped at a `FLUSH` before the timer came. The NMI path's later DDR code never ran. The last system interrupt was the MSI's, and it had returned. DMC0_STAT idle; the DMC PHY status words never changed.

**Cache-tag snapshots.** One build reads the tag of the timer handler's own line every tick, in both ways, through the L1 data memory's extended access mode, into L1 (1.84 million ticks without fault). In the hang: just before the fatal `FLUSH` the line was valid with no fill pending; after the reset its contents were complete in DDR. But neither `FLUSH` retired. Data still moved after the stop; no instruction that waits for completion finished. That looks like one outstanding transaction never answered, blocking later synchronising accesses.

**Our reading.** A wrong-path load reaches one of those regions through a register holding a data value, and is never answered. A Q31 value between 0.4375 and 0.5625 is an address in `0x38000000..0x47FFFFFF`. In a cycle model of our own, one piece of software made two wrong-path loads into the SPI2 window during an interrupt flush. A CSYNC per call cures and a NOP does not; after a CSYNC a load is not fetched speculatively (Programming Reference 7-29). This is what SC58x anomaly 20000018 ("Speculative Read Accesses May Lead to System Hang") describes, naming SMC and memory-mapped SPI2 among the regions. The BF70x list has no such entry, and the BF707's SMPUs cover only L2 and DMC, so the CPLB is the only control we have.

**Questions**

1. Does ADSP-BF707 silicon 1.1 have the behaviour of SC58x anomaly 20000018: can a speculative read or line fill to SMC bank 0, the SPI2 window with `MMSE = 0`, or OTP be left without a response, so that later `FLUSH` or SSYNC never complete?
2. Which of the three regions can do it? Is I/O device space in the data CPLBs the recommended workaround on the BF70x, or is there a better one (leaving them out of the CPLBs, or `SMC_B0CTL.RDYABTEN`)?
3. A build polled `SPI_STAT.MMRE` every 1 ms and never saw it set (last poll 75 ms before a hang). Would an unanswered speculative read of the SPI2 window set MMRE at all?
4. Do the instruction CPLBs need the same care? Ours also cover the SPI2 window as cacheable.
5. Is there a register readable from L1 in the NMI routine that would show an outstanding, unanswered transaction on the core's system port, and its address?
