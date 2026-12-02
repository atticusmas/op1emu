# The freeze: outside sources

This page lists the outside sources used to explain the OP-1 Field's whole-unit freeze: ADI's anomaly lists, ADI's reference manuals, ADI's own tool scripts, EngineerZone threads and an old Blackfin Linux bug. For each it says what it settles. The search was made on 2026-11-30, before the cause was proven on the unit; the frame here is the settled story of 2026-12-01 (mechanism.md).

Condensed from open-field research reports (private notes of atticusmas); firmware listings left out.

See also: mechanism.md, cplb-fix.md, adi-posts.md, ../../docs/FREEZE-ADVISORY.md.

## In one paragraph

No ADI document describes this freeze on the BF70x. But ADI says, for a sister part, that a speculative read to memory that cannot answer stalls the whole system for ever. On the SHARC+ ADSP-SC58x that is anomaly 20000018, and ADI's own tools still configure SC58x and SC57x boards to avoid it. The unit's data CPLBs left four device pages open to such reads. ADI's remedy on the Blackfin+ core is the CPLB property *I/O device space*, which is never read speculatively. That change cured the freeze on the unit (ab-test.md).

## ADI anomaly lists

| Source | What it says | What it settles |
| --- | --- | --- |
| [ADSP-SC58x / ADSP-2158x anomaly list](https://www.analog.com/media/en/dsp-documentation/integrated-circuit-anomalies/ADSP-2158x_ADSP-SC58x-SHARC-Anomaly.pdf), **20000018**, "Speculative Read Accesses May Lead to System Hang" | After a change of program flow (an interrupt, conditional code), an aborted read's pre-fetch still goes out. A speculative read to inaccessible or uninitialized memory hangs the core. Sensitive targets: DMC, SMC, and SPI2's memory-mapped window, which must be in memory-mapped mode (MMSE) to answer. Listed for SC58x silicon 0.1 only (rev D of the list, Oct 2018; [PCN copy](https://www-cce.cldnet.analog.com/media/en/PCN/ADI_PCN_19_0030_Rev_-_ADSP-2158x_ADSP-SC58x-SHARC-Anomaly_D.pdf)) | **The freeze's shape.** On the unit SPI2 runs in register mode and its window had a valid, cacheable CPLB. Not listed for BF70x |
| Same list, **20000083**, "Speculatively Executed Pre-Modify DM Reads Can Cause Processor Malfunction" | A stale register value is forwarded to a speculatively run pre-modify read at a flush point (a branch, a loop end, an interrupt), so the read goes outside its region | The shape of the lanes fault: a data CPLB miss at address 5, a pointer register's value before its adds, at a hardware loop's end |
| ADSP-BF70x anomaly list, rev H (all 23 entries) | Nothing on speculative reads, hardware loops, the loop buffer, FLUSH or syncs. **19000058**: a non-speculative system register read can pend for ever around a change of flow, ended only by an NMI; root cause in the pre-fetch unit. **19000054**: self-nested interrupts with the predictor on (silicon 1.0 only) | No entry fits directly. 19000058 shows this core does have unending reads tied to a change of flow. Its padding rule (8-byte aligned register reads) was followed in every diagnostic build |
| [ADSP-BF54x anomaly list](https://www.analog.com/media/en/dsp-documentation/integrated-circuit-anomalies/adsp-bf542-bf544-bf547-bf548-bf549-anomaly.pdf), **05000220**, **05000416**, **05000245**, **05000426** | 05000220: a write-back held off by DMA, and a read of the other memory level never completes. 05000416: speculative reads in a hardware loop after a change of flow hit an async FIFO; two instructions of padding stop it. 05000245 / 05000426: false hardware errors from speculative fetches | The classic Blackfin had the wrong-path family as listed anomalies. 05000220 was tested as a hypothesis and is out (writes completed in the records) |
| [ADSP-BF60x anomaly list](https://www.analog.com/media/en/dsp-documentation/integrated-circuit-anomalies/ADSP-BF60x-anomaly.pdf), **16000017** (search snippet) | "Speculative Fetches Can Cause Undesired External FIFO Operations" | The same family on BF60x. Full text not read |
| [SC57x anomaly list](https://wcm-cce.cldnet.analog.com/media/en/dsp-documentation/integrated-circuit-anomalies/ADSP-SC570_571_572_573_ADSP-21571_573-Silicon-Anomaly-List.pdf) | Not read | Whether 20000018 is listed there, and for which revisions |

## ADI's tools and code

| Source | What it says | What it settles |
| --- | --- | --- |
| [CCES 2.2.0 release notes](https://download.analog.com/tools/CrossCoreEmbeddedStudio/Releases/Release_2.2.0/CrossCoreEmbeddedStudio_2.2.0_Release_Notes.pdf), §2.4.1 | The workaround for 20000018: preloads "disable speculative accesses to unused DMC and SMC memory using the SMPU", and put SPI2 into memory-mapped mode "where SPI memory is not set up". The BF707 init code in the same release has no such change (§2.4.2) | Names an un-mapped SPI2 window as a hang source on the sister part. Nothing like it was done for BF70x |
| [ADI's openocd, `tcl/board/adspsc5xx_ezbrd.tcl`](https://github.com/analogdevicesinc/openocd/blob/HEAD/tcl/board/adspsc5xx_ezbrd.tcl) | "This will avoid the possibility of an infinite stall in the system due to a speculative access to a disabled or uninitialized memory. This is also part of the workaround for silicon anomaly 20000018." Applied to SC589, SC573 and SC59x | ADI treats this as a general hazard, not only an erratum of one silicon revision |
| [ADI's SHARC+ startup code in sam-audio-starter](https://github.com/analogdevicesinc/sam-audio-starter/blob/HEAD/SHARC0/startup_ldf/app_startup.s) | Return prediction is turned off because "a speculative access to an invalid address can cause a hardware error" | On the sister core ADI treats wrong-path accesses through stale registers as real |
| [ADI system-level docs, SMPU](https://github.com/analogdevicesinc/system-level/blob/HEAD/docs/products/adsp/smpu.rst), with the BF70x HRM chapter 5 | The BF70x has only two SMPUs, for L2 and DMC. None covers SPI2, SMC or OTP | On the BF707 the SMPU route of the workaround is not available for those regions. The CPLB is the only control |

## ADI's reference manuals

| Source | What it says | What it settles |
| --- | --- | --- |
| Blackfin+ Processor Programming Reference (PRM), 7-27 to 7-31 and Table 7-2 | Loads run ahead of branches. A cancelled load's CPLB miss "will be suppressed". After a CSYNC "the load is not speculatively fetched". Reads of **I/O device space** and memory-mapped registers are never speculative. CPROPS (bits 14:12 of DCPLB_DATA) = 4 selects I/O device space | **The fix:** DCPLBs 7 to 10 to CPROPS 4. Also why a sync in a pack's routine helped. The lanes fault contradicts the "suppressed" sentence |
| ADSP-BF70x Hardware Reference (HRM) 29-23, 29-26 | `SPI_STAT.MMRE` is set when the memory-mapped window is read while memory mapping is off. The memory-mapped hardware "assumes that SPI memory is always able to respond" | A sticky witness for reads into SPI2's window. The HRM implies an error response; the unit hung |
| HRM chapter 10 (SMC) | With ready enabled and its abort off, "there is no upper limit to how many wait states" | A read of SMC bank 0 can wait for ever |
| HRM 36-12, Table 36-15 | The boot ROM sets up CPLBs for `0x40000000`, `0x40010000` and `0x70000000` with the same properties | TE's CPLB table looks like the boot ROM's layout carried into the application (inferred) |
| ADSP-BF706/707 data sheet rev D, Figure 3 | `0x38000000` OTP, `0x40000000..0x47FFFFFF` SPI2 memory, `0x70000000` SMC bank 0, DDR 256 MB | Names what stands behind each CPLB |

## EngineerZone

| Thread | What it is | What it settles |
| --- | --- | --- |
| [CPLB enhancements in Blackfin+ core](https://ez.analog.com/dsp/blackfin-processors/bf70x/w/documents/893/cplb-enhancements-in-blackfin-core) | ADI's note introducing the I/O device space property (from its search snippet) | ADI's intended use for device regions. Full page not read |
| [BF707 memory error and FPGA connection](https://ez.analog.com/dsp/blackfin-processors/f/q-a/100048/bf707-memory-error-and-fpga-connection) | Title only | Possibly an SMC read case. Not read |
| [Incorrect DDR writing](https://ez.analog.com/dsp/blackfin-processors/bf70x/f/q-a/12838/incorrect-ddr-writing) | Title only | Not read |
| [The BF70x forum](https://ez.analog.com/dsp/blackfin-processors/bf70x) | Where the question about this freeze was posted (adi-posts.md) | ADI has not confirmed |

## The old Blackfin Linux bugs

**Linux-Blackfin bug 6014** (and the related **5412**), on the BF537 and BF527: a silent stall at a load or a sync next to a data-cache invalidate of a DMA buffer, done inside the interrupt handler. It looked close, because the freeze records ended on the eMMC's interrupt and the firmware's eMMC driver does cache maintenance of its DMA buffer. It does not carry over: the eMMC handler does no cache work, and the driver's write-back and drop run on the main thread, never in the handler (mechanism.md, section 7).

## What was looked for and not found

Any BF70x, BF60x or SC5xx report of a hang cured by a sync after a DSP loop; any DMC lock-up erratum for BF70x (19000051 is the PHY's DLL at a clock change); any Blackfin+ fill or victim buffer deadlock erratum; RTOS port notes for BF70x about syncs; U-Boot or Linux ports for BF70x (Linux-Blackfin ended before it).

## Not yet read

None is needed for the fix: the SC57x list (is 20000018 there, for which revisions), the BF60x list (16000017's text), CCES's "Silicon Anomaly Tools Support" for BF70x silicon 1.1 (does any workaround pad loops or branches), and the EngineerZone "CPLB enhancements" page in full.
