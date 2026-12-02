# Variable index (OS 1.7.3+0)

Every firmware data address the atlas knows, in address order: 588 addresses (variables, tables, objects, strings, registers). Each row: the address, its name, its type and range, what it is, who writes and reads it, how it was found, how sure, the source, and the atlas files that describe it ("In"). Code addresses are in [functions.md](functions.md). At the end, the 1009 other addresses the topic files mention without an index row. Index: [README.md](README.md).

- Data regions: L1 data A `0x11800000..`, L1 data B `0x11900000..0x11908000`, L1 scratch `0x11b00000..0x11b02000`, L2 `0x08000000..0x0803ffff`, data and bss `0x84000000..0x84d262a0`, system registers `0x2000xxxx`, core registers `0x1fc0xxxx` ([memory-map.md](memory-map.md)).
- Rows from hasis's private repository say `hasis field-packs (private)` in their Source.

| Address | Name | Type, units, range | What it is | Written / read by | How found | Conf. | Source | In |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `0x04023daa` | ctype classification table (ROM) | u16[257], from EOF | Dinkumware's character classes: 0x01 hex digit, 0x02 upper, 0x04 space, 0x08 punctuation, 0x10 lower, 0x20 digit, 0x40 CR FF HT NL VT, 0x80 other control | read by the number parser (`0x8c04181a`, bit 5) | call sites | read | emulator/src/rom.c | [rom](rom.md) |
| `0x04023fbc` | float constant (ROM) | float bits | taken as +Inf (GUESS) | the classification at `0x8c064bce` | call site | inferred | emulator/src/rom.c | [rom](rom.md) |
| `0x04023fc4` | float constant (ROM) | float bits | taken as a quiet NaN (GUESS) | `0x8c064bce` | call site | inferred | emulator/src/rom.c | [rom](rom.md) |
| `0x04023fcc` | float constant (ROM) | float bits | taken as a signalling NaN (GUESS) | `0x8c064bce` | call site | inferred | emulator/src/rom.c | [rom](rom.md) |
| `0x04023fe6` | tolower table (ROM) | u16[257] | - | `0x8fcc6648` | call site | read | emulator/src/rom.c | [rom](rom.md) |
| `0x040241ea` | toupper table (ROM) | u16[257] | by elimination | - | elimination | inferred | emulator/src/rom.c | [rom](rom.md) |
| `0x08002000` | L2 data | 1,140 + 12 bytes (records 1-2) | the image's initialised data in L2 | - | LDR | read | emulator/tools/ldr.py | [memory-map](memory-map.md) |
| `0x08011480` | L2 bss | 125,824 bytes zero fill | uninitialised data in L2 (holds the RTC's struct tm `0x08014440`, request 0x33's answer `0x0801b120`, the frame pointer `0x0801b804`) | - | LDR | read | emulator/tools/ldr.py | [memory-map](memory-map.md) |
| `0x08013b7c` | logger sink slots | [ourpacks] 4 fn pointers (L2) — [hasis] 4 function pointers | [ourpacks] The logger's sinks — [hasis] The logger's 4 sink slots; `0x8c053778` fills the first free one | [ourpacks] log_add_sink writes; vlog reads — [hasis] zprobe registers its sink | hasis: read | read | op1f-packs/zsolo/zsolo.cpp; hasis field-packs (private) packs/zprobe/zprobe_pack.cpp | [log](log.md), [memory-map](memory-map.md) |
| `0x08014440` | the RTC's struct tm | struct tm (L2) | the time read from the RTC; 13:52:02 24/11/2026 at the capture | the RTC code | capture | proven | emulator/src/devices.c; research/emulator.md | [devices](devices.md), [memory-map](memory-map.md), [tape](tape.md) |
| `0x08014f84` | TE's USB function driver's state | pointer (0x15c bytes) | +4 audio data in, +8 MIDI data in, +0x148/+0x14c the MIDI IN requests, +0x150 the next one, +0x158 the event handler | made at device event 2 (`0x8c091778`) | read; the emulator: `0x80055b20` | seen | | [midi-usb](midi-usb.md) |
| `0x080152b4` | disk lock handle | handle (L2) | The disk path's lock (yaffs) | take `0x8c04fdc4` / give `0x8c050090` | read (emulator test) | read | op1f-packs/tests/zcap_emulator/hle_cap.c | [files](files.md), [memory-map](memory-map.md) |
| `0x08018778` | input on | u8 | While 0 the key thread's dispatch drops every record and every turn | read by `0x8c0b1d00`, `0x8c0b1bc0`; the writer was not read | read 2026-11-30 | read | research/reports/2026-11-30/emulator-gaps-closed.md | [keys-input](keys-input.md) |
| `0x0801877c` | encoder click pending flags | u8 or word [4] | One pending flag per knob's click | (A_CLICK_PENDING; no pack here) | hasis: read | taken | hasis field-packs (private) common/addrs.h | [keys-input](keys-input.md), [memory-map](memory-map.md) |
| `0x080187dc` | SeqThread's semaphore | handle | A counting semaphore (1000) made by `0x8c0b5504`; its handle is also kept at `0x11902da0`, where the audio side gives it every block | taken in `0x8c0b5478` | read 2026-11-30 | read | research/reports/2026-11-30/emulator-gaps-closed.md | [keys-input](keys-input.md) |
| `0x0801b094` | the synth's list mode | u32: 0 effects, 1 LFOs, 2 sounds, 3 engines | What the open preset browser is for; the pick handler `0x8c0d5e78` jumps on it (table `0x84013a04`) | the four list openers; the pick handler | read | read | research/reports/2026-11-27/hide-engines.md | [ui-screens](ui-screens.md) |
| `0x0801b110` | A timer | - | `0x0801b110` +8 / +0xc compared with 3000 (ms) through `0x8fca8374` | - | read; inferred "3 seconds since USB connect" | read | research/knowledge/firmware-facts.md | [tape](tape.md) |
| `0x0801b120` | request 0x33's answer / Its answer | bytes (L2) | at **`0x0801b120`** (L2): byte 4 a status (must be 0), byte 5 a current in 10 mA steps (× 10 = mA) | kb_request (0x33) from `UsbControl.cpp` | read | read | research/emulator.md; research/knowledge/firmware-facts.md | [devices](devices.md), [keys-input](keys-input.md), [tape](tape.md) |
| `0x0801b240` | stage profiler table A | 12 × 44-byte records (start, delta, max at +16, min, sum as lo/hi pairs, count) | CYCLES records the audio block function keeps around its stages: 0 the block, 2 main-bus stage, 3 instrument stage, 6 record stage, 7 tape block driver, 9-10 tape mix | written by the audio block function; read (max cleared) by fx train's measure | Faust's code | taken | `third-party/LaP0573_open-field-packs/fx train/build_h_fx.cpp` | [audio](audio.md), [memory-map](memory-map.md), [methods](methods.md) |
| `0x0801b240` (record 10) | the master's effect stage (stock profiler) | cycles a block | On OS 1.7.3 record 10 follows the master's effect: 1.35 k off, 29 k with a TE effect, 79-87 k with mother and beignet riding train on the master (2026-11-26; not "a stage of the tape mix" as the 1.7.0 reading says) | the audio block function; train's `fx stage a:` line reads it | the unit's logs against the `fx:` line's master state | proven | research/performance/README.md | [audio](audio.md), [contradictions](contradictions.md) |
| `0x0801b450` | stage profiler table B | 4 × 44 bytes | The synth stage's records: 0 voice loop, 2 engine render, 3 after it; counts only blocks with a voice rendered | as above | Faust's code; unit logs | taken | `third-party/LaP0573_open-field-packs/fx train/build_h_fx.cpp` | [audio](audio.md), [memory-map](memory-map.md), [methods](methods.md) |
| `0x0801b804` | the frame being drawn / frame word / frame buffer pointer | u16 * (L2) | [emulator] pointer to the frame the display thread draws into — [ourpacks] The frame buffer being drawn — [openfield-base] the frame being drawn: 480 columns of 256 RGB565 pixels, the column of x = 479 first, 224 rows shown (y 0..223) — [hasis] The frame buffer about to be shown: 480 columns of 256 rows RGB565 (216 rows shown), pixel index y + ((479 - x) << 8). TE redraws its whole frame every frame — [ff] `*(u16**)0x0801b804` 480 × 256 RGB565, pixel index `y + ((479 − x) << 8)`, 216 rows shown — [ff] `*(u16**)0x0801b804` = `0x8c000000` | [emulator] display thread; packs — [ourpacks] the display thread; zprobe / zsolo / zcap read — [openfield-base] the display thread; the base's paint — [hasis] markers, miditracks, lanes, zprobe (shots), the gfx commit (T_COMMIT/T_FBLOAD load it) | [emulator] read; used; [openfield-base] open-field's paint source (helper report); [hasis] proven (markers' shots, zprobe); [ff] ff status: Taken (markers); [ff] ff status: Proved in the emulator; the start screen drew there | proven | emulator/src/emu.h; emulator/src/hle.c; op1f-packs/zsolo/zsolo.cpp; op1f-packs/zcap/zcap.cpp; `module/build_r6b_paint.cpp`; hasis field-packs (private) packs/markers/markers_pack.cpp, packs/lanes/lanes_pack.cpp, common/addrs.h; research/knowledge/firmware-facts.md | [display](display.md), [memory-map](memory-map.md), [open-field](open-field.md) |
| `0x0801c608` | IDLE TCB | FreeRTOS TCB | the idle task's record in L2: priority 0, stack from `0x0801c678`, number 6; it logs the minute's RTC line | FreeRTOS | capture: name at +52 | proven | `unit/capture/2026-11-24-run2/memory/l2.bin` | [memory-map](memory-map.md), [threads](threads.md) |
| `0x0801c678` | IDLE stack | 8 KiB | the idle task's stack, right after its TCB, up to `0x0801e678` | FreeRTOS | capture | proven | `unit/capture/2026-11-24-run2/memory/l2.bin` | [threads](threads.md) |
| `0x0801e678` | Tmr Svc TCB | FreeRTOS TCB | the timer task's record in L2: priority 15, number 7 | FreeRTOS | capture | proven | `unit/capture/2026-11-24-run2/memory/l2.bin` | [memory-map](memory-map.md), [threads](threads.md) |
| `0x0801e6e8` | Tmr Svc stack | - | the timer task's stack base | FreeRTOS | capture | proven | `unit/capture/2026-11-24-run2/memory/l2.bin` | [threads](threads.md) |
| `0x080226ec` | the OS heap's state pointer | u32 (L2) | Points at dlmalloc's state of the firmware's own heap; `0x080226f0` a byte, set once it is made | the firmware; read by the base's measure and our census | the base's source | read + seen | `module/build_r2_measure.cpp`; `scratchpad train4/emu/heapwalk.py` | [memory-map](memory-map.md) |
| `0x0802327e` | tape db dirty | u8 | Not 0 while stock has not written the tape's document after a set | stock's tape db; read by 8 tracks' frame work | Faust's code | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_l3_maps.cpp` | [tape](tape.md) |
| `0x08023284` | the catalog document | jsoncpp value | `content/op1_factory.json` as read (with the base's rows); written back only when dirty | `0x8d4f11b4` and the catalog lookups | read | read | research/reports/2026-11-27/hide-engines.md | [ui-screens](ui-screens.md), [files](files.md) |
| `0x0802346c` | the engine list's vector | std::vector of 52-byte rows; begin +4, end +8 | Made by `0x8d4f7c34` at every shift + T1; its static guard `0x0802345c` | `0x8d4f7c34`; the browser while open | read | read | research/reports/2026-11-27/hide-engines.md | [ui-screens](ui-screens.md) |
| `0x080235dc` | synth slot records / synth effect slot records | [faust-interfaces] 8 × 52 bytes — [openfield-base] 8 records of 52 bytes; a record holds its sound's JSON document 8 bytes in — [hasis] 8 x 52 bytes | [faust-interfaces] Per slot: +0 table of virtuals (+0x10 apply, +0x14 LFO apply), +4 slot number, +8 the JSON document — [openfield-base] A synth slot's record (handed to the pick, the fx_active setter, the params setter) — [hasis] Each synth slot's record; the sound's document (json) at +8 | [faust-interfaces] the firmware; fx train, lfo read the document — [openfield-base] the firmware; the base reads by address — [hasis] snowtrain, fx train (fx_type, fx_params, fx_active into the document) | [faust-interfaces] Faust's code; [openfield-base] open-field's code; [hasis] fx train ran it on the unit | taken | `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp`, `third-party/LaP0573_open-field-packs/fx train/build_r4c_patch.cpp`, `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp`; `module/build_r6d_effects.cpp:167,192`; hasis field-packs (private) packs/snowtrain/snowtrain_pack.cpp, README.md | [audio](audio.md), [files](files.md), [memory-map](memory-map.md) |
| `0x0802377c` | drum slot records / drum effect slot records | [faust-interfaces] 8 × 52 bytes — [openfield-base] 8 records of 52 bytes — [hasis] 8 x 52 bytes | [faust-interfaces] The same for the drum — [hasis] The drum side's records, document at +8 | [faust-interfaces] as above — [hasis] snowtrain, fx train | [faust-interfaces] Faust's code; [openfield-base] open-field's code; [hasis] fx train | taken | `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp`, `third-party/LaP0573_open-field-packs/fx train/build_r4c_patch.cpp`; `module/build_r6d_effects.cpp:193`; hasis field-packs (private) packs/snowtrain/snowtrain_pack.cpp | [audio](audio.md), [files](files.md), [memory-map](memory-map.md) |
| `0x08023a7c` | the synth's factory sound count | u32 | The scan's count after `content/synth_presets` (the total less this = the owner's sounds) | `0x8d4fd914` | read | read | research/reports/2026-11-27/hide-engines.md | [ui-screens](ui-screens.md) |
| `0x08023a98` | the synth's sound folders | std::vector of 52-byte folder rows | The sound list's folders from `content/synth_presets` and `user/synth_presets` (user_patch_db.cpp, `0x8d4fd914`); `0x8d4fd070` answers it; the drum's is `0x08023ab0` | the sound list (`0x8c0d5de4`), the engine list's sampler rows | read | read | research/reports/2026-11-27/hide-engines.md | [ui-screens](ui-screens.md) |
| `0x08024ce8` | synth envelopes / play mode | 8 × 32 bytes (L2) | per synth slot; the word at +16's top 4 bits ≠ 0 = mono play mode | read by garden | garden's code | taken | `third-party/seajaysec_garden-op1f/garden.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x080266e8` | nitro static struct | words; 0..2 move, 4 and 5 constants | Nitro's inner process state (its envelope follower) | nitro's process; fx train swaps words 0..2 per instance | Faust's code | taken | `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x080267ac` | tremolo keep | 11 words | The struct the tremolo LFO's page draws from (its apply and note-on write it) | tremolo LFO; lfo swaps it per LFO | Faust's code | taken | `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x08026818` | midi LFO keep | 2 words | Four half-words the voices' direct volume reads | midi LFO | Faust's code | taken | `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x08026a14` | value LFO shared oscillator | 3 words | The oscillator all voices share in the FREE form; the value kind's fx-side call advances it | value LFO | Faust's code | taken | `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x08026ac4` | velocity LFO keep | 1 word | A byte for the page | velocity LFO | Faust's code | taken | `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x0802be08` | octave table | [ourpacks] int[8] (L2) — [hasis] int [8], -4..4 | [ourpacks] The octave by key slot `[0x11904704] & 7` (deck clamps ±4) — [hasis] The keyboard octave of each synth slot; note = key + 53 + 12 x octave[slot] | [ourpacks] deck reads — [hasis] written by `0x8f009318`; read by cherd, lanes, miditracks | [ourpacks] taken; [hasis] hasis: read | taken | op1f-packs/deck/deck.cpp; hasis field-packs (private) common/addrs.h | [keys-input](keys-input.md), [memory-map](memory-map.md), [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0x0802be58` | cents ratio table | u32[2400], filled at the start (in L2); index 1200 is the ratio 1; index 1200+c the ratio of c cents (c -1200..1199). The base multiplies (a*b)>>31 then <<1, so the ratios are fixed point with 1.0 = 2^30 (inferred from the arithmetic) | The firmware's table of pitch ratios by cents | read by the base's op1f_seq_pitch (upper half, 0..1199 cents) | open-field's code | taken | `module/build_r6_seq.cpp:158,963` | [memory-map](memory-map.md) |
| `0x0802fea8` | GUI host / LFO page's instrument | [faust-interfaces] u32: 0 synth, else drum — [openfield-base] u32: 0 the synth | [faust-interfaces] What the GUI's host getter returns; the param-name function picks its arrays by it — [openfield-base] The instrument the LFO pages name | [faust-interfaces] GUI — [openfield-base] read by the base's knob names | [faust-interfaces] Faust's code; [openfield-base] open-field's code | taken | `third-party/LaP0573_open-field-packs/fx train/build_r5_lfopage.cpp`; `module/build_r6d_effects.cpp:198` | [memory-map](memory-map.md), [ui-screens](ui-screens.md) |
| `0x0803f000` | L2 top page | 4,096 bytes (record 4) | a stored 4 KiB record at the top of the CPLB-covered 256 KiB of L2 | - | LDR | read | emulator/tools/ldr.py | [memory-map](memory-map.md) |
| `0x11802f24` | pxCurrentTCB / FreeRTOS v10.0.0 | TCB * (L1 A) | [emulator] FreeRTOS's running task — [ourpacks] FreeRTOS's current task — [ff] pxCurrentTCB at `0x11802f24`; TCB name at +52; context's PC (RETI) at +0xac, RETS +0xa8, FP +0x18 | [emulator] the scheduler; read by the restore `0x8c04f1ac` — [ourpacks] zcap reads to tag records | ff status: Read + proved in the emulator; the port's restore code `0x8c04f1ac..0x8c04f29a` | proven | emulator/src/hle.c; op1f-packs/zcap/zcap.cpp; research/knowledge/firmware-facts.md | [memory-map](memory-map.md), [open-field](open-field.md), [threads](threads.md) |
| `0x11802f4c` | uxSchedulerSuspended | u32 (L1 A) | FreeRTOS: non-zero while the scheduler is suspended | vTaskDelay's assert | read | read | research/emulator.md "Timing" | [threads](threads.md) |
| `0x11802fe8` | "tmp/" | text | the temporary folder name | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x11802ff4` | Log verbosity | - | `[0x11802ff4]` (word): log calls of `rtc.cpp` and `UsbControl.cpp` are skipped when it is below 3; tape_snapshots' undo and redo cores (`0x8fc22bb4`, `0x8fc22c14`) log `Cannot undo` / `Cannot redo` only when it is 2 or more, and the main loop tests it against 4 at its start (stretch 2's read, 2026-11-27) | - | read (`CC = R0 < 3` before the log call, twice); inferred to be the global log level | read | research/knowledge/firmware-facts.md | [log](log.md), [tape](tape.md) |
| `0x11900388` | USB MIDI receive buffer | 512 bytes | event 2 copies the endpoint's data here before the receive function | `0x8d4e5a82` | read | read | | [midi-usb](midi-usb.md) |
| `0x1190059f` | SeqThread's stop flag | u8 | Not 0 ends the loop `0x8c0b5478` | read there | read 2026-11-30 | read | research/reports/2026-11-30/emulator-gaps-closed.md | [keys-input](keys-input.md) |
| `0x119005a0` | SPORT0 send buffer | 2,048 bytes, Q31 x 8 slots x 64 frames | the codec's output block, refilled by the audio thread each block | audio thread; DMA `0x2007f000` | descriptor | seen | research/emulator.md; emulator/src/devices.c | [audio](audio.md), [memory-map](memory-map.md) |
| `0x119025a0` | input block | [hasis] 64 frames x 2 x i32 (Q31), interleaved — [thirdparty] 128 × i32 | [hasis] One block of the live input (mic, line in, USB), written by the input fill `0x8d504fe0` on the audio thread — [thirdparty] the input's audio block (64 stereo frames) | [hasis] recstart (level test), autotune (tuned in place) — [thirdparty] read by loopback | [hasis] hasis: read; used on the unit; [thirdparty] loopback | taken | hasis field-packs (private) packs/recstart/recstart_pack.cpp, packs/autotune/autotune_entries.s; `third-party/seajaysec_loopback-op1f/loopback.cpp` | [audio](audio.md), [devices](devices.md), [memory-map](memory-map.md) |
| `0x119027a0` | tape sum left / stereo sum L / master buffer, left / tape sum / master L | [research] 64 words (inferred) — [faust-interfaces] 64 × i32 / i32 block — [openfield-base] i32[64], Q1.31 — [hasis] 64 x i32 | [research] The tape mix's left sum in L1 data B — [faust-interfaces] The tape's left mix of a block The master's producer runs on it — [openfield-base] The unit's whole sum, left, before and after the master effect (the same buffer at both points) — [hasis] The left sum of the tape tracks of the block ("master bus" in addrs.h; "the tape's two sums", saturated, in snowtrain) | [research] the firmware's tape mix; 8 tracks adds tracks 5-8 (`build_b_play.cpp` 405-409) — [faust-interfaces] the resampler writes, the mixer filters in place; audio — [openfield-base] the base's master stages — [hasis] written by the tape read loop `0x11a07778`; snowtrain adds its trains' wet - dry | [research] 8 tracks' source; [faust-interfaces] Faust's code; [openfield-base] open-field's code; [hasis] hasis: read; tape train on the unit | taken | research/per-track-fx.md; `third-party/LaP0573_open-field-packs/8 tracks/build_b_play.cpp`, `third-party/LaP0573_open-field-packs/fx train/build_h_fx.cpp`; `module/build_r5_stages.cpp:117`; hasis field-packs (private) common/addrs.h, packs/snowtrain/snowtrain_pack.cpp | [audio](audio.md), [memory-map](memory-map.md), [tape](tape.md) |
| `0x119028a0` | tape sum right / stereo sum R / master buffer, right / tape sum / master R | [research] 64 words (inferred) — [faust-interfaces] 64 × i32 / i32 block — [openfield-base] i32[64], Q1.31 — [hasis] 64 x i32 | [research] The right sum — [faust-interfaces] The right mix as above — [openfield-base] The right one | [faust-interfaces] as above; audio — [openfield-base] the base's master stages | [research] 8 tracks' source; [faust-interfaces] Faust's code; [openfield-base] open-field's code; [hasis] as above | taken | research/per-track-fx.md; `third-party/LaP0573_open-field-packs/8 tracks/build_b_play.cpp`, `third-party/LaP0573_open-field-packs/fx train/build_h_fx.cpp`; `module/build_r5_stages.cpp:118`; hasis field-packs (private) common/addrs.h, packs/snowtrain/snowtrain_pack.cpp | [audio](audio.md), [memory-map](memory-map.md), [tape](tape.md) |
| `0x11902ba0` | instrument bus L / instrument buffer, left / synth bus L | [openfield-base] i32[64], Q1.31 (full scale -2^31..2^31-1) — [hasis] 64 x i32 Q31 — [thirdparty] 2 × 64 × i32 (L at +0, R at +0x100) | [faust-interfaces] The instrument's left bus; the effect processes it in place — [openfield-base] The left buffer of an instrument's sound after its effect: the synth's and the drum's sound come here in turn each block (the same two buffers for both); the firmware's own code still works on it after the place — [hasis] The instrument's left bus: the voices summed, before the T3 effect and fx train — [thirdparty] the block the amp engine's return passes through; loopback takes and clears it | [faust-interfaces] audio — [openfield-base] written by the firmware's effect; read and written in place by the base's stages — [hasis] synthbus, autotune (MONITOR), snowtrain (rack runs on it), engine packs — [thirdparty] loopback | [faust-interfaces] Faust's code; [openfield-base] open-field's code; [hasis] hasis: read (engines.pack 10); [thirdparty] asm | taken | `third-party/LaP0573_open-field-packs/fx train/build_h_fx.s`, `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp`; `module/build_r5_stages.cpp:115`; hasis field-packs (private) packs/synthbus/synthbus_pack.cpp, packs/snowtrain/snowtrain_pack.cpp; `loopback.s` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x11902ca0` | instrument bus R / instrument buffer, right / synth bus R | [openfield-base] i32[64], Q1.31 — [hasis] 64 x i32 Q31 | [faust-interfaces] The right bus — [openfield-base] The right one | [faust-interfaces] audio — [openfield-base] as above | [faust-interfaces] Faust's code; [openfield-base] open-field's code; [hasis] as above | taken | as above; `module/build_r5_stages.cpp:116`; hasis field-packs (private) packs/synthbus/synthbus_pack.cpp | [audio](audio.md), [memory-map](memory-map.md) |
| `0x11902da0` | the semaphore the audio side gives each block | handle | The copy of `[0x080187dc]` (set by `0x8d505a88`) | written at SeqThread's set-up | read 2026-11-30 | read | research/reports/2026-11-30/emulator-gaps-closed.md | [keys-input](keys-input.md) |
| `0x11902da4` | instrument whose block runs / audio mode (instrument playing) / (mode word) | [faust-interfaces] u32 (0 synth, 1 drum) — [openfield-base] u32: 0 the synth, 1 the drum — [hasis] word: 0 synth, 1 drum | [faust-interfaces] The instrument the audio side runs (Faust's build_h_fx.cpp computes it as 0x11902dfc − 0x58) — [openfield-base] The audio block writes it before it builds the effect objects — [hasis] Which instrument the audio plays now; fx train zeroes the effect object word only where the slot plays (audio mode = the instrument and built slot = the slot) — [thirdparty] must be 0 for loopback's amp path (probably synth mode, not drum) | [faust-interfaces] audio / GUI — [openfield-base] read by the base's effect wrapper on the audio thread — [hasis] snowtrain, fx train — [thirdparty] read by loopback | [faust-interfaces] Faust's code; [openfield-base] open-field's code; [hasis] fx train 16; [thirdparty] asm | taken | `third-party/LaP0573_open-field-packs/fx train/build_h_fx.cpp`, `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp`; `module/build_r6d_effects.cpp:176`; hasis field-packs (private) packs/snowtrain/snowtrain_pack.cpp, README.md; `loopback.s` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x11902dac` | (unnamed) | word | Read by the clock function at `0x8fc97cf0..` | - | read (sweep) | inferred | research/meter/sw_pmtick.txt | [tempo-sync](tempo-sync.md) |
| `0x11902dd0` | engine part's address | - | The address loaded at the engine-part site `0x11a045c0`; its content not said | the synth stage | Faust's comment and stub | taken | `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.s` | [audio](audio.md) |
| `0x11902df4` | fade level | Q31 | The rebuild fade's level, stepped per sample by the sum to the main buses | audio | Faust's code | taken | `third-party/LaP0573_open-field-packs/fx train/build_h_fx.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x11902df8` | fade step | i32 | The fade's step | audio | Faust's code | taken | `third-party/LaP0573_open-field-packs/fx train/build_h_fx.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x11902dfc` | (base of a computation) / input state base | struct | [faust-interfaces] Faust's build_h_fx.cpp names the audio mode as this address less 0x58 (= `0x11902da4`); what lies at `0x11902dfc` itself is not said — [thirdparty] +0x48 route, +0x4c source | read by loopback | [faust-interfaces] Faust's code; [thirdparty] asm | taken | `third-party/LaP0573_open-field-packs/fx train/build_h_fx.cpp`; `loopback.s` | [audio](audio.md) |
| `0x11902e00` | fade step magnitude | i32 | The step's magnitude | audio | Faust's code | taken | `third-party/LaP0573_open-field-packs/fx train/build_h_fx.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x11902e04` | input peak left / input meter L / play peak | i32 Q31 | [hasis] The input's level the tape screen's meter shows (max with R) — [thirdparty] the output's peak | [ourpacks] deck reads — [hasis] lanes — [thirdparty] read by loopback | [ourpacks] taken; [hasis] hasis: read (R); [thirdparty] loopback | taken | op1f-packs/deck/deck.cpp; hasis field-packs (private) packs/lanes/lanes_pack.cpp; `loopback.cpp` | [audio](audio.md), [memory-map](memory-map.md), [open-field](open-field.md) |
| `0x11902e08` | input peak right / input meter R | i32 Q31 | - | [ourpacks] deck reads — [hasis] lanes | [ourpacks] taken; [hasis] hasis: read (R) | taken | op1f-packs/deck/deck.cpp; hasis field-packs (private) packs/lanes/lanes_pack.cpp | [audio](audio.md) |
| `0x11902e14` | play meter | i32 | the output's level | read by loopback | loopback | taken | `loopback.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x11902e24` | master effect type | [openfield-base] u32 — [thirdparty] i32, 0..10 | 0 delay, 1 grid, 2 punch, 3 phone, 4 spring, 5 mother, 6 nitro, 7 cwo, 8 vocoder, 9 terminal, 10 fazer | [openfield-base] as above — [thirdparty] op1.json load/save; save mod; the base watches it | [openfield-base] open-field's code; [thirdparty] save mod | taken | `module/build_r6d_effects.cpp:183`; `third-party/Reverdy-Carrasco_save-mod/examples/save-mod/save-mod.cpp` | [audio](audio.md), [files](files.md), [memory-map](memory-map.md) |
| `0x11902e34` | track mutes 1–4 / mute flags / track mute bytes / track mute flags 1-4 | [faust-interfaces] 4 × u8 (1 = muted) / u8 × 4 (tracks 1-4) — [hasis] u8 [4], 1 = muted | [ourpacks] not 0 muted — [faust-interfaces] Tracks 1-4's mutes One byte per stock track; shift + track key on the mixer's levels page toggles it; not saved with the tape — [hasis] TE's mute flags of tape tracks 1-4. Writers: tape shift + track key `0x8c0c444a` (keys 6-9), mixer track keys `0x8c0bb9b2` and knob clicks `0x8c0bc372` (through `0x8c0bb990`), the MIDI CC handler `0x8f00fa00`; the plain track key `0x8c0c229c` clears it while held — [thirdparty] one of the four-entry tables the track-key handler writes (agrees with firmware-facts' mutes) — [ff] `0x11902e34` (a byte each) | [ourpacks] deck reads — [faust-interfaces] the tape and mixer keys; the mute-gain computer reads; MixerController's shifted key-down; read by stock's mixer paths — [hasis] miditracks (a MIDI track's MIDI mute), lanes — [thirdparty] 8 tracks | [faust-interfaces] Faust's code; read by Faust; used in code; [hasis] hasis: read (V); proven (S); [thirdparty] comment; [ff] ff status: Taken | taken | op1f-packs/deck/deck.cpp; `third-party/LaP0573_open-field-packs/8 tracks/build_b_mix.cpp`, `third-party/LaP0573_open-field-packs/8 tracks/build_r4b_mixer.cpp`; hasis field-packs (private) packs/miditracks/miditracks_pack.cpp, packs/lanes/lanes_pack.cpp; `third-party/Reverdy-Carrasco_green-field/module/build_b_record.cpp`; research/knowledge/firmware-facts.md | [audio](audio.md), [keys-input](keys-input.md), [memory-map](memory-map.md), [open-field](open-field.md), [tape](tape.md), [ui-screens](ui-screens.md) |
| `0x11902e3c` | rewind / REW held byte | u8 | [ourpacks] winding back — [hasis] Set by << (key 36, `0x8c0c3b4c`) before it spools; cleared at release (I) | [ourpacks] deck reads — [hasis] lanes | [ourpacks] taken; [hasis] hasis: read (R); clear inferred | taken | op1f-packs/deck/deck.cpp; hasis field-packs (private) packs/lanes/lanes_pack.cpp | [open-field](open-field.md), [tape](tape.md) |
| `0x11902e3d` | fast forward / FF held byte | u8 | [ourpacks] winding forward — [hasis] Set by >> (key 37, `0x8c0c3ac0`) | [ourpacks] deck reads — [hasis] lanes | [ourpacks] taken; [hasis] hasis: read (R) | taken | op1f-packs/deck/deck.cpp; hasis field-packs (private) packs/lanes/lanes_pack.cpp | [tape](tape.md) |
| `0x11902e44` | input live / input state / input route | [ourpacks] word, 2 = on — [hasis] word: 2 live, 0 or 1 off (1: off with the 5th source, USB) — [thirdparty] u32 | [hasis] TE's input on/off, read by `0x8d504388`, set by `0x8d50439c` through the mic toggle. recstart saw it read 0 on the unit (2026-11-21) while an MPC's audio filled the input block — [thirdparty] 0 open, 2 into the synth (amp) **Corrected 2026-11-26 (deck v23 work): 0 is on, 2 is off** (1: on, with the out-in source). The emulator, stock (base only), line in at −12 dBFS: TE's input popup shows its jack icon after the write of 0 and its X after the write of 2; TE's own tape meter and the input level `0x11902e08` move only at 0; TE's mic toggle `0x8c0ce99c` writes 2 to switch off and 0 (or 1 with out-in) to switch on ([audio.md](audio.md), "TE's input switch, read again"). | [ourpacks] deck reads — [hasis] lanes, autotune — [thirdparty] read by loopback | [ourpacks] taken; [hasis] hasis: read; unit observation; [thirdparty] loopback | taken | op1f-packs/deck/deck.cpp; hasis field-packs (private) packs/lanes/lanes_pack.cpp, packs/autotune/autotune_pack.cpp, packs/recstart/recstart_pack.cpp; `loopback.cpp`, `loopback.s` | [audio](audio.md), [devices](devices.md), [memory-map](memory-map.md), [ui-screens](ui-screens.md) |
| `0x11902e48` | input source | u32, 0..4 | 0 mic, 1 line, 2 radio, 3 USB, 4 ear | read by loopback | loopback | taken | `loopback.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x119035a0` | synth LFO kinds | u32[8] | + 4 × slot: the slot's LFO kind (0..5; 6 an unknown name) | GUI / audio | Faust's code | taken | `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp`, `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x119035c0` | drum LFO kinds | u32[8] | as above, drum | as above | Faust's code | taken | `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x119035e0` | knob words (live params) | i32 Q31 x 8 per slot, 0x20 apart (8 slots) | A synth slot's eight knob words as set (value 0..32767 = word >> 16); the base reads them too (KNOB_WORDS) | clarinet, lilith (op1f_engine.h live_knobs); engine packs | hasis: read | taken | hasis field-packs (private) common/addrs.h, common/op1f_engine.h | [audio](audio.md), [memory-map](memory-map.md) |
| `0x119036e0` | synth effect parameters / synth slots' effect knob words / synth effect value words | [faust-interfaces] u32[8][8] (0x20 a slot) — [openfield-base] u32[8][8], 32 bytes a slot: a knob's value shifted left by 16 — [hasis] u32 x 8 per slot, 0x20 a slot; the value in the high half | [faust-interfaces] The slot's eight effect words — [openfield-base] A slot's eight knob words as set (the knob's place) — [hasis] TE's effect slot's eight value words (synth) | [faust-interfaces] GUI writes; audio copies to the scratch — [openfield-base] the knobs; the base reads and writes (op1f_param_get/set) — [hasis] snowtrain, fx train, tape train | [faust-interfaces] Faust's code; [openfield-base] open-field's code; [hasis] run on the unit by fx train | taken | `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp`; `module/build_r6d_effects.cpp:187`; hasis field-packs (private) packs/snowtrain/snowtrain_pack.cpp | [audio](audio.md), [memory-map](memory-map.md) |
| `0x119037e0` | synth LFO blocks | u32[8][8] | + 32 × slot: the slot's eight LFO words | GUI / audio | Faust's code | taken | `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp`, `third-party/LaP0573_open-field-packs/fx train/build_i_lfofx.s` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x119039e0` | drum effect parameters / drum slots' effect knob words / drum effect value words | [faust-interfaces] u32[8][8] — [hasis] as above | [faust-interfaces] as synth — [hasis] The drum side's | [faust-interfaces] as above — [hasis] snowtrain, fx train | [faust-interfaces] Faust's code; [openfield-base] open-field's code; [hasis] fx train | taken | `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp`; `module/build_r6d_effects.cpp:188`; hasis field-packs (private) packs/snowtrain/snowtrain_pack.cpp | [audio](audio.md), [memory-map](memory-map.md) |
| `0x11903ae0` | drum LFO blocks | u32[8][8] | as synth | as above | Faust's code | taken | `third-party/LaP0573_open-field-packs/fx train/build_i_lfofx.s`, `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x11903be0` | master effect knob words / master effect values | [openfield-base] u32[8] — [thirdparty] 8 × i32 (value in the high half) | [openfield-base] The master's eight, which its block hands its effect — [thirdparty] mixer page 3; read by the audio code | [openfield-base] as above — [thirdparty] save mod | [openfield-base] open-field's code; [thirdparty] save mod | taken | `module/build_r6d_effects.cpp:189`; `save-mod.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x11903c04` | voice buffer / pitch block / phase step word | [faust-interfaces] buffer — [hasis] u32 | [faust-interfaces] Filled in the voice loop's engine part — [hasis] The rendering voice's pitch (phase-step) word, as engines.pack read it | [faust-interfaces] synth stage — [hasis] the base's engine level (Op1fVoiceBlock.step) | [faust-interfaces] Faust's comment; [hasis] hasis: read | taken | `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.s`; hasis field-packs (private) common/addrs.h, common/op1f_engine.h | [audio](audio.md), [memory-map](memory-map.md) |
| `0x11903e04` | voice buffer | buffer | as above | synth stage | Faust's comment | taken | `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.s` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x11904004` | effect scratch buffer | buffer | Filled and consumed within one call (delay, nitro) | effects | Faust's census | taken | `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x11904404` | envelope buffer / amp envelope | [faust-interfaces] buffer — [hasis] i32 Q31 per frame | [faust-interfaces] The envelope's output, an argument of the envelope's call — [hasis] The rendering voice's amp envelope (one Q31 per frame) | [faust-interfaces] synth stage — [hasis] lilith, Oberon | [faust-interfaces] Faust's stub (displaced load); [hasis] hasis: read | taken | `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.s`; hasis field-packs (private) common/addrs.h, packs/lilith/lilith_pack.cpp | [audio](audio.md), [memory-map](memory-map.md) |
| `0x11904604` | effect scratch buffer | buffer | Filled and consumed within one call | effects | Faust's census | taken | `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x11904704` | GUI synth slot / synth slot shown / key slot / synth GUI slot | [faust-interfaces] u32 0..7 — [hasis] int 0..7 | [ourpacks] Index of the octave table (the sound slot keys play) — [openfield-base] The synth slot the GUI shows (the one the owner sees) — [hasis] The synth slot on the screen (the keyboard's note = key + 53 + 12 x octave[slot]) — [thirdparty] the current synth sound slot | [ourpacks] deck reads — [openfield-base] read by the base (pages, LFO names, engines) — [hasis] cherd, lanes, miditracks (A_KEY_SLOT), snowtrain (GUI_SLOT[0]) — [thirdparty] read by garden | [ourpacks] taken; [faust-interfaces] Faust's code; [openfield-base] open-field's code; [hasis] hasis: read; [thirdparty] garden | taken | op1f-packs/deck/deck.cpp; `third-party/LaP0573_open-field-packs/fx train/build_h_fx.cpp`, `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp`; `module/build_r6d_effects.cpp:179`; hasis field-packs (private) common/addrs.h, packs/snowtrain/snowtrain_pack.cpp; `garden.cpp` | [audio](audio.md), [keys-input](keys-input.md), [memory-map](memory-map.md), [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0x11904708` | GUI drum slot / drum slot shown / drum GUI slot | [faust-interfaces] u32 0..7 — [hasis] int 0..7 | [faust-interfaces] The drum slot on the screen — [openfield-base] The drum slot the GUI shows — [drumchop 2026-11-27] read by the drum key-down and knob handlers (`0x8c0cfe7c`, `0x8c0b7634`) to pick the slot's record `0x0802377c` + slot x 0x34 and its key records | [faust-interfaces] GUI — [openfield-base] read by the base — [hasis] snowtrain | [faust-interfaces] Faust's code; [openfield-base] open-field's code; [hasis] fx train's HOST[] | taken | `third-party/LaP0573_open-field-packs/fx train/build_h_fx.cpp`, `third-party/LaP0573_open-field-packs/fx train/build_r4c_patch.cpp`; `module/build_r6d_effects.cpp:180`; hasis field-packs (private) packs/snowtrain/snowtrain_pack.cpp | [audio](audio.md), [memory-map](memory-map.md) |
| `0x11904714` | synth engine types / engine per synth slot | [faust-interfaces] u32[8] — [hasis] per slot — [thirdparty] 8 × u32 | [faust-interfaces] + 4 × slot: the slot's engine — [hasis] The engine type of each synth slot (Lilith rode engine slot 12 = dsynth) — [thirdparty] engine type of each slot; 14 = amp | [faust-interfaces] GUI / audio — [hasis] (A_ENGINE_TYPES) — [thirdparty] read by loopback | [faust-interfaces] Faust's code; [hasis] hasis: read; [thirdparty] asm | taken | `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp`; hasis field-packs (private) common/addrs.h; `loopback.s` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x11904754` | the scratch (ctx) / the instrument's effect words this block | u32[8] | [faust-interfaces] The eight words the effect (and the envelope / engine) reads this block; the LFO adds its offset to them — [openfield-base] The eight words the instrument's block hands its effect, copied each block (the LFOs' moves applied: what the sound plays now) | the audio block; the base reads them for a pack effect's tails | [faust-interfaces] Faust's code; [openfield-base] open-field's code | taken | `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp`, `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp`; `module/build_r6d_effects.cpp:190,631` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x11904774` | modulated params | i32 Q31 x 8 | The current synth slot's 8 params WITH the LFO applied (what the engine renders) | engine packs | hasis: read | taken | hasis field-packs (private) common/addrs.h | [audio](audio.md) |
| `0x11904794` | synth effect types / synth slots' effect types | [openfield-base] u32[8]: a slot's effect type, a word a slot — [hasis] int x 8 (+ 4 x slot) | [faust-interfaces] + 4 × slot: the effect type (0..10) — [hasis] TE's effect type of each synth slot (0 delay 1 grid 2 punch 3 phone 4 spring 5 mother 6 nitro 7 cwo 8 vocoder 9 terminal 10 fazer) | [faust-interfaces] GUI / audio — [openfield-base] the firmware's apply writes; the base reads — [hasis] snowtrain, fx train | [faust-interfaces] Faust's code; [openfield-base] open-field's code; [hasis] run on the unit | taken | `third-party/LaP0573_open-field-packs/fx train/build_h_fx.cpp`, `third-party/LaP0573_open-field-packs/fx train/build_r5_lfopage.cpp`; `module/build_r6d_effects.cpp:181`; hasis field-packs (private) packs/snowtrain/snowtrain_pack.cpp, snow_core.h | [audio](audio.md), [memory-map](memory-map.md), [ui-screens](ui-screens.md) |
| `0x119047b4` | drum effect types / drum slots' effect types | [faust-interfaces] u32[8] — [hasis] int x 8 | [faust-interfaces] as above, drum — [hasis] The drum side's | [faust-interfaces] as above — [hasis] snowtrain, fx train | [faust-interfaces] Faust's code; [openfield-base] open-field's code; [hasis] as above | taken | as above; `module/build_r6d_effects.cpp:182`; hasis field-packs (private) packs/snowtrain/snowtrain_pack.cpp | [audio](audio.md), [memory-map](memory-map.md), [ui-screens](ui-screens.md) |
| `0x119047d4` | effect levels for the screen | u32 x 4 | The levels a TE effect leaves for its screen; swapped around each tape-train call so the synth's effect page shows the synth's | snowtrain | tape train | taken | hasis field-packs (private) packs/snowtrain/snowtrain_pack.cpp | [audio](audio.md) |
| `0x11904af4` | coefficient table (phase 0) | i32 table, 16 taps × 64 phases | Tap k of phase f at this − 4f + 0x100 k | the tape resampler reads | Faust's code | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_b_play.cpp` | [memory-map](memory-map.md), [tape](tape.md) |
| `0x11905a04` | transport mode / transport (tape mode) | [ourpacks] u8 / word: 0 stop, 1 rec, 2 play — [faust-interfaces] i32 (1 = recording) / i32: 0 stopped, 1 recording (others play) — [openfield-base] u32 read as a word: 1 or 2 while the tape plays — [hasis] u8: 0 stop, 1 record, 2 play | [faust-interfaces] Stock refuses a track change while 1 Stock changes the selected track only while it is not 1; the drop-all moves the position to the drop's end only while it is 0 — [openfield-base] In L1 data — [hasis] TE's tape core mode — [ff] `0x11905a04` (u8: 0 stop, 1 record, 2 play) | [ourpacks] the tape engine writes; deck, meter, zcap, the metronome and the BPM page read — [faust-interfaces] the tape; tape engine; read by 8 tracks and sidechain — [openfield-base] read by the base's tick (OP1F_CLOCK_TAPE) — [hasis] markers, miditracks, lanes, cherd (A_TAPE_MODE) | [faust-interfaces] Faust's code; used in code; [openfield-base] open-field's code; [hasis] proven (S); [ff] ff status: Taken (hasis addrs.h) | proven | op1f-packs/deck/deck.cpp; op1f-packs/meter/meter.cpp; `third-party/LaP0573_open-field-packs/8 tracks/build_b_record.cpp`, `third-party/LaP0573_open-field-packs/8 tracks/build_d_clip.cpp`, `third-party/LaP0573_open-field-packs/sidechain/build_r4b_duck.cpp`; `module/build_r6_seq.cpp:155`; hasis field-packs (private) common/addrs.h; research/knowledge/firmware-facts.md | [memory-map](memory-map.md), [open-field](open-field.md), [tape](tape.md), [tempo-sync](tempo-sync.md), [ui-screens](ui-screens.md) |
| `0x11905a04` | transport word, as TE's stop reads it | i32 | The stop helper's first half acts only on 1 and writes 2 (the record state was 7 or 8) or 0; set-position clears the reader only at 0; the reader's clear zeroes it | `0x8c0c335c`, `0x8f01ff6c` write; `0x8f01ff94` reads | read | read | research/reports/2026-11-30/loop-end-jump.md | [tape](tape.md) |
| `0x11905a08` | selected track | [ourpacks] int — [faust-interfaces] i32 0..3 / i32, 0..3 in stock (8 tracks: 0..7) | [faust-interfaces] The GUI's selected track and the record track The GUI's selected track, what `0x8d514348` returns; a change is the word plus `0x8fca1ed2(0x8c0c1dd0())` — [hasis] The selected tape track — [thirdparty] the tape's selected (record) track — [ff] `0x11905a08` | [ourpacks] deck reads — [faust-interfaces] TapeController writes; L1 core, screens, json writer read; written by stock's tape keys, 8 tracks, sidechain — [hasis] miditracks, lanes, markers (chunk swap) — [thirdparty] tape controller; 8 tracks | [faust-interfaces] Faust's code; used in code; [hasis] proven (S, 8 tracks' build_b_record.cpp); [thirdparty] comment; [ff] ff status: Taken | taken | op1f-packs/deck/deck.cpp; `third-party/LaP0573_open-field-packs/8 tracks/build_b_record.cpp`, `third-party/LaP0573_open-field-packs/8 tracks/build_e_screens.cpp`, `third-party/LaP0573_open-field-packs/sidechain/build_r4b_duck.cpp`; hasis field-packs (private) packs/miditracks/miditracks_pack.cpp; green-field `build_b_record.cpp`; research/knowledge/firmware-facts.md | [open-field](open-field.md), [tape](tape.md) |
| `0x11905a0c` | tape speed / reader state / Tape speed sign | [ourpacks] int, < 0 reverse — [hasis] i32, signed | [hasis] addrs.h: "signed speed" (lanes: < 0 reverse; packs test > 0 for rolling forward); markers calls it the reader state that `0x8f01ff6c` clears — [ff] `0x11905a0c` (< 0 reverse) Not the varispeed amount | [ourpacks] deck reads — [hasis] miditracks, lanes, cherd, snap | [hasis] hasis: read; [ff] ff status: Taken | taken | op1f-packs/deck/deck.cpp; hasis field-packs (private) common/addrs.h, packs/markers/markers_pack.cpp; research/knowledge/firmware-facts.md | [open-field](open-field.md), [tape](tape.md) |
| `0x11905a14` | tape state +0x10 | word | Read by the metronome's block function | - | read (sweep) | inferred | research/meter/sw_metro.txt | [tape](tape.md), [tempo-sync](tempo-sync.md) |
| `0x11905a18` | play head / position / tape position | [faust-interfaces] i32, 1/64 frames / i32, frames × 64 (1/64 frames) — [hasis] u32, samples << 6 | [faust-interfaces] The tape position The play position; frame = word >> 6 — [hasis] The tape position; TE's own getter `0x8d516dfc` is float(this) / 64 — [ff] `0x11905a18` (samples << 6) | [ourpacks] deck reads; the metronome's beat helper reads — [faust-interfaces] the tape driver; read by sidechain's beat source — [hasis] markers, miditracks, lanes, cherd, snap | [faust-interfaces] Faust's code; used in code; [hasis] proven (S); [ff] ff status: Taken | taken | op1f-packs/deck/deck.cpp; research/meter/sw_metro.txt; `third-party/LaP0573_open-field-packs/8 tracks/build_b_play.cpp`, `third-party/LaP0573_open-field-packs/sidechain/build_r4b_duck.cpp`; hasis field-packs (private) common/addrs.h, packs/markers/markers_pack.cpp; research/knowledge/firmware-facts.md | [memory-map](memory-map.md), [open-field](open-field.md), [tape](tape.md), [tempo-sync](tempo-sync.md) |
| `0x11905a34` | VU words / track VU peak words | 4 × u16 / u16 × 4, stride 2 bytes; 0..32767 | Per-track level-meter peaks, W[+2k] The block peaks of tracks 1-4; `0x8d516c90` turns them into dB and clears them as it reads | the L1 core writes; meters read; audio thread writes; mixer and signal-flow screens read (and clear) | Faust's stub comment; used in code | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_b_record.s`, `third-party/LaP0573_open-field-packs/8 tracks/build_r4b_mixer.cpp` | [audio](audio.md), [open-field](open-field.md) |
| `0x11905a48` | tape state word (before the loop bytes) | u32 | read 0 in every deck line | deck (read) | deck's log | proven | `D/logs/*.txt` | [tape](tape.md) |
| `0x11905a4c` | loop word / tape state word with the loop bytes | [ourpacks] word — [unitfiles] u32 | [ourpacks] `0x00010100` with set and engaged — [unitfiles] 0x00010100 loop set and engaged, 0x00000100 set only, 0 neither (bytes +1 `0x11905a4d` set, +2 `0x11905a4e` engaged) | the tape engine; deck reads | [ourpacks] read; [unitfiles] deck's log | proven | op1f-packs/deck/deck.cpp; `D/logs/*.txt` | [tape](tape.md) |
| `0x11905a4d` | loop set (tape) / loop-set byte (Faust: "the shift byte") / Loop set (on/off as the user sets it) | u8 | [emulator] the tape's loop switch byte (stored by an absolute 8-bit store) — [research] The loop's on/off as the user sets it; it stays set while stopped (deck v13 draws the loop from it so the loop shows when stopped) — [ourpacks] The loop as set; drawn from it — [faust-interfaces] Stock's shift + lift runs the TapeController's lift-all only with it set; TapeScreen's overlay of lifted-clip lines is drawn only while it is set. firmware-facts.md proves it is the loop's on/off as the user sets it — [ff] **`0x11905a4d`** (u8) TE's tape screen draws its loop marks only when it is set (`0x8fc81638`, `0x8fc83040`); the tape keys test it (`0x8c0c1a78`). It stays set while stopped | [research] the tape engine; deck reads — [ourpacks] tape keys write; tape screen, deck read — [faust-interfaces] tape keys, tape screen | [emulator] known variable; [research] read + proved (firmware-facts); [ourpacks] read + unit; [faust-interfaces] comment (L1 data, same in both versions); [ff] ff status: **Read + proved** 2026-11-23 | proven | research/emulator.md; research/knowledge/tasks.md; op1f-packs/deck/deck.cpp; `third-party/LaP0573_open-field-packs/8 tracks/build_d_clip.cpp`, `third-party/LaP0573_open-field-packs/8 tracks/build_f_lanes.s`; research/knowledge/firmware-facts.md | [cpu](cpu.md), [open-field](open-field.md), [tape](tape.md), [ui-screens](ui-screens.md) |
| `0x11905a4e` | Loop engaged (while playing) | u8 | `0x11905a4e` (u8) Set with the loop while the tape plays, **cleared by stop**. The word `0x11905a4c` reads `0x00010100` with both set | playback reads (`0x8f020210`); deck | [ourpacks] read + unit; [ff] ff status: Read + proved | proven | op1f-packs/deck/deck.cpp; research/knowledge/firmware-facts.md | [open-field](open-field.md), [tape](tape.md) |
| `0x11905a4f` | a loop move waiting for the wrap | u8 | While set, the loop's wrap `0x8f020208` first moves the loop's out (setter `0x8f0201a8`) and marks the loop buffers | the wrap reads and clears | read | read | research/reports/2026-11-30/loop-end-jump.md | [tape](tape.md) |
| `0x11905aa8` | solo words / hold-to-solo words | 4 × Q31 / i32 × 4, Q31 (0x7fffffff = unity) | Tracks 1-4's solo gains (0 = soloed out) The tape block driver writes 0x7fffffff into each every block, 0 for a track a held track key solos out; read_block's gain section multiplies them into tracks 1-4's ramped gains. sidechain multiplies its duck gain into them right after the driver writes them | the solo writer `0x8f01e850` writes; the tape gains follow; tape driver (L1); read_block; sidechain | Faust's code; read by Faust; used in code | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_r6g_solo.cpp`, `third-party/LaP0573_open-field-packs/sidechain/build_r4b_duck.cpp` | [audio](audio.md), [tape](tape.md) |
| `0x11905d48` | SEC handler table / The SEC's handler table | {handler, argument} x n, 8 bytes each | [emulator] the IVG11 handler calls the handler with its argument (the driver's object) — [ff] `0x11905d48` (handler, argument pairs) indexed by the bytes at `0x1190623c`; every system source goes through the same wrapper `0x11a090a0`, whose argument is the driver's object | IVG11 `0x11a09ef8` | ff status: Read | seen | research/emulator.md; emulator/src/devices.c; research/knowledge/firmware-facts.md | [cpu](cpu.md), [memory-map](memory-map.md) |
| `0x11905d4c` | SEC handler table's arguments | word (each entry's +4) | the driver's object for each source | IVG11 | read | seen | emulator/src/devices.c | - |
| `0x11906208` | end of the CPLB install's locked pass | word | the next ADDR register's address after the locked pass; `0x1fc00100` (no entry locked) | `0x11a08b80` | capture | proven | research/emulator.md | [memory-map](memory-map.md), [tape](tape.md) |
| `0x1190623c` | SEC index bytes | u8 per source | index into the handler table for each SEC source | IVG11 | read | seen | research/emulator.md; emulator/src/devices.c | [cpu](cpu.md) |
| `0x119062d8` | shared voice pool | dsynth: 6 x 0x48; Pd: 6 x 0x20; voltage: 6 x 0x34 | The synth's voice pool (getter `0x8f01d7fc` for dsynth) | engine packs | hasis: read | taken | hasis field-packs (private) common/addrs.h | [audio](audio.md), [memory-map](memory-map.md) |
| `0x11906918` | producer storage 0 | object | Where the factory builds the synth's / drum's effect object | audio | Faust's comment | taken | `third-party/LaP0573_open-field-packs/fx train/build_h_fx.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x11906af8` | producer storage 1 | object | The master's effect object | audio | Faust's comment | taken | `third-party/LaP0573_open-field-packs/fx train/build_h_fx.cpp` | [audio](audio.md), [memory-map](memory-map.md), [other](other.md) |
| `0x11906ef8` | value LFO fx-side object | object | One object for both hosts | audio | Faust's comment | taken | `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x11b01d5c` | SPORT0 send descriptor / SPORT0 send buffer | {next, start} | [emulator] self-linked, start `0x119005a0` — [ff] one self-linked descriptor `0x11b01d5c` -> `0x119005a0`; CFG `0x04a14325`: 8-byte elements, XCNT 4 XMOD 512, YCNT 64 YMOD -1528: 8 slots of 32 bits a frame, 64 frames a block | the audio driver | [emulator] logged; [ff] ff status: Read + measured; slots 0/1 = codec left/right (a synth F3 comes out at 174.3 Hz, C4 at 261.4 Hz), 2/3 the same, 6/7 a mono sum, 4/5 silent | seen | research/emulator.md; research/knowledge/firmware-facts.md | [audio](audio.md), [memory-map](memory-map.md) |
| `0x11b01e8c` | master compressor values | 4 × i32 (high half) | L, R, drive, release; read by the audio code | save mod, master mod | save mod | taken | `save-mod.cpp` | [audio](audio.md), [keys-input](keys-input.md), [memory-map](memory-map.md) |
| `0x11b01eb0` | track volumes / mixer words / mixer level values | [faust-interfaces] 4 × Q31 / i32 × 12, Q31 — [thirdparty] 8 × i32 | [faust-interfaces] Tracks 1-4's volumes +0x00 the volumes of tracks 1-4, +0x10 their pans (0x40000000 centre), +0x20 their mute gains; effective volume = volume × mute gain (a Q31 multiply with truncation); the mixer knobs move +4 × index; the MixerScreen loads the base of the level numbers with an 8-byte load at `0x8fc30340` — [thirdparty] mixer page 1 | [faust-interfaces] the mixer and tape knobs; read_block and the L1 monitoring read; MixerController; TapeController load/save; read_block; lift-all — [thirdparty] the memory take | [faust-interfaces] Faust's code; read by Faust; used in code; [thirdparty] save mod | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_b_mix.cpp`, `third-party/LaP0573_open-field-packs/8 tracks/build_d_clip.cpp`, `third-party/LaP0573_open-field-packs/8 tracks/build_r4b_mixer.cpp`; `reverse-tricks-m1m2-2026-11-23.md` | [audio](audio.md), [memory-map](memory-map.md), [open-field](open-field.md), [tape](tape.md), [ui-screens](ui-screens.md) |
| `0x11b01ec0` | track pans | 4 × Q31, −0.5..0.5 | Tracks 1-4's pans (positive right) | as above | Faust's code | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_b_mix.cpp` | [audio](audio.md) |
| `0x11b01ed0` | mute gains / track gains 1-4 | [faust-interfaces] 4 × Q31 (0x7fffffff / 0) — [hasis] u32 [4] | The gains TE's recompute `0x8d505a1c` makes from the mute flags | [faust-interfaces] the mute-gain computer writes; read_block reads — [hasis] miditracks zeroes a MIDI track's gain after every recompute | [faust-interfaces] Faust's code; [hasis] hasis: read (V) | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_b_mix.cpp`; hasis field-packs (private) packs/miditracks/miditracks_pack.cpp | [audio](audio.md), [memory-map](memory-map.md), [tape](tape.md) |
| `0x11b01f00` | the restart note | u32 `0xdeadf00d`, u16 code | The note the firmware's restart leaves for the bootloader; outside both images' records, so it lives through the reset | written by `0x8c053a7c` (pointer at `0x840004a0`) and by watchdog's arming; read and its first word cleared by the bootloader | both images' records; the bootloader's reader | read | research/reports/2026-11-30/watchdog-24.md | [boot](boot.md), [memory-map](memory-map.md) |
| `0x11b01f40` | watchdog 24's L1 record of an NMI | u32[16] | SEQSTAT, RETN, RETI, RETX, RETS, LC0, LC1, USP, LB0, LB1, a stage, a word read back, a mark, the tick, the start, a check | written by the pack's NMI routine in L1 code and at the arming; read and cleared at the next start | the pack's source | seen (emulator) | same | [memory-map](memory-map.md), [cpu](cpu.md) |
| `0x11b01f80` | watchdog 24's restart mark | u32[3] | a mark, the start's number, its complement: says at the next start whether this memory lived through the restart | written and read by the pack at every start | the pack's source | seen (emulator) | same | [memory-map](memory-map.md) |
| `0x1fc00004` | DMEM_CONTROL / L1 code as data | MMR | [ourpacks] 0x207 on the unit; bit 1 CPLBs on (zcap's check), bit 16 L1 code readable as data — [ff] only with bit 16 of DMEM_CONTROL (`0x1fc00004`) set | zcap reads | [ourpacks] the Reference + the loader's log; [ff] ff status: Read; open-field's `module/build_j_boot.s` (te-boot's way) | proven | op1f-packs/zcap/zcap_mmr.h, zcap.cpp; research/knowledge/firmware-facts.md | [cpu](cpu.md), [memory-map](memory-map.md) |
| `0x1fc00100` | DCPLB_ADDR0..15 | 16 MMR words | the data CPLBs' addresses | zcap reads | the Reference | read | op1f-packs/zcap/zcap_mmr.h | [cpu](cpu.md), [memory-map](memory-map.md), [tape](tape.md) |
| `0x1fc00200` | DCPLB_DATA0..15 | 16 MMR words | bit 0 valid, bit 2 user read, PSIZE bits 16..19 (4^n KiB) | zcap reads | the Reference | read | op1f-packs/zcap/zcap_mmr.h | [cpu](cpu.md), [memory-map](memory-map.md) |
| `0x1fc01004` | IMEM_CONTROL | MMR | - | zcap reads | the Reference | read | op1f-packs/zcap/zcap_mmr.h | [cpu](cpu.md), [memory-map](memory-map.md) |
| `0x1fc01100` | ICPLB_ADDR / DATA 0..15 | MMR | the instruction CPLBs | zcap reads | the Reference | read | op1f-packs/zcap/zcap_mmr.h | [cpu](cpu.md) |
| `0x1fc02000` | EVT0..15 | MMR | event vectors | zcap reads | the Reference | read | op1f-packs/zcap/zcap_mmr.h | [cpu](cpu.md) |
| `0x1fc02104` | IMASK, IPEND, ILAT | MMR | - | zcap reads | the Reference | read | op1f-packs/zcap/zcap_mmr.h | [cpu](cpu.md) |
| `0x1fc02118` | CEC_SID | - | `0x1fc02118`: the system interrupt being served | - | ff status: Read; the IVG11 handler `0x11a09ef8` reads it, writes it back, calls the handler table `0x11905d48` (index bytes at `0x1190623c`) and writes the number to `0x2000400c` | read | research/knowledge/firmware-facts.md | [cpu](cpu.md) |
| `0x1fc03000` | TCNTL, TPERIOD, TSCALE, TCOUNT | MMR | the core timer | zcap reads | the Reference | read | op1f-packs/zcap/zcap_mmr.h | [cpu](cpu.md) |
| `0x1fc0a000` | BP_CFG | MMR | the branch predictor's configuration: `0x02778001` from the first instruction | the firmware's start | the emulator's MMR log | seen | research/emulator.md "Timing" | [cpu](cpu.md) |
| `0x20000020` | RCU0 SVECT0, MSG | MMR | `0x20000020` = `0x11a00000` | zcap reads | [ourpacks] ADI layout; [ff] ff status: Read; first instructions of the start-up | read | op1f-packs/zcap/zcap_mmr.h; research/knowledge/firmware-facts.md | [boot](boot.md), [cpu](cpu.md), [devices](devices.md) |
| `0x20002000` | CGU0 CTL, PLLCTL, STAT, DIV | MMR | `0x20002000`: STAT at +8, bit 2 = PLL locked | zcap reads | [ourpacks] ADI layout; [ff] ff status: Read + proved in the emulator; `0x8fcc8f0a` reads +8 with a mask; the caller waits for bit 2 | seen | op1f-packs/zcap/zcap_mmr.h; research/knowledge/firmware-facts.md | [cpu](cpu.md), [devices](devices.md) |
| `0x20004000` | SEC0 GCTL (+0x10 FCTL, +0x400 CCTL0, +0x404 CSTAT0) | MMR | `0x20004000`: GCTL +0, RAISE +8, END +0xc, CCTL0 +0x400, SCTLn +0x800+8n | zcap reads | [ourpacks] ADI layout; [ff] ff status: Read; constants of the SEC driver `0x8fcc9f78..0x8fcca35e` | read | op1f-packs/zcap/zcap_mmr.h; research/knowledge/firmware-facts.md | [cpu](cpu.md), [devices](devices.md) |
| `0x20004800` | SEC0 SCTL0..106 | MMR, 8 bytes apart | source controls (no source above 106) | zcap reads | ADI layout + the driver | read | op1f-packs/zcap/zcap.cpp | [cpu](cpu.md), [devices](devices.md) |
| `0x20040000` | PORTA, PORTB, PORTC | MMR | FER, DATA, DIR, INEN, MUX | zcap reads | ADI layout | read | op1f-packs/zcap/zcap_mmr.h | [cpu](cpu.md), [devices](devices.md) |
| `0x20040404` | PADS0 | MMR | - | zcap reads | ADI layout | read | op1f-packs/zcap/zcap_mmr.h | [cpu](cpu.md), [devices](devices.md) |
| `0x20041000` | PINT0, PINT1, PINT2 | MMR | PINT2 the display's TE pin | zcap reads | ADI layout | read | op1f-packs/zcap/zcap_mmr.h | [cpu](cpu.md), [devices](devices.md) |
| `0x2004a000` | TWI0 (I2C) | 16-bit MMRs | [ourpacks] I2C — [ff] `0x2004a000` (16-bit registers, ADI layout) | zcap reads | [ourpacks] ADI layout; [ff] ff status: Read; the driver at `0x8fccc64e..` | read | op1f-packs/zcap/zcap_mmr.h; research/knowledge/firmware-facts.md | [cpu](cpu.md), [devices](devices.md) |
| `0x2004e000` | DMA of SPORT0 A / B | MMR | - | zcap reads | ADI layout | read | op1f-packs/zcap/zcap_mmr.h | [audio](audio.md), [cpu](cpu.md), [devices](devices.md) |
| `0x20057000` | SPI (flash) | - | `0x20057000` (ADI SPI layout: CTL +4 .. STAT +0x40) | - | ff status: Read; driver `0x8fcca8ce..`; the SPI flash holds the unit's metadata (`metadata.cpp`) | read | research/knowledge/firmware-facts.md | [devices](devices.md) |
| `0x20057004` | SPI (the flash) | MMR | CTL..TWCR | zcap reads | ADI layout | read | op1f-packs/zcap/zcap_mmr.h | [cpu](cpu.md), [devices](devices.md) |
| `0x2005f004` | UART0, UART1 | MMR | CTL, CLK, IMSK_SET | zcap reads | ADI layout | read | op1f-packs/zcap/zcap_mmr.h | [cpu](cpu.md), [devices](devices.md) |
| `0x20076000` | MSI (eMMC) | - | `0x20076000` (Synopsys DesignWare MMC layout: CMD +0x2c, RESP +0x30.., FIFO +0x100) | - | ff status: Read; the RSI driver `0x8c05f1ca..0x8c05fd92` | read | research/knowledge/firmware-facts.md | [devices](devices.md) |
| `0x2007e000` | SPORT0 A / B | MMR | CTL, DIV, MCTL, CS0..3 | zcap reads | ADI layout | read | op1f-packs/zcap/zcap_mmr.h | [audio](audio.md), [cpu](cpu.md), [devices](devices.md) |
| `0x20086000` | DMA of UART0 TX / RX, UART1 TX / RX | MMR | - | zcap reads | ADI layout | read | op1f-packs/zcap/zcap_mmr.h | [cpu](cpu.md), [devices](devices.md) |
| `0x200a1000` | DMA of CRC0 (frame clear), the display's frame, CRC1 (display bus) | MMR | - | zcap reads | ADI layout | read | op1f-packs/zcap/zcap_mmr.h | [cpu](cpu.md), [devices](devices.md), [display](display.md) |
| `0x200b0000` | CRC0, CRC1 | MMR | CTL, DCNT, FILLVAL | zcap reads | ADI layout | read | op1f-packs/zcap/zcap_mmr.h | [cpu](cpu.md), [devices](devices.md), [display](display.md) |
| `0x200d0000` | USB | - | `0x200d0000` (MUSB layout, 8/16-bit registers) | - | ff status: Read | read | research/knowledge/firmware-facts.md | [midi-usb](midi-usb.md) |
| `0x200d0000` | USB0 (MUSB) | MMRs | the USB controller; see midi-usb.md for the registers the driver uses | smxUSBD | read | read | | [midi-usb](midi-usb.md) |
| `0x200d1280` | The RTC / RTC0 clock register | - | one word, `0x200d1280` (ADI driver `0x8fcc9f16`): seconds 5:0, minutes 11:6, hours 16:12, days since 1970-01-01 from bit 17; local time; the firmware's reading skips 2000-12-30 and -31 (later days read two on), its setting does the same, so the unit's word is the plain count less two; ends in 2059 (15-bit days) — `0x200d1280` (32-bit) | - | ff status: Read + measured in the emulator; capture (struct tm at `0x08014440` = 13:52:02 24/11/2026); `rtc.cpp` prints `RTC: dd/mm yyyy hh:mm:ss` when the seconds are 0; read (`0x8fcc9f42` loads it; `0x8fcc9e26` unpacks with EXTRACT 6@0, 6@6, 5@12 and `>> 17`) + seen (setting it moves the logged date) | proven | research/knowledge/firmware-facts.md | [devices](devices.md), [tape](tape.md) |
| `0x80000000` | DDR is executable | - | the instruction CPLBs I3–I6 cover `0x80000000`..`0x8fffffff` (above), so code copied into working memory can run, after a data-cache flush and an instruction-cache invalidate of its lines | - | ff status: inferred (not tried); the CPLB table | inferred | research/knowledge/firmware-facts.md | [audio](audio.md), [boot](boot.md), [log](log.md), [memory-map](memory-map.md), [other](other.md), [rom](rom.md), [tape](tape.md), [threads](threads.md) |
| `0x80057180` | deck's working memory (emulator) | address | where the base placed deck's working memory in the emulator's run | the base | dump | seen | research/emulator.md | [memory-map](memory-map.md) |
| `0x800dd3c0` | deck's working memory (unit) / deck's working memory (on the unit) | [emulator] address — [ourpacks] 899,540 bytes | [emulator] the same on the unit at the capture (about 549 KB further: beignet was there too) — [ourpacks] the base's memory ask for deck, at the capture | [emulator] the base — [ourpacks] deck | [emulator] capture; [ourpacks] the unit's log | proven | research/emulator.md; research/knowledge/firmware-facts.md | [memory-map](memory-map.md), [other](other.md), [tape](tape.md) |
| `0x80134000` | zcap's working memory (emulator) | address | - | the base | dump | seen | research/emulator.md | [memory-map](memory-map.md) |
| `0x801ba000` | zcap's working memory (unit) / zcap's working memory (on the unit) | [emulator] address — [ourpacks] 8.3 MB | - | [emulator] the base — [ourpacks] zcap | [emulator] capture; [ourpacks] the unit's log | proven | research/emulator.md; research/knowledge/firmware-facts.md | [memory-map](memory-map.md), [other](other.md), [tape](tape.md) |
| `0x80e04ff8` | porta's state (on the unit) | 4,416 bytes | amps' porta effect's state | amps | the unit's log | proven | research/knowledge/firmware-facts.md | [other](other.md), [tape](tape.md) |
| `0x84000000` | the image's data | region start | initialised data to `0x840b0bec` | - | LDR | read | emulator/tools/ldr.py | [memory-map](memory-map.md), [tape](tape.md) |
| `0x840004b8` | the clock's shift | word | the firmware's clock shifts by it through the ROM's 64-bit shift; 0 on the unit | `0x8c053ab0` | capture | proven | emulator/src/rom.c | [cpu](cpu.md), [rom](rom.md), [tape](tape.md) |
| `0x84000a15` | disk log on | byte | when 0 the start opens no log file (`0x8c055360` reads it) | the log file's open `0x8c0e09ac` | read (sweep) | read | research/reports/2026-12-01/late-logs.md | [log](log.md) |
| `0x84001290` | words read by an early deck | u32 × 6 | read 00000006 00000008 00000001 00000000/00000100 00000000 00000080; the 4th follows the loop byte (meaning not known) | deck v3 (read) | deck's log | seen | `D/logs/*.txt` | [tape](tape.md) |
| `0x8400129d` | loop crossfade flag / "TE's loop on" (hasis) | u8 | [ourpacks] Set within 297 samples of the loop's ends — [faust-interfaces] Set within 297 frames of a loop point — [hasis] hasis's packs read it as the loop's on byte. **Our firmware-facts: the loop crossfade flag, set only within 297 samples of the loop's ends; the loop set is `0x11905a4d`** — [ff] `0x8400129d` (u8) **Not** "loop on": playback sets it only within 297 samples of the loop's ends (`0x8f01f3c0`..`0x8f01f438`). Its setter `0x8fc23368` is what markers calls "LOOP_ON"; lanes reads it as loop on. Both are mistaken | [ourpacks] playback, `0x8fc23368` write; lanes, markers, deck read — [faust-interfaces] read_block sets/clears — [hasis] markers, miditracks, lanes (read); set by `0x8fc23368` | [ourpacks] read + unit; [faust-interfaces] Faust's code; [hasis] hasis: S (markers); [ff] ff status: Read + proved | proven | op1f-packs/deck/deck.cpp; `third-party/LaP0573_open-field-packs/8 tracks/build_b_play.cpp`; hasis field-packs (private) packs/markers/markers_pack.cpp, packs/lanes/lanes_pack.cpp; research/knowledge/firmware-facts.md | [open-field](open-field.md), [tape](tape.md) |
| `0x840012e0` | the link parser's CRC-8 table | u8[256] | `crc = table[byte ^ crc]`, start 0, over a message's bytes before its last | read by the parser `0x8c057a50` | read; frames with a CRC made from it are taken (emulator) | read + seen | research/reports/2026-11-30/emulator-gaps-closed.md | [keys-input](keys-input.md) |
| `0x84003abc` | the eMMC driver's EXT_CSD copy before the newest | pointer | one of the two buffers | `0x8c060820` | read | read | research/reports/2026-11-30/watchdog-22.md | [devices](devices.md) |
| `0x84003ac0` | the eMMC driver's newest EXT_CSD copy | pointer | `0x84003ae0` or `0x84003ce0`; byte N of it is EXT_CSD[N] | `0x8c060820`, `0x8c060990`; watchdog 22 (read) | read; the emulator's `--msi raw` run | read; seen (emulator) | same | [devices](devices.md) |
| `0x84003ac4` | the eMMC driver's EXT_CSD reads counted | u32 | 0 until the first read (and always in the stable emulator); its lowest bit picks the buffer of the next read | `0x8c060820` | read; 5 after the start in the `--msi raw` run | read; seen (emulator) | same | [devices](devices.md) |
| `0x84003ae0`, `0x84003ce0` | the two EXT_CSD buffers | u8[512] each | the card's EXT_CSD as last read and as read before | `0x8c060820` | read | read; seen (emulator) | same | [devices](devices.md) |
| `0x84009910` | smxUSBD's device | pointer | its +8 the USB state (6 configured; 1 after the emulator's boot) | smxUSBD; TE's sends check it | read; the emulator | seen | | [midi-usb](midi-usb.md) |
| `0x84009cd8` | TE's driver: configured | u32 0/1, then audio parameters | 1 at device event 6, 0 at 4; `midi_out` and the MIDI receive copy need it | `0x8c091724`; the emulator's link sets 1 | read; 0 in the emulator's boot | seen | | [midi-usb](midi-usb.md) |
| `0x8400bb90` | "lost+found" | text | yaffs lost+found name | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x8400dbbc` | the click's record, plain (`0x8400dbac`: with shift) | 4 words | The record a knob's click is made from at the release (its key is put in) | read by `0x8c0b1c30` | read 2026-11-30 | read | research/reports/2026-11-30/emulator-gaps-closed.md | [keys-input](keys-input.md) |
| `0x8400dec4` | CC 108..115 switch | u8 | While set, the CC handler sends CC 108..115 through the table `0x848c748c` | `0x8f00f900` reads | read | read | research/reports/2026-11-30/loop-end-jump.md | [tape](tape.md) |
| `0x8400dec9` | jack / speaker gate | u8 | 0 = a cable in the jack (speaker off) | read and overridden by loopback | loopback | taken | `loopback_os.h` | [audio](audio.md), [devices](devices.md) |
| `0x8400e074` | "/yaffs2" | text | the mount point | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x8400e090` | "main_task" | text | task name | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8400e09c` | "Keyhandler" | text | task name | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8400e0a8` | "BgWorker" | text | task name | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8400e0b4` | "SeqThread" | text | task name | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8400e0c0` | "GfxThread" | text | task name | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8400e0dc` | "cdc init" | text | a start step name (not seen in logs) | the firmware | firmware string list | read | `research/meter/strings.txt` | [log](log.md) |
| `0x8400e0e8` | "nordic init" | text | a start step name (not seen in logs) | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8400e0f4` | "init rtc" | text | a start step name (not seen in logs) | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8400e100` | "init midi log" | text | a start step name (not seen in logs) | the firmware | firmware string list | read | `research/meter/strings.txt` | [log](log.md) |
| `0x8400e118` | "op1.dev" | text | root marker file checked at start (absent on this unit) | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x8400e120` | "store.mode" | text | root marker file checked at start (absent) | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x8400e12c` | "fazer.unlock" | text | root file that unlocks the fazer effect (present) | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x8400e13c` | "db init" | text | boot step 4 name | the firmware | firmware string list | read | `research/meter/strings.txt` | [boot](boot.md) |
| `0x8400e144` | "scan presets" | text | boot step 5 name | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8400e154` | "init tape" | text | boot step 6 name | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8400e160` | "load clips" | [ourpacks] string — [unitfiles] text | boot step 7 name | the firmware | [ourpacks] strings; [unitfiles] firmware string list | read | research/meter/strings.txt | [log](log.md) |
| `0x8400e16c` | "init disk" | text | boot step 8 name | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8400e178` | "init dsp" | text | boot step 9 name | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8400e184` | "init op1" | text | boot step 10 name | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8400e190` | "load patches" | text | boot step 11 name | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8400e1a0` | "core setup" | text | boot step 12 name | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8400e1ac` | "master params" | text | boot step 13 name | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8400e1bc` | "input handler" | text | boot step 15 name | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8400e1cc` | "init screens" | text | boot step 16 name | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8400e1dc` | "init callbacks" | text | boot step 17 name | the firmware | firmware string list | read | `research/meter/strings.txt` | [boot](boot.md) |
| `0x8400e1ec` | "mfi init" | text | device bring-up line | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8400e1f8` | "codec init" | text | device bring-up line | the firmware | firmware string list | read | `research/meter/strings.txt` | [log](log.md) |
| `0x8400e204` | "CS43131 init" | text | device bring-up line | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8400e214` | "audio init" | text | device bring-up line | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8400e220` | "usb init" | text | device bring-up line | the firmware | firmware string list | read | `research/meter/strings.txt` | [log](log.md) |
| `0x8400e2d0` | "Entering main loop. build date: %s, %s" | [ourpacks] string — [unitfiles] text | main loop banner (never seen in the logs) | the firmware | [ourpacks] strings; [unitfiles] firmware string list | read | research/meter/strings.txt | [log](log.md) |
| `0x8400e2f8` | "battery: %d/100, %dmA, %d.%03dV, %dC" | text | battery status line | the firmware | firmware string list | read | `research/meter/strings.txt` | [log](log.md) |
| `0x8400e320` | "usb: acting power sink. ilim: %dmA" | text | USB sink line | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8400e344` | "usb: acting power source" | text | USB source line | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8400e360` | "os heap now:%dkB min:%dkB" | text | heap line | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8400e37c` | "Event: hp jack inserted" | text | jack event | the firmware | firmware string list | read | `research/meter/strings.txt` | [log](log.md) |
| `0x8400e3b4` | last key event | 16 bytes: code, down, clock lo, clock hi | The last key event; packs copy its two clock words into a key they queue | recstart, miditracks, markers | hasis: read; proven | taken | hasis field-packs (private) packs/recstart/recstart_pack.cpp | [keys-input](keys-input.md) |
| `0x8400e5e4` | "[%s (%d)]: done %llu ms" | text | boot step line format | the firmware | firmware string list | read | `research/meter/strings.txt` | [boot](boot.md), [log](log.md) |
| `0x8400e624` | "yaffs %i kB free" | text | yaffs free line | the firmware | firmware string list | read | `research/meter/strings.txt` | [log](log.md) |
| `0x8400e638` | "init filesystem" | text | boot step 3 name | the firmware | firmware string list | read | `research/meter/strings.txt` | [boot](boot.md) |
| `0x8400e648` | "firmware.version" | text | version file name | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x8400e65c` | "firmware version %s" | text | version line | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x8400e670` | "create controllers" | text | boot step 14 name | the firmware | firmware string list | read | `research/meter/strings.txt` | [boot](boot.md) |
| `0x8400e684` | "enable silabs i2s" | text | I2S line (FM chip) | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8400e698` | "enable nordic i2s" | text | I2S line (BLE chip) | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8400ea3c` | drum controller's table: its key-down handler | u32, a function's address | A word in the drum controller's table: its key-down handler. | replaced by fx train (Faust) with `op1f_fx_key_down` | a place of the profile `third-party/LaP0573_open-field-packs/fx train/profile.json` (address, length and CRC-32 of the stock bytes, which the loader checks before it changes anything) | taken | `third-party/LaP0573_open-field-packs/fx train/profile.json` | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x8400ea40` | drum controller's table: its handler for a key pressed with shift | u32, a function's address | A word in the drum controller's table: its handler for a key pressed with shift. | replaced by fx train (Faust) with `op1f_fx_key_shift` | a place of the profile `third-party/LaP0573_open-field-packs/fx train/profile.json` (address, length and CRC-32 of the stock bytes, which the loader checks before it changes anything) | taken | `third-party/LaP0573_open-field-packs/fx train/profile.json` | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x8400ea44` | drum controller's table: its key-up handler | u32, a function's address | A word in the drum controller's table: its key-up handler. | replaced by fx train (Faust) with `op1f_fx_key_up` | a place of the profile `third-party/LaP0573_open-field-packs/fx train/profile.json` (address, length and CRC-32 of the stock bytes, which the loader checks before it changes anything) | taken | `third-party/LaP0573_open-field-packs/fx train/profile.json` | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x8400ea48` | drum controller's table: its knob handler | u32, a function's address | A word in the drum controller's table: its knob handler. | replaced by fx train (Faust) with `op1f_fx_encoder` | a place of the profile `third-party/LaP0573_open-field-packs/fx train/profile.json` (address, length and CRC-32 of the stock bytes, which the loader checks before it changes anything) | taken | `third-party/LaP0573_open-field-packs/fx train/profile.json` | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x8400f2cc` | mixer controller's table: the function that puts an effect picked in the list on the master / (W3) mixer controller's table, word +0x28 / mixer table word / mixer controller table word +0x28 (our reading) | [faust-interfaces] u32, a function's address — [openfield-base] function pointer / u32 (function pointer) | [faust-interfaces] A word in the mixer controller's table: the function that puts an effect picked in the list on the master. — [openfield-base] The mixer controller's function for an effect picked in the list for the master (stock `0x8c0bb684`, args controller and id); the base puts op1f_fx_master_pick there (sum `0x85566a12`). So the mixer controller's table begins at `0x8400f2a4` (inferred from the +0x28) / a word of the mixer's table that the base replaces — [thirdparty] the controller's "pick a list effect for the master" word; stock `0x8c0bb684`; the base puts `op1f_fx_master_pick` there | [faust-interfaces] replaced by the base (open-field) with `op1f_fx_master_pick` — [openfield-base] the mixer screen / the base's table — [thirdparty] save mod; the base | [faust-interfaces] a place of the profile `profiles/op1f-1.7.3.json` (address, length and CRC-32 of the stock bytes, which the loader checks before it changes anything); [openfield-base] open-field's code, `module/build_r5_base.h` and the profile / open-field's base table (helper report); [thirdparty] save mod note | taken | `profiles/op1f-1.7.3.json`; `module/build_r5_base.h:33`, `module/build_r6d_base_table.s:50` / `module/build_r6d_base_table.s`; session doc | [audio](audio.md), [keys-input](keys-input.md), [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0x8400f330` | mixer key table | char* table | `op1.json` keys of the mixer from `master`; +0x24 `fx_type`, +0x44 `trick_1`, +0x4c `trick_2` | mixer load/save | save mod | taken | `reverse-tricks-m1m2-2026-11-23.md` | [files](files.md) |
| `0x8400f738` | the mixer's shifted key table, keys 45..57 | 13 code words | Shifted key-down targets by key − 45; 54..57 go to the pan reset (`0x8c0bbaa4`: on page 0 the pan word `0x11b01ec0 + 4k` set to 0) | `0x8c0bb9b0` | read (bfin_sweep, ldrmem) | read | research/knowledge/os/keys-input.md | [keys-input](keys-input.md) |
| `0x8400f76c` | the mixer's shifted key table, keys 6..20 | 15 code words | Shifted key-down targets by key − 6: T1..T4 the mute toggles of page 0 (T3 on page 2 the master's effect list) | `0x8c0bb9b0` | read | read | research/knowledge/os/keys-input.md | [keys-input](keys-input.md) |
| `0x8400f874` | the mixer's key-down table | 53 code words, keys 5..57 | Key-down targets by key − 5: 5/6 levels page, 7 EQ, 8 the master's effect, 9 master, 54..57 the knob clicks (`0x8c0bc364`); 12 and 53 the "answer 0" exit | `0x8c0bbef8` | read | read | research/knowledge/os/keys-input.md | [keys-input](keys-input.md) |
| `0x8400f978` | current mode word / current controller (mode) / mode | [faust-interfaces] i32: 3 mixer, 13 signal flow (shift + mixer) — [openfield-base] u32: 0 synth, 1 drum, 2 tape, 3 mixer; 7 while the sequencer's screen is up / u32: 0 synth, 1 drum, 2 tape, 3 mixer | [faust-interfaces] The mode shown; sidechain resets its page when it is not 13 — [openfield-base] The id of the current mode / controller; the base's sequencer controller carries id 7 at its +4 / the unit's mode | [faust-interfaces] read by sidechain once a frame — [openfield-base] read by the base's standing / the firmware; the base's frame | [faust-interfaces] used in code; [openfield-base] open-field's code / open-field's cards source (helper report) | taken | `third-party/LaP0573_open-field-packs/sidechain/build_r4b_duck.cpp`; `module/build_r6_seq.cpp:159` / `module/build_r6d_cards.cpp` | [ui-screens](ui-screens.md) |
| `0x8400ffa8` | "user/synth_presets/" | text | user synth presets folder | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x8400ffbc` | "user/drum_presets/" | text | user drum presets folder | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8401003c` | "revert fazer unlock!" | text | fazer unlock text | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x84010144` | sequencer menu callback word | function pointer | The menu's callback; selects the sequencer for a row | cherd (selects id 7 for its row) | hasis: read | taken | hasis field-packs (private) packs/cherd/cherd_pack.cpp | [other](other.md) |
| `0x840101fc` | signal flow controller's table: its key-down handler | u32, a function's address | A word in the signal flow controller's table: its key-down handler. | replaced by sidechain (Faust) with `op1f_duck_key_down` | a place of the profile `third-party/LaP0573_open-field-packs/sidechain/profile.json` (address, length and CRC-32 of the stock bytes, which the loader checks before it changes anything) | taken | `third-party/LaP0573_open-field-packs/sidechain/profile.json` | [keys-input](keys-input.md), [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0x84010200` | signal flow controller's table: its handler for a key pressed with shift | u32, a function's address | A word in the signal flow controller's table: its handler for a key pressed with shift. | replaced by sidechain (Faust) with `op1f_duck_key_shift` | a place of the profile `third-party/LaP0573_open-field-packs/sidechain/profile.json` (address, length and CRC-32 of the stock bytes, which the loader checks before it changes anything) | taken | `third-party/LaP0573_open-field-packs/sidechain/profile.json` | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x84010204` | signal flow controller's table: its key-up handler | u32, a function's address | A word in the signal flow controller's table: its key-up handler. | replaced by sidechain (Faust) with `op1f_duck_key_up` | a place of the profile `third-party/LaP0573_open-field-packs/sidechain/profile.json` (address, length and CRC-32 of the stock bytes, which the loader checks before it changes anything) | taken | `third-party/LaP0573_open-field-packs/sidechain/profile.json` | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x84010208` | signal flow controller's table: its knob handler | u32, a function's address | A word in the signal flow controller's table: its knob handler. | replaced by sidechain (Faust) with `op1f_duck_encoder` | a place of the profile `third-party/LaP0573_open-field-packs/sidechain/profile.json` (address, length and CRC-32 of the stock bytes, which the loader checks before it changes anything) | taken | `third-party/LaP0573_open-field-packs/sidechain/profile.json` | [keys-input](keys-input.md), [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0x84010218` | tape key held / TAPE held | u8 | [faust-interfaces] Set while the tape key (4) is held — [hasis] TE's tape controller sets it at TAPE's down and clears it at the up | [faust-interfaces] TapeController — [hasis] markers, lanes | [faust-interfaces] Faust's code; [hasis] hasis: read; agrees with firmware-facts; [thirdparty] comment | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_b_record.cpp`; hasis field-packs (private) packs/markers/markers_pack.cpp; green-field `build_b_record.cpp` | [keys-input](keys-input.md), [tape](tape.md) |
| `0x84010250` | tape controller's table: its key-up handler / TapeController vtable: key-up | u32, a function's address / function pointer | A word in the tape controller's table: its key-up handler. The slot of the key-up handler `0x8c0c2158` | replaced by 8 tracks (Faust) with `op1f_tape_key_up`; the key dispatcher calls through it | a place of the profile `third-party/LaP0573_open-field-packs/8 tracks/profile.json` (address, length and CRC-32 of the stock bytes, which the loader checks before it changes anything); Faust's profile | taken | `third-party/LaP0573_open-field-packs/8 tracks/profile.json`, `third-party/LaP0573_open-field-packs/8 tracks/build_r6g_solo.cpp` | [keys-input](keys-input.md), [open-field](open-field.md), [tape](tape.md) |
| `0x8401026c` | `loop` | string | tape file key | - | strings | read | research/meter/strings.txt | [files](files.md) |
| `0x84010274` | `loop_in` | string | tape file key | - | strings | read | research/meter/strings.txt | [files](files.md) |
| `0x8401027c` | `loop_out` | string | tape file key | - | strings | read | research/meter/strings.txt | [files](files.md) |
| `0x8401029c` | `temposyncout` | string | tape file key | - | strings | read | research/meter/strings.txt | [files](files.md) |
| `0x840102ac` | `temposynctype` | string | tape file key | - | strings | read | research/meter/strings.txt | [files](files.md) |
| `0x840102bc` | `mixer_params` | string | tape file key | - | strings | read | research/meter/strings.txt | [files](files.md) |
| `0x8401033c` | `tempobpmdecimal` | string | tape file key | - | strings | read | research/meter/strings.txt | [files](files.md) |
| `0x8401034c` | `tempometronomelevel` | string | tape file key | - | strings | read | research/meter/strings.txt | [files](files.md) |
| `0x84010360` | `tempometronometype` | string | tape file key | - | strings | read | research/meter/strings.txt | [files](files.md) |
| `0x84012458` | main-mode word | i32 | The fallback's mixer key writes 3 here after `0x8c0bce20(3)`; its track keys switch back to the main mode | written by stock's fallback and by sidechain | read by Faust; used in code | taken | `third-party/LaP0573_open-field-packs/sidechain/build_r4b_duck.cpp` | [keys-input](keys-input.md), [ui-screens](ui-screens.md) |
| `0x84012704` | "user/audio/preset_%s/snapshot/%s#%02i.raw" | text | snapshot preset audio path format | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x84012744` | "user/audio/%s/%s_%i.raw" | text | slot audio path format | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x840128f0` | tape-mode key table | table | The tape mode's key dispatcher table; entry 43 = the mic key `0x8c0cedd8` | (context) | hasis: read | taken | hasis field-packs (private) packs/autotune/autotune_pack.cpp | [keys-input](keys-input.md) |
| `0x840134b4` | table of the settings row SYSTEM: its function for the row being chosen, which fills the lines on the right / settings table word (KEYBOARD/SYSTEM/MIDI) | u32, a function's address | [faust-interfaces] A word in the table of the settings row SYSTEM: its function for the row being chosen, which fills the lines on the right. — [openfield-base] one of six words of the settings categories' tables the base replaces to add its lines | [faust-interfaces] replaced by the base (open-field) with `op1f_settings_chosen_system` — [openfield-base] the base's table, `build_r8_options.cpp` | [faust-interfaces] a place of the profile `profiles/op1f-1.7.3.json` (address, length and CRC-32 of the stock bytes, which the loader checks before it changes anything); [openfield-base] open-field's base table (helper report) | taken | `profiles/op1f-1.7.3.json`; `module/build_r6d_base_table.s` | [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0x840134bc` | table of the settings row SYSTEM: its function for a turn of the red knob on a line / settings table word | u32, a function's address | [faust-interfaces] A word in the table of the settings row SYSTEM: its function for a turn of the red knob on a line. — [openfield-base] as above | replaced by the base (open-field) with `op1f_settings_red_system` | [faust-interfaces] a place of the profile `profiles/op1f-1.7.3.json` (address, length and CRC-32 of the stock bytes, which the loader checks before it changes anything); [openfield-base] as above | taken | `profiles/op1f-1.7.3.json`; `module/build_r6d_base_table.s` | [keys-input](keys-input.md), [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0x840134d8` | table of the settings row KEYBOARD: its function for the row being chosen, which fills the lines on the right / settings table word | u32, a function's address | [faust-interfaces] A word in the table of the settings row KEYBOARD: its function for the row being chosen, which fills the lines on the right. — [openfield-base] as above | replaced by the base (open-field) with `op1f_settings_chosen_keyboard` | [faust-interfaces] a place of the profile `profiles/op1f-1.7.3.json` (address, length and CRC-32 of the stock bytes, which the loader checks before it changes anything); [openfield-base] as above | taken | `profiles/op1f-1.7.3.json`; `module/build_r6d_base_table.s` | [keys-input](keys-input.md), [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0x840134e0` | table of the settings row KEYBOARD: its function for a turn of the red knob on a line / settings table word | u32, a function's address | [faust-interfaces] A word in the table of the settings row KEYBOARD: its function for a turn of the red knob on a line. — [openfield-base] as above | replaced by the base (open-field) with `op1f_settings_red_keyboard` | [faust-interfaces] a place of the profile `profiles/op1f-1.7.3.json` (address, length and CRC-32 of the stock bytes, which the loader checks before it changes anything); [openfield-base] as above | taken | `profiles/op1f-1.7.3.json`; `module/build_r6d_base_table.s` | [keys-input](keys-input.md), [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0x840134fc` | table of the settings row MIDI: its function for the row being chosen, which fills the lines on the right / settings table word | u32, a function's address | [faust-interfaces] A word in the table of the settings row MIDI: its function for the row being chosen, which fills the lines on the right. — [openfield-base] as above | replaced by the base (open-field) with `op1f_settings_chosen_midi` | [faust-interfaces] a place of the profile `profiles/op1f-1.7.3.json` (address, length and CRC-32 of the stock bytes, which the loader checks before it changes anything); [openfield-base] as above | taken | `profiles/op1f-1.7.3.json`; `module/build_r6d_base_table.s` | [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0x84013504` | table of the settings row MIDI: its function for a turn of the red knob on a line / settings table word | u32, a function's address | [faust-interfaces] A word in the table of the settings row MIDI: its function for a turn of the red knob on a line. — [openfield-base] as above | replaced by the base (open-field) with `op1f_settings_red_midi` | [faust-interfaces] a place of the profile `profiles/op1f-1.7.3.json` (address, length and CRC-32 of the stock bytes, which the loader checks before it changes anything); [openfield-base] as above | taken | `profiles/op1f-1.7.3.json`; `module/build_r6d_base_table.s` | [keys-input](keys-input.md), [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0x84013564` | `count_in` | string | unit settings key | - | strings | read | research/meter/strings.txt | [files](files.md), [midi-usb](midi-usb.md) |
| `0x84013614` | `midi_clock` | string | unit settings key | - | strings | read | research/meter/strings.txt | [files](files.md), [midi-usb](midi-usb.md) |
| `0x84013638` | `spp_from_loop` | string | unit settings key | - | strings | read | research/meter/strings.txt | [files](files.md), [midi-usb](midi-usb.md) |
| `0x84013740` | settings rows table | table | the settings' six row entries, added by `0x8c0d57a8`; the last row is "monitor"; the base adds PACKS after them | the settings screen; the base | open-field's options source (helper report) | taken | `module/build_r8_options.cpp` | [ui-screens](ui-screens.md) |
| `0x84013834` | synth controller's table: its key-down handler | u32, a function's address | A word in the synth controller's table: its key-down handler. | replaced by fx train (Faust) with `op1f_fx_key_down`; replaced by lfo (Faust) with `op1f_lfo_alone_key_down` | a place of the profile `third-party/LaP0573_open-field-packs/fx train/profile.json` (address, length and CRC-32 of the stock bytes, which the loader checks before it changes anything) | taken | `third-party/LaP0573_open-field-packs/fx train/profile.json`, `third-party/LaP0573_open-field-packs/lfo/profile.json` | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x84013838` | synth controller's table: its handler for a key pressed with shift | u32, a function's address | A word in the synth controller's table: its handler for a key pressed with shift. | replaced by fx train (Faust) with `op1f_fx_key_shift`; replaced by lfo (Faust) with `op1f_lfo_alone_key_shift` | a place of the profile `third-party/LaP0573_open-field-packs/fx train/profile.json` (address, length and CRC-32 of the stock bytes, which the loader checks before it changes anything) | taken | `third-party/LaP0573_open-field-packs/fx train/profile.json`, `third-party/LaP0573_open-field-packs/lfo/profile.json` | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x8401383c` | synth controller's table: its key-up handler | u32, a function's address | A word in the synth controller's table: its key-up handler. | replaced by fx train (Faust) with `op1f_fx_key_up`; replaced by lfo (Faust) with `op1f_lfo_alone_key_up` | a place of the profile `third-party/LaP0573_open-field-packs/fx train/profile.json` (address, length and CRC-32 of the stock bytes, which the loader checks before it changes anything) | taken | `third-party/LaP0573_open-field-packs/fx train/profile.json`, `third-party/LaP0573_open-field-packs/lfo/profile.json` | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x84013840` | synth controller's table: its knob handler | u32, a function's address | A word in the synth controller's table: its knob handler. | replaced by fx train (Faust) with `op1f_fx_encoder`; replaced by lfo (Faust) with `op1f_lfo_alone_encoder` | a place of the profile `third-party/LaP0573_open-field-packs/fx train/profile.json` (address, length and CRC-32 of the stock bytes, which the loader checks before it changes anything) | taken | `third-party/LaP0573_open-field-packs/fx train/profile.json`, `third-party/LaP0573_open-field-packs/lfo/profile.json` | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x84013aec` | `../src/main/ctls/tape_browser_controller.cpp` | string | the tape browser's source file | - | strings | read | research/meter/strings.txt | [ui-screens](ui-screens.md) |
| `0x8401aee0` | "logs/%s" | text | log folder format | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md), [log](log.md) |
| `0x8401af80` | "logs/log_%04d-%02d-%02d_%02d.%02d.%02d_%d.txt" | text | log file name format | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md), [log](log.md) |
| `0x8401afb4` | the frame handed to the display | u16 * | set by `0x8c0e0bf4` | display thread | read | seen | emulator/src/emu.h; emulator/src/live.c | [display](display.md) |
| `0x8401b018` | FM tune busy | word | falls to 0 when the FM chip's "tune complete" interrupt comes | `fm_radio.cpp`; wait at `0x8c0e0f4c` | read | seen | emulator/src/hle_dev.c | [devices](devices.md), [threads](threads.md) |
| `0x8401bd68` | USB mode | [ourpacks] word, 1 connected — [hasis] word; 1 = MIDI can go out | zprobe sends only when it reads 1 | [ourpacks] probes read — [hasis] zprobe | [ourpacks] taken; [hasis] the door, proven | proven | op1f-packs/zsolo/zsolo.cpp; hasis field-packs (private) packs/zprobe/zprobe_pack.cpp | [midi-usb](midi-usb.md), [open-field](open-field.md) |
| `0x8401bd88` | smx_usb.cpp: the MIDI receive function | pointer | `0x8fc8e0a8` (UsbMidi) | `0x8d4e497c` | read; the emulator | seen | | [midi-usb](midi-usb.md) |
| `0x8401c0f8` | smx_usb.cpp: the device events' table | 10 code addresses | events 1..10 of `0x8d4e59f8` | - | read | read | | [midi-usb](midi-usb.md) |
| `0x8401e90c` | a table of code that loads sounds: the function that applies a sound loaded step by step | u32, a function's address | A word in a table of the code that loads sounds: the function that applies a sound loaded step by step. | replaced by fx train (Faust) with `op1f_fx_patch_apply` | a place of the profile `third-party/LaP0573_open-field-packs/fx train/profile.json` (address, length and CRC-32 of the stock bytes, which the loader checks before it changes anything) | taken | `third-party/LaP0573_open-field-packs/fx train/profile.json` | [audio](audio.md), [files](files.md), [open-field](open-field.md) |
| `0x8401ebe0` | TE's clip store edit state | word, 0 idle | [ourpacks] CSSIdle / Lift / Drop — [ff] **`0x8401ebe0`** (word, just before the store's pointer): 0 idle; not 0 while a lift, drop or slide of the clip store runs (`Clips.cpp` asserts name CSSIdle / CSSLift / CSSDrop; `0x8d4ed6fc` tests == 2) The stock tape screen gives no clip its active colour while it is not 0: `0x8d4ed6e4` answers `[0x8401ebe0] == 0`, asked at `0x8fc83d14`. deck v19 reads it — [ff] `0x8401ebe0` not 0 while the store runs a lift, drop or slide (v19); deck v20 also scans the block map while it is not 0 | Clips.cpp; deck reads | [ff] ff status: Read 2026-11-24; [ff] ff status: read + seen | seen | op1f-packs/deck/deck.cpp; research/knowledge/firmware-facts.md | [methods](methods.md), [open-field](open-field.md), [tape](tape.md) |
| `0x8401ebe4` | clip store pointer / s_clips_instance / clip store instance pointer | pointer | [ourpacks] 512 × 28-byte records, has-bits at +0x3800 — [faust-interfaces] The current snapshot's clip store (Clips.cpp), 0 before the first; store = 512 records × 28 bytes (+0 track, +4 four paddings, +0x14 start, +0x18 stop), then the has-clip bitmap at +0x3800 (32 half-words: bit id & 15 of half-word id >> 4) and a count of free records — [hasis] TE's clip store (db2/Clips.cpp): 512 records of 28 bytes from its start ([0] track 0..3, 4 paddings -1, [0x14] start, [0x18] stop, samples); has-bits as halfwords at +0x3800; free count at +0x3840. Holds all 8 tracks' clips with 8 tracks — [ff] `0x8401ebe4` → 512 records of 28 bytes (+0 track, +0x14 start, +0x18 stop, samples), has-bits at +0x3800; a record's index seems to be the clip's `id` in `user/tapeNN.json` (the drawing order seen in the emulator matches) Edits change it at once: deck reads it every frame. Clips.cpp's asserts name it | [ourpacks] deck, lanes read — [faust-interfaces] Clips.cpp; 8 tracks reads it — [hasis] markers, lanes, miditracks | [faust-interfaces] used in code; [hasis] read; layout confirmed on the unit (markers v28); [ff] ff status: Taken (lanes) + read | proven | op1f-packs/deck/deck.cpp; `third-party/LaP0573_open-field-packs/8 tracks/build_k_clips.cpp`; hasis field-packs (private) packs/markers/markers_pack.cpp, packs/lanes/lanes_pack.cpp; research/knowledge/firmware-facts.md | [memory-map](memory-map.md), [open-field](open-field.md), [tape](tape.md) |
| `0x8401ebe8` | text "clips" | C text | Stock's own key for the tape document's clip array; its four Clips.cpp list functions load this address into a register before the db call | Clips.cpp | used in code | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_k_clips.cpp`, `third-party/LaP0573_open-field-packs/8 tracks/build_k_clips.s` | [tape](tape.md) |
| `0x8401ec20` | Clips.cpp asserts | strings | `../src/db2/Clips.cpp` (CSSIdle `0x8401ed5c`, CSSLift `0x8401ed90`, CSSDrop `0x8401edc4`) | - | strings | read | research/meter/strings.txt | [tape](tape.md) |
| `0x8401f080` | "user/album.json" | text | album file | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x8401f0f4` | fazer shown | u8 | [faust-interfaces] Not 0 while fazer is unlocked (the effect list's builder reads it) — [hasis] Not 0 while the unit's effect list shows fazer | [faust-interfaces] GUI — [hasis] snowtrain (wagon 1's list) | [faust-interfaces] Faust's code; [hasis] fx train | taken | `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp`; hasis field-packs (private) packs/snowtrain/snowtrain_pack.cpp | [audio](audio.md), [ui-screens](ui-screens.md) |
| `0x8401f104` | `kerntable` | [ourpacks] string — [unitfiles] text | [ourpacks] the kerning file's key — [unitfiles] kerning key name | the firmware | [ourpacks] strings; [unitfiles] firmware string list | read | research/meter/strings.txt | [files](files.md) |
| `0x8401f138` | "/init_complete" | text | first-start mark (root form) | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x8401f158` | "user/op1.json" | text | settings file | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x8401f2cc` | db2.cpp:146 assert | string | `tape_index != -1` | - | strings | read | research/meter/strings.txt | [log](log.md) |
| `0x8401f2f4` | `user/tape%02d.json` | [ourpacks] string — [unitfiles] text | tape file format (db2) | the firmware | [ourpacks] strings; [unitfiles] firmware string list | read | research/meter/strings.txt | [files](files.md) |
| `0x8401f42c` | "user/init_complete" | text | first-start mark | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x8401f484` | "content/op1.json" | text | factory settings file | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x8401f498` | "content/synth_slots.json" | text | factory synth slots | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8401f4b4` | "user/synth_slots.json" | text | synth slots file | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8401f4cc` | "content/drum_slots.json" | text | factory drum slots | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8401f4e4` | "user/drum_slots.json" | text | drum slots file | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8401f4fc` | `content/tape_index.json` | [ourpacks] string — [unitfiles] text | factory tape index | the firmware | [ourpacks] strings; [unitfiles] firmware string list | read | research/meter/strings.txt | [files](files.md) |
| `0x8401f514` | `user/tape_index.json` | [ourpacks] string — [unitfiles] text | tape index file | the firmware | [ourpacks] strings; [unitfiles] firmware string list | read | research/meter/strings.txt | [files](files.md) |
| `0x8401f52c` | " copy content/audio" | text | first-start copy line | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x8401f58c` | "content/op1_factory.json" | text | type catalogue file | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x8401f5a8` | `content/kerntable.json` | [ourpacks] string — [unitfiles] text | kerning file | the firmware | [ourpacks] strings; [unitfiles] firmware string list | read | research/meter/strings.txt | [files](files.md), [te-design](te-design.md) |
| `0x8401f870` | table of the drum's sound slots: the function that puts a slot's settings onto the sound engine | u32, a function's address | A word in the table of the drum's sound slots: the function that puts a slot's settings onto the sound engine. | replaced by fx train (Faust) with `op1f_fx_apply_drum` | a place of the profile `third-party/LaP0573_open-field-packs/fx train/profile.json` (address, length and CRC-32 of the stock bytes, which the loader checks before it changes anything) | taken | `third-party/LaP0573_open-field-packs/fx train/profile.json` | [audio](audio.md), [files](files.md), [open-field](open-field.md) |
| `0x8401f894` | table of the synth's sound slots: the function that puts a slot's settings onto the sound engine | u32, a function's address | A word in the table of the synth's sound slots: the function that puts a slot's settings onto the sound engine. | replaced by fx train (Faust) with `op1f_fx_apply_synth` | a place of the profile `third-party/LaP0573_open-field-packs/fx train/profile.json` (address, length and CRC-32 of the stock bytes, which the loader checks before it changes anything) | taken | `third-party/LaP0573_open-field-packs/fx train/profile.json` | [audio](audio.md), [files](files.md), [open-field](open-field.md) |
| `0x8401f940` | `"knobs"` | string | the member name TE's load of a synth sound's knob words asks its document for (`0x8d4f70fa`) | read by `0x8d4f70ee` | `ldrmem str` | read | guitar 2 (2026-11-26) | [audio](audio.md) |
| `0x84020000` | the partition table's page / (the page holding the eMMC partition table) | 4 KiB | [emulator] the capture kit's `partition-table.bin` region; holds emmc_partition's table at `0x84020c4c` — [research] The image-data page that holds `emmc_partition.cpp`'s table (the table at `0x84020c4c`): 16 entries; the capture decodes name, start sector, sectors and the open byte | [emulator] the tape engine — [research] the partition open / close; zcap reads | [emulator] capture format; [research] zcap MEM read on the unit (both runs) | proven | emulator/src/hle.c; research/unit-capture.md; unit/capture/2026-11-24/memory/partitions.json | [memory-map](memory-map.md) |
| `0x840200b0` | `tape%02d.raw` | [ourpacks] string — [unitfiles] text | raw tape partition name format | the firmware | [ourpacks] strings; [unitfiles] firmware string list | read | research/meter/strings.txt | [files](files.md) |
| `0x840200cc` | "tape%02d" | text | tape folder format | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x84020234` | `user/tape%02d.json` | [ourpacks] string — [unitfiles] text | [ourpacks] a second copy — [unitfiles] tape file format | the firmware | [ourpacks] strings; [unitfiles] firmware string list | read | research/meter/strings.txt | [files](files.md) |
| `0x84020248` | `content/tape01/tape.json` | [ourpacks] string — [unitfiles] text | empty tape template | the firmware | [ourpacks] strings; [unitfiles] firmware string list | read | research/meter/strings.txt | [files](files.md) |
| `0x840203fc` | `user/tape%02d_map.bin` | [ourpacks] string — [unitfiles] text | tape map file format | the firmware | [ourpacks] strings; [unitfiles] firmware string list | read | research/meter/strings.txt | [files](files.md) |
| `0x840204f4` | "Failed to allocate chunk buffer for cloning" | string | - | - | strings | read | research/meter/strings.txt | [log](log.md) |
| `0x8402054c` | `user/tape_index.json` | string | a second copy | - | strings | read | research/meter/strings.txt | [files](files.md) |
| `0x84020598` | tape_index.cpp asserts | strings | partition bounds | - | strings | read | research/meter/strings.txt | [files](files.md) |
| `0x84020658` | "content/" | text | content prefix | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x84020664` | "user/" | text | user prefix | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x84020c00` | partition table page | 4 KiB | the page holding the eMMC raw partition table (16 entries) | the disk layer | capture manifest | proven | `unit/capture/2026-11-24-run2/manifest.json` | [memory-map](memory-map.md), [tape](tape.md) |
| `0x84020c4c` | emmc_partition's table / eMMC partition table / Raw eMMC partitions | [emulator] 16 x 20 bytes — [ourpacks] 16 × 20 bytes | [emulator] word0, start (+4) and size (+8) in 512 KiB units, open byte (+0x10) — [ourpacks] {name pointer, start, length (512 KiB units), -, open byte at +16} — [ff] table of 16 x 20 bytes at `0x84020c4c` (+4 start, +8 size in 512 KiB units, +0x10 open); tape N = partition N-1 at 4 GiB + (N-1) GiB, 1 GiB each — [ff] offset and bytes whole sectors (else an error path), partition < 16, the partition open (`[0x84020c4c + 20 × p + 0x10]`, else an error path); takes the disk lock (`0x8c0a2928`, released by `0x8c0a2940`) for each 4 KiB-aligned piece, reads synchronously through the RSI driver (which retries for ever) Conf.: read | [emulator] the firmware fills it; read by the tape engine — [ourpacks] capture.mjs reads | ff status: Read in the emulator's memory; `src/disk/emmc_partition.cpp`; read `0x8d5004bc` (partition, offset, len, buffer), RSI block functions `0x8c06004c`, `0x8c0600d8`, writes `0x8c060ad8`, `0x8c060b88` | seen | emulator/src/hle_dev.c; research/emulator.md; scripts/capture/capture.mjs; research/knowledge/firmware-facts.md | [files](files.md), [memory-map](memory-map.md), [other](other.md), [tape](tape.md) |
| `0x84020d8c` | `tape01.raw`..`tape08.raw` | strings | partition names | - | strings | read | research/meter/strings.txt | [files](files.md) |
| `0x84020e2c` | clipboard partition names | 4 × 24-byte texts | "clipboard/track_1.raw" .. "_4.raw" | the lift helper and drops open them | Faust's code | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_b_edit.cpp` | [files](files.md), [tape](tape.md) |
| `0x84021858` | yaffs's device | pointer | the device te-drv's sync hands to `0x8c0a8cd8` | yaffs's background worker | read | read | emulator/src/hle_fs.c | [files](files.md), [threads](threads.md) |
| `0x84026dc8` | random latch | u8 | Set at the stage's start; the first random-LFO apply of the block takes it and leaves a value for the page | audio | Faust's code | taken | `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp` | [audio](audio.md) |
| `0x84027594` | the delay's size table | u32[6] | 44100 >> table[5 - (knob word 0 >> 27)] is the delay's length in frames; beside the strings `../src/dsp/Dssd.cpp`, `bad DssdSize %i => %i` (`0x840275c0`) | the delay's process `0x8d50621c` | read | research/reports/2026-11-27/dssd-crash.md | [audio](audio.md) |
| `0x8402760c` | a data-region fill | 550,456 bytes zero fill | a large uninitialised block inside the first data region | - | LDR | read | emulator/tools/ldr.py | [memory-map](memory-map.md) |
| `0x8402960c` | mother regions base | address | Mother state at base + 0x42318 × index | mother process | Faust's code | taken | `third-party/LaP0573_open-field-packs/fx train/build_h_regions.s`, `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x840addec` | tremolo keep word | 1 word | The tremolo LFO's step | tremolo LFO | Faust's code | taken | `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x840addf8` | tremolo LFO class | vtable | The tremolo's voice class | - | Faust's code | taken | `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x840adf14` | midi LFO voice class | vtable | - | - | Faust's code | taken | `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp` | [audio](audio.md) |
| `0x840adf4c` | midi LFO fx-side class | vtable | fx train tells the midi kind's fx-side object by it | - | Faust's code | taken | `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp`, `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp` | [audio](audio.md) |
| `0x840ae078` | element LFO voice class | vtable | - | - | Faust's code | taken | `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp` | [audio](audio.md) |
| `0x840ae0b0` | element LFO fx-side class | vtable | - | - | Faust's code | taken | `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp`, `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp` | [audio](audio.md) |
| `0x840ae220` | random LFO voice class | vtable | - | - | Faust's code | taken | `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp` | [audio](audio.md) |
| `0x840ae258` | random LFO fx-side class | vtable | - | - | Faust's code | taken | as above | [audio](audio.md) |
| `0x840ae384` | value LFO voice class | vtable | - | - | Faust's code | taken | `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp` | [audio](audio.md) |
| `0x840ae3bc` | value LFO fx-side class | vtable | - | - | Faust's code | taken | `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp`, `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp` | [audio](audio.md) |
| `0x840ae518` | velocity LFO voice class | vtable | word 4: the velocity method | - | Faust's code | taken | `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp` | [audio](audio.md) |
| `0x840ae550` | velocity LFO fx-side class | vtable | - | - | Faust's code | taken | as above | [audio](audio.md), [memory-map](memory-map.md) |
| `0x840ae684` | terminal effect class | vtable | The terminal's vtable, written at +0 by its construction sequence | - | Faust's code | taken | `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x840af848` | effect parameter names / effect value names | [faust-interfaces] const char*[11][4] — [hasis] char* x 4 per type | [faust-interfaces] Four name pointers per effect type — [hasis] The firmware's names of each effect type's four values | [faust-interfaces] param_name — [hasis] snowtrain (values page) | [faust-interfaces] Faust's code; [hasis] tape train | taken | `third-party/LaP0573_open-field-packs/fx train/build_r5_lfopage.cpp`; hasis field-packs (private) packs/snowtrain/snowtrain_pack.cpp, snow_track.h | [audio](audio.md), [memory-map](memory-map.md), [ui-screens](ui-screens.md) |
| `0x840af8fe` | tape speed range descriptor | data | the range `0x8d50ff34` holds the speed to | speed step | save mod | taken | session doc | [tape](tape.md) |
| `0x840af940` | LFO knob table: tremolo (0) / LFO descriptors | [unitfiles] s16 × 3 × 8 (48 B) — [faust-interfaces] 48 bytes a kind, 6 a parameter (signed half-words) | [unitfiles] min, max, a third value for each of 8 parameters (audio.md) — [faust-interfaces] The lowest and highest value of each LFO parameter, filled at boot | [unitfiles] the firmware; fx train reads — [faust-interfaces] the converter | [unitfiles] fx train's log; [faust-interfaces] Faust's code | proven | `D/logs/*.txt`; `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp`, `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x840af970` | LFO knob table: value (1) | 48 B | as above | fx train reads | log | proven | `D/logs/*.txt` | [audio](audio.md) |
| `0x840af9a0` | LFO knob table: random (2) | 48 B | as above | fx train reads | log | proven | `D/logs/*.txt` | [audio](audio.md) |
| `0x840af9d0` | LFO knob table: element (3) | 48 B | as above | fx train reads | log | proven | `D/logs/*.txt` | [audio](audio.md) |
| `0x840afa00` | LFO knob table: midi (4) | 48 B | as above | fx train reads | log | proven | `D/logs/*.txt` | [audio](audio.md) |
| `0x840afa30` | LFO knob table: velocity (5) | 48 B | as above | fx train reads | log | proven | `D/logs/*.txt` | [audio](audio.md) |
| `0x840afe60` | effect knob table: delay (0) / effect descriptors / effect knob rows | [faust-interfaces] 48 bytes a type, 6 a parameter — [openfield-base] 48 bytes a type, 6 a knob: three halfwords, the lowest (signed), the highest (unsigned), the fine step — [hasis] 48 bytes a type: 8 x {lowest, highest, step} shorts — [thirdparty] 11 × 48 bytes | [unitfiles] min, max, third value × 8 parameters — [faust-interfaces] (lowest signed, highest, step) per parameter, read by the converter; the image's static rows read (0, 0, step) — [openfield-base] The knob travel of each effect type; a row with highest ≤ lowest has no span — [hasis] Each effect type's value rows (a row not filled holds nothing) — [thirdparty] per effect type, 6 bytes a knob (low i16, high u16) | [unitfiles] fx train reads — [faust-interfaces] the converter, the random preset job — [openfield-base] read by the base at its first frame — [hasis] snowtrain (knob law `0x8d511d24`, per cent) — [thirdparty] filled at start; save mod, the base read it | [unitfiles] log; [faust-interfaces] Faust's code; [openfield-base] open-field's code; [hasis] tape train; [thirdparty] save mod | proven | `D/logs/*.txt`; `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp`; `module/build_r6d_effects.cpp:71,194,1250`; hasis field-packs (private) packs/snowtrain/snowtrain_pack.cpp, snow_track.h; `save-mod.cpp` | [audio](audio.md), [log](log.md), [memory-map](memory-map.md) |
| `0x840afe90` | effect knob table: grid (1) | 48 B | as above | fx train reads | log | proven | `D/logs/*.txt` | [audio](audio.md) |
| `0x840afec0` | effect knob table: punch (2) | 48 B | as above; amps reads its rows too | fx train, amps | log | proven | `D/logs/*.txt` | [audio](audio.md) |
| `0x840afef0` | effect knob table: phone (3) | 48 B | as above | fx train | log | proven | `D/logs/*.txt` | [audio](audio.md) |
| `0x840aff20` | effect knob table: spring (4) | 48 B | as above | fx train | log | proven | `D/logs/*.txt` | [audio](audio.md) |
| `0x840aff50` | effect knob table: mother (5) | 48 B | as above | fx train | log | proven | `D/logs/*.txt` | [audio](audio.md) |
| `0x840aff80` | effect knob table: nitro (6) | 48 B | as above | fx train | log | proven | `D/logs/*.txt` | [audio](audio.md) |
| `0x840affb0` | effect knob table: cwo (7) | 48 B | as above | fx train | log | proven | `D/logs/*.txt` | [audio](audio.md) |
| `0x840affe0` | effect knob table: vocoder (8) | 48 B | as above | fx train | log | proven | `D/logs/*.txt` | [audio](audio.md) |
| `0x840b0010` | effect knob table: terminal (9) | 48 B | as above | fx train | log | proven | `D/logs/*.txt` | [audio](audio.md) |
| `0x840b0040` | effect knob table: fazer (10) | 48 B | as above | fx train | log | proven | `D/logs/*.txt` | [audio](audio.md) |
| `0x840b086c` | "-" | text | Stock's dash | LFO pages | Faust's code | taken | `third-party/LaP0573_open-field-packs/fx train/build_r5_lfopage.cpp` | [memory-map](memory-map.md), [ui-screens](ui-screens.md) |
| `0x840b0bec` | bss | 8,467,200 bytes | zero fill to `0x848c3eec` | - | LDR | read | emulator/tools/ldr.py | [memory-map](memory-map.md), [tape](tape.md) |
| `0x848c3eec` | the second data region | records and fills to `0x8491c7d4` | holds the CPLB tables, the switch tables, the RTC's base date, the controller's table | - | LDR | read | emulator/tools/ldr.py | [memory-map](memory-map.md), [tape](tape.md) |
| `0x848c5270` | note pitch table | u32[128]: a note's own pitch word (linear: an octave up doubles it; held below 2^31) | The pitch word of each MIDI note, as the bend takes it | read by the base's op1f_seq_pitch | open-field's code | taken | `module/build_r6_seq.cpp:157,962` | - |
| `0x848c5bc0` | clipboard content names | const char* × 6 | "", tape, drum, sampler, synth, synth_drum: the clipboard state's content index to the name written in "content" | clipboard writer | used in code | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_k_clip.cpp` | [files](files.md), [tape](tape.md) |
| `0x848c5c48` | "user/clipboard.json" | text | clipboard file | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x848c5c5c` | audio_clipboard.cpp asserts | strings | - | - | strings | read | research/meter/strings.txt | [log](log.md) |
| `0x848c5fd8` | "content/audio/store/store01.raw" | text | store audio 1 | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x848c6058` | the padding store's head | i32, 0..1999 | the ring slot the next padding takes; `0x848c605c` beside it is `last_id` | padding_save, the index's load and save | read | read | research/reports/2026-11-30/tape-shelf.md | [tape](tape.md) |
| `0x848c60ac` | `user/padding_index.json` | [ourpacks] string — [unitfiles] text | padding index file | the firmware | [ourpacks] strings; [unitfiles] firmware string list | read | research/meter/strings.txt | [files](files.md) |
| `0x848c71fc` | click play flag / Click flags | u8 | `0x848c71fc` (play), `0x848c71fd` (accent) Written right after M1 | the metronome block writes; the sounds' caller reads | ff status: Read | read | research/meter/report.md 1d; research/knowledge/firmware-facts.md | [tempo-sync](tempo-sync.md) |
| `0x848c71fd` | click accent flag | u8, 0/1 | - | written at `0x8f00f1a2`, `0x8f00f21a`; sound 0 reads; meter's M4 reads | read | read | op1f-packs/meter/meter.cpp | [open-field](open-field.md), [tempo-sync](tempo-sync.md) |
| `0x848c7200` | metronome sound type / The click dot (`metronomeclick`) | word, 0/1 | [ff] `0x848c7200` (word; setter `0x8f00f240`) 0: `0x8f00ee44`, 1: `0x8f00ecf4` — [ff] shown while the sound `[0x848c7200]` is 0, hidden otherwise | `0x8f00f240` writes; the block function, the BPM page, meter read | ff status: Read (`0x8fc374e4`) + emulator + **the unit's shot** 2026-11-23 22:18 (the dot lit on sound 0); it is not a beat flash | read | op1f-packs/meter/meter.cpp; research/knowledge/firmware-facts.md | [open-field](open-field.md), [tempo-sync](tempo-sync.md), [ui-screens](ui-screens.md) |
| `0x848c7204` | the beat function's last position | word, frames | The tape's position at the beat function's last call (the position less 32 after `0x8f00f02c`) | the beat function `0x8f00ef54`, `0x8f00f02c` | read | read | research/meter/notes.md (v10) | [tempo-sync](tempo-sync.md) |
| `0x848c7208` | the click hold | word | Counted down by 1 each block while above 0 (`0x8f00f17c`); a tape click's play flag is (this == 0). What sets it is not read | the block function | read | read | research/meter/notes.md (v10) | [tempo-sync](tempo-sync.md) |
| `0x848c720c` | (metronome, unnamed) | byte | Written by the block function's path | - | read (sweep) | inferred | research/meter/sw_metro.txt | [tempo-sync](tempo-sync.md) |
| `0x848c7210` | metronome.cpp:211 assert | string | `level >= 0 && level <= 32768` | - | strings | read | research/meter/strings.txt | [tempo-sync](tempo-sync.md) |
| `0x848c732c` | MIDI volume pair | {lo, hi} i16 | 0..32767: the range a MIDI volume 0..127 is scaled into | stock's MIDI mixer handler | Faust's code | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_b_mix.cpp` | [audio](audio.md), [midi-usb](midi-usb.md) |
| `0x848c7330` | MIDI pan pair | {lo, hi} i16 | −16384..16384 | as above | Faust's code (the table's second word) | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_b_mix.cpp` | [audio](audio.md), [midi-usb](midi-usb.md) |
| `0x848c74ac` | MIDI CC 82..88's table | 7 code addresses | Previous / next bar, the tape's start, the tape's end (6:00), loop in / out at the head, the loop's toggle | `0x8f00f900` reads | read | read | research/reports/2026-11-30/loop-end-jump.md | [tape](tape.md) |
| `0x848c7560` | engine voice-getter jump table | table | Used by the switch `0x8f0112e8` | (context) | hasis: read | taken | hasis field-packs (private) common/addrs.h | [audio](audio.md) |
| `0x848cbc1c` | Pd (phase) voice vtable | vtable | Slot 3 voice start `0x8f0194c2`; slot 7 returns 1 (polyphonic) | Oberon | hasis: read | taken | hasis field-packs (private) common/addrs.h | [audio](audio.md) |
| `0x848cbd20` | voltage voice vtable | vtable | voltage (type 13, Slump.cpp): poly (slot 7 returns 1), all 8 knob rows 0..32767 | oberon's host | hasis: read | taken | hasis field-packs (private) common/addrs.h | [audio](audio.md) |
| `0x848cbe40` | synth sampler voice vtable | vtable | +8 the render `0x8f01a4e0`, +0x14 `0x8f01a2d0`, +0x1c `0x8f01a224`; the `0x8d5114xx` words shared with dsynth's and phase's tables | the engines' call site `0x11a04776` | read (2026-12-01) | read | this study | [synth-sampler](synth-sampler.md) |
| `0x848cc9ac` | dsynth voice vtable | vtable | dsynth's slot 7 returns 0 | engine packs | hasis: read | taken | hasis field-packs (private) common/addrs.h | [audio](audio.md) |
| `0x848ce514` | USB audio mode | u32 | ==1 selects the buffer loopback peaks | read by loopback | loopback | taken | `loopback_os.h` | [audio](audio.md), [midi-usb](midi-usb.md) |
| `0x848ce51c` | playhead the audio follows | int samples | Written by set position `0x8f01ff94` | (context) | hasis: read | taken | hasis field-packs (private) packs/markers/markers_pack.cpp | [tape](tape.md) |
| `0x848ce51c` | the seek's mailbox | i32 samples, -1 none | set-position stores the target; the audio side takes it and writes -1 (store at `0x8f02038e`) | set-position writes; the audio side reads and clears | emulator watch | seen | research/reports/2026-11-30/loop-end-jump.md | [tape](tape.md) |
| `0x848ce520` | tape grid level | u32, 0..3 | `0x848ce520` (0..3; shift + stop adds 1) Ticks a bar {1, 2, 4, 8} in 4/4; meter replaces the table | shift + stop writes; grid drawing, grid step, deck read | ff status: Read + proved | proven | research/meter/report.md; op1f-packs/deck/deck.cpp; research/knowledge/firmware-facts.md | [open-field](open-field.md), [tape](tape.md), [tempo-sync](tempo-sync.md) |
| `0x848ce524` | a byte set at every transport change | u8 | Written 1 by `0x8c0c1a5e` (in `0x8c0c1a3c`, called from `0x8c0c1fac`) at every STOP and PLAY; cleared in the global key-up function when a wind ends | TE's STOP tail, PLAY | emulator watch | seen | research/reports/2026-11-30/loop-end-jump.md | [tape](tape.md) |
| `0x848ce528` | record state | [ourpacks] int — [hasis] word: REC down from idle 2 (5 with shift), REC up from 2 / 5 -> 0 (seen 2026-11-24: REC up leaves 5); 3, 4, 6 recording | [ourpacks] 2/5 REC held; 3/4/6 recording — [hasis] The keyboard's start (`0x8f01e598`) reads 2 / 5 as waiting (it is the key poster's at-once test; the key start is `0x8c0cd55c`, 2 alone: keys-input.md) — [ff] `0x848ce528` (0 idle, 2 REC held, 5 shift+REC armed, 3/4/6 recording, 8 playing) | [ourpacks] deck reads — [hasis] recstart, markers, miditracks, lanes, snap, cherd | [ourpacks] taken; [hasis] hasis: read; proven; [ff] ff status: Read | read | op1f-packs/deck/deck.cpp; hasis field-packs (private) packs/recstart/recstart_pack.cpp; research/knowledge/firmware-facts.md | [open-field](open-field.md), [tape](tape.md) |
| `0x848ce52c` | `version` | - | From: `[0x848ce52c]` also the `round` flag of the tempo setter | - | - | - | research/knowledge/firmware-facts.md | [files](files.md), [tempo-sync](tempo-sync.md) |
| `0x848ce530` | tape level pair | 2 × i16, Q15 | Low half the current level, high half the target | the tape driver | Faust's code | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_b_play.cpp` | [tape](tape.md) |
| `0x848ce538` | recording byte / (a byte markers tests as "REC") | u8 | [faust-interfaces] Not 0 while the L1 record function records — [hasis] Not 0: markers refuses a chunk move ("REC") | [faust-interfaces] the L1 record function — [hasis] markers | [faust-interfaces] Faust's code; [hasis] hasis: read | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_b_storage.cpp`; hasis field-packs (private) packs/markers/markers_pack.cpp | [tape](tape.md) |
| `0x848ce55c` | scrub's limit | int samples | Lies past the last clip (markers v18 used it as the end of what is recorded; loops ran into silence) | (none now) | hasis: read; unit | taken | hasis field-packs (private) packs/markers/markers_pack.cpp | [tape](tape.md) |
| `0x848ce570` | tape_c.cpp asserts | strings | incl. the tape-speed index assert `0x848ce7d4` | - | strings | read | research/meter/strings.txt | [log](log.md) |
| `0x848ce930` | "[invalid tape rec pos] ..." | string | - | - | strings | read | research/meter/strings.txt | [log](log.md) |
| `0x848ceb8c` | "do_lift: ch=%d, start=%d, end=%d (lifting %d frames)" | string | - | - | strings | read | research/meter/strings.txt | [log](log.md) |
| `0x848ced20` | "do_drop: src_ch=%d, dst_ch=%d, start=%d, framecount=%d" | string | - | - | strings | read | research/meter/strings.txt | [log](log.md) |
| `0x848ced58` | tape cache LRU head | StSlot* | [faust-interfaces] The cache's LRU list head — [hasis] The head of the cache slots' list. Slot: valid u8 +0, stale +1, write_pending +2, dirty u16 +4, logical short +6, index u16 +8, frame_pos int +12, data ptr +16, next +20 | [faust-interfaces] tape_chunks_init, chunks_service — [hasis] markers (E0 log, chunk move guard) | [faust-interfaces] Faust's code; [hasis] read (D: the fields mark_range reads) + 8 tracks' sources (F) | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_b_cache.cpp`; hasis field-packs (private) packs/markers/markers_pack.cpp | [tape](tape.md) |
| `0x848ced5c` | LRU tail | Slot* | The tail | as above | Faust's code | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_b_cache.cpp` | [tape](tape.md) |
| `0x848ced60` | slot_by_logical | 969 × Slot* | The slot of each logical chunk, or 0 | slot_for_logical reads | Faust's code | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_b_cache.cpp` | [tape](tape.md) |
| `0x848cfc84` | cache init flag | u8 | 0 during tape_chunks_init, 1 after | tape_chunks_init | Faust's code | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_b_cache.cpp` | [tape](tape.md) |
| `0x848cfcec` | open tape / current tape index / The tape TE has open | [ourpacks] int, −1..7 — [hasis] int: -1 none, 0..7 = tape 1..8 | [hasis] Read by `0x8fc219a8`, set by `0x8fc219bc` — [ff] `[0x848cfcec]` (0..7, -1 none; `0x8fc219a8` answers it); tape N is partition N − 1 Conf.: read + seen | [ourpacks] deck reads — [hasis] lanes (A_TAPE_INDEX), markers | [ourpacks] taken; [hasis] proven (S) | taken | op1f-packs/deck/deck.cpp; hasis field-packs (private) common/addrs.h; research/knowledge/firmware-facts.md | [open-field](open-field.md), [tape](tape.md) |
| `0x848cfcf4` | `tape%02d.raw` | [ourpacks] string — [unitfiles] text | raw tape partition name format (tape_io) | the firmware | [ourpacks] strings; [unitfiles] firmware string list | read | research/meter/strings.txt | [files](files.md) |
| `0x848cfda8` | tape_io.cpp:43 assert | string | - | - | strings | read | research/meter/strings.txt | [log](log.md) |
| `0x848cff68` | "Failed to allocate chunk for write" | string | - | logged at `0x8fc21ea8` | strings | read | research/meter/strings.txt | [log](log.md), [tape](tape.md) |
| `0x848cff90` | undo snapshot index / current snapshot / live undo record number | [ourpacks] u32, 0..7 — [faust-interfaces] i32 0..7 — [hasis] int 0..7 | [faust-interfaces] The live record's index — [hasis] TE's undo depth / snapshot index; +4 how many, +8 the allocator's cursor, +0xc a byte "the map wants saving" — [ff] `0x848cff90`, 0..7: each lift, drop and split moves it on; at 7 it stays (oldest dropped) deck's debug log | [ourpacks] tape edits write; deck reads — [faust-interfaces] undo/redo, take_snapshot — [hasis] markers, miditracks, lanes (undo/redo by its change) | [faust-interfaces] Faust's code; [hasis] read (D); proven (S); [ff] ff status: Taken | proven | op1f-packs/deck/deck.cpp; `third-party/LaP0573_open-field-packs/8 tracks/build_b_storage.cpp`; hasis field-packs (private) packs/markers/markers_pack.cpp; research/knowledge/firmware-facts.md | [open-field](open-field.md), [tape](tape.md) |
| `0x848cff94` | snapshot count / undo records held | [faust-interfaces] i32 1..8 — [hasis] int | [faust-interfaces] Records in use — [hasis] How many records | [faust-interfaces] snapshot functions — [hasis] markers (log) | [faust-interfaces] Faust's code; [hasis] hasis: read | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_b_storage.cpp`; hasis field-packs (private) packs/markers/markers_pack.cpp | [tape](tape.md) |
| `0x848cff98` | alloc cursor / chunk allocator cursor | [faust-interfaces] i32 0..8191 — [hasis] int | The allocator's next-fit cursor; 0 at every tape load | [faust-interfaces] alloc_chunk — [hasis] markers (log) | [faust-interfaces] Faust's code; [hasis] hasis: read | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_b_storage.cpp`; hasis field-packs (private) packs/markers/markers_pack.cpp | [tape](tape.md) |
| `0x848cff9c` | map dirty / map wants saving | u8 | The block map must be saved | [faust-interfaces] mark_map_dirty sets; save clears — [hasis] markers (log) | [faust-interfaces] Faust's code; [hasis] hasis: read | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_b_storage.cpp`; hasis field-packs (private) packs/markers/markers_pack.cpp | [tape](tape.md) |
| `0x848d009c` | tape_snapshots.cpp asserts and texts | strings | "Cannot undo ..." `0x848d053c`, "Cannot redo ..." `0x848d0564`; the file name `0x848d0408` | - | strings | read | research/meter/strings.txt | [tape](tape.md) |
| `0x848d0678` | "user/tape%02d_map.tmp" | text | tape map temporary file format | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x848d06bc` | "user/tape%02d_map.bin" | text | tape map file format (tape_snapshots) | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x848d07c0` | xfade valid mask | u32 bits 0-3 | The loop buffers of tracks 1-4 are computed | the crossfade compute sets; the mark functions clear | Faust's code | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_b_xfade.cpp` | [tape](tape.md) |
| `0x848d07c4` | xfade dirty mask | u32 bits 0-3, init 0xF | They need a recompute | the mark functions set; the compute clears | Faust's code | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_b_xfade.cpp` | [tape](tape.md) |
| `0x848d23b4` | the last knob clicked | i32, 0..3 | Written by `0x8fc25198` at every click | `0x8fc25198` | read | read | research/knowledge/os/keys-input.md | [keys-input](keys-input.md) |
| `0x848d2540` | current screen id / screen shown / current screen | u32: the id of the screen shown / u32 screen id | [faust-interfaces] The id of the screen the GUI shows — [openfield-base] the screen shown now | [faust-interfaces] GUI — [openfield-base] read by the base's controller (its screen function answers it) / the firmware; the base's frame | [faust-interfaces] Faust's code; [openfield-base] open-field's code / as above | taken | `third-party/LaP0573_open-field-packs/fx train/build_r5_lfopage.cpp`; `module/build_r6_seq.cpp:160` / `module/build_r6d_cards.cpp` | [ui-screens](ui-screens.md) |
| `0x848d258c` | Screen.cpp asserts | strings | - | - | strings | read | research/meter/strings.txt | [ui-screens](ui-screens.md) |
| `0x848d2af0` | "palette.svg" | text | palette picture | the firmware | firmware string list | read | `research/meter/strings.txt` | [te-design](te-design.md) |
| `0x848d2bb4` | "color-classic.svg" | text | classic colour picture | the firmware | firmware string list | read | `research/meter/strings.txt` | [te-design](te-design.md) |
| `0x848d2e30` | `op_font_34.svg` | [ourpacks] string — [unitfiles] text | font picture | the firmware | [ourpacks] strings; [unitfiles] firmware string list | read | research/meter/strings.txt | [files](files.md), [te-design](te-design.md) |
| `0x848d3138` | "content/guide/%i/%i" | text | guide page path format | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x848d3214` | "content/guide/index.txt" | text | guide index file | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x848d3314` | "loaded user guide (%lu chapters)" | text | guide loaded line | the firmware | firmware string list | read | `research/meter/strings.txt` | [log](log.md) |
| `0x848d43e4` | light threshold | float 0.9 | A signal-flow bracket at or above this level takes the palette's word at +0x38 | signal-flow screen | used in code | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_e_screens.cpp` | [ui-screens](ui-screens.md) |
| `0x848d4668` | `tempo.svg` | [ourpacks] string — [unitfiles] text | tempo screen picture | [ourpacks] the tempo screen loads it — [unitfiles] the firmware | [ourpacks] strings; [unitfiles] firmware string list | read | research/meter/strings.txt | [ui-screens](ui-screens.md) |
| `0x848d4690` | `beatmatch`, `beatmatchicon`, `metronomeicon`, `metronomelevel`, `metronomeclick` | strings | tempo.svg node names | the tempo screen | strings | read | research/meter/strings.txt | [ui-screens](ui-screens.md) |
| `0x848d47f0` | TempoScreen.cpp:205 assert | string | `level >= 0.f && level <= 1.f` | - | strings | read | research/meter/strings.txt | [ui-screens](ui-screens.md) |
| `0x848d7138` | the count-in popup's class table | table | Its +8 the update `0x8fc5fc10`, its +0xc the draw `0x8fc5fc5c`; written into the popup by `0x8fc5fcd0` | `0x8fc5fcd0` | read (`fw_xref`) | read | research/meter/notes.md (v10) | [tempo-sync](tempo-sync.md), [ui-screens](ui-screens.md) |
| `0x848d7a2c` | "fazer fx unlocked!" | text | fazer unlocked text | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x848d8668` | a table of firmware's: the function that says, for a screen, whether the notice that the sequencer is off stands over it / (table word) the "sequencer off" notice's matcher / notice table word | [faust-interfaces] u32, a function's address — [openfield-base] a function pointer in a firmware table / u32 (function pointer) | [faust-interfaces] A word in a table of the firmware's: the function that says, for a screen, whether the notice that the sequencer is off stands over it. — [openfield-base] Holds the address of the function that says, for a screen, whether the notice that the sequencer is off stands over it (stock `0x8fc681a0`); the base puts op1f_seq_overlay_is there (sum `0x6c7f59d7`) / a word of the notices' table that the base's table replaces (a `word` place) | [faust-interfaces] replaced by the base (open-field) with `op1f_seq_overlay_is` — [openfield-base] the display thread, every frame / the base's table | [faust-interfaces] a place of the profile `profiles/op1f-1.7.3.json` (address, length and CRC-32 of the stock bytes, which the loader checks before it changes anything); [openfield-base] the profile and open-field's code / open-field's base table (helper report) | taken | `profiles/op1f-1.7.3.json`; `module/build_r6d_base_table.s:33` / `module/build_r6d_base_table.s` | [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0x848d8f3c` | "id.svg" | text | picture named but absent from the disk | the firmware | firmware string list | read | `research/meter/strings.txt` | [te-design](te-design.md) |
| `0x848d9ce0` | tape view target scale | float px a second | Written by `0x8fc8265c` each animation step (40, or fitted to the loop); starts at 40.0, as the shown scale `0x848d9ce4` does; TE alone keeps it in 5..40 (deck 36's reading: tape.md "The view's scale, TE's own range") | markers writes its zoom over it every frame | hasis: read; unit (v24) | taken | hasis field-packs (private) packs/markers/markers_pack.cpp | [tape](tape.md) |
| `0x848d9ce4` | tape view shown scale / Tape view scale | [ourpacks] float, px/s — [hasis] float px a second (40 at rest, down to 5 with a loop on) | [hasis] Eased toward the target each step — [ff] `0x848d9ce4` (float px a second) | [ourpacks] tape screen; deck, markers read — [hasis] markers, miditracks, lanes | [hasis] proven (markers ml_x); [ff] ff status: Taken | taken | op1f-packs/deck/deck.cpp; hasis field-packs (private) common/marker_labels.h; research/knowledge/firmware-facts.md | [display](display.md), [open-field](open-field.md), [tape](tape.md) |
| `0x848d9ce8` | Where the held clip is kept / `0x8fc83e34` | - | **not found**: not in the clip store's has-bits (deck saw no clip), not in the highlight range; `[0x848d9ce8]` / `[0x848d9cec]` were not written during it — draws two small triangles at the sample positions `[0x848d9ce8]` and `[0x848d9cec]` (both must be ≥ 0) in the palette's light grey × the ramp `0x84c9ffe4`; not the slide's held clip | - | ff status: proven (negative); negative result; ff status: read; read | proven | research/knowledge/firmware-facts.md | [tape](tape.md) |
| `0x848d9cf0` | highlight start / Highlight range start / end | i32 samples, −1 none | `0x848d9cf0` / `0x848d9cf4` | `0x8fc809fc` / `0x8fc809cc`; deck | [ourpacks] read + watch; [ff] ff status: proven; `--watch`: the lift writes the lifted range, the drop the dropped range, each cleared about 3 ms later in the emulator | proven | op1f-packs/deck/deck.cpp; research/knowledge/firmware-facts.md | [open-field](open-field.md), [tape](tape.md) |
| `0x848d9cf4` | highlight end | i32 samples, −1 none | - | as above | read + watch | proven | op1f-packs/deck/deck.cpp | [tape](tape.md) |
| `0x848d9cf8` | Word written with the range / the flashed track | i32, −1 or a track 0..7 | `0x848d9cf8`. [2026-11-26, read] The track whose number the tape screen shows while shift is held: written only by `0x8fc809b8` (flash_track); read by the tape screen's update at `0x8fc84294`, which shows that track while it is not −1; −1 put back by the fallback's shift release (`0x8c0ce642`). 1.7.0's `0x848d98e4` in Faust's comment | `0x8fc809b8`; `0x8fc84294` | ff status: seen; the watch (set to -1 at a drop); read (fw_xref, bfin_sweep) | seen | research/knowledge/firmware-facts.md; research/knowledge/os/keys-input.md | [tape](tape.md), [keys-input](keys-input.md) |
| `0x848d9cfc` | highlight track | i32, −1 none | `0x848d9cfc` | as above | [ourpacks] read + watch; [ff] ff status: proven; the same watch | proven | op1f-packs/deck/deck.cpp; research/knowledge/firmware-facts.md | [tape](tape.md) |
| `0x848d9dac` | `tape.svg`, `track_active`, `track_inactive`, `clips` | [ourpacks] strings — [unitfiles] text | tape screen picture | [ourpacks] the tape screen — [unitfiles] the firmware | [ourpacks] strings; [unitfiles] firmware string list | read | research/meter/strings.txt | [tape](tape.md) |
| `0x848d9f24` | grid ticks table / Grid level table | 4 × float {1, 2, 4, 8} | `0x848d9f24` + level × 4 (with the level `[0x848ce520]`) read | grid drawing reads (through G2) | ff status: deck (meter replaces it); read | read | research/meter/report.md 1a; research/knowledge/firmware-facts.md | [tape](tape.md), [tempo-sync](tempo-sync.md) |
| `0x848daa84` | the text "speedbox" | [ourpacks] string — [faust-interfaces] C text | [ourpacks] (the address upstream's interfaces page gives for "rb") — [faust-interfaces] What OS 1.7.3 holds at the address open-field's interface page gives for "rb" (the page is wrong there). | - | [ourpacks] read; [faust-interfaces] `tools/ldrmem.py research/meter/rec str 0x848daa84` (2026-11-24) | read | op1f-packs/deck/deck.cpp; `docs/firmware-interfaces.md`, `research/knowledge/firmware-facts.md` | [files](files.md), [open-field](open-field.md) |
| `0x848daec0` | the text "rb" | [research] string — [faust-interfaces] C text | [research] The file mode "rb" a pack passes to the firmware's `file_open`; upstream's firmware-interfaces page had it wrong, hooligan333's open-field PR #44 corrects it to this address (the one found here) — [faust-interfaces] The firmware's own read-mode text, which its open compares the mode with; the base hands it to `file_open` `0x8fc8a9d8`. — [openfield-base] The firmware's own read-mode text, which its file open compares; the base hands this address | [research] the base's modules; deck — [ourpacks] deck, the base — [faust-interfaces] read by file_open; the base, deck — [openfield-base] handed to the file open `0x8fc8a9d8` | [research] the PR; our reading; [faust-interfaces] `tools/ldrmem.py research/meter/rec str 0x848daec0` (re-read 2026-11-24); every base module binds it; [openfield-base] open-field's code | read | research/hasis-releases-2026-11-24.md; op1f-packs/deck/deck.cpp; `research/knowledge/firmware-facts.md`, `module/build_r2_art.cpp`; `module/build_r6_seq.cpp:136` | [files](files.md), [methods](methods.md), [open-field](open-field.md) |
| `0x848daf5c` | "content/display/%s" / The font's and kerning's paths | text | [unitfiles] picture path format — [ff] `content/display/` + `op_font_34.svg` (the format `content/display/%s` at `0x848daf5c`, the name at `0x848d2e30`); `content/kerntable.json` (a text of its own at `0x8401f5a8`) deck v17 reads both from the display thread | the firmware | [unitfiles] firmware string list; [ff] ff status: Read (firmware strings) | read | `research/meter/strings.txt`; research/knowledge/firmware-facts.md | [files](files.md), [te-design](te-design.md) |
| `0x848e0e94` | Midi object pointer | pointer | TE's Midi object; 8 link slots of 0x6c bytes | markers, miditracks | proven (S) | taken | hasis field-packs (private) common/addrs.h | [midi-usb](midi-usb.md) |
| `0x848e1438` | a fill in the second data region | 167,968 bytes zero fill | a large uninitialised block | - | LDR | read | emulator/tools/ldr.py | [memory-map](memory-map.md) |
| `0x848ea444` | USB SysEx buffer | 0x20000 bytes | a SysEx gathered from USB-MIDI packets; count `0x8490a444`, complete `0x8490a448` (byte), source id `0x8490a44c` | UsbMidi `0x8fc8e0a8`; handed on by `0x8fc8e53c` | read | read | module/build_r4c_door.cpp | [midi-usb](midi-usb.md) |
| `0x8490a448` | USB SysEx complete | byte 0/1 | set when CIN 5..7 end a SysEx; cleared by the main loop's hand-on | UsbMidi | read | read | | [midi-usb](midi-usb.md) |
| `0x8490a520` | UsbMidi: the CIN table | 14 code addresses | CIN 2..15 | `0x8fc8e0a8` | read | read | | [midi-usb](midi-usb.md) |
| `0x8490aaf4` | ENDLESS class word | vtable / class | The first word of an ENDLESS object | seqbank, miditracks (checked before each write) | hasis: read | taken | hasis field-packs (private) packs/seqbank/seqbank_pack.cpp | [other](other.md) |
| `0x8490ba40` | pending octave steps | int: the octave steps a key made while a sequencer is on, until the next tick | Handed to a pack sequencer's `octave` at the pulse after an octave key | read by the base's player | open-field's code | taken | `module/build_r6_seq.cpp:151` | [keys-input](keys-input.md) |
| `0x8490c010` | arp player vtable | vtable | [2] key-down `0x8fc9ab18`, [3] key-up `0x8fc9abac` | (context) | hasis: read | taken | hasis field-packs (private) common/addrs.h | - |
| `0x8490c110` | FINGER class word | class | - | seqbank | hasis: read | taken | hasis field-packs (private) packs/seqbank/seqbank_pack.cpp | [other](other.md) |
| `0x8490c5e4` | a sequencer class / PATTERN class word | [unitfiles] pointer value — [hasis] class | [unitfiles] the class word of the synth's pattern sequencer object (miditracks: "object 84d20040 class 8490c5e4 (wanted 8490c5e4)") — [hasis] The first word of a PatternData object | [unitfiles] miditracks compares it — [hasis] seqbank, miditracks | [unitfiles] log; [hasis] hasis: read | taken | `D/logs/*.txt`; hasis field-packs (private) packs/seqbank/seqbank_pack.cpp | [other](other.md) |
| `0x8490c8c8` | pattern player vtable | vtable | [2] key-down `0x8fc9e1e4`, [3] key-up `0x8fc9dba4`, [5] tick `0x8fc9e65c` | cherd copies it (id 7 player) | hasis: read | taken | hasis field-packs (private) common/addrs.h | - |
| `0x8490c8f4` | sync mode / `temposyncout` | [ourpacks] i32: 0 FREE, 1 BEAT MATCH — [openfield-base] u32: 2 and 4 = a clock from outside over MIDI leads | [openfield-base] The base's clock_now: 2 or 4 MIDI, else the tape's while it plays, else the unit's own — [ff] `0x8490c8f4` (getter `0x8fc9e7f0`) i32: 0 FREE, 1 BEAT MATCH; set at `0x8fc9f128`; the tempo screen's second knob steps it (down from BEAT MATCH: FREE; up: stays, no other mode without an outside clock); 2 and 4 are treated alike by `0x8fc81cdc` (other modes, not seen) — [ff] **`0x8490c8f4`** (word); getter `0x8fc9e7f0` (27 callers) — [ff] From: **the sync mode** `[0x8490c8f4]` (despite its name) all of the owner's tapes: 1 (BEAT MATCH) | [ourpacks] written at `0x8fc9f128`; read by its getter, deck — [openfield-base] read by the base's tick | [ourpacks] read + watch; [openfield-base] open-field's code; [ff] ff status: proven; `--watch` while turning; the tempo screen's shots; [ff] ff status: seen; read; seen (`--watch` and shots of TE's page: tape 6 loads 1; the 2nd encoder steps 0..4; `unit/compare/loop-to-tempo/`) | proven | op1f-packs/deck/deck.cpp; research/knowledge/firmware-facts.md; `module/build_r6_seq.cpp:154` | [files](files.md), [open-field](open-field.md), [tempo-sync](tempo-sync.md) |
| `0x8490c8f8` | A flag set with the mode | - | `B[0x8490c8f8]` | - | ff status: read; read | read | research/knowledge/firmware-facts.md | [tempo-sync](tempo-sync.md) |
| `0x8490c8fc` | BPM / tape tempo / song tempo | [openfield-base] float, beats a minute — [hasis] float BPM (40..220) | [faust-interfaces] The tape's tempo; the tape JSON writer stores it as "tempobpmdecimal" = bpm × 10 rounded (the loader's default 1200) — [openfield-base] The tempo; the base turns its bits into hundredths (12000 = 120) without float arithmetic — [hasis] tempo.cpp's BPM — [ff] `0x8490c8fc` float BPM; `0x8490cc91` near it — [ff] **`0x8490c8fc`** (float BPM); getter `0x8fc9e804` (12 callers) | [ourpacks] deck reads — [faust-interfaces] read by sidechain once a frame — [openfield-base] read by the base's tick — [hasis] cherd, markers, miditracks, lanes, snap, wagons | [faust-interfaces] used in code; [openfield-base] open-field's code; [hasis] proven (S); [ff] ff status: deck, meter; taken; [ff] ff status: seen; read; seen (tape 6: 173.7 written as 173.70183) | seen | op1f-packs/deck/deck.cpp; `third-party/LaP0573_open-field-packs/sidechain/build_r4b_duck.cpp`; `module/build_r6_seq.cpp:152`; hasis field-packs (private) common/addrs.h, packs/wagons/src/addrs.h; research/knowledge/firmware-facts.md | [open-field](open-field.md), [tempo-sync](tempo-sync.md) |
| `0x8490c900` | clock counters | words | wrap at 4, 48, {12, 6} | the clock function | read | inferred | research/meter/report.md 1g | [tempo-sync](tempo-sync.md) |
| `0x8490c908` | tick counter ("beat counter" in addrs.h) | int, wraps 47 -> 0 | Counts TE's 96-ppq tempo ticks and wraps at `[0x8490c92c]` = 48, so every half beat (wagons, read 2026-11-21). A jump to 0 from anywhere but 47 = the transport (re)starting | cherd, wagons (GATE's clock) | hasis: read | taken | hasis field-packs (private) common/addrs.h, packs/wagons/src/fx_special.cpp | [tempo-sync](tempo-sync.md) |
| `0x8490c918` | (clock, unnamed) / Option of modes 3/4 / `temposynctype` | words | [ourpacks] Read by the clock function — [ff] `0x8490c918` (word 0..1), setter `0x8fc9e754`, getter `0x8fc9e7dc` — [ff] From: the option `[0x8490c918]` all 0 | - | [ourpacks] read (sweep); [ff] ff status: read; read | read | research/meter/sw_pmtick.txt; research/knowledge/firmware-facts.md | [files](files.md), [tempo-sync](tempo-sync.md), [ui-screens](ui-screens.md) |
| `0x8490c92c` | tick counter's wrap | int, 48 in the image | - | wagons | hasis: read 2026-11-21 | taken | hasis field-packs (private) packs/wagons/src/fx_special.cpp | [tempo-sync](tempo-sync.md) |
| `0x8490c940` | grid step table | 4 × float {1, 2, 4, 8} | - | the grid step reads (through S2) | read | read | research/meter/report.md 1b | [tape](tape.md), [tempo-sync](tempo-sync.md) |
| `0x8490c9f8` | keyboard key table | table | TE's own table of the keyboard's keys from its lowest key (F) up: 39 13 40 14 41 15 42 28 32 29 22 30 31 23 48 24 49 25 50 51 26 52 27 53; read through the MIDI note map `0x8fc9f788` | zprobe | hasis: read | taken | hasis field-packs (private) packs/zprobe/probe_cli.mjs | [keys-input](keys-input.md) |
| `0x8490cc92` | headset byte | u8 | With source 0: not 0 = headset mic, 0 = internal mic | lanes | hasis: read | taken | hasis field-packs (private) packs/lanes/lanes_pack.cpp | [devices](devices.md) |
| `0x8490cd14` | stock sequencer catalog | 7 entries of 8 bytes: +0 a pointer to the name text, +4 the type | The firmware's seven sequencers; the base refuses a pack sequencer whose name is one of these and answers names by type | read by the base's sequencer unit | open-field's code | taken | `module/build_r6_seq.cpp:156,309` | - |
| `0x8490ce24` | "content/op1.classic" | text | classic look marker file (absent) | the firmware | firmware string list | read | `research/meter/strings.txt` | [te-design](te-design.md) |
| `0x8490d530` | "got backplane revision %02x" | text | backplane revision line | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8490d54c` | "got greeting from nordic, resetting state" | text | nordic greeting line | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8490d6c8` | the keyboard controller's table (a word) | function pointer | holds the key message handler `0x8fca5436` | - | read | read | emulator/src/hle_input.c | [keys-input](keys-input.md) |
| `0x8490e288` | effect name table / the firmware's effects table | [faust-interfaces] {const char*, u32} × 11 — [openfield-base] 11 entries of 8 bytes: +0 the address of a name, +4 the type — [hasis] 8 bytes a type, name pointer first — [thirdparty] 11 × {char*, i32} | [faust-interfaces] delay, grid, punch, phone, spring, mother, nitro, cwo, vocoder, terminal, fazer — [openfield-base] The unit's eleven effects by name and type — [hasis] The firmware's effect names by type (fx_type is written by name) — [thirdparty] name ↔ type | [faust-interfaces] read by name lookups and packs — [openfield-base] read by the base to find a type by name — [hasis] snowtrain — [thirdparty] save mod | [faust-interfaces] Faust's code; [openfield-base] open-field's code; [hasis] fx train; [thirdparty] save mod | taken | `third-party/LaP0573_open-field-packs/fx train/build_h_fx.cpp`, `third-party/LaP0573_open-field-packs/fx train/build_r6b_train.cpp`; `module/build_r6d_effects.cpp:199,955`; hasis field-packs (private) packs/snowtrain/snowtrain_pack.cpp; `save-mod.cpp` | [audio](audio.md) |
| `0x8490fc4c` | the loader's data word / table of the disk mode's root folder: the function that answers a folder's name with what that folder does / open-field loader's place | [ourpacks] 4 bytes — [faust-interfaces] u32, a function's address | [ourpacks] One of the loader's own three changes (a data word) — [faust-interfaces] A word in the table of the disk mode's root folder: the function that answers a folder's name with what that folder does. — [hasis] One of the loader's own stock changes (a word) — [thirdparty] one of the loader's three own sites (kind 0x10) | [faust-interfaces] replaced by the loader (open-field) with `op1f_base_root_child` — [hasis] open-field loader | [ourpacks] the loader's source (places_check.py); [faust-interfaces] a place of the profile `profiles/op1f-1.7.3.json` (address, length and CRC-32 of the stock bytes, which the loader checks before it changes anything); [hasis] hasis's loader simulation; [thirdparty] mtp1f-web | read | op1f-packs/scripts/places_check.py; `profiles/op1f-1.7.3.json`; hasis field-packs (private) tools/loadsim.py; `third-party/seajaysec_mtp1f-web/volume.js` | [boot](boot.md), [midi-usb](midi-usb.md), [open-field](open-field.md) |
| `0x8491a214` | "../src/usb/mtp/behavior/emmc_wav.h:30 tape_index >= 0 && tape_index < 8" | text | MTP wav assert text | the firmware | firmware string list | read | `research/meter/strings.txt` | [files](files.md) |
| `0x8491abe8` | "MTP firmware version not set" | text | MTP version text | the firmware | firmware string list | read | `research/meter/strings.txt` | - |
| `0x8491b6c0` | data CPLB table | [emulator] {address, data} pairs, -1 at the end — [research] {address, flags} pairs, -1 end | [emulator] D0..D10 (memory-map.md) — [research] The start-up's data CPLB table (11 entries installed on the unit) | [emulator] `0x11a08b80` — [research] the CPLB installer at start-up — [ourpacks] the start-up installs; zcap's test reads | [emulator] read; installed; [research] read; emulator | seen | research/emulator.md; research/unit-capture.md; research/knowledge/tasks.md; op1f-packs/zcap/zcap.cpp; op1f-packs/tests/zcap_emulator/hle_cap.c | [boot](boot.md), [memory-map](memory-map.md), [tape](tape.md) |
| `0x8491b720` | instruction CPLB table | [emulator] {address, data} pairs — [research] {address, flags} pairs, -1 end | [emulator] I0..I8 — [research] The instruction CPLB table (9 entries installed) | [emulator] `0x11a08b80` — [research] the CPLB installer | [emulator] read; installed; [research] read; emulator | seen | research/emulator.md; research/unit-capture.md; research/knowledge/tasks.md | [boot](boot.md), [memory-map](memory-map.md), [tape](tape.md) |
| `0x8491b960` | a switch table | N, values, default, targets | printf's flag letters (the compiler's switch helper) | printf | read | read | emulator/src/rom.c | [cpu](cpu.md), [rom](rom.md) |
| `0x8491b990` | a switch table | same | printf's length letters | printf | read | read | emulator/src/rom.c | [cpu](cpu.md), [rom](rom.md) |
| `0x8491c270` | the RTC's base date | three words: 1970, 1, 1 | days are counted from it | `0x8fcc9e26` | read | seen | emulator/src/devices.c | [devices](devices.md), [memory-map](memory-map.md), [tape](tape.md) |
| `0x8491c7d4` | bss (second part) | 4,233,932 bytes | zero fill to `0x84d262a0` | - | LDR | read | emulator/tools/ldr.py | [memory-map](memory-map.md), [tape](tape.md) |
| `0x8491cfc8` | main_task stack | 32 KiB | main_task's stack base | FreeRTOS | capture | proven | `unit/capture/2026-11-24-run2/memory/ddr.bin` | [memory-map](memory-map.md), [threads](threads.md) |
| `0x84924fd0` | main_task TCB | TCB | priority 3, number 1 | FreeRTOS | capture | proven | `unit/capture/2026-11-24-run2/memory/ddr.bin` | [threads](threads.md) |
| `0x84925048` | Keyhandler stack | 32 KiB | - | FreeRTOS | capture | proven | `unit/capture/2026-11-24-run2/memory/ddr.bin` | [threads](threads.md) |
| `0x8492d050` | Keyhandler TCB | TCB | priority 5, number 2 | FreeRTOS | capture | proven | `unit/capture/2026-11-24-run2/memory/ddr.bin` | [threads](threads.md) |
| `0x8492d0c8` | BgWorker stack | 32 KiB | - | FreeRTOS | capture | proven | `unit/capture/2026-11-24-run2/memory/ddr.bin` | [threads](threads.md) |
| `0x849350d0` | BgWorker TCB | TCB | priority 1, number 3 | FreeRTOS | capture | proven | `unit/capture/2026-11-24-run2/memory/ddr.bin` | [threads](threads.md) |
| `0x84935148` | SeqThread stack | 32 KiB | - | FreeRTOS | capture | proven | `unit/capture/2026-11-24-run2/memory/ddr.bin` | [threads](threads.md) |
| `0x8493d150` | SeqThread TCB | TCB | priority 8, number 4 | FreeRTOS | capture | proven | `unit/capture/2026-11-24-run2/memory/ddr.bin` | [threads](threads.md) |
| `0x8493d1c8` | GfxThread stack | 32 KiB | - | FreeRTOS | capture | proven | `unit/capture/2026-11-24-run2/memory/ddr.bin` | [threads](threads.md) |
| `0x849451d0` | GfxThread TCB | TCB | priority 2, number 5; the task of almost every open-field log record | FreeRTOS | capture | proven | `unit/capture/2026-11-24-run2/memory/ddr.bin` | [log](log.md), [threads](threads.md) |
| `0x84945248` | the disk lock (its value on the unit) | FreeRTOS mutex | What `[0x080152b4]` holds, on the unit (capture 2026-11-24) and in the emulator: +4 holder, +0x24 tasks waiting, +0x38 1 free / 0 held | every disk call takes it; deck 32 reads it | the unit's memory capture; emulator dump | proven | research/reports/2026-11-28/deck-32.md | files.md, threads.md |
| `0x8494fe08` | SportThread stack | 32 KiB | - | FreeRTOS | capture | proven | `unit/capture/2026-11-24-run2/memory/ddr.bin` | [threads](threads.md) |
| `0x84957e10` | SportThread TCB | TCB | priority 9, number 8: the audio thread | FreeRTOS | capture | proven | `unit/capture/2026-11-24-run2/memory/ddr.bin` | [threads](threads.md) |
| `0x8401c144` | the send interrupt's count | u32 | +1 at every send interrupt after the first (the handler `0x8d4e6078`): the block signal's count | watchdog | read; emulator | seen | research/reports/2026-11-28/watchdog.md | [audio](audio.md) |
| `0x8401c12c` | the audio thread's semaphore | handle | Given by the send interrupt, taken by the audio thread's loop `0x8d4e61b0`; the thread waiting for it has its block +0x28 inside it; its count at +0x38 | watchdog | read; emulator | seen | same | [audio](audio.md), [threads](threads.md) |
| `0x84957db0` | SportThread TCB on 2026-11-28 | TCB | The same block as the row above, 0x60 lower with the pack set of 2026-11-28: the tasks' blocks move with the heap; find them by form | watchdog | emulator | seen | same | [threads](threads.md) |
| `0x8495c1a8` | jack_task stack | 32 KiB | - | FreeRTOS | capture | proven | `unit/capture/2026-11-24-run2/memory/ddr.bin` | [threads](threads.md) |
| `0x849641b0` | jack_task TCB | TCB | priority 4, number 10 | FreeRTOS | capture | proven | `unit/capture/2026-11-24-run2/memory/ddr.bin` | [memory-map](memory-map.md), [threads](threads.md) |
| `0x8497c7e8` | key queue semaphore | handle | Posted by `0x8c0b2530` | (context) | hasis: read | taken | hasis field-packs (private) packs/recstart/recstart_pack.cpp | [keys-input](keys-input.md), [threads](threads.md) |
| `0x8497c7f4` | the key thread's queue / key queue | 256 x 16-byte records | [emulator] key records {key, 127/0, CYCLES lo, hi} — [hasis] Where `0x8c0b2794` queues key events | [emulator] `0x8c0b2794` posts; the key thread takes — [hasis] (context) | hasis: read | seen | emulator/src/live.c; emulator/src/hle_input.c; hasis field-packs (private) packs/recstart/recstart_pack.cpp | [keys-input](keys-input.md), [threads](threads.md) |
| `0x8497d7f4` | the key queue's first index | word (queue + 0x1000) | - | key thread | read | seen | emulator/src/live.c | - |
| `0x8497d7f8` | the key queue's second index | word (queue + 0x1004) | (b - a) & 255 = records waiting | key thread | read | seen | emulator/src/live.c | - |
| `0x8497d808` | knob counters / Knob turns | 4 words, blue first | [emulator] a turn adds to a counter; the key thread takes the even part, 1024 a step — [ff] four counters (one word per knob, blue first) at `0x8497d808`; when the key thread wakes it takes the even part of each and calls `0x8c0b1bc0 (knob, part << 9)`: 1024 a step | the keyboard handler; the key thread | [emulator] read; written by the emulator; [ff] ff status: Read; `0x8c0b26d8..0x8c0b2720` | seen | emulator/src/hle_input.c; research/knowledge/firmware-facts.md | [keys-input](keys-input.md) |
| `0x8497d844` | keyboard controller link | object | - | kb_request's first argument | read | read | op1f-packs/tests/zcap_hooks_sim.cpp | [keys-input](keys-input.md), [tape](tape.md) |
| `0x84985a38` | the keyboard controller's UART object | object | The receive's own object (the controller's object + 0x81f8): port 0, its receive DMA channel `0x20087000`, its ring 4096 bytes at `0x800021a0` | polled each audio block | `--log-call 11a00900`; the emulator's `kb-uart` line | seen (emulator) | research/reports/2026-11-30/emulator-gaps-closed.md | [keys-input](keys-input.md) |
| `0x84985a7c` / `0x84985a80` | the keyboard controller's map of keys held | u32 + u32: bit n for key n (keys 0..31, then 32..63) | The controller's object `0x8497d840` + `0x823c` / `+0x8240`, stored by its key message handler `0x8fca5436` at every report of the keyboard. Keys of the keyboard are in it as the others: held key 53 reads `0x00200000` in the second word, key 39 `0x00000080`, shift (38) `0x00000040`; key 3 `0x8`, lift (10) `0x400`, drop (11) `0x800` in the first | written by the handler (the audio thread mostly); read by the base's door and by drumchop 4 | the base's door source (`build_r4c_door.cpp` KEY_MAP); the unit's door lines ("the firmware stores the map at 0x84985a7c", T1 down `00000040`); emulator with `--kb-handler`: dcprobe's lines over a run of keys (run gs1, 2026-11-27) | seen (emulator for the keyboard keys; unit for T1/T2) | research/knowledge/os/keys-input.md | [keys-input](keys-input.md) |
| `0x84996f7c` | the disk log's object | struct, 0x10010 bytes | +0 file handle (-1 none), +4 the 65,536-byte ring, +0x10004 / +0x10008 read / write index (16-bit, wrap at 64 KiB, no overflow check), +0x1000c bytes in the current file (rotation at 0x80000) | the logger (writes), BgWorker's flush `0x8c0e0adc` | read + emulator trace | seen | research/reports/2026-12-01/late-logs.md | [log](log.md) |
| `0x849a8714` | four-entry table | 4 entries | written by the track-key press handler | stock tape controller | comment | inferred | green-field `build_b_record.cpp` | [tape](tape.md) |
| `0x849a8998` | master EQ | 3 × i32 (high half) | low, mid, high | save mod | save mod | taken | `save-mod.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x849a89b4` | the mixer's page word | i32, 0..3 | 0 levels, 1 EQ, 2 the master's effect, 3 master; `[0x849a8994 + 0x20]` in the key-down handler (the mixer key and T1 write 0, T2 1, T3 2, T4 3); the knob clicks and shifted keys branch on it. 1.7.0 `0x849a856c` | `0x8c0bbef8` (writes), `0x8c0bb9b0`, `0x8c0bc364` (read) | read | read | research/knowledge/os/keys-input.md | [keys-input](keys-input.md), [ui-screens](ui-screens.md) |
| `0x849a89c4` | mixer controller | object | singleton (getter `0x8c0ba620`) | save mod | save mod | taken | session doc | [audio](audio.md), [memory-map](memory-map.md) |
| `0x849a8a10` | M1 memory (`trick_1`) | 40 bytes | +0 page, +4 has-data byte, +8 eight i32 values | mixer; save mod | save mod | taken | `reverse-tricks-m1m2-2026-11-23.md` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x849a8a38` | M2 memory (`trick_2`) | 40 bytes | M1 + 0x28 | same | save mod | taken | same | [audio](audio.md), [memory-map](memory-map.md) |
| `0x849a8b5c` | mutes kept while a track key is held | u8 [4] | The plain track key keeps the flag here (+t) and its release puts it back | miditracks (ignores those tracks) | hasis: read (V) | taken | hasis field-packs (private) packs/miditracks/miditracks_pack.cpp | [tape](tape.md) |
| `0x849a947c` | USB MIDI output ring | [ourpacks] +4 taken, +0x8014 written, 0x2000 words — [hasis] words: taken index +4, written index +0x8014, 0x2000 words | The ring `0x8d4e5cb8` writes; TE keeps 512 words free | [ourpacks] midi_out writes; probes read — [hasis] zprobe | [ourpacks] taken; [hasis] hasis: read | proven | op1f-packs/zsolo/zsolo.cpp; hasis field-packs (private) packs/zprobe/zprobe_pack.cpp | [midi-usb](midi-usb.md), [open-field](open-field.md) |
| `0x84a01524` | built synth slot / slot the synth's effect object was built for / synth built slot (A_TRACK) | [faust-interfaces] u32 (& 7) — [openfield-base] u32, slot (low 3 bits) — [hasis] int 0..7 — [thirdparty] u32, 0..7 | [faust-interfaces] The synth slot the audio thread plays — [hasis] The slot the synth's voices were built for: the current synth slot — [thirdparty] indexes the engine table `0x11904714` (see open questions: garden uses `0x11904704`) | [faust-interfaces] audio — [openfield-base] read by the base — [hasis] cherd, the base (BUILT_SLOT), snowtrain (BUILT_SLOT[0]), engine packs — [thirdparty] read by loopback | [faust-interfaces] Faust's code; [openfield-base] open-field's code; [hasis] hasis: read; [thirdparty] asm | taken | `third-party/LaP0573_open-field-packs/fx train/build_h_fx.cpp`, `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp`; `module/build_r6d_effects.cpp:177`; hasis field-packs (private) common/addrs.h, common/op1f_engine.h; `loopback.s` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x84a01528` | built drum slot / slot the drum's effect object was built for / drum built slot | [openfield-base] u32, slot (low 3 bits) — [hasis] int 0..7 | [faust-interfaces] The drum slot the audio thread plays — [hasis] The slot the drum audio plays | [faust-interfaces] audio — [openfield-base] read by the base — [hasis] snowtrain | [faust-interfaces] Faust's code; [openfield-base] open-field's code; [hasis] fx train | taken | `third-party/LaP0573_open-field-packs/fx train/build_h_fx.cpp`; `module/build_r6d_effects.cpp:178`; hasis field-packs (private) packs/snowtrain/snowtrain_pack.cpp | [audio](audio.md) |
| `0x84a0154c` | synth fx_active / synth slots' effect on / synth effect on bytes | [openfield-base] u8[8]: a slot's effect switched on, a byte a slot — [hasis] u8 x 8 (+ slot) | [faust-interfaces] + slot: the effect is on — [hasis] TE's effect on/off of each synth slot | [faust-interfaces] GUI / audio — [openfield-base] set by `0x8d504320`; read by the base — [hasis] snowtrain, fx train | [faust-interfaces] Faust's code; [openfield-base] open-field's code; [hasis] run on the unit | taken | `third-party/LaP0573_open-field-packs/fx train/build_h_fx.cpp`; `module/build_r6d_effects.cpp:184`; hasis field-packs (private) packs/snowtrain/snowtrain_pack.cpp | [audio](audio.md) |
| `0x84a01554` | synth LFO on / (an address loaded) synth's sound after its effect / synth slot base | [faust-interfaces] u8[8] — [openfield-base] an address the audio code loads into P2 at `0x11a052ee` | [faust-interfaces] + slot: the LFO is on — [openfield-base] Where the synth's sound lies just after its effect (what stands at it is not described) — [hasis] Loaded at snowtrain's place `0x11a052e6` (the instruction it displaces) — [train 3, 2026-11-24] the AMP path makes `0x84a0152c + 0x28` and tests the byte at + slot before each of its two LFO applies (`0x8d504b66..0x8d504b76` for the engine, `0x8d504c1c..0x8d504c2c` for the effect): read, so the LFO-on reading of + slot holds for the synth | [faust-interfaces] GUI / audio — [openfield-base] the audio thread — [hasis] snowtrain's stub redoes the load | [faust-interfaces] Faust's code; [openfield-base] open-field's code; [hasis] hasis: read | taken | `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp`, `third-party/LaP0573_open-field-packs/fx train/build_h_fx.s`; `module/build_r4_stages.s:9,31`; hasis field-packs (private) packs/snowtrain/snowtrain_entries.s | [audio](audio.md) |
| `0x84a0155c` | drum fx_active / drum slots' effect on / drum effect on bytes | [faust-interfaces] u8[8] — [hasis] u8 x 8 | + slot | [faust-interfaces] GUI / audio — [openfield-base] set by `0x8d5042f0` — [hasis] snowtrain, fx train | [faust-interfaces] Faust's code; [openfield-base] open-field's code | taken | `third-party/LaP0573_open-field-packs/fx train/build_h_fx.cpp`; `module/build_r6d_effects.cpp:185`; hasis field-packs (private) packs/snowtrain/snowtrain_pack.cpp | [audio](audio.md) |
| `0x84a01564` | drum LFO on (inferred) / (an address loaded) drum's sound after its effect / drum slot base | [faust-interfaces] u8[8] — [openfield-base] an address loaded into P2 at `0x11a03e70` | [faust-interfaces] Loaded after the drum's effect call; by symmetry the drum's LFO on bytes — [openfield-base] Where the drum's sound lies just after its effect — [hasis] Loaded at `0x11a03e68` | [openfield-base] the audio thread — [hasis] snowtrain | [faust-interfaces] Faust's stub; meaning inferred; [openfield-base] open-field's code; [hasis] hasis: read | taken | `third-party/LaP0573_open-field-packs/fx train/build_h_fx.s`; `module/build_r4_stages.s:10,32`; hasis field-packs (private) packs/snowtrain/snowtrain_entries.s | [audio](audio.md) |
| `0x84a0156c` | master fx active / master effect on | u8 | The master's effect runs while set | [faust-interfaces] audio — [openfield-base] set by `0x8d5042c0` | [faust-interfaces] Faust's code; [openfield-base] open-field's code | taken | `third-party/LaP0573_open-field-packs/fx train/build_h_fx.cpp`; `module/build_r6d_effects.cpp:186` | [audio](audio.md), [other](other.md) |
| `0x84a01570` | synth fx-side LFO object | pointer | Read by the synth stage, and by the AMP path at `0x8d504bd0` (its class table's third word called with class 2 at `0x8d504d90`, the place train 3 takes) | audio | Faust's code; read (the AMP path) | taken | `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp`; research/knowledge/os/audio.md | [audio](audio.md) |
| `0x84a01574` | drum fx-side LFO object | pointer | Read by the drum stage | audio | Faust's code | taken | `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp` | [audio](audio.md) |
| `0x84a015d0` | (an address loaded) the sum after the master effect | an address loaded into P0 at `0x11a02ee0` | Where the unit's whole sum lies just after the master effect | the audio thread | open-field's code | taken | `module/build_r4_stages.s:12,34` | - |
| `0x84a01640` | instrument gain | 2 × i32 Q31 | left/right gain of the synth's dry sound | read by loopback | loopback | taken | `loopback_os.h` | [audio](audio.md) |
| `0x84a03c84` | producer slot / effect objects / effect object word (producer) | [faust-interfaces] pointer — [openfield-base] void*[2]: +0 index 0 (the instrument's), +4 index 1 (the master's) | [faust-interfaces] The synth's and drum's effect object — [openfield-base] The live effect objects; the base checks whether one is its wrapper — [hasis] Zeroed where the slot plays before a type change (fx train 16's slot_put order) | [faust-interfaces] build_producer writes; stages read — [openfield-base] built by `0x8d505390`; read by the base — [hasis] snowtrain, fx train | [faust-interfaces] Faust's code; [openfield-base] open-field's code; [hasis] fx train ran it on the unit | taken | `third-party/LaP0573_open-field-packs/fx train/build_h_fx.cpp`, `third-party/LaP0573_open-field-packs/lfo/build_j5h_lfo_alone.s`; `module/build_r6d_effects.cpp:191,622`; hasis field-packs (private) packs/snowtrain/snowtrain_pack.cpp | [audio](audio.md) |
| `0x84a03c88` | master producer slot / (a word) tested before the master effect | [faust-interfaces] pointer — [openfield-base] u32 loaded into R0 at `0x11a02ec0` | [faust-interfaces] The master's effect object — [openfield-base] A word the audio code loads and tests right before the master effect. It is the second word of the effect objects `0x84a03c84`, the master's object (inferred: the effects unit names `0x84a03c84` + 4 as index 1, the master's) | [faust-interfaces] as above — [openfield-base] the audio thread | [faust-interfaces] Faust's code; [openfield-base] open-field's code | taken | `third-party/LaP0573_open-field-packs/fx train/build_h_fx.cpp`; `module/build_r4_stages.s:11,33` | [audio](audio.md), [memory-map](memory-map.md), [other](other.md) |
| `0x84a03c90` | synth engine-side LFO object | pointer | The synth's LFO object for the engine's words: the AMP path tests it at `0x8d504b4a` and calls its class table's third word (class 0) at `0x8d504dd0` when the slot's LFO byte is set | read by `0x8d504a80` | read | read | research/knowledge/os/audio.md | [audio](audio.md) |
| `0x84ab3fb0` | spring regions base | address | Spring delay lines at base + 58,272 × index | spring process | Faust's code | taken | `third-party/LaP0573_open-field-packs/fx train/build_h_regions.s` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x84ad06f0` | input threshold | i32 Q31 linear | The word the sampler's record loop `0x8f0032f8` compares max(\|L\|,\|R\|) with; written by the mic controller (knob "threshold" at controller+0xc8, value +0xd4, -24..0 dB, default -12) through `0x8f003404` | recstart (0 = never written: -40 dBFS fallback 21474836) | hasis: read | taken | hasis field-packs (private) packs/recstart/recstart_pack.cpp | [audio](audio.md) |
| `0x84ad06f8` | cwo pointer table | u32[] | Entry 0 read inside cwo's process; points at a 512 KB region | cwo | Faust's code | taken | `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x84ad0700` | delay pointer table | u32 table | [faust-interfaces] Entry 0 read inside the delay's process; points at a 512 KB region — [hasis] Entry 0 = the delay's buffer region; tape train swaps a region of its own in around each delay call | [faust-interfaces] delay — [hasis] snowtrain | [faust-interfaces] Faust's code; [hasis] tape train | taken | `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp`; hasis field-packs (private) packs/snowtrain/snowtrain_pack.cpp | [audio](audio.md), [memory-map](memory-map.md) |
| `0x84bdd8a8` | TE's edit queue | ring | Idle when `0x8f00bfbc()` answers 0 | markers | hasis: read | taken | hasis field-packs (private) packs/markers/markers_pack.cpp | [tape](tape.md) |
| `0x84bdd930` | the edit queue's read index | u32 | `0x84bdd8a8` + 0x88: the next edit to run; rises after the edit's handler is done | TE's dispatcher; deck 32 reads it | emulator `--watch` | seen | research/reports/2026-11-28/deck-32.md | tape.md |
| `0x84bdd934` | the edit queue's write index | u32 | `0x84bdd8a8` + 0x8c: the next free place; rises as a key's edit is queued | the key's handler; deck 32 reads it | emulator `--watch` | seen | research/reports/2026-11-28/deck-32.md | tape.md |
| `0x84bdd944` | clipboard state (audio_clipboard.cpp) | struct | [faust-interfaces] +0x04/+0x08 begin/end of the vector of lifted tracks; +0x10 four effective volumes (Q31); +0x20 four pans; +0x30 four 28-byte clip records, one per stock track (a fifth would overwrite the length and the content); +0xa0 the length in frames; +0xa4 the content (index into `0x848c5bc0`; 1 tape); +0xa8 the patch's data, a stock string object — [hasis] +4 / +8 the lifted tracks' list (begin / end, words), +0xa0 the length; set by the lift-all worker `0x8f00b24c` | [faust-interfaces] lift, lift-all, drop, clipboard JSON writer and loader — [hasis] markers checks the lift by it | [faust-interfaces] read by Faust; used in code; [hasis] hasis: read (D) | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_d_clip.cpp`, `third-party/LaP0573_open-field-packs/8 tracks/build_k_clip.cpp`; hasis field-packs (private) packs/markers/markers_pack.cpp | [tape](tape.md) |
| `0x84bdd948` | clipboard vector begin / clipboard: track list begin | [faust-interfaces] i32* — [hasis] pointer | [faust-interfaces] The clipboard state's vector of lifted track numbers (the state object begins 4 bytes before, inferred) — [hasis] (= `0x84bdd944` + 4) | [faust-interfaces] lift and drop handlers set; workers read — [hasis] markers | [faust-interfaces] Faust's code; [hasis] hasis: read | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_b_edit.cpp`; hasis field-packs (private) packs/markers/markers_pack.cpp | [tape](tape.md) |
| `0x84bdd94c` | clipboard vector end / clipboard: track list end | [faust-interfaces] i32* — [hasis] pointer | [faust-interfaces] Its end — [hasis] (end - begin) >> 2 = the tracks lifted | [faust-interfaces] as above — [hasis] markers | [faust-interfaces] Faust's code; [hasis] hasis: read | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_b_edit.cpp`; hasis field-packs (private) packs/markers/markers_pack.cpp | [tape](tape.md) |
| `0x84bdd954` | clipboard volumes | 4 × Q31 | Effective volumes (volume × mute) as the lift found them | the lift; the mix drop and the sampler render read | Faust's code | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_b_edit.cpp` | [tape](tape.md) |
| `0x84bdd964` | clipboard pans | 4 × Q31 | Pans as the lift found them | as above | Faust's code | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_b_edit.cpp` | [tape](tape.md) |
| `0x84bdd9e4` | clipboard length | [faust-interfaces] i32 frames — [hasis] int samples | [faust-interfaces] The clipboard's length — [hasis] (= `0x84bdd944` + 0xa0) | [faust-interfaces] as above — [hasis] markers | [faust-interfaces] Faust's code; [hasis] hasis: read | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_b_edit.cpp`; hasis field-packs (private) packs/markers/markers_pack.cpp | [tape](tape.md) |
| `0x84bdda08` | edit worker "at work" byte | u8 | Set by the dispatcher `0x8f00bcbc` before a request, cleared once the ring is empty | (via `0x8f00bfbc`) | hasis: read | taken | hasis field-packs (private) packs/markers/markers_pack.cpp | [tape](tape.md) |
| `0x84bdda0c` | the padding store | lock at +0, the id -> slot map at +4 (`0x84bdda10`), the notifier at +0x10, the 4 KiB buffer at `0x84bdda2c`, the slot -> id table of 2,000 words at `0x84bdfa2c` | crossfade_buffer.cpp's state | padding_save, padding_load | read | read | research/reports/2026-11-30/tape-shelf.md | [tape](tape.md) |
| `0x84be196c` | metronome level word / What sets sound 0's pitch | both halves the level | [ourpacks] sound 0's coefficient its low half — [ff] its coefficient g = the level (`W[0x84be196c]`'s low half, read every block at `0x8f00eeb2`) No oscillator: a pulse of one block (64 samples) of 0x3333 on beat one, 0x1999 otherwise (the stock accent), through two filter stages with feedback (states `W[0x84be199a]`, `W[0x84be199c]`). It rings at about 6.9 kHz × g, heavily damped (Q about 1.7, 1.5 to 18 ms). In a model: 133 Hz at g 0.02, 689 Hz at 0.1, 3.7 kHz at 0.5, no ring near 1. The level knob is this sound's tone, not its loudness | `0x8f00f284` writes | ff status: Read; modelled | read | research/meter/sw_metro.txt; research/knowledge/firmware-facts.md | [tempo-sync](tempo-sync.md) |
| `0x84be196e` | metronome level / The level line | i16, 0..32704 | [ff] `W[0x84be196e]` The level setter `0x8f00f284` (asserts 0..32768) writes it into both halves of the word `0x84be196c`. The tempo screen's 4th knob turns it — [ff] `metronomelevel` scaled about its foot: level = `W[0x84be196e]` (signed) / 32768.0 (`0x8f00f2d8`, asserted 0..1), L = int(level × 1024) = W >> 5; matrix move(−foot)·scale(1024, L)·move(foot), each product floored >> 10 (`0x8c03da94`): `[1024,0,0, 0,L,0, 0, py + floor(−py·L/1024), 1024]`, py = `0x36600` (217.5 px) | the BPM page's level line, meter read | ff status: Read + **proved in the emulator**: meter's line pixel-identical to stock's at levels 0, 13, 35, 50, 64; the line's box (minx, maxx, miny, maxy in 1024ths) is kept at this+0x80: `0x75ccc`, `0x75ccc`, `0x6400`, `0x36600` | seen | op1f-packs/meter/meter.cpp; research/knowledge/firmware-facts.md | [open-field](open-field.md), [tempo-sync](tempo-sync.md), [ui-screens](ui-screens.md) |
| `0x84be1971` | (metronome, unnamed) | byte | Written by a metronome helper | - | read (sweep) | inferred | research/meter/sw_metro.txt | [tempo-sync](tempo-sync.md) |
| `0x84be1974` | (metronome, unnamed) | word | Written and read by a metronome helper | - | read (sweep) | inferred | research/meter/sw_metro.txt | [tempo-sync](tempo-sync.md) |
| `0x84be1978` | the beat length | i32, frames << 14 | The click spacing in frames × 16384 (2,646,000 / BPM, written by `0x8f00f350`); `0x15888000` at 120. Not a phase (corrected 2026-11-26) | written `0x8f00f350`; read by the beat function, `0x8f00f33c`, `0x8f00f304`, meter v10 | read; emulator | seen | research/meter/notes.md (v10) | [tempo-sync](tempo-sync.md) |
| `0x84be197c` | the metronome's phase | word (× 16384, inferred) | Since the last click; 0 at every click (`0x8f00f1b0`, `0x8f00f1fe`), advanced each block by `0x8f00f0ac`, at most a beat; `0x8f00f304` divides it by `[0x84be1978]` for the arm | the block function, `0x8f00f0ac`, `0x8f00f02c`; meter v10's M1 puts it back after an eighth note | read; emulator (the arm's swing) | seen | research/meter/notes.md (v10) | [tempo-sync](tempo-sync.md) |
| `0x84be1980` | click's starting level | i16 | `W[0x84be1980]` Both sounds write it when a click starts; the type setter `0x8f00f240` clears it | both sounds at a click's start; the type setter clears it | ff status: Read | read | research/knowledge/firmware-facts.md; research/meter/sw_metro.txt | [tempo-sync](tempo-sync.md) |
| `0x84be198c` | sound 1 coefficient | i16 | level × 655 / 32768 + 163 | sound 1 | read | read | research/knowledge/firmware-facts.md; op1f-packs/tests/meter_routines.cpp | [tempo-sync](tempo-sync.md) |
| `0x84be198e` | sound 1 filter state | i16 | - | sound 1 | read | read | research/knowledge/firmware-facts.md | [tempo-sync](tempo-sync.md) |
| `0x84be1990` | sound 1 half-period less one / What sets sound 1's pitch | word | `[0x84be1990]` = N, the half-period less one A square wave at full scale (state `W[0x84be1998]`), turned over every N + 1 samples by a counter (`[0x84be1994]`) that runs on and is not reset at a click. When a click starts: N = 100 − k, k = level × 80 / 32768 rounded down. So the level sets the pitch: 218.3 Hz at the bottom, 1002.3 Hz at the top (44.1 kHz). Then a one-pole low-pass, coefficient c = `W[0x84be198c]` = level × 655 / 32768 + 163 (state `W[0x84be198e]`), and the envelope `W[0x84be1980]` × 0x7ff0 / 0x8000 a sample (a time constant of about 46 ms) | sound 1 | ff status: Read; modelled | read | research/knowledge/firmware-facts.md; op1f-packs/meter/meter.s | [tempo-sync](tempo-sync.md) |
| `0x84be1994` | sound 1 counter | word | not reset at a click | sound 1 | read | read | research/knowledge/firmware-facts.md | [tempo-sync](tempo-sync.md) |
| `0x84be1998` | sound 1 square state | i16 | - | sound 1 | read | read | research/knowledge/firmware-facts.md | [tempo-sync](tempo-sync.md) |
| `0x84be199a` | sound 0 filter states | i16 | - | sound 0 | read | read | research/knowledge/firmware-facts.md; research/meter/sw_metro.txt | [tempo-sync](tempo-sync.md) |
| `0x84c61d8c` | four-entry table (older copy) | - | named in the 0.12 copy's comment in place of `0x84c62218` (probably a 1.7.0 address) | - | comment | inferred | green-field `build_b_record.cpp` | [tape](tape.md) |
| `0x84c62200` | (the tape speed words' range) | words | The range holding the varispeed word: `tools/ldr_xref.py --value` found 0 references to it because the firmware reaches it with 8-byte absolute loads/stores; `scripts/fw_xref.py 0x84c62200 0x84c62240` lists them | the tape speed code | method note | read | research/knowledge/workflow.md | - |
| `0x84c62214` | tape service lock | word (semaphore handle) | The lock TE's tape io takes (`0x8fca825a` / `0x8fca8272` with this address) | markers | hasis: read (D) | taken | hasis field-packs (private) packs/markers/markers_pack.cpp | [tape](tape.md), [threads](threads.md) |
| `0x84c62218` | held bytes / four-entry table | [faust-interfaces] 4 × u8 — [thirdparty] 4 entries | [faust-interfaces] Track keys 1-4 held on the tape — [thirdparty] written by the track-key press handler (current source) | [faust-interfaces] the TapeController's press / release — [thirdparty] stock tape controller | [faust-interfaces] Faust's code; [thirdparty] comment | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_r6g_solo.cpp`; `third-party/LaP0573_open-field-packs/8 tracks/build_b_record.cpp` (compared) | [tape](tape.md) |
| `0x84c62220` | loop A / Loop in / out | [ourpacks] i32 samples — [faust-interfaces] i32 frames — [hasis] int samples | [faust-interfaces] The loop start — [hasis] Set by `0x8f020144` (TE's setter adjusts the value) — [ff] `0x84c62220` / `0x84c62224` (int, samples) Setters `0x8f020144` / `0x8f0201a8` | [ourpacks] deck reads — [faust-interfaces] the loop logic — [hasis] markers, miditracks, lanes | [ourpacks] taken; [faust-interfaces] Faust's code; [hasis] proven (S); [ff] ff status: Proved | proven | op1f-packs/deck/deck.cpp; `third-party/LaP0573_open-field-packs/8 tracks/build_b_play.cpp`; hasis field-packs (private) packs/markers/markers_pack.cpp; research/knowledge/firmware-facts.md | [open-field](open-field.md), [tape](tape.md) |
| `0x84c62224` | loop out / loop B | [ourpacks] i32 samples — [faust-interfaces] i32 frames — [hasis] int samples | [faust-interfaces] The loop end — [hasis] Set by `0x8f0201a8` | [ourpacks] deck reads — [faust-interfaces] the loop logic — [hasis] as above | [ourpacks] taken; [faust-interfaces] Faust's code; [hasis] proven (S) | proven | op1f-packs/deck/deck.cpp; `third-party/LaP0573_open-field-packs/8 tracks/build_b_play.cpp`; hasis field-packs (private) packs/markers/markers_pack.cpp | [tape](tape.md) |
| `0x84c62228` | tape speed / Varispeed (grey knob) | [emulator] s16 — [thirdparty] i16, semitones × 1024, −24..+12 | [emulator] the tape's speed (loaded with an absolute 16-bit sign-extending load) — [ourpacks] rest 512 — [thirdparty] the varispeed — [ff] `0x84c62228` (16-bit, semitones × 1024, −24 .. +12) TE shows whole steps. Apply a written value with `0x8d50ff34(0, 0)` (save mod's way) | [emulator] the tape engine; save mod — [ourpacks] the grey knob, `0x8d5048ee`; deck reads | [emulator] known variable; [ourpacks] taken + read; [ff] ff status: Taken (save mod) + proved | proven | research/emulator.md; op1f-packs/deck/deck.cpp, deck_core.h; `save-mod.cpp`; research/knowledge/firmware-facts.md | [cpu](cpu.md), [tape](tape.md), [tempo-sync](tempo-sync.md) |
| `0x84c67c5c` | per-track resampler outputs | (t + phase) × 512 bytes: 64 L + 64 R words a track | Tracks 1-4's 64-frame outputs of the block, formed before the sum | the firmware's resampler; 8 tracks' record path reads | 8 tracks' `build_b_record.cpp` 58, 89 | taken | research/per-track-fx.md | [memory-map](memory-map.md), [tape](tape.md) |
| `0x84c680d4` | count-in state | struct (20 bytes) | +0 running, +1 done, +4 the position at the end, +8 length / time left (frames), +0xc beats left (−1 idle), +0x10 a click mark | the count-in block `0x8f01fd00`; play `0x8c0c40d0` sets running; the metronome reads it through the load at `0x8f00f180` (meter v10: a record of the pack's instead); the popup's update `0x8fc5fc10` | read; emulator (`peek`) | seen | research/meter/notes.md (v10); research/meter/report.md 1e | [tempo-sync](tempo-sync.md) |
| `0x84c68ae8` | tape cache slot records / tape cache slots / cache slot descriptors | 24 × 28 bytes | [research] Per slot: valid, dirty tracks, chunk, first frame, data pointer — [faust-interfaces] +0 valid, +1 stale, +2 write_pending, +4 dirty_tracks, +6 logical_chunk, +8 index, +0xc frame_pos, +0x10 data, +0x14 next, +0x18 prev — [ff] `0x84c68ae8`, 24 records of 28 bytes Used by deck for waveforms | [research] the tape engine; deck, 8 tracks read — [ourpacks] tape thread; deck reads — [faust-interfaces] the cache, read_block, the record function | [research] 8 tracks' source; [faust-interfaces] Faust's code; [ff] ff status: Taken (8 tracks) | proven | research/tape-screen.md; research/waveforms.md; op1f-packs/deck/deck.cpp; `third-party/LaP0573_open-field-packs/8 tracks/build_b_cache.cpp`; research/knowledge/firmware-facts.md | [memory-map](memory-map.md), [open-field](open-field.md), [tape](tape.md) |
| `0x84c68d88` | block map / snapshot records / undo records (tape store) | [ourpacks] u16 [8][4][969] — [faust-interfaces] 8 × 22,160 bytes — [hasis] 8 x 0x5690 bytes | [faust-interfaces] Four 1,938-byte track maps at the start of each, a tag at +22,156 — [hasis] Each record: 4 track maps of 969 halfwords (track stride 0x792; logical chunk of 16384 frames -> physical chunk or 0xffff), then the clip table — [ff] `0x84c68d88` + snapshot × 22160 + track × 1938 + chunk × 2 | [ourpacks] `0x8fc22650`; deck reads — [faust-interfaces] the snapshot functions, map_lookup — [hasis] markers (chunk move), miditracks (fingerprint of a record) | [faust-interfaces] Faust's code; [hasis] hasis: read (D); [ff] ff status: proven; getter `0x8fc225bc (track, chunk)` reads it with the current snapshot `[0x848cff90]`; setter `0x8fc22650 (track, chunk, block)`; `--watch` showed whole copies of the map for each new snapshot and only the edited chunks changed | proven | op1f-packs/deck/deck.cpp; `third-party/LaP0573_open-field-packs/8 tracks/build_b_storage.cpp`; hasis field-packs (private) packs/markers/markers_pack.cpp; research/knowledge/firmware-facts.md | [files](files.md), [memory-map](memory-map.md), [open-field](open-field.md), [tape](tape.md) |
| `0x84c94208` | chunk reference bytes / Block bitmap | [faust-interfaces] 8,192 × u8 — [hasis] u8 per physical chunk; bit i = record i names it | [faust-interfaces] Bit n = record n holds that physical chunk — [ff] `0x84c94208` | [faust-interfaces] alloc_chunk, snapshot functions, unmap — [hasis] markers (chunk move: frees, allocates); speedlock 2 (a chunk with the live record's bit that none of TE's four maps names is 8 tracks' tracks 5-8: counted and refused; [tape](tape.md), speedlock 2) | [faust-interfaces] Faust's code; [hasis] hasis: read (D); [ff] ff status: read; read | read | `third-party/LaP0573_open-field-packs/8 tracks/build_b_storage.cpp`; hasis field-packs (private) packs/markers/markers_pack.cpp; research/knowledge/firmware-facts.md | [memory-map](memory-map.md), [tape](tape.md) |
| `0x84c960f4` | screens registry array | 86 pointers | the screens the registry `0x8fc261fc` answers (ids 0..85); a screen object's +0 is its table (render at table +0xc, `is` likely at +8), +4 its document (read at every draw), +0x10 the byte set each frame to the `is` answer | the render loop; the base | open-field's cards source (helper report) | taken | `module/build_r6d_cards.cpp` | - |
| `0x84c96224` | the knobs' clicked bytes | u8 [4], then u8 [4] at `+4` | Set to 1 by `0x8fc25198(k)` at a click (the second four with shift) | `0x8fc25198` | read | read | research/knowledge/os/keys-input.md | [keys-input](keys-input.md) |
| `0x84c96ac8` | screens' colour words (palette) | u32 words, 4 bytes in memory order | The signal-flow screen uses +0x20 bright, +0x28 dim, +0x38 "over the threshold" for its brackets | signal-flow screen | used in code | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_e_screens.cpp` | [display](display.md), [ui-screens](ui-screens.md) |
| `0x84c96ae8` | palette light grey / Lit colour | 4 × u8 (#CDD0C2) | palette word `[0x84c96ae8]` (light grey #CDD0C2, 3 bytes R, G, B) times the level: each 8-bit channel × level >> 10, then to 565 (`0x8fc83da0`) | tape screen reads; deck reads | ff status: read; read + host test | read | op1f-packs/deck/deck.cpp; research/knowledge/firmware-facts.md | [open-field](open-field.md), [tape](tape.md) |
| `0x84c96af4` | (palette word?) | word | Read by the grid drawing (beside the palette entry `0x84c96ae8`) | - | read (sweep) | inferred | research/meter/sweep_tapegrid.txt | [display](display.md), [ui-screens](ui-screens.md) |
| `0x84c9752c` | meter smoothing gain | i32, about 1024 | Stock's one-pole meter smoothing: new = ((gain − 921) × fixed + old × 921) >> 10; also the cap of the bracket blend | signal-flow meters | used in code | taken | `third-party/LaP0573_open-field-packs/8 tracks/build_e_screens.cpp`, `third-party/LaP0573_open-field-packs/sidechain/build_r4b_duck.cpp` | [display](display.md), [ui-screens](ui-screens.md) |
| `0x84c97718` | The arms' pivots | - | the pendulum's box centre x and foot y, in 1024ths: `pendulum` (`0x75cff`, `0x4600`) at `0x84c97718/1c`; `pendulum2` (`0x39000`, `0x1ea00`) at `0x84c97724/28` | - | ff status: Emulator (`--watch`); worked out by the constructor from the nodes' boxes | seen | research/knowledge/firmware-facts.md | [ui-screens](ui-screens.md) |
| `0x84c97750` | the BPM page's arm guard | byte | The guard of the arm's slewed value | the BPM page, meter | read + emulator | proven | op1f-packs/meter/meter.cpp | [display](display.md), [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0x84c977fc` | (the BPM page's arm state) / arm's way | [research] bytes / words — [ourpacks] u8 | [research] The range watched (`--watch`) to compare meter's metronome page with stock's: the arm's turning way, last x and slewed angle — [ourpacks] which way the arm swings | [research] the tempo screen — [ourpacks] the BPM page, meter write | [research] emulator `--watch`; [ourpacks] read + emulator | proven | research/knowledge/workflow.md; op1f-packs/meter/meter.cpp | [open-field](open-field.md), [tempo-sync](tempo-sync.md), [ui-screens](ui-screens.md) |
| `0x84c97800` | arm's last x | float | where in its beat it was drawn last | the BPM page, meter write | read + emulator | proven | op1f-packs/meter/meter.cpp | [open-field](open-field.md), [tempo-sync](tempo-sync.md), [ui-screens](ui-screens.md) |
| `0x84c97804` | arm's slewed angle | slew object | rate 0x5000 both ways | the BPM page, meter | read + emulator | proven | op1f-packs/meter/meter.cpp | [display](display.md), [open-field](open-field.md), [tempo-sync](tempo-sync.md), [ui-screens](ui-screens.md) |
| `0x84c9780c` | arm's target | int (slew + 8) | - | slew set writes | emulator watch | seen | scripts/emucompare/armcheck.py | [display](display.md) |
| `0x84c9a858` | MIDI LFO screen (35) | screen object | the screen's static object | fx train finds it | log | proven | `D/logs/*.txt` | [memory-map](memory-map.md), [ui-screens](ui-screens.md) |
| `0x84c9a9a4` | element LFO screen (34) | screen object | - | fx train | log | proven | `D/logs/*.txt` | [memory-map](memory-map.md), [ui-screens](ui-screens.md) |
| `0x84c9aa7c` | random LFO screen (33) | screen object | - | fx train | log | proven | `D/logs/*.txt` | [memory-map](memory-map.md), [ui-screens](ui-screens.md) |
| `0x84c9aba0` | value LFO screen (32) | screen object | - | fx train | log | proven | `D/logs/*.txt` | [memory-map](memory-map.md), [ui-screens](ui-screens.md) |
| `0x84c9ace4` | velocity LFO screen (36) | screen object | - | fx train | log | proven | `D/logs/*.txt` | [memory-map](memory-map.md), [ui-screens](ui-screens.md) |
| `0x84c9b10c` | UI's copy of the input state | word | Kept by `0x8fc61374` | lanes (log) | hasis: read | taken | hasis field-packs (private) packs/lanes/lanes_pack.cpp | - |
| `0x84c9b110` | input source word (in.svg) | word: 0 mic (or headset), 1 line, 4 what-you-hear (R); 2 usb, 3 radio (I) | The source the input popup shows | lanes | hasis: read; 2 / 3 inferred from the order of compares | taken | hasis field-packs (private) packs/lanes/lanes_pack.cpp | [audio](audio.md), [devices](devices.md), [ui-screens](ui-screens.md) |
| `0x84c9b3e4` | power popup shown / power popup byte / power popup flag | u8: 1 while the power-off countdown is on the screen / u8 | [faust-interfaces] 1 while the shutdown countdown popup is on the screen — [openfield-base] The base says its last lines and keeps its files at once when it comes up / not 0 while the power popup is up | [faust-interfaces] the power popup's two functions — [openfield-base] read by the base's frame work / the base's frame `popup` | [faust-interfaces] Faust's code; [openfield-base] open-field's code / as above | taken | `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp`, `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp`; `module/build_r6_seq.cpp:161` / `module/build_r6d_cards.cpp` | [ui-screens](ui-screens.md) |
| `0x84c9b928` | settings chosen row | u32 | the settings' chosen left row | the settings screen; the base | open-field's options source (helper report) | taken | `module/build_r8_options.cpp` | [ui-screens](ui-screens.md) |
| `0x84c9b97c` | settings list | object | the settings' list (right side, seven shared lines) | the settings screen; the base | as above | taken | `module/build_r8_options.cpp` | [ui-screens](ui-screens.md) |
| `0x84c9fdb8` | tape view: recompute target | u8 | While set, the animation step works the target scale out | markers sets 1 for AUTO | hasis: read | taken | hasis field-packs (private) packs/markers/markers_pack.cpp | [tape](tape.md) |
| `0x84c9fdbc` | TapeScreen s_view_tape_pos / Tape view centre | float seconds (0..360) | [hasis] The view centre: x = 240 + (t - view) x scale. While the tape rolls the view follows the playhead — [ff] `0x84c9fdbc` (float seconds) | [ourpacks] tape screen; deck reads — [hasis] markers, miditracks, lanes (timecode) | [hasis] proven (markers); [ff] ff status: Taken (lanes) | taken | op1f-packs/deck/deck.cpp; hasis field-packs (private) common/marker_labels.h; research/knowledge/firmware-facts.md | [display](display.md), [open-field](open-field.md), [tape](tape.md) |
| `0x84c9fdc4` | (tape screen, unnamed) | word | Read by the grid drawing | - | read (sweep) | inferred | research/meter/sweep_tapegrid.txt | [display](display.md), [ui-screens](ui-screens.md) |
| `0x84c9fddc` | highlight on all tracks / Highlight on every track | u8 | `B[0x84c9fddc]` | clipboard; deck reads | ff status: read; read in the in-range test | read | op1f-packs/deck/deck.cpp; research/knowledge/firmware-facts.md | [open-field](open-field.md), [tape](tape.md) |
| `0x84c9fe20` | meter: static guard byte | u8 | A C++ static's guard that the reclevel element tests | lanes (negative: not an input sign) | hasis: read | taken | hasis field-packs (private) packs/lanes/lanes_pack.cpp | [display](display.md) |
| `0x84c9fe58` | the tape screen's object | - | What it is and does: `this` of the tape screen's draw and of its clip drawing `0x8fc836a8` (called from `0x8fc847bc`) Conf.: seen | - | `--log-call 0x8fc836a8` (R0 every frame) | seen | research/knowledge/firmware-facts.md | [tape](tape.md) |
| `0x84c9fecf` | recording (object + 0x77) | - | What it is and does: 1 while a take is recorded (written every block), 0 otherwise Conf.: seen | - | `--watch 0x84c9fec0:0x84c9fee0` while recording | seen | research/knowledge/firmware-facts.md | [tape](tape.md) |
| `0x84c9fed4` | the take's span (object + 0x7c / + 0x80) | - | What it is and does: first and last sample recorded; written by the tape engine at `0x8f01e4c0` / `0x8f01e4c4` every block; the start only falls and the end only rises: **at a loop's wrap the head goes back to the loop's in and the span becomes the whole loop** (1005855..1146455 before the wrap, 882000..1146599 after it, the loop being 882000..1146600) Conf.: seen | - | the same watch | seen | research/knowledge/firmware-facts.md | [tape](tape.md) |
| `0x84c9ff8c` | meter: clip warning's time left | int, ms | Set when the record level (max of `0x11902e04`, `0x11902e08`) is above 0.95 (`0x7999999a`), counted down by each frame's ms by the tape screen's meter element; the warning shows while it is above 0 | `0x8fc820dc` | hasis: read; read again 2026-11-26 | read | hasis field-packs (private) packs/lanes/lanes_pack.cpp; research/knowledge/os/audio.md | [display](display.md), [audio](audio.md) |
| `0x84a015fc` | the input meter's state | words: +0 and +4 the level (as `0x11902e08`), +0x10 the rise coefficient (Q31, 0.840), +0x14 the fall coefficient (0.928) | made once (guard `0x84a015c8`) by `0x8f005c54` from 0.6 and 1.4 | `0x8d504710` | read | read | research/knowledge/os/audio.md | [audio](audio.md) |
| `0x84a015f8` | the input's held peak counter | int, blocks | 689 (1 s) when a new peak is held; at below 0 the held peak `0x11902e0c` is cleared | `0x8d504710` | read | read | same | [audio](audio.md) |
| `0x84c9fff8` | highlight ramp object / The level's ramp | {u8 started; i32 level +4; target +8; rates +0xc, +0x10} | object at `0x84c9fff8`: u8 started (+0), i32 level (+4), i32 target (+8), rate up (+0xc) 0x400, rate down (+0x10) 0x400 | the tape screen's frame step | ff status: read; read; stepped by `0x8fc29068` each tape screen frame (`0x8fc84520` steps this and three other ramps: `0x84c9ffbc`, `0x84c9ffd0`, `0x84c9ffe4`) | read | op1f-packs/deck/deck.cpp; research/knowledge/firmware-facts.md | [tape](tape.md) |
| `0x84c9fffc` | highlight ramp level | i32, 307..1024 | - | deck reads | read | read | op1f-packs/deck/deck.cpp | [open-field](open-field.md), [tape](tape.md) |
| `0x84ca000c` | frame time step / The frame's time step | ms | [ourpacks] The ramps' step, read by the grid drawing too — [ff] `[0x84ca000c]` (ms since the last frame, as the ramps take it) | tape screen | [ourpacks] read (sweep); [ff] ff status: read; read | read | research/meter/sweep_tapegrid.txt; research/knowledge/firmware-facts.md | [tape](tape.md) |
| `0x84ca13f0` | the object of the second reader (messages 0xbb, 0xbc) | object | A link of its own at +4, polled from the main loop; not the keyboard controller's | `0x8fc8cb54` | `tools/bfin_callers.py` | read | research/reports/2026-11-30/emulator-gaps-closed.md | [keys-input](keys-input.md) |
| `0x84ca9730` | Midi default sender | object | The sender passed to noteOn / noteOff (S over USB: to an MPC) | markers, miditracks | proven (S) | taken | hasis field-packs (private) common/addrs.h | [midi-usb](midi-usb.md) |
| `0x84ca973c` | stock MIDI out channel | u8 (& 15) | TE's own MIDI out channel | miditracks (no echo on TE's channel) | hasis: read | taken | hasis field-packs (private) common/addrs.h | [midi-usb](midi-usb.md) |
| `0x84ca9814` | ENDLESS "slots" word 1 | int | Logged by seqbank for the first unit runs; meaning not given | seqbank (log) | hasis | inferred | hasis field-packs (private) packs/seqbank/seqbank_pack.cpp | [audio](audio.md) |
| `0x84ca9818` | ENDLESS "slots" word 2 | int | - | seqbank (log) | hasis | inferred | hasis field-packs (private) packs/seqbank/seqbank_pack.cpp | [audio](audio.md) |
| `0x84d0f4ac` | ENDLESS player (drum) | object | One of the two players `0x8fc93c14` answers (step index +0x10) | seqbank | hasis: read | taken | hasis field-packs (private) packs/seqbank/seqbank_pack.cpp | - |
| `0x84d10b98` | ENDLESS player (synth) | object | - | seqbank | hasis: read | taken | hasis field-packs (private) packs/seqbank/seqbank_pack.cpp | - |
| `0x84d122c4` | sketch synth data guard | u8 | The object's C++ guard | cherd | hasis: read | taken | hasis field-packs (private) common/addrs.h | - |
| `0x84d122d4` | sketch synth data | object | SKETCH's synth data (points at +6, 6 bytes each; length at +0x1c10; bg_saver dirty byte +4); kept in op1.json "sequencers.sketch_synth.points" | cherd (old settings home) | hasis: read | taken | hasis field-packs (private) common/addrs.h, packs/cherd/cherd_pack.cpp | - |
| `0x84d16548` | sketch drum data | object | - | cherd (drum pattern bank) | hasis: read | taken | hasis field-packs (private) common/addrs.h | - |
| `0x84d1a7bc` | sketch data loaded flag | u8 | - | cherd | hasis: read | taken | hasis field-packs (private) common/addrs.h | - |
| `0x84d1c7e4` | sketch player guard | u8 | (= `0x84d1c7ec` - 8) | cherd | hasis: read | taken | hasis field-packs (private) common/addrs.h | - |
| `0x84d1c7ec` | sketch player singleton | object | - | cherd | hasis: read | taken | hasis field-packs (private) common/addrs.h | [other](other.md) |
| `0x84d1ccc0` | PlayerManager: active drum player | pointer | - | cherd | hasis: read | taken | hasis field-packs (private) common/addrs.h | [other](other.md) |
| `0x84d1ccc4` | PlayerManager: active synth player | pointer | - | cherd | hasis: read | taken | hasis field-packs (private) common/addrs.h | [other](other.md) |
| `0x84d1ccc8` | drum sequencer on / sequencer enabled: drum | u8: the drum's | (A_SEQ_EN_SYNTH - 1: "+0 drum, +1 synth") | [openfield-base] the base — [hasis] (context) | [openfield-base] open-field's code; [hasis] hasis: read; address derived | taken | `module/build_r6_seq.cpp:150`; hasis field-packs (private) common/addrs.h | [other](other.md) |
| `0x84d1ccc9` | synth sequencer on / sequencer enabled: synth | u8: not 0 while the synth's sequencer is on (the byte the tick reads) | The synth SEQ on (the SEQ button) | [openfield-base] the base's standing (the "off" bit of a pack's page) — [hasis] cherd | [openfield-base] open-field's code; [hasis] hasis: read | taken | `module/build_r6_seq.cpp:149`; hasis field-packs (private) common/addrs.h | [other](other.md) |
| `0x84d1cccc` | sequencer type words / current sequencer id: synth | [openfield-base] u32[2]: +0 the synth's sequencer type, +4 the drum's; firmware types 0..6, the base's 7 and on — [hasis] int: PATTERN 0, ENDLESS 1, FINGER 3 (TE's 0..6); CHERD 7 | The sequencer chosen for each instrument; the base writes its type here at a switch to one of its own | [openfield-base] firmware's switch; the base reads and writes — [hasis] seqbank, miditracks | [openfield-base] open-field's code; [hasis] hasis: read | taken | `module/build_r6_seq.cpp:147`, `module/build_r3_seq.s:27`; hasis field-packs (private) packs/seqbank/seqbank_pack.cpp, packs/miditracks/miditracks_pack.cpp | [other](other.md) |
| `0x84d1ccd0` | current sequencer id: drum | int | - | seqbank, miditracks | hasis: read | taken | hasis field-packs (private) packs/seqbank/seqbank_pack.cpp | [other](other.md) |
| `0x84d1ccd4` | instrument changing | u8: not 0 while the firmware changes the instrument (its own ticks wait while it is set) | - | the base tests it before it begins a note | open-field's code | taken | `module/build_r6_seq.cpp:148` | [tempo-sync](tempo-sync.md) |
| `0x84d1ccf4` | (clock, unnamed) | words | Read by the clock function | - | read (sweep) | inferred | research/meter/sw_pmtick.txt | [tempo-sync](tempo-sync.md) |
| `0x84d1dc44` | arp player singleton | object | - | (A_ARP_PLAYER) | hasis: read | taken | hasis field-packs (private) common/addrs.h | [other](other.md) |
| `0x84d20038` | pattern drum data guard | u8 | - | cherd | hasis: read | taken | hasis field-packs (private) common/addrs.h | - |
| `0x84d20040` | the synth's sequencer object / PATTERN synth object | [unitfiles] object — [hasis] PatternData, 0x19c bytes | [unitfiles] the pattern sequencer object of the synth (miditracks' "PAT NOW" line) — [hasis] The synth side's PatternData | [unitfiles] miditracks reads — [hasis] miditracks (EDIT) | [unitfiles] log; [hasis] hasis: read | taken | `D/logs/*.txt`; hasis field-packs (private) packs/miditracks/miditracks_pack.cpp | [other](other.md) |
| `0x84d201dc` | PATTERN drum object | PatternData | Notes [step x 24 + key] at +6; bg_saver dirty byte +4 | cherd, miditracks | hasis: read | taken | hasis field-packs (private) common/addrs.h | [other](other.md) |
| `0x84d20378` | pattern data loaded flag | u8 | - | cherd | hasis: read | taken | hasis field-packs (private) common/addrs.h | - |
| `0x84d203a4` | pattern player singleton | object | = drum pattern object + 0x1c8 (as on 1.6.9); getter `0x8fc9dcd8`, constructor `0x8fc9dc8a` stores vtable `0x8490c8c8` | cherd | hasis: read | taken | hasis field-packs (private) common/addrs.h | [other](other.md) |
| `0x84d20e80` | (tempo, unnamed) / pulse period | [ourpacks] word — [openfield-base] u32: samples a pulse at 44,100 a second, times 2^18 (a pulse = 1/96 quarter note) | [ourpacks] Read in the tempo setter's region — [openfield-base] The base turns it into microseconds a pulse: period x 46,440 / 2^29, rounded | read by the base's tick | [ourpacks] read (sweep); [openfield-base] open-field's code | taken | research/meter/sw_tempo_f1.txt; `module/build_r6_seq.cpp:153,720` | [tempo-sync](tempo-sync.md) |
| `0x84d20f64` | the frame tick's object | object | The object the display thread's frame loop hands to the frame's work before the draw (`0x8fca6940`, called at `0x8c0b1904`). | display thread | the base's binding comment | taken | `module/build_r2_cost.cpp` (cross-check) | [open-field](open-field.md) |
| `0x84d21088` | GUI mode / instrument (the instrument the unit is on) / instrument / play mode | [openfield-base] u32: 0 the synth, 1 the drum, another number while on neither (a note then goes out over MIDI only) / u32: 0 synth, 1 drum — [hasis] u8: 0 synth, 1 drum | [faust-interfaces] The mode on the screen — [openfield-base] The word the firmware's own getters read for "synth or drum"; a sequencer's drum words are read for any value but 0 / the current instrument | [faust-interfaces] GUI — [openfield-base] read by the base's sequencer, notes, keeps and engines units, by its stubs / the base — [hasis] cherd, miditracks, seqbank | [faust-interfaces] Faust's code; [openfield-base] open-field's code / as above; [hasis] hasis: read | taken | `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp`, `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp`; `module/build_r6_seq.cpp:146`, `module/build_r3_notes.cpp:61` / `module/build_r6d_cards.cpp`; hasis field-packs (private) common/addrs.h | [keys-input](keys-input.md), [midi-usb](midi-usb.md), [tempo-sync](tempo-sync.md), [ui-screens](ui-screens.md) |
| `0x84d213e8` | key velocity on | u8 | When set and the key map's message is 10 bytes or longer, a down's value comes from the word at message + 12 (`0x8fca4b04`) instead of 127 | read by `0x8fca5436` | read 2026-11-30 | read | research/reports/2026-11-30/emulator-gaps-closed.md | [keys-input](keys-input.md) |
| `0x84d25644` | engine name table | 16 entries | instr_types.cpp's names for name -> type | (engines) | hasis: read | taken | hasis field-packs (private) common/addrs.h | [other](other.md) |
| `0x84d256c4` | LFO kind names | {const char*, u32} × 6 | tremolo, value, random, element, midi, velocity; not in the image (a static constructor fills it before main) | the kind lookup; packs | Faust's code | taken | `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp`, `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp` | [audio](audio.md), [memory-map](memory-map.md) |
| `0x84d25bcc` | disk mode word | u32 | not 0 while the disk mode (MTP) is open | the base's frame `disk` | as above | taken | `module/build_r6d_cards.cpp` | - |
| `0x88000000` | frame | 480 x 256 RGB565 | one of the two frames | display thread | seen | seen | emulator/src/emu.h | [display](display.md), [memory-map](memory-map.md), [tape](tape.md) |
| `0x8a000000` | te-boot's copy of the firmware file | 2,104,908 bytes | [emulator] `open-field-os.ldr` byte for byte, left by the bootloader — [ff] the whole `open-field-os.ldr` at `0x8a000000`, still there 80 s after the start | te-boot | ff status: Capture (514 of 514 pages); the emulator puts it there too | proven | research/emulator.md; emulator/src/emu.c; research/knowledge/firmware-facts.md | [boot](boot.md), [memory-map](memory-map.md), [tape](tape.md) |
| `0x8c000000` | frame | 480 x 256 RGB565 | the other frame (the first drawn at boot) | display thread | seen | seen | emulator/src/emu.h | [display](display.md), [memory-map](memory-map.md), [tape](tape.md) |
| `0x8c0e4234` | the OS heap / OS heap (fill base) | [emulator] 20 MiB — [openfield-base] 20,971,520 bytes in stock (18 MiB with the loader) | [emulator] op1_heap's arena — [openfield-base] the firmware's own heap region `0x8c0e4234..0x8d4e4234`; the loader cuts its top 2 MiB for open-field | [emulator] `0x8d4e42a4` — [openfield-base] the firmware's allocator; the loader's edit at `0x8d4e4260` | [emulator] LDR; log; [openfield-base] the manifest | proven | research/emulator.md; emulator/tools/ldr.py; `builder/loader.json` | [boot](boot.md), [display](display.md), [memory-map](memory-map.md), [open-field](open-field.md), [tape](tape.md) |
| `0x8c0e4240` | OS heap state / `0x8c0e4234..0x8d4e4234` | allocator state | [unitfiles] "os heap: 18432 KiB in all … state at 8c0e4240" — [ff] the OS heap (20 MiB fill; 18,432 KiB in use by its allocator, state at `0x8c0e4240`) | the OS allocator; the base reads | read + the base's log | proven | `D/logs/*.txt`; research/knowledge/firmware-facts.md | [memory-map](memory-map.md), [tape](tape.md) |
| `0x8ce01038` | OS heap top chunk (example) | pointer | the top chunk at one moment (seen `0x8ce01038`..`0x8ceef888`) | OS allocator | log | proven | `D/logs/*.txt`, `unit/logs/probe-*.txt` | [memory-map](memory-map.md) |
| `0x8ce02868` | OS heap top chunk (emulator, before the loop fix) | address | - | op1_heap | dump | seen | research/emulator.md | [memory-map](memory-map.md) |
| `0x8ce02878` | OS heap top chunk (emulator, after the loop fix) | address | 16 bytes on: a size computed with a mixed multiply | op1_heap | dump | seen | research/emulator.md | [memory-map](memory-map.md) |
| `0x8ce84198` | OS heap top chunk (unit, capture) | address | with beignet on the master | op1_heap | capture | proven | research/emulator.md | [memory-map](memory-map.md), [tape](tape.md) |
| `0x8ce84858` | OS heap top chunk (emulator, capture comparison) | address | 1,728 bytes from the unit's | op1_heap | dump | seen | research/emulator.md | [memory-map](memory-map.md) |
| `0x8d2e4234` | (a stored record inside the OS heap's range) / open-field's reserve (module_base) / open-field loader base | [emulator] 25,876 bytes — [ourpacks] 2 MiB reserve — [openfield-base] 2,097,152 bytes | [emulator] the image's last stored record, laid after the heap's fill (what it is not said: inferred open-field's loader) — [ourpacks] The pack room's reserve (to `0x8d4e4234`, the top of the OS heap's fill) — [openfield-base] the loader's 64 KiB then the packs' room `0x8d2f4234..0x8d4e4234` (2,031,616 bytes); cut from the OS heap's top — [thirdparty] `module_base` of pack profiles | the loader | [emulator] LDR; [ourpacks] the profiles; [openfield-base] manifest, linker scripts | proven | emulator/tools/ldr.py; op1f-packs/meter/profile.json; `builder/loader.json`, `linker/*.ld`; master mod `profile.json`, loopback `profile.json` | [boot](boot.md), [memory-map](memory-map.md), [open-field](open-field.md) |
| `0x8d2f4234` | packs' link address / pack room / open-field pack base | [unitfiles] 2,031,616 B — [thirdparty] room `0x1f0000` | [ourpacks] Where our packs are linked (module_base + 64 KiB) — [unitfiles] where the loader places packs (to `0x8d4e4234`) — [thirdparty] where packs are linked | [ourpacks] our packs — [thirdparty] the loader | [ourpacks] our pack headers; [unitfiles] log; [thirdparty] mtp1f-web | proven | scripts/room_status.py; op1f-packs/out/*.pack; `D/logs/*.txt`; `volume.js` | [log](log.md), [memory-map](memory-map.md), [open-field](open-field.md) |
| `0x8d32f148` | the base's card list | list | cards handed by the loader | loader, base | log | proven | `D/logs/*.txt` | [log](log.md), [memory-map](memory-map.md) |
| `0x8d518598` | heap0 | 28,224,020 bytes | the base's heap0 | the base | LDR | read | research/emulator.md; emulator/tools/ldr.py | [memory-map](memory-map.md), [tape](tape.md) |
| `0x8f021280` | the tape cache / stock tape cache fill / Slot data | 12 MiB | [emulator] tape blocks: track t at a slot's data + t x 128 KiB — [faust-interfaces] Slots' audio in the stock layout (with 8 tracks: slots 0-11 at 1 MiB each) — [ff] slot i's audio at `0x8f021280 + i × 0x80000`, track t at + t × 0x20000 (16384 stereo i32 frames) slot records' +16 (written once at start, `0x8fc213f0`) | [emulator] the tape engine; deck — [faust-interfaces] tape_chunks_init | [emulator] LDR; reads; [faust-interfaces] Faust's code; [ff] ff status: proven; watch | seen | research/emulator.md; `third-party/LaP0573_open-field-packs/8 tracks/build_b_cache.cpp`; research/knowledge/firmware-facts.md | [memory-map](memory-map.md), [tape](tape.md) |
| `0x92492493` | Mixed 32-bit multiply (`R = R * R (M, T)`, `0xc331`) | - | not shifted left (only a signed, not mixed fraction is); the compiler divides by constants with it (records of 28 bytes: × `0x92492493`, `>>> 4`) | - | ff status: Reference ("MAC Operation", the (M) option); the tape browser's crash in the emulator | read | research/knowledge/firmware-facts.md | [cpu](cpu.md), [tape](tape.md) |
| `0xcccccccd` | Its use | - | under 500 mA (`0x1f4`) and verbosity 3: logs "not enumerated within 3 seconds. set charger iLim %dmA" with 1000 (UsbControl.cpp:222); a second path keeps the highest current seen and sends it back divided by 10 (× `0xcccccccd`, `>> 3`) into `B[0x0801b125]` with a 2-byte request: the charger's input current limit while USB enumerates | - | read | read | research/knowledge/firmware-facts.md | [tape](tape.md) |
| `0xffffffff` | LSETUP with an immediate count of 0 | - | count -1: the counter is loaded with 0xffffffff, a loop left only by a jump; 860 such loops in the image (220 run in a boot); the compiler puts a jump back to the top after the bottom, so they also work as software loops, but the CPLB install (`0x11a08be4`) has none | - | ff status: Reference (uimm10's encoding, LoopSetup); the emulator read it as 0 and installed one CPLB of each kind | read | research/knowledge/firmware-facts.md | [cpu](cpu.md), [midi-usb](midi-usb.md), [open-field](open-field.md), [rom](rom.md) |
| `0x848cdcf8` | the varispeed's speed table | i32[37], Q27 | the speed of each step -24..+12, equal temperament (2^(n/12) x 2^27 rounded; entry 24 = 2^27) | read by `0x8f01fb3e`, `0x8f01fba4` | ldrmem + arithmetic | read | tape.md "speedlock (2026-11-26)" | [tape](tape.md) |
| `0x848cff8c` | undo's reload callback | function pointer | invalidate_range `0x8fc218f8`, registered at the tape engine's init (`0x8f02126c`); undo/redo call it with the changed range when the record's tag is below 0 | undo, redo | read | read | tape.md "speedlock (2026-11-26)" | [tape](tape.md) |
| `0x848ce55c` | the scrub limit (loop out's cap) | i32 frames | the loop out setter stores the smaller of its value and this | read by `0x8f0201a8`, `0x8f0200f2` | read | read | tape.md "speedlock (2026-11-26)" | [tape](tape.md) |
| `0x11905a0c` / `0x11905a14` | the speed played this block / its size | i32 Q27 signed / u32 | written by the L1 block driver each block: the speed source's value (not only a sign) | the driver; lanes, deck (sign) | read | read | tape.md "speedlock (2026-11-26)" | [tape](tape.md) |
| `0x84c6220c` | the tape mixer's fade state | i32 x 2 | +0 the fade (0..0x7fffffff), +4 its step (0x01ffffff up, 0xfe000000 down) | the block driver, the mixer | read | read | tape.md "speedlock (2026-11-26)" | [tape](tape.md) |
| `0x84c62310` | the mixer's speed gain | i32 Q31 | ramps toward (the speed's size << 6)^2, saturated (1.0 from a quarter speed up) | the mixer | read | read | tape.md "speedlock (2026-11-26)" | [tape](tape.md) |
| `0x849a8bc0` | the tape settings object | object | answered by `0x8c0c1dd0`; +4/+5 dirty bytes set by `0x8fca1ed2` | the loop key handlers, speedlock | read | read | tape.md "speedlock (2026-11-26)" | [tape](tape.md) |
| `0x848d0678` / `0x848d06bc` | the map file's names | text | "user/tape%02d_map.tmp" / "user/tape%02d_map.bin" | save_block_map | ldrmem | read | tape.md "speedlock (2026-11-26)" | [tape](tape.md), [files](files.md) |
| `0x848d0794` | text | text | "Cannot ensure %d free chunks: at snapshot 0" (take_snapshot_ex, line 609) | take_snapshot_ex | ldrmem | read | tape.md "speedlock (2026-11-26)" | [tape](tape.md) |
| `0x848d0428` | text | text | "Block pool exhausted! No free chunks available." (alloc_chunk, line 304) | alloc_chunk | ldrmem | read | tape.md "speedlock (2026-11-26)" | [tape](tape.md) |

## Other addresses the atlas mentions

Addresses that appear in a topic file but have no row above or in [functions.md](functions.md): call sites inside functions, constants, estimates. Follow the link to the topic file.

| Address | Kind | In |
| --- | --- | --- |
| `0x00000100` | data | [tape](tape.md) |
| `0x00000207` | data | [boot](boot.md), [cpu](cpu.md), [log](log.md), [memory-map](memory-map.md), [tape](tape.md) |
| `0x00000300` | data | [memory-map](memory-map.md) |
| `0x00000f00` | data | [memory-map](memory-map.md) |
| `0x00010001` | data | [midi-usb](midi-usb.md) |
| `0x0001009d` | data | [memory-map](memory-map.md) |
| `0x00010100` | data | [tape](tape.md) |
| `0x00041005` | data | [memory-map](memory-map.md) |
| `0x0004109d` | data | [memory-map](memory-map.md) |
| `0x00080014` | data | [open-field](open-field.md) |
| `0x00081005` | data | [memory-map](memory-map.md) |
| `0x0008109d` | data | [memory-map](memory-map.md) |
| `0x000920d5` | data | [cpu](cpu.md) |
| `0x00400000` | data | [audio](audio.md) |
| `0x006c88f2` | data | [open-field](open-field.md), [tape](tape.md) |
| `0x00f23fa0` | data | [tape](tape.md) |
| `0x01200000` | data | [boot](boot.md), [memory-map](memory-map.md), [open-field](open-field.md) |
| `0x01234567` | data | [rom](rom.md) |
| `0x01400000` | data | [boot](boot.md) |
| `0x019de670` | data | [other](other.md) |
| `0x01a23c82` | data | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x01aadabc` | data | [other](other.md) |
| `0x01fffffc` | data | [boot](boot.md) |
| `0x02468acf` | data | [rom](rom.md) |
| `0x02750317` | data | [files](files.md), [open-field](open-field.md) |
| `0x0286c9a3` | data | [open-field](open-field.md), [tape](tape.md) |
| `0x02e6e40e` | data | [open-field](open-field.md), [tape](tape.md) |
| `0x02fa5c2e` | data | [open-field](open-field.md), [tape](tape.md) |
| `0x03ffffff` | data | [tape](tape.md) |
| `0x04000000` | code | [memory-map](memory-map.md), [rom](rom.md), [tape](tape.md) |
| `0x0400ffe0` | code | [other](other.md) |
| `0x0400fff0` | code | [rom](rom.md) |
| `0x04010000` | code | [memory-map](memory-map.md), [rom](rom.md) |
| `0x04023000` | code | [memory-map](memory-map.md), [other](other.md), [rom](rom.md) |
| `0x04024fff` | code | [memory-map](memory-map.md) |
| `0x04025000` | code | [memory-map](memory-map.md), [other](other.md), [rom](rom.md) |
| `0x04040000` | code | [memory-map](memory-map.md), [rom](rom.md) |
| `0x0407ffff` | code | [memory-map](memory-map.md), [rom](rom.md) |
| `0x04080000` | data | [memory-map](memory-map.md), [rom](rom.md) |
| `0x04200427` | data | [display](display.md) |
| `0x0490bc68` | data | [open-field](open-field.md), [tape](tape.md) |
| `0x04a14325` | data | [audio](audio.md) |
| `0x062c0000` | data | [tape](tape.md) |
| `0x08000000` | data | [memory-map](memory-map.md) |
| `0x080114a8` | data | [display](display.md) |
| `0x08011684` | data | [ui-screens](ui-screens.md) |
| `0x0801443c` | data | [tape](tape.md) |
| `0x0801b0e4` | data | [devices](devices.md) |
| `0x0801b125` | data | [tape](tape.md) |
| `0x08023ae0` | data | [other](other.md) |
| `0x080268a4` | data | [audio](audio.md) |
| `0x08026aa8` | data | [audio](audio.md) |
| `0x0802e3c4` | data | [audio](audio.md) |
| `0x0802fe60` | data | [tape](tape.md) |
| `0x0803ffff` | data | [memory-map](memory-map.md) |
| `0x08040000` | data | [memory-map](memory-map.md) |
| `0x080fffff` | data | [memory-map](memory-map.md) |
| `0x088299d9` | data | [audio](audio.md), [open-field](open-field.md) |
| `0x08961d03` | data | [methods](methods.md), [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0x098bb2c8` | data | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x0ac8dd2d` | data | [open-field](open-field.md), [tape](tape.md) |
| `0x0bbbd416` | data | [audio](audio.md), [open-field](open-field.md) |
| `0x0da7e86a` | data | [midi-usb](midi-usb.md), [open-field](open-field.md) |
| `0x0ee6b628` | data | [audio](audio.md), [open-field](open-field.md) |
| `0x0f800000` | data | [files](files.md) |
| `0x0fbfa31c` | data | [display](display.md), [open-field](open-field.md) |
| `0x10f5d4e8` | data | [audio](audio.md) |
| `0x11800000` | data | [cpu](cpu.md), [memory-map](memory-map.md) |
| `0x11803000` | data | [memory-map](memory-map.md) |
| `0x11804000` | data | [memory-map](memory-map.md) |
| `0x11807fff` | data | [memory-map](memory-map.md) |
| `0x11808000` | data | [memory-map](memory-map.md) |
| `0x118699a0` | data | [audio](audio.md), [open-field](open-field.md) |
| `0x11900000` | data | [memory-map](memory-map.md) |
| `0x1190299f` | data | [memory-map](memory-map.md) |
| `0x11902d9f` | data | [memory-map](memory-map.md) |
| `0x119049f8` | data | [memory-map](memory-map.md), [tape](tape.md) |
| `0x119059f8` | data | [memory-map](memory-map.md), [tape](tape.md) |
| `0x11905a58` | data | [tempo-sync](tempo-sync.md) |
| `0x11905a5c` | data | [tempo-sync](tempo-sync.md) |
| `0x11905aab` | data | [memory-map](memory-map.md) |
| `0x1190620c` | data | [tape](tape.md) |
| `0x11907fff` | data | [memory-map](memory-map.md) |
| `0x11908000` | data | [memory-map](memory-map.md) |
| `0x11a0012c` | code | [tape](tape.md) |
| `0x11a00134` | code | [tape](tape.md) |
| `0x11a002dc` | code | [rom](rom.md) |
| `0x11a00336` | code | [rom](rom.md) |
| `0x11a003a4` | code | [rom](rom.md) |
| `0x11a00418` | code | [rom](rom.md) |
| `0x11a00480` | code | [rom](rom.md) |
| `0x11a004f6` | code | [devices](devices.md) |
| `0x11a00510` | code | [rom](rom.md) |
| `0x11a005a2` | code | [rom](rom.md) |
| `0x11a00760` | code | [rom](rom.md) |
| `0x11a007b4` | code | [rom](rom.md) |
| `0x11a00800` | code | [rom](rom.md) |
| `0x11a009ac` | code | [devices](devices.md) |
| `0x11a00d52` | code | [rom](rom.md) |
| `0x11a02866` | code | [rom](rom.md) |
| `0x11a03670` | code | [audio](audio.md) |
| `0x11a036a0` | code | [audio](audio.md) |
| `0x11a04130` | code | [audio](audio.md) |
| `0x11a04160` | code | [audio](audio.md) |
| `0x11a05650` | code | [audio](audio.md) |
| `0x11a05682` | code | [tempo-sync](tempo-sync.md) |
| `0x11a06350` | code | [rom](rom.md) |
| `0x11a06360` | code | [rom](rom.md) |
| `0x11a06380` | code | [rom](rom.md) |
| `0x11a0639a` | code | [rom](rom.md) |
| `0x11a063aa` | code | [rom](rom.md) |
| `0x11a063b2` | code | [rom](rom.md) |
| `0x11a063ce` | code | [rom](rom.md) |
| `0x11a063f6` | code | [rom](rom.md) |
| `0x11a063fe` | code | [rom](rom.md) |
| `0x11a0641e` | code | [rom](rom.md) |
| `0x11a0644c` | code | [rom](rom.md) |
| `0x11a064c2` | code | [rom](rom.md) |
| `0x11a06694` | code | [audio](audio.md) |
| `0x11a066c4` | code | [audio](audio.md) |
| `0x11a0696a` | code | [rom](rom.md) |
| `0x11a0698e` | code | [rom](rom.md) |
| `0x11a07166` | code | [rom](rom.md) |
| `0x11a07346` | code | [rom](rom.md) |
| `0x11a07748` | code | [tape](tape.md) |
| `0x11a07912` | code | [rom](rom.md) |
| `0x11a07952` | code | [rom](rom.md) |
| `0x11a07aa4` | code | [audio](audio.md), [tape](tape.md) |
| `0x11a07c8a` | code | [rom](rom.md) |
| `0x11a07cfa` | code | [tape](tape.md) |
| `0x11a07d2a` | code | [tape](tape.md) |
| `0x11a07d60` | code | [tape](tape.md) |
| `0x11a07d90` | code | [tape](tape.md) |
| `0x11a07fe4` | code | [tape](tape.md) |
| `0x11a08014` | code | [audio](audio.md), [tape](tape.md) |
| `0x11a0809a` | code | [rom](rom.md) |
| `0x11a081e4` | code | [tape](tape.md) |
| `0x11a08214` | code | [tape](tape.md) |
| `0x11a08a34` | code | [cpu](cpu.md) |
| `0x11a08b9c` | code | [memory-map](memory-map.md) |
| `0x11a08c14` | code | [tape](tape.md) |
| `0x11a08cb6` | code | [memory-map](memory-map.md) |
| `0x11a08d18` | code | [tape](tape.md) |
| `0x11a08f34` | code | [tape](tape.md) |
| `0x11a08f3a` | code | [tape](tape.md) |
| `0x11a08f46` | code | [tape](tape.md) |
| `0x11a08f4c` | code | [tape](tape.md) |
| `0x11a09228` | code | [rom](rom.md) |
| `0x11a093e0` | code | [rom](rom.md) |
| `0x11a097da` | code | [rom](rom.md) |
| `0x11a09812` | code | [rom](rom.md) |
| `0x11a098fa` | code | [rom](rom.md) |
| `0x11a09914` | code | [rom](rom.md) |
| `0x11a09920` | code | [rom](rom.md) |
| `0x11a099ec` | code | [rom](rom.md) |
| `0x11a09a44` | code | [rom](rom.md) |
| `0x11a09a94` | code | [rom](rom.md) |
| `0x11a09ad8` | code | [rom](rom.md) |
| `0x11a09c82` | code | [rom](rom.md) |
| `0x11a09cae` | code | [rom](rom.md) |
| `0x11a09d48` | code | [display](display.md) |
| `0x11a0a1dc` | code | [display](display.md) |
| `0x11a0a20c` | code | [display](display.md) |
| `0x11a0a8ac` | code | [rom](rom.md) |
| `0x11a0adfe` | code | [rom](rom.md) |
| `0x11a0ae74` | code | [rom](rom.md) |
| `0x11a0bc2a` | code | [rom](rom.md) |
| `0x11a0ffff` | code | [memory-map](memory-map.md) |
| `0x11b00000` | data | [memory-map](memory-map.md) |
| `0x11b01edf` | data | [memory-map](memory-map.md) |
| `0x11b01f00` | data | [memory-map](memory-map.md) |
| `0x11b02000` | data | [memory-map](memory-map.md) |
| `0x11b03fff` | data | [memory-map](memory-map.md) |
| `0x11c00000` | data | [memory-map](memory-map.md) |
| `0x12345678` | data | [rom](rom.md), [tape](tape.md) |
| `0x13ae96bb` | data | [open-field](open-field.md), [tape](tape.md) |
| `0x16e5d4c3` | data | [rom](rom.md), [tape](tape.md) |
| `0x16ecb7df` | data | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x171a00d9` | data | [open-field](open-field.md), [tape](tape.md) |
| `0x195e0af3` | data | [audio](audio.md), [open-field](open-field.md) |
| `0x1a0505dc` | data | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x1ac44c2a` | data | [open-field](open-field.md), [tape](tape.md) |
| `0x1aeb34d1` | data | [midi-usb](midi-usb.md) |
| `0x1d1a3439` | data | [audio](audio.md), [open-field](open-field.md) |
| `0x1d1c8919` | data | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x1de0691a` | data | [audio](audio.md), [open-field](open-field.md) |
| `0x1e2c99c6` | data | [audio](audio.md), [open-field](open-field.md) |
| `0x1f0d0900` | data | [cpu](cpu.md) |
| `0x1fbc106d` | data | [boot](boot.md), [open-field](open-field.md) |
| `0x1fc00000` | data | [cpu](cpu.md), [memory-map](memory-map.md) |
| `0x1fc00008` | data | [cpu](cpu.md) |
| `0x1fc0000c` | data | [cpu](cpu.md) |
| `0x1fc00010` | data | [cpu](cpu.md), [memory-map](memory-map.md), [tape](tape.md) |
| `0x1fc0013c` | data | [cpu](cpu.md) |
| `0x1fc0023c` | data | [cpu](cpu.md) |
| `0x1fc01010` | data | [cpu](cpu.md), [memory-map](memory-map.md), [tape](tape.md) |
| `0x1fc01200` | data | [cpu](cpu.md) |
| `0x1fc01240` | data | [cpu](cpu.md) |
| `0x1fc02008` | data | [cpu](cpu.md) |
| `0x1fc0203c` | data | [cpu](cpu.md) |
| `0x1fc02100` | data | [cpu](cpu.md) |
| `0x1fc02108` | data | [cpu](cpu.md) |
| `0x1fc0210c` | data | [cpu](cpu.md) |
| `0x1fc02110` | data | [cpu](cpu.md) |
| `0x1fc03004` | data | [cpu](cpu.md) |
| `0x1fc03008` | data | [cpu](cpu.md) |
| `0x1fc0300c` | data | [cpu](cpu.md) |
| `0x1fffffff` | data | [memory-map](memory-map.md) |
| `0x20000000` | data | [memory-map](memory-map.md), [rom](rom.md) |
| `0x20000060` | data | [cpu](cpu.md), [devices](devices.md) |
| `0x2000200c` | data | [cpu](cpu.md) |
| `0x2000400c` | data | [cpu](cpu.md) |
| `0x20004010` | data | [cpu](cpu.md), [devices](devices.md) |
| `0x20004400` | data | [cpu](cpu.md), [devices](devices.md) |
| `0x20004404` | data | [cpu](cpu.md) |
| `0x20040080` | data | [cpu](cpu.md), [devices](devices.md) |
| `0x20040100` | data | [cpu](cpu.md), [devices](devices.md) |
| `0x20041100` | data | [cpu](cpu.md), [devices](devices.md) |
| `0x20041200` | data | [cpu](cpu.md), [devices](devices.md), [display](display.md) |
| `0x20041204` | data | [cpu](cpu.md) |
| `0x20041208` | data | [cpu](cpu.md) |
| `0x20043000` | data | [cpu](cpu.md), [tape](tape.md) |
| `0x2004e080` | data | [audio](audio.md), [cpu](cpu.md), [devices](devices.md) |
| `0x20057028` | data | [cpu](cpu.md) |
| `0x2005d000` | data | [cpu](cpu.md), [tape](tape.md) |
| `0x2005f000` | data | [devices](devices.md) |
| `0x2005f010` | data | [cpu](cpu.md) |
| `0x2005f018` | data | [cpu](cpu.md) |
| `0x2005f400` | data | [devices](devices.md) |
| `0x2005f404` | data | [devices](devices.md) |
| `0x2007e018` | data | [cpu](cpu.md) |
| `0x2007f000` | data | [audio](audio.md), [cpu](cpu.md), [devices](devices.md) |
| `0x20087000` | data | [cpu](cpu.md), [devices](devices.md) |
| `0x20088000` | data | [cpu](cpu.md), [devices](devices.md) |
| `0x20089000` | data | [cpu](cpu.md), [devices](devices.md) |
| `0x200a2000` | data | [cpu](cpu.md), [devices](devices.md), [display](display.md) |
| `0x200a3000` | data | [cpu](cpu.md), [devices](devices.md), [display](display.md), [memory-map](memory-map.md) |
| `0x200b1000` | data | [cpu](cpu.md), [devices](devices.md), [display](display.md) |
| `0x200d1288` | data | [tape](tape.md) |
| `0x200d128c` | data | [tape](tape.md) |
| `0x200d1298` | data | [tape](tape.md) |
| `0x21521f3e` | data | [open-field](open-field.md) |
| `0x22478061` | data | [audio](audio.md) |
| `0x2263a65f` | data | [boot](boot.md), [open-field](open-field.md) |
| `0x24b4cc54` | data | [methods](methods.md), [open-field](open-field.md), [tape](tape.md) |
| `0x268a6bc4` | data | [open-field](open-field.md) |
| `0x269d869b` | data | [open-field](open-field.md), [tape](tape.md) |
| `0x279103f2` | data | [open-field](open-field.md) |
| `0x29fb618c` | data | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x2feb443b` | data | [boot](boot.md), [open-field](open-field.md) |
| `0x2fffffff` | data | [memory-map](memory-map.md) |
| `0x30306a51` | data | [open-field](open-field.md) |
| `0x31504b44` | data | [files](files.md) |
| `0x318ff028` | data | [audio](audio.md) |
| `0x3485b3f4` | data | [audio](audio.md), [methods](methods.md), [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0x349e40c1` | data | [audio](audio.md), [methods](methods.md), [open-field](open-field.md) |
| `0x34cfb303` | data | [audio](audio.md), [open-field](open-field.md) |
| `0x38000000` | data | [devices](devices.md), [memory-map](memory-map.md) |
| `0x38c68d65` | data | [audio](audio.md), [open-field](open-field.md) |
| `0x3c064b4b` | data | [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0x3c2214a8` | data | [boot](boot.md), [open-field](open-field.md) |
| `0x3e9028e7` | data | [open-field](open-field.md), [tempo-sync](tempo-sync.md) |
| `0x3eea4ae4` | data | [open-field](open-field.md), [tape](tape.md) |
| `0x3fc90fd0` | data | [tempo-sync](tempo-sync.md) |
| `0x40000000` | data | [audio](audio.md), [devices](devices.md), [memory-map](memory-map.md) |
| `0x40490fd0` | data | [tempo-sync](tempo-sync.md) |
| `0x40b50593` | data | [open-field](open-field.md), [tape](tape.md) |
| `0x420d32d0` | data | [boot](boot.md), [open-field](open-field.md) |
| `0x4270cf71` | data | [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0x42fe0000` | data | [audio](audio.md) |
| `0x43410d73` | data | [cpu](cpu.md) |
| `0x43a76c1f` | data | [open-field](open-field.md) |
| `0x43df8e7b` | data | [audio](audio.md) |
| `0x44000000` | data | [memory-map](memory-map.md) |
| `0x455bee11` | data | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x45ed3d6e` | data | [rom](rom.md) |
| `0x47ffffff` | data | [devices](devices.md), [memory-map](memory-map.md) |
| `0x484e403c` | data | [open-field](open-field.md), [tape](tape.md) |
| `0x496eee2c` | data | [open-field](open-field.md) |
| `0x49ef6ba4` | data | [audio](audio.md), [open-field](open-field.md) |
| `0x4a79151e` | data | [open-field](open-field.md), [tape](tape.md) |
| `0x4aa79ea4` | data | [audio](audio.md), [open-field](open-field.md) |
| `0x4aba7116` | data | [open-field](open-field.md), [tempo-sync](tempo-sync.md) |
| `0x4b4f4f4c` | data | [files](files.md) |
| `0x4b710449` | data | [midi-usb](midi-usb.md), [open-field](open-field.md) |
| `0x4be482d0` | data | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x4f000000` | data | [rom](rom.md) |
| `0x5041435a` | data | [other](other.md) |
| `0x5075df6d` | data | [open-field](open-field.md) |
| `0x50b28802` | data | [open-field](open-field.md), [tape](tape.md) |
| `0x5139c3ee` | data | [audio](audio.md), [open-field](open-field.md) |
| `0x52e30bb1` | data | [open-field](open-field.md) |
| `0x5485a989` | data | [midi-usb](midi-usb.md), [open-field](open-field.md) |
| `0x554cc307` | data | [audio](audio.md), [open-field](open-field.md) |
| `0x5c888013` | data | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x5cc76e86` | data | [open-field](open-field.md) |
| `0x5e40e0a1` | data | [audio](audio.md), [methods](methods.md), [open-field](open-field.md) |
| `0x5ec95481` | data | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x5f219dfb` | data | [audio](audio.md), [open-field](open-field.md) |
| `0x5fba1368` | data | [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0x613e3b1a` | data | [files](files.md), [open-field](open-field.md) |
| `0x6424bb53` | data | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x6487ed51` | data | [rom](rom.md) |
| `0x64ade193` | data | [audio](audio.md), [open-field](open-field.md) |
| `0x66a79560` | data | [open-field](open-field.md) |
| `0x66f6bb3f` | data | [open-field](open-field.md) |
| `0x6a39f2c6` | data | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x6a53fd01` | data | [audio](audio.md) |
| `0x6a70f92b` | data | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x6a8f248c` | data | [cpu](cpu.md) |
| `0x6c7f59d7` | data | [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0x6c84efd9` | data | [audio](audio.md) |
| `0x6e3ad79c` | data | [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0x6e415f42` | data | [keys-input](keys-input.md), [methods](methods.md), [open-field](open-field.md), [tape](tape.md), [ui-screens](ui-screens.md) |
| `0x70000000` | data | [display](display.md), [memory-map](memory-map.md) |
| `0x70ccca87` | data | [open-field](open-field.md) |
| `0x712953dc` | data | [display](display.md), [open-field](open-field.md) |
| `0x71785ad2` | data | [audio](audio.md), [methods](methods.md), [open-field](open-field.md) |
| `0x71befb8a` | data | [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0x75a30269` | data | [audio](audio.md), [open-field](open-field.md) |
| `0x769f5060` | data | [open-field](open-field.md) |
| `0x76e90cd4` | data | [tempo-sync](tempo-sync.md) |
| `0x790b3215` | data | [open-field](open-field.md), [tape](tape.md) |
| `0x79c6abcc` | data | [audio](audio.md), [open-field](open-field.md) |
| `0x79fa658e` | data | [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0x7a6083f6` | data | [files](files.md), [open-field](open-field.md) |
| `0x7a82d54f` | data | [audio](audio.md) |
| `0x7b3304d7` | data | [files](files.md), [open-field](open-field.md) |
| `0x7edd457d` | data | [midi-usb](midi-usb.md), [open-field](open-field.md) |
| `0x7ee0ac3a` | data | [open-field](open-field.md), [tempo-sync](tempo-sync.md) |
| `0x7eeb5374` | data | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x7f000000` | data | [audio](audio.md) |
| `0x7ff00000` | data | [rom](rom.md) |
| `0x7ffffffe` | data | [files](files.md) |
| `0x7fffffff` | data | [audio](audio.md), [files](files.md), [rom](rom.md), [tape](tape.md) |
| `0x80000064` | data | [devices](devices.md) |
| `0x800021a0` | data | [devices](devices.md) |
| `0x80005220` | data | [devices](devices.md) |
| `0x800dc3b8` | data | [memory-map](memory-map.md) |
| `0x800dc3c0` | data | [memory-map](memory-map.md) |
| `0x8012a3e0` | data | [memory-map](memory-map.md) |
| `0x8019c3e0` | data | [memory-map](memory-map.md) |
| `0x8019d828` | data | [memory-map](memory-map.md) |
| `0x8019d840` | data | [memory-map](memory-map.md) |
| `0x804ddfd8` | data | [memory-map](memory-map.md) |
| `0x805ba000` | data | [memory-map](memory-map.md) |
| `0x80e06148` | data | [tape](tape.md) |
| `0x82000000` | heap 1 (`heap_malloc(1)`, 24 MiB; 8 tracks' 12 MiB block at `0x82000028`) | [memory-map](memory-map.md) |
| `0x8341c8af` | data | [audio](audio.md), [open-field](open-field.md) |
| `0x83f00000` | data | [memory-map](memory-map.md) |
| `0x83f08000` | data | [memory-map](memory-map.md) |
| `0x840004b0` | data | [cpu](cpu.md), [tape](tape.md) |
| `0x840004bc` | data | [tape](tape.md) |
| `0x840004c4` | data | [tape](tape.md) |
| `0x840004cc` | data | [cpu](cpu.md), [tape](tape.md) |
| `0x840004d4` | data | [tape](tape.md) |
| `0x840004dc` | data | [tape](tape.md) |
| `0x84000640` | data | [devices](devices.md) |
| `0x84000a14` | data | [tape](tape.md) |
| `0x8400db24` | data | [display](display.md) |
| `0x8400e408` | data | [log](log.md) |
| `0x8400e88c` | data | [keys-input](keys-input.md) |
| `0x8400ea30` | data | [keys-input](keys-input.md), [ui-screens](ui-screens.md) |
| `0x8400f100` | data | [ui-screens](ui-screens.md) |
| `0x8400f2a4` | data | [ui-screens](ui-screens.md) |
| `0x8400fc00` | data | [files](files.md) |
| `0x8401004c` | data | [ui-screens](ui-screens.md) |
| `0x840101f0` | data | [ui-screens](ui-screens.md) |
| `0x84010248` | data | [keys-input](keys-input.md) |
| `0x84010254` | data | [keys-input](keys-input.md) |
| `0x84010540` | data | [tape](tape.md) |
| `0x84010584` | data | [tape](tape.md) |
| `0x840106fc` | data | [ui-screens](ui-screens.md) |
| `0x84010708` | data | [tempo-sync](tempo-sync.md) |
| `0x84010724` | data | [ui-screens](ui-screens.md) |
| `0x84010978` | data | [files](files.md) |
| `0x84012484` | data | [files](files.md) |
| `0x84013474` | data | [tempo-sync](tempo-sync.md) |
| `0x8401364c` | data | [keys-input](keys-input.md) |
| `0x84013828` | data | [keys-input](keys-input.md), [ui-screens](ui-screens.md) |
| `0x8401afb8` | data | [display](display.md) |
| `0x8401afbc` | data | [display](display.md) |
| `0x8401afc0` | data | [display](display.md) |
| `0x8401e35c` | data | [files](files.md) |
| `0x8401e4dc` | data | [files](files.md) |
| `0x8401e538` | data | [files](files.md) |
| `0x8401ea04` | data | [tape](tape.md) |
| `0x8401ed5c` | data | [tape](tape.md) |
| `0x8401ed90` | data | [tape](tape.md) |
| `0x8401edc4` | data | [tape](tape.md) |
| `0x8401f024` | data | [tape](tape.md) |
| `0x840205c4` | data | [files](files.md) |
| `0x84020de0` | data | [files](files.md) |
| `0x84021000` | data | [memory-map](memory-map.md) |
| `0x840b0070` | data | [memory-map](memory-map.md) |
| `0x847f7e79` | data | [open-field](open-field.md) |
| `0x84802f0b` | data | [audio](audio.md), [open-field](open-field.md) |
| `0x848c5fa8` | data | [log](log.md) |
| `0x848c6038` | data | [files](files.md) |
| `0x848c6f20` | data | [audio](audio.md) |
| `0x848cdcf8` | data | [tempo-sync](tempo-sync.md) |
| `0x848ce7d4` | data | [tape](tape.md) |
| `0x848ceb0c` | data | [log](log.md) |
| `0x848d053c` | data | [tape](tape.md) |
| `0x848d0564` | data | [tape](tape.md) |
| `0x848d05e4` | data | [tape](tape.md) |
| `0x848d284c` | data | [ui-screens](ui-screens.md) |
| `0x848d4674` | data | [ui-screens](ui-screens.md) |
| `0x848d469c` | data | [ui-screens](ui-screens.md) |
| `0x848d4710` | data | [ui-screens](ui-screens.md) |
| `0x848d4720` | data | [ui-screens](ui-screens.md) |
| `0x848d4730` | data | [ui-screens](ui-screens.md) |
| `0x848d98e0` | data | [methods](methods.md) |
| `0x848d98e4` | data | [tape](tape.md), [ui-screens](ui-screens.md) |
| `0x848d9cec` | data | [tape](tape.md) |
| `0x848d9d00` | data | [tape](tape.md) |
| `0x848d9db8` | data | [tape](tape.md) |
| `0x848d9dd4` | data | [tape](tape.md) |
| `0x848d9de4` | data | [tape](tape.md) |
| `0x8490c904` | data | [tempo-sync](tempo-sync.md) |
| `0x8490c90c` | data | [tempo-sync](tempo-sync.md) |
| `0x8490c914` | data | [tempo-sync](tempo-sync.md) |
| `0x8490c920` | data | [tempo-sync](tempo-sync.md) |
| `0x8490c924` | data | [tempo-sync](tempo-sync.md) |
| `0x8490c950` | data | [tempo-sync](tempo-sync.md) |
| `0x8490cc91` | data | [tempo-sync](tempo-sync.md) |
| `0x8490d6b4` | data | [keys-input](keys-input.md) |
| `0x8490e038` | data | [open-field](open-field.md) |
| `0x8490fda4` | data | [files](files.md) |
| `0x8491a450` | data | [files](files.md) |
| `0x8491b2e0` | data | [open-field](open-field.md) |
| `0x8491c26c` | data | [tape](tape.md) |
| `0x8491c274` | data | [tape](tape.md) |
| `0x8491c278` | data | [tape](tape.md) |
| `0x84924e64` | data | [threads](threads.md) |
| `0x8492cf18` | data | [threads](threads.md) |
| `0x84934f7c` | data | [threads](threads.md) |
| `0x8493d018` | data | [threads](threads.md) |
| `0x84944e60` | data | [threads](threads.md) |
| `0x84957cfc` | data | [threads](threads.md) |
| `0x8496408c` | data | [threads](threads.md) |
| `0x8497c7f0` | data | [keys-input](keys-input.md) |
| `0x849a856c` | data | [ui-screens](ui-screens.md) |
| `0x849a8a60` | data | [memory-map](memory-map.md) |
| `0x849a8bd8` | data | [ui-screens](ui-screens.md) |
| `0x84bdda2c` | data | [tape](tape.md) |
| `0x84be199c` | data | [tempo-sync](tempo-sync.md) |
| `0x84c61e88` | data | [tape](tape.md) |
| `0x84c6221c` | data | [tape](tape.md), [tempo-sync](tempo-sync.md) |
| `0x84c8dc08` | data | [memory-map](memory-map.md) |
| `0x84c96207` | data | [memory-map](memory-map.md) |
| `0x84c96230` | data | [keys-input](keys-input.md) |
| `0x84c96c20` | data | [ui-screens](ui-screens.md) |
| `0x84c97724` | data | [ui-screens](ui-screens.md) |
| `0x84c97768` | data | [ui-screens](ui-screens.md) |
| `0x84c977f8` | data | [ui-screens](ui-screens.md) |
| `0x84c9ad00` | data | [memory-map](memory-map.md) |
| `0x84c9fb74` | data | [display](display.md), [ui-screens](ui-screens.md) |
| `0x84c9fdd8` | data | [tape](tape.md) |
| `0x84c9fec0` | data | [tape](tape.md) |
| `0x84c9fee0` | data | [tape](tape.md) |
| `0x84c9ffbc` | data | [tape](tape.md) |
| `0x84c9ffd0` | data | [tape](tape.md) |
| `0x84c9ffe4` | data | [tape](tape.md) |
| `0x84ca0010` | data | [tape](tape.md) |
| `0x84d20f8c` | data | [tempo-sync](tempo-sync.md), [ui-screens](ui-screens.md) |
| `0x84d262a0` | data | [memory-map](memory-map.md), [tape](tape.md) |
| `0x85000000` | data | [memory-map](memory-map.md) |
| `0x85566a12` | data | [audio](audio.md), [open-field](open-field.md) |
| `0x8568e504` | data | [open-field](open-field.md), [tempo-sync](tempo-sync.md) |
| `0x86234e27` | data | [open-field](open-field.md), [tempo-sync](tempo-sync.md) |
| `0x86237b46` | data | [devices](devices.md), [open-field](open-field.md) |
| `0x87d85a8e` | data | [audio](audio.md), [open-field](open-field.md) |
| `0x8803d02c` | data | [boot](boot.md) |
| `0x88644db8` | data | [open-field](open-field.md) |
| `0x8898bdc0` | data | [open-field](open-field.md) |
| `0x889e0000` | data | [memory-map](memory-map.md) |
| `0x889e1950` | data | [memory-map](memory-map.md) |
| `0x889e31d4` | data | [memory-map](memory-map.md) |
| `0x88a1ca70` | data | [boot](boot.md) |
| `0x88a22b3c` | data | [boot](boot.md) |
| `0x89f53f9a` | data | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x8a201000` | data | [memory-map](memory-map.md) |
| `0x8a202000` | data | [tape](tape.md) |
| `0x8c03c000` | code | [memory-map](memory-map.md), [tape](tape.md) |
| `0x8c03d0ba` | code | [rom](rom.md) |
| `0x8c03d64c` | code | [rom](rom.md) |
| `0x8c03d668` | code | [rom](rom.md) |
| `0x8c03da6c` | code | [display](display.md) |
| `0x8c03da94` | code | [display](display.md), [ui-screens](ui-screens.md) |
| `0x8c03e290` | code | [rom](rom.md) |
| `0x8c03e880` | code | [rom](rom.md) |
| `0x8c041820` | code | [rom](rom.md) |
| `0x8c04191c` | code | [rom](rom.md) |
| `0x8c04193a` | code | [rom](rom.md) |
| `0x8c041ade` | code | [rom](rom.md) |
| `0x8c041af2` | code | [rom](rom.md) |
| `0x8c041c9a` | code | [rom](rom.md) |
| `0x8c041dd6` | code | [rom](rom.md) |
| `0x8c041ebe` | code | [rom](rom.md) |
| `0x8c0422a2` | code | [rom](rom.md) |
| `0x8c046896` | code | [rom](rom.md) |
| `0x8c04d7a8` | code | [rom](rom.md) |
| `0x8c04d7b0` | code | [rom](rom.md) |
| `0x8c04d81e` | code | [rom](rom.md) |
| `0x8c04d86c` | code | [rom](rom.md) |
| `0x8c04deb0` | code | [rom](rom.md) |
| `0x8c04e232` | code | [rom](rom.md) |
| `0x8c04e31a` | code | [rom](rom.md) |
| `0x8c04e3f2` | code | [rom](rom.md) |
| `0x8c04f29a` | code | [threads](threads.md) |
| `0x8c051478` | code | [threads](threads.md) |
| `0x8c052080` | code | [files](files.md) |
| `0x8c052088` | code | [rom](rom.md) |
| `0x8c0520ae` | code | [rom](rom.md) |
| `0x8c0526fa` | code | [rom](rom.md) |
| `0x8c05394a` | code | [rom](rom.md) |
| `0x8c053af4` | code | [rom](rom.md) |
| `0x8c053b0c` | code | [tape](tape.md) |
| `0x8c053b50` | code | [rom](rom.md) |
| `0x8c053b84` | code | [tape](tape.md) |
| `0x8c053bc8` | code | [rom](rom.md) |
| `0x8c0544a6` | code | [rom](rom.md) |
| `0x8c0544dc` | code | [rom](rom.md) |
| `0x8c054b86` | code | [rom](rom.md) |
| `0x8c054b96` | code | [rom](rom.md) |
| `0x8c054bd6` | code | [rom](rom.md) |
| `0x8c0559c0` | code | [tape](tape.md) |
| `0x8c0559f4` | code | [tape](tape.md) |
| `0x8c055c0c` | code | [tape](tape.md) |
| `0x8c056720` | code | [rom](rom.md) |
| `0x8c05967a` | code | [open-field](open-field.md) |
| `0x8c05e896` | code | [rom](rom.md) |
| `0x8c05f1ca` | code | [devices](devices.md) |
| `0x8c05fd92` | code | [devices](devices.md) |
| `0x8c060fa8` | code | [files](files.md), [other](other.md) |
| `0x8c061c08` | code | [rom](rom.md) |
| `0x8c065248` | code | [rom](rom.md) |
| `0x8c06be32` | code | [rom](rom.md) |
| `0x8c06c22c` | code | [rom](rom.md) |
| `0x8c07b814` | code | [rom](rom.md) |
| `0x8c0800f2` | code | [rom](rom.md) |
| `0x8c0858ea` | code | [rom](rom.md) |
| `0x8c0858fe` | code | [rom](rom.md) |
| `0x8c087000` | code | [files](files.md) |
| `0x8c087a7a` | code | [rom](rom.md) |
| `0x8c087b7c` | code | [rom](rom.md) |
| `0x8c089178` | code | [rom](rom.md) |
| `0x8c0895aa` | code | [rom](rom.md) |
| `0x8c0895bc` | code | [rom](rom.md) |
| `0x8c08ae14` | code | [rom](rom.md) |
| `0x8c092a40` | code | [rom](rom.md) |
| `0x8c092a52` | code | [rom](rom.md) |
| `0x8c092a62` | code | [rom](rom.md) |
| `0x8c092a74` | code | [rom](rom.md) |
| `0x8c092ae0` | code | [rom](rom.md) |
| `0x8c09633e` | code | [rom](rom.md) |
| `0x8c096a8c` | code | [rom](rom.md) |
| `0x8c0a2928` | code | [files](files.md), [tape](tape.md) |
| `0x8c0a2940` | code | [files](files.md), [tape](tape.md) |
| `0x8c0a49e8` | code | [open-field](open-field.md) |
| `0x8c0a4c10` | code | [open-field](open-field.md) |
| `0x8c0a4c28` | code | [open-field](open-field.md) |
| `0x8c0a4e54` | code | [open-field](open-field.md) |
| `0x8c0b110c` | code | [open-field](open-field.md) |
| `0x8c0b118e` | code | [open-field](open-field.md) |
| `0x8c0b13f8` | code | [keys-input](keys-input.md), [methods](methods.md) |
| `0x8c0b145a` | code | [keys-input](keys-input.md), [tape](tape.md) |
| `0x8c0b1468` | code | [keys-input](keys-input.md) |
| `0x8c0b18a0` | code | [display](display.md) |
| `0x8c0b1bc0` | code | [keys-input](keys-input.md), [methods](methods.md) |
| `0x8c0b1c22` | code | [keys-input](keys-input.md), [methods](methods.md), [tape](tape.md) |
| `0x8c0b1d00` | code | [keys-input](keys-input.md) |
| `0x8c0b2720` | code | [keys-input](keys-input.md) |
| `0x8c0b2ec0` | code | [threads](threads.md) |
| `0x8c0b2ee8` | code | [threads](threads.md) |
| `0x8c0b67c8` | code | [ui-screens](ui-screens.md) |
| `0x8c0b6900` | code | [ui-screens](ui-screens.md) |
| `0x8c0b78ee` | code | [rom](rom.md) |
| `0x8c0b790a` | code | [rom](rom.md) |
| `0x8c0bacec` | code | [rom](rom.md) |
| `0x8c0c116c` | code | [tape](tape.md) |
| `0x8c0c1bf0` | code | [files](files.md) |
| `0x8c0c1c98` | code | [tape](tape.md) |
| `0x8c0c1d50` | code | [files](files.md) |
| `0x8c0c2280` | code | [ui-screens](ui-screens.md) |
| `0x8c0c2608` | code | [tape](tape.md) |
| `0x8c0c267e` | code | [tape](tape.md) |
| `0x8c0c28d4` | code | [tape](tape.md) |
| `0x8c0c2e16` | code | [tempo-sync](tempo-sync.md) |
| `0x8c0c3740` | code | [ui-screens](ui-screens.md) |
| `0x8c0c3844` | code | [tempo-sync](tempo-sync.md) |
| `0x8c0c3c6e` | code | [keys-input](keys-input.md), [tape](tape.md) |
| `0x8c0c3d14` | code | [keys-input](keys-input.md), [tape](tape.md) |
| `0x8c0c4e04` | code | [tempo-sync](tempo-sync.md) |
| `0x8c0c5028` | code | [ui-screens](ui-screens.md) |
| `0x8c0c5090` | code | [ui-screens](ui-screens.md) |
| `0x8c0c5130` | code | [ui-screens](ui-screens.md) |
| `0x8c0c51bc` | code | [ui-screens](ui-screens.md) |
| `0x8c0c54f0` | code | [ui-screens](ui-screens.md) |
| `0x8c0c8aa2` | code | [rom](rom.md) |
| `0x8c0cec20` | code | [keys-input](keys-input.md) |
| `0x8c0d5eb4` | code | [tape](tape.md) |
| `0x8c0d611c` | code | [tape](tape.md) |
| `0x8c0d6a1c` | code | [tape](tape.md) |
| `0x8c0d6c84` | code | [tape](tape.md) |
| `0x8c0d7824` | code | [tape](tape.md) |
| `0x8c0d838c` | code | [tape](tape.md) |
| `0x8c0dca5e` | code | [keys-input](keys-input.md) |
| `0x8c0dcd2e` | code | [keys-input](keys-input.md), [threads](threads.md) |
| `0x8c0dcdaa` | code | [tape](tape.md) |
| `0x8c0dd78c` | code | [tape](tape.md) |
| `0x8c0dd9c0` | code | [display](display.md) |
| `0x8c0ddc5e` | code | [display](display.md) |
| `0x8c0e0bd4` | code | [display](display.md) |
| `0x8c0e10a8` | code | [other](other.md) |
| `0x8c0e257e` | code | [tape](tape.md) |
| `0x8c0e25c4` | code | [tape](tape.md) |
| `0x8c0e36cc` | code | [open-field](open-field.md) |
| `0x8c0e4236` | data | [memory-map](memory-map.md) |
| `0x8cb0a7c0` | data | [memory-map](memory-map.md) |
| `0x8cb37910` | data | [memory-map](memory-map.md) |
| `0x8cb3aa30` | data | [display](display.md), [memory-map](memory-map.md) |
| `0x8cb3e048` | data | [memory-map](memory-map.md) |
| `0x8cb5b0c8` | data | [display](display.md), [ui-screens](ui-screens.md) |
| `0x8cb5fed0` | data | [memory-map](memory-map.md) |
| `0x8cb92e60` | data | [memory-map](memory-map.md) |
| `0x8cb94c00` | data | [display](display.md), [memory-map](memory-map.md) |
| `0x8cb96ab8` | data | [display](display.md) |
| `0x8cb97ba0` | data | [memory-map](memory-map.md) |
| `0x8cb99598` | data | [memory-map](memory-map.md) |
| `0x8cbb10c0` | data | [tape](tape.md) |
| `0x8cc5d3c8` | data | [memory-map](memory-map.md) |
| `0x8cc936c8` | data | [memory-map](memory-map.md) |
| `0x8ceef888` | data | [memory-map](memory-map.md) |
| `0x8d2ea748` | code | [memory-map](memory-map.md) |
| `0x8d375510` | code | [memory-map](memory-map.md) |
| `0x8d4e36cc` | code | [open-field](open-field.md) |
| `0x8d4e373c` | code | [open-field](open-field.md) |
| `0x8d4e4486` | code | [keys-input](keys-input.md) |
| `0x8d4e606a` | code | [audio](audio.md) |
| `0x8d4eccc0` | code | [tape](tape.md) |
| `0x8d4ed6fc` | code | [tape](tape.md) |
| `0x8d4ed828` | code | [tape](tape.md) |
| `0x8d4ed84a` | code | [tape](tape.md) |
| `0x8d4edd04` | code | [tape](tape.md) |
| `0x8d4ede02` | code | [tape](tape.md) |
| `0x8d4eeafc` | code | [rom](rom.md) |
| `0x8d4ef760` | code | [tape](tape.md) |
| `0x8d4ef84c` | code | [tape](tape.md) |
| `0x8d4ef8ec` | code | [tape](tape.md) |
| `0x8d4f1428` | code | [tape](tape.md) |
| `0x8d4f1ad0` | code | [files](files.md) |
| `0x8d4f2548` | code | [tape](tape.md) |
| `0x8d4f6e4a` | code | [methods](methods.md) |
| `0x8d4f6ea4` | code | [methods](methods.md) |
| `0x8d4fa4f8` | code | [files](files.md), [tape](tape.md) |
| `0x8d4fb66c` | code | [midi-usb](midi-usb.md) |
| `0x8d4fb6c0` | code | [midi-usb](midi-usb.md) |
| `0x8d5018e4` | code | [files](files.md) |
| `0x8d501a16` | code | [files](files.md) |
| `0x8d502698` | code | [rom](rom.md) |
| `0x8d5026aa` | code | [rom](rom.md) |
| `0x8d50393e` | code | [rom](rom.md) |
| `0x8d5039ba` | code | [rom](rom.md) |
| `0x8d5039fe` | code | [rom](rom.md) |
| `0x8d5041c0` | code | [midi-usb](midi-usb.md) |
| `0x8d50485c` | code | [audio](audio.md) |
| `0x8d504e14` | code | [audio](audio.md) |
| `0x8d50542c` | code | [audio](audio.md) |
| `0x8d507154` | code | [rom](rom.md) |
| `0x8d510ac0` | code | [rom](rom.md) |
| `0x8d516b28` | code | [audio](audio.md) |
| `0x8d517ce8` | code | [audio](audio.md) |
| `0x8e2c6a48` | data | [audio](audio.md), [open-field](open-field.md) |
| `0x8f002abc` | data | [tape](tape.md) |
| `0x8f002ccc` | data | [tape](tape.md) |
| `0x8f0053a0` | code | [audio](audio.md) |
| `0x8f0061d8` | code | [rom](rom.md) |
| `0x8f008690` | code | [tape](tape.md) |
| `0x8f009130` | code | [tape](tape.md) |
| `0x8f009548` | code | [tape](tape.md) |
| `0x8f0098b0` | code | [tape](tape.md) |
| `0x8f009c78` | code | [tape](tape.md) |
| `0x8f00a370` | code | [tape](tape.md) |
| `0x8f00a7d2` | code | [tape](tape.md) |
| `0x8f00a7d6` | code | [tape](tape.md) |
| `0x8f00a850` | code | [tape](tape.md) |
| `0x8f00a854` | code | [tape](tape.md) |
| `0x8f00a964` | code | [tape](tape.md) |
| `0x8f00a968` | code | [tape](tape.md) |
| `0x8f00abd2` | code | [tape](tape.md) |
| `0x8f00abd6` | code | [tape](tape.md) |
| `0x8f00ad30` | code | [tape](tape.md) |
| `0x8f00ad82` | code | [tape](tape.md) |
| `0x8f00af54` | code | [tape](tape.md) |
| `0x8f00b068` | code | [tape](tape.md) |
| `0x8f00b2d8` | code | [tape](tape.md) |
| `0x8f00b37c` | code | [tape](tape.md) |
| `0x8f00c036` | code | [open-field](open-field.md), [tape](tape.md) |
| `0x8f00cda4` | code | [tape](tape.md) |
| `0x8f00cf00` | code | [audio](audio.md) |
| `0x8f00cfae` | code | [audio](audio.md) |
| `0x8f00de30` | code | [midi-usb](midi-usb.md), [tape](tape.md) |
| `0x8f00e5f0` | code | [tape](tape.md) |
| `0x8f00e8ea` | code | [tape](tape.md) |
| `0x8f00eb80` | code | [tape](tape.md) |
| `0x8f00eeb2` | code | [tempo-sync](tempo-sync.md) |
| `0x8f00f088` | code | [rom](rom.md) |
| `0x8f00f0ac` | code | [tempo-sync](tempo-sync.md) |
| `0x8f00f1ec` | code | [tempo-sync](tempo-sync.md) |
| `0x8f00f21a` | code | [tempo-sync](tempo-sync.md) |
| `0x8f00f2d0` | code | [tape](tape.md) |
| `0x8f00f2d8` | code | [ui-screens](ui-screens.md) |
| `0x8f00f974` | code | [midi-usb](midi-usb.md) |
| `0x8f00f990` | code | [rom](rom.md) |
| `0x8f00f9f0` | code | [midi-usb](midi-usb.md) |
| `0x8f01cc10` | code | [tape](tape.md) |
| `0x8f01d3d4` | code | [audio](audio.md) |
| `0x8f01d4d4` | code | [audio](audio.md) |
| `0x8f01d8ac` | code | [rom](rom.md) |
| `0x8f01dc24` | code | [tape](tape.md) |
| `0x8f01dc38` | code | [tape](tape.md) |
| `0x8f01dd00` | code | [tape](tape.md) |
| `0x8f01de0e` | code | [tape](tape.md) |
| `0x8f01dec4` | code | [tape](tape.md) |
| `0x8f01e4c0` | code | [tape](tape.md) |
| `0x8f01e4c4` | code | [tape](tape.md) |
| `0x8f01e700` | code | [tape](tape.md) |
| `0x8f01ebc4` | code | [tape](tape.md) |
| `0x8f01ecec` | code | [tape](tape.md) |
| `0x8f01eec4` | code | [audio](audio.md) |
| `0x8f01efc4` | code | [audio](audio.md) |
| `0x8f01f438` | code | [tape](tape.md) |
| `0x8f01f9b4` | code | [tape](tape.md) |
| `0x8f01fac0` | code | [ui-screens](ui-screens.md) |
| `0x8f01fba4` | code | [tempo-sync](tempo-sync.md) |
| `0x8f01fba8` | code | [tempo-sync](tempo-sync.md) |
| `0x8f01fc18` | code | [tempo-sync](tempo-sync.md) |
| `0x8f02016a` | code | [tape](tape.md) |
| `0x8f0201e0` | code | [tape](tape.md) |
| `0x8f020332` | code | [tape](tape.md) |
| `0x8f020458` | code | [tape](tape.md) |
| `0x8f0205e8` | code | [tape](tape.md) |
| `0x8f02073e` | code | [rom](rom.md) |
| `0x8f020cce` | code | [tape](tape.md) |
| `0x8f02115e` | code | [tape](tape.md) |
| `0x8f5dd5ed` | data | [open-field](open-field.md) |
| `0x8f621280` | data | [other](other.md) |
| `0x8f641280` | data | [other](other.md) |
| `0x8f681280` | data | [other](other.md) |
| `0x8fc1fdf7` | data | [methods](methods.md), [tape](tape.md) |
| `0x8fc2018e` | data | [tape](tape.md) |
| `0x8fc204d4` | data | [tape](tape.md) |
| `0x8fc20934` | data | [tape](tape.md) |
| `0x8fc20a6b` | data | [tape](tape.md) |
| `0x8fc20acc` | data | [tape](tape.md) |
| `0x8fc20afa` | data | [tape](tape.md) |
| `0x8fc20b08` | data | [methods](methods.md), [tape](tape.md) |
| `0x8fc20b22` | data | [tape](tape.md) |
| `0x8fc20ea0` | data | [tape](tape.md) |
| `0x8fc213f0` | code | [tape](tape.md) |
| `0x8fc2150e` | code | [tape](tape.md) |
| `0x8fc21516` | code | [tape](tape.md) |
| `0x8fc216b3` | code | [tape](tape.md) |
| `0x8fc216b4` | code | [methods](methods.md), [tape](tape.md) |
| `0x8fc2175c` | code | [tape](tape.md) |
| `0x8fc21834` | code | [tape](tape.md) |
| `0x8fc21864` | code | [tape](tape.md) |
| `0x8fc21878` | code | [tape](tape.md) |
| `0x8fc218f7` | code | [tape](tape.md) |
| `0x8fc21a38` | code | [tape](tape.md) |
| `0x8fc21c78` | code | [tape](tape.md) |
| `0x8fc21c96` | code | [other](other.md) |
| `0x8fc21d1b` | code | [tape](tape.md) |
| `0x8fc21d54` | code | [tape](tape.md) |
| `0x8fc21dac` | code | [tape](tape.md) |
| `0x8fc21e02` | code | [tape](tape.md) |
| `0x8fc22060` | code | [tape](tape.md) |
| `0x8fc22424` | code | [tape](tape.md) |
| `0x8fc2255b` | code | [tape](tape.md) |
| `0x8fc22990` | code | [tape](tape.md) |
| `0x8fc22a1c` | code | [tape](tape.md) |
| `0x8fc22af8` | code | [tape](tape.md) |
| `0x8fc22bb4` | code | [tape](tape.md) |
| `0x8fc22c14` | code | [tape](tape.md) |
| `0x8fc22c18` | code | [tape](tape.md) |
| `0x8fc22d6f` | code | [tape](tape.md) |
| `0x8fc22d90` | code | [tape](tape.md) |
| `0x8fc22f5a` | code | [tape](tape.md) |
| `0x8fc231a3` | code | [tape](tape.md) |
| `0x8fc232b4` | code | [methods](methods.md) |
| `0x8fc23354` | code | [tape](tape.md) |
| `0x8fc23455` | code | [tape](tape.md) |
| `0x8fc2348f` | code | [tape](tape.md) |
| `0x8fc23528` | code | [tape](tape.md) |
| `0x8fc23768` | code | [tape](tape.md) |
| `0x8fc23844` | code | [tape](tape.md) |
| `0x8fc2389c` | code | [tape](tape.md) |
| `0x8fc238f2` | code | [tape](tape.md) |
| `0x8fc239f4` | code | [ui-screens](ui-screens.md) |
| `0x8fc24cb8` | code | [keys-input](keys-input.md) |
| `0x8fc2550c` | code | [ui-screens](ui-screens.md) |
| `0x8fc25af4` | code | [ui-screens](ui-screens.md) |
| `0x8fc25d64` | code | [display](display.md) |
| `0x8fc25df4` | code | [display](display.md) |
| `0x8fc25f74` | code | [ui-screens](ui-screens.md) |
| `0x8fc275e4` | code | [ui-screens](ui-screens.md) |
| `0x8fc2e6a4` | code | [ui-screens](ui-screens.md) |
| `0x8fc30224` | code | [ui-screens](ui-screens.md) |
| `0x8fc33b8a` | code | [ui-screens](ui-screens.md) |
| `0x8fc33bc4` | code | [ui-screens](ui-screens.md) |
| `0x8fc3570a` | code | [ui-screens](ui-screens.md) |
| `0x8fc35744` | code | [ui-screens](ui-screens.md) |
| `0x8fc36cb4` | code | [ui-screens](ui-screens.md) |
| `0x8fc37258` | code | [ui-screens](ui-screens.md) |
| `0x8fc372c8` | code | [ui-screens](ui-screens.md) |
| `0x8fc37378` | code | [ui-screens](ui-screens.md) |
| `0x8fc37462` | code | [ui-screens](ui-screens.md) |
| `0x8fc374e4` | code | [ui-screens](ui-screens.md) |
| `0x8fc40000` | code | [display](display.md) |
| `0x8fc42344` | code | [rom](rom.md) |
| `0x8fc5344a` | code | [rom](rom.md) |
| `0x8fc61438` | code | [ui-screens](ui-screens.md) |
| `0x8fc6144c` | code | [ui-screens](ui-screens.md) |
| `0x8fc6e948` | code | [rom](rom.md) |
| `0x8fc6ec60` | code | [rom](rom.md) |
| `0x8fc6ecd0` | code | [rom](rom.md) |
| `0x8fc7633c` | code | [rom](rom.md) |
| `0x8fc80ba8` | code | [tempo-sync](tempo-sync.md) |
| `0x8fc80e50` | code | [ui-screens](ui-screens.md) |
| `0x8fc81c12` | code | [ui-screens](ui-screens.md) |
| `0x8fc81cdc` | code | [tempo-sync](tempo-sync.md) |
| `0x8fc81e7c` | code | [ui-screens](ui-screens.md) |
| `0x8fc825fa` | code | [tape](tape.md) |
| `0x8fc827dc` | code | [tape](tape.md), [ui-screens](ui-screens.md) |
| `0x8fc829b0` | code | [ui-screens](ui-screens.md) |
| `0x8fc82cda` | code | [tape](tape.md) |
| `0x8fc82d66` | code | [tape](tape.md) |
| `0x8fc82fac` | code | [display](display.md) |
| `0x8fc836a8` | code | [tape](tape.md) |
| `0x8fc836ea` | code | [tape](tape.md) |
| `0x8fc83772` | code | [ui-screens](ui-screens.md) |
| `0x8fc83958` | code | [tape](tape.md) |
| `0x8fc839dc` | code | [tape](tape.md), [ui-screens](ui-screens.md) |
| `0x8fc83a5e` | code | [tape](tape.md) |
| `0x8fc83e34` | code | [tape](tape.md) |
| `0x8fc83e8a` | code | [tape](tape.md) |
| `0x8fc84138` | code | [tempo-sync](tempo-sync.md) |
| `0x8fc84520` | code | [tape](tape.md) |
| `0x8fc847bc` | code | [tape](tape.md) |
| `0x8fc848cc` | code | [tape](tape.md) |
| `0x8fc848d0` | code | [tape](tape.md) |
| `0x8fc84a10` | code | [tape](tape.md) |
| `0x8fc88c6c` | code | [open-field](open-field.md) |
| `0x8fc88e70` | code | [open-field](open-field.md) |
| `0x8fc8b51a` | code | [devices](devices.md) |
| `0x8fc921fa` | code | [tempo-sync](tempo-sync.md) |
| `0x8fc97fb6` | code | [tempo-sync](tempo-sync.md) |
| `0x8fc97fe4` | code | [tempo-sync](tempo-sync.md) |
| `0x8fc98000` | code | [tempo-sync](tempo-sync.md) |
| `0x8fc98018` | code | [tempo-sync](tempo-sync.md) |
| `0x8fc9ca18` | code | [tape](tape.md) |
| `0x8fc9e754` | code | [tempo-sync](tempo-sync.md) |
| `0x8fc9e7dc` | code | [tempo-sync](tempo-sync.md) |
| `0x8fc9ea80` | code | [tempo-sync](tempo-sync.md) |
| `0x8fc9eb40` | code | [ui-screens](ui-screens.md) |
| `0x8fc9eb70` | code | [tempo-sync](tempo-sync.md) |
| `0x8fc9ec44` | code | [tempo-sync](tempo-sync.md) |
| `0x8fc9ee52` | code | [rom](rom.md) |
| `0x8fc9efa8` | code | [tempo-sync](tempo-sync.md) |
| `0x8fc9f128` | code | [tempo-sync](tempo-sync.md) |
| `0x8fc9f15c` | code | [ui-screens](ui-screens.md) |
| `0x8fca5630` | code | [keys-input](keys-input.md) |
| `0x8fca8374` | code | [tape](tape.md) |
| `0x8fcaf70c` | code | [midi-usb](midi-usb.md) |
| `0x8fcaf738` | code | [midi-usb](midi-usb.md) |
| `0x8fcb9a84` | code | [midi-usb](midi-usb.md) |
| `0x8fcb9cac` | code | [midi-usb](midi-usb.md) |
| `0x8fcbb8a4` | code | [midi-usb](midi-usb.md) |
| `0x8fcbb8bc` | code | [midi-usb](midi-usb.md) |
| `0x8fcbba20` | code | [midi-usb](midi-usb.md) |
| `0x8fcbbacc` | code | [midi-usb](midi-usb.md) |
| `0x8fcbbb8e` | code | [midi-usb](midi-usb.md) |
| `0x8fcbbb96` | code | [midi-usb](midi-usb.md) |
| `0x8fcc3472` | code | [rom](rom.md) |
| `0x8fcc3dc4` | code | [rom](rom.md) |
| `0x8fcc3de8` | code | [rom](rom.md) |
| `0x8fcc3e0a` | code | [rom](rom.md) |
| `0x8fcc4278` | code | [cpu](cpu.md), [rom](rom.md) |
| `0x8fcc4e10` | code | [memory-map](memory-map.md) |
| `0x8fcc538e` | code | [rom](rom.md) |
| `0x8fcc539e` | code | [rom](rom.md) |
| `0x8fcc5430` | code | [tape](tape.md) |
| `0x8fcc54a0` | code | [rom](rom.md) |
| `0x8fcc5742` | code | [rom](rom.md) |
| `0x8fcc5744` | code | [memory-map](memory-map.md) |
| `0x8fcc5782` | code | [rom](rom.md) |
| `0x8fcc58f6` | code | [rom](rom.md) |
| `0x8fcc590c` | code | [rom](rom.md) |
| `0x8fcc5ee6` | code | [rom](rom.md) |
| `0x8fcc685a` | code | [rom](rom.md) |
| `0x8fcc99be` | code | [tape](tape.md) |
| `0x8fcc99e2` | code | [tape](tape.md) |
| `0x8fcc9ac6` | code | [tape](tape.md) |
| `0x8fcc9f42` | code | [tape](tape.md) |
| `0x8fcc9f78` | code | [cpu](cpu.md) |
| `0x8fcca170` | code | [cpu](cpu.md) |
| `0x8fcca35e` | code | [cpu](cpu.md) |
| `0x8fcca8ce` | code | [devices](devices.md) |
| `0x8fccc64e` | code | [devices](devices.md) |
| `0x8fccdd38` | data | [memory-map](memory-map.md), [tape](tape.md) |
| `0x8fe00000` | data | [memory-map](memory-map.md) |
| `0x8ff90000` | data | [memory-map](memory-map.md) |
| `0x8fffffff` | data | [memory-map](memory-map.md), [other](other.md) |
| `0x90000000` | data | [memory-map](memory-map.md) |
| `0x9027b844` | data | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x9076b0e1` | data | [audio](audio.md), [open-field](open-field.md) |
| `0x911f04ae` | data | [audio](audio.md), [methods](methods.md), [open-field](open-field.md), [tape](tape.md) |
| `0x92fcaede` | data | [devices](devices.md), [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x93d3530e` | data | [devices](devices.md), [open-field](open-field.md) |
| `0x9403a020` | data | [memory-map](memory-map.md), [open-field](open-field.md) |
| `0x9558751d` | data | [display](display.md), [open-field](open-field.md) |
| `0x957f02a7` | data | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0x99097ebb` | data | [audio](audio.md), [open-field](open-field.md) |
| `0x9a15d063` | data | [open-field](open-field.md), [tape](tape.md) |
| `0x9abb922c` | data | [audio](audio.md) |
| `0x9bcf6068` | data | [midi-usb](midi-usb.md), [open-field](open-field.md) |
| `0x9da09958` | data | [midi-usb](midi-usb.md), [open-field](open-field.md) |
| `0x9dc2d472` | data | [tempo-sync](tempo-sync.md) |
| `0x9f01fe7e` | data | [open-field](open-field.md), [tape](tape.md) |
| `0x9f4e65a3` | data | [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0x9f7d109d` | data | [methods](methods.md), [open-field](open-field.md), [tape](tape.md) |
| `0xa0a2fdc2` | data | [tempo-sync](tempo-sync.md) |
| `0xa15b2423` | data | [display](display.md), [open-field](open-field.md) |
| `0xa53e25d0` | data | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0xa5e5801f` | data | [midi-usb](midi-usb.md), [open-field](open-field.md) |
| `0xa5e817d7` | data | [audio](audio.md), [open-field](open-field.md) |
| `0xa744ef38` | data | [files](files.md), [open-field](open-field.md) |
| `0xa80c51d1` | data | [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0xa90691ad` | data | [audio](audio.md), [open-field](open-field.md) |
| `0xacd4bb15` | data | [devices](devices.md), [open-field](open-field.md) |
| `0xad316f5e` | data | [audio](audio.md), [open-field](open-field.md) |
| `0xb1e00000` | data | [devices](devices.md), [midi-usb](midi-usb.md) |
| `0xb20ff2ae` | data | [open-field](open-field.md), [tape](tape.md) |
| `0xb220c4a2` | data | [midi-usb](midi-usb.md), [open-field](open-field.md) |
| `0xb23c7c82` | data | [open-field](open-field.md), [tape](tape.md) |
| `0xb72f20ce` | data | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0xb896142a` | data | [audio](audio.md), [open-field](open-field.md) |
| `0xb98515a5` | data | [open-field](open-field.md), [tape](tape.md) |
| `0xba8c6605` | data | [audio](audio.md), [open-field](open-field.md) |
| `0xbaed63c3` | data | [audio](audio.md), [open-field](open-field.md) |
| `0xbb0cdc26` | data | [midi-usb](midi-usb.md), [open-field](open-field.md) |
| `0xbcc738c2` | data | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0xbceddcc8` | data | [audio](audio.md) |
| `0xbdea37ad` | data | [audio](audio.md), [open-field](open-field.md) |
| `0xbf339f84` | data | [audio](audio.md), [files](files.md), [methods](methods.md), [open-field](open-field.md) |
| `0xc1091572` | data | [display](display.md), [open-field](open-field.md) |
| `0xc2522830` | data | [open-field](open-field.md) |
| `0xc4d88876` | data | [open-field](open-field.md), [tape](tape.md) |
| `0xc551714d` | data | [methods](methods.md), [open-field](open-field.md), [tape](tape.md) |
| `0xc6055a47` | data | [open-field](open-field.md) |
| `0xc9008b60` | data | [audio](audio.md), [open-field](open-field.md) |
| `0xc91d4c94` | data | [audio](audio.md), [open-field](open-field.md) |
| `0xc9b421ed` | data | [open-field](open-field.md), [tape](tape.md) |
| `0xc9f1010d` | data | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0xcb36d53e` | data | [devices](devices.md), [open-field](open-field.md) |
| `0xcb4e35d8` | data | [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0xcbf68a07` | data | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0xcd06f979` | data | [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0xcd3b6057` | data | [open-field](open-field.md) |
| `0xcd7673a5` | data | [cpu](cpu.md) |
| `0xcf000000` | data | [rom](rom.md) |
| `0xd4310f5a` | data | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0xd633e586` | data | [open-field](open-field.md), [tape](tape.md) |
| `0xd67577f9` | data | [midi-usb](midi-usb.md) |
| `0xd72d6514` | data | [open-field](open-field.md), [tempo-sync](tempo-sync.md) |
| `0xd85441f5` | data | [open-field](open-field.md), [tape](tape.md) |
| `0xd8b74769` | data | [audio](audio.md), [open-field](open-field.md) |
| `0xda1407d6` | data | [audio](audio.md) |
| `0xdeadbabe` | data | [devices](devices.md) |
| `0xdf3b2629` | data | [open-field](open-field.md) |
| `0xdfaf55a7` | data | [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0xe095e325` | data | [audio](audio.md), [open-field](open-field.md) |
| `0xe4119375` | data | [open-field](open-field.md), [tape](tape.md) |
| `0xe4c2b241` | data | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0xe51e6d34` | data | [open-field](open-field.md), [tempo-sync](tempo-sync.md) |
| `0xe6ba2eef` | data | [files](files.md), [open-field](open-field.md) |
| `0xe90ef6b6` | data | [audio](audio.md), [open-field](open-field.md) |
| `0xe9eb747d` | data | [open-field](open-field.md), [tape](tape.md) |
| `0xea3ec432` | data | [keys-input](keys-input.md), [methods](methods.md), [open-field](open-field.md), [tape](tape.md) |
| `0xeaee9f44` | data | [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0xec428f6e` | data | [open-field](open-field.md), [tape](tape.md) |
| `0xec7395a1` | data | [open-field](open-field.md), [tape](tape.md) |
| `0xecf7dbe0` | data | [audio](audio.md), [methods](methods.md), [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0xef3ea86f` | data | [audio](audio.md), [open-field](open-field.md) |
| `0xef535c8c` | data | [audio](audio.md), [open-field](open-field.md) |
| `0xf015c7f7` | data | [audio](audio.md), [open-field](open-field.md) |
| `0xf2cc27ba` | data | [cpu](cpu.md) |
| `0xf3b056db` | data | [open-field](open-field.md), [tape](tape.md) |
| `0xf5f3b463` | data | [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0xf625992e` | data | [audio](audio.md), [open-field](open-field.md) |
| `0xf728dfbf` | data | [methods](methods.md), [open-field](open-field.md), [ui-screens](ui-screens.md) |
| `0xf74c1ee5` | data | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0xf7f951d4` | data | [keys-input](keys-input.md), [open-field](open-field.md) |
| `0xf8a96178` | data | [audio](audio.md), [open-field](open-field.md) |
| `0xfc7ef728` | data | [cpu](cpu.md) |
| `0xffe00000` | data | [cpu](cpu.md), [memory-map](memory-map.md) |
| `0xffffff00` | data | [rom](rom.md) |

## Added by the loopback 3 and recstart work (2026-11-24)

| Address | Name | Type, units, range | What it is | Written / read by | How found | Conf. | Source | In |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `0x119015a0`, `0x11901ba0` | the received blocks | 2 × 384 × i32 | SPORT0 A's receive buffers: 64 frames × 6 slots (mic 0/1, line 2/3, radio 4/5) | the receive DMA; read by the input fill | emulator; read | seen | research/knowledge/os/audio.md | [audio](audio.md) |
| `0x11902e04` | the synth's level | i32 Q31 | the synth stage's level (not the input's) | written at `0x11a02c16`/`0x11a02d24`; read by the tape screen's meter, deck, lanes | `--watch` with a receive test signal | seen | same | [audio](audio.md), [contradictions](contradictions.md) |
| `0x11902e08` | the input's level | i32 Q31 | smoothed peak of the input block while the route is 0; 0 otherwise | `0x8d504710`, `0x8d5050d0`; the tape screen's meter, deck | read; `--watch` | seen | same | [audio](audio.md) |
| `0x11902e0c` | the input's held peak | i32 Q31 | held 689 blocks (1 s) | `0x8d504710` | read | read | same | [audio](audio.md) |
| `0x840270c8` | the input fill's table | 4 × code address | one branch a source (mic, line, radio, USB) | `0x8d504fe0` | read | read | same | [audio](audio.md) |
| `0x84a01670` | the radio's fade-in gain | i32 | rises 0x2000 a frame while the radio is the source | `0x8d504fe0` | read | read | same | [audio](audio.md) |
| `0x84c9b16c`, `0x84c9b170` | the input block's keep | u32, u8 | the input block is zeroed unless the word is 1 or the byte is not 0 (meaning not known) | `0x8c0d4e72`, `0x8c0b1b08` (key 57) | read | read | same | [audio](audio.md) |
| `0x848ce528` | TE's record state | u32, 0..8 | 0 idle, 2 REC held, 5 armed (shift + REC), 3 recording, 6, 1 stopping, 8. Writers seen 2026-11-26: `0x8c0cd412` (2), `0x8c0cd402` (5), `0x8c0c417a` (3), `0x8c0cda38` (1), `0x8c0ce5de` (0), `0x8c0cd4b4` (0, REC up from 2); recstart 12 and 14 write 2 over 5 (at a key, in TE's key test; before the sound's PLAY) | REC handlers; recstart (reads; 12 and 14 write), deck (reads: ARM for 2 and 5) | emulator `--watch` | seen | research/knowledge/os/keys-input.md | [keys-input](keys-input.md), [tape](tape.md) |
| `0x848ce528` | record state, what STOP does to it | u32, 0..8 | STOP's down writes 1 (from 3, 5, 6, 7, 8, and from 0 after its seek); **2 and 4 (REC down) are left as they are**; STOP's up writes 0 over a 1. 4: recording with REC down while the tape played | `0x8c0cda38` (1), `0x8c0ce5de` (0), `0x8c0c417a` (7 at PLAY), `0x8c0ce586` (8 at PLAY's up) | read; emulator watch | seen | research/reports/2026-11-30/loop-end-jump.md | [tape](tape.md), [keys-input](keys-input.md) |
| `0x840125b0` | REC down's table | 9 × code address | one entry a record state | `0x8c0cd390` | read | read | same | [keys-input](keys-input.md) |
| `0x840105b4` | play's record-state table | 5 x code address | states 2..6: where play goes after the tape starts (2, 4, 5, 6 record; 3 -> 7) | `0x8c0c40d0` | read | read | research/knowledge/os/tape.md | [tape](tape.md) |
| `0x840128f0` | the global controller's key-down table | 60 x code address | one handler a key number below 60 (33 REC, 34 PLAY, 35 STOP, 43 the input key; the keyboard's keys the default `0x8c0cea94`) | `0x8c0cea50` | read | read | research/knowledge/os/keys-input.md | [keys-input](keys-input.md) |
| `0x840129e0` | the global controller's key-up table | 48 x code address | one handler a key number below 48 | `0x8c0cef1c` | read | read | same | [keys-input](keys-input.md) |
| `0x0801afbc` | count-in option | u8 | not 0: TE's count-in on (only for an armed start with sync on). 0 on the owner's disk (`count_in` 3); 1 with `count_in` 8 (emulator, 2026-11-26) | written `0x8c0d4f16`; read `0x8c0ced40`, `0x8c0c4254` | read; emulator | seen | research/knowledge/os/tape.md | [tape](tape.md), [tempo-sync](tempo-sync.md) |
| `0x8490a75d` | MIDI in on | u8 | 0: the MIDI-in handler drops every message; 1 on the owner's disk | `0x8fc91e18` | read; emulator | seen | research/knowledge/os/keys-input.md | [midi-usb](midi-usb.md) |
| `0x84ca9738` | MIDI-in settings | struct | +0 a byte (not 0: `0x8fc654ac` first), +4 TE's MIDI channel (0-based; 3 on the owner's disk), +8 the dispatcher `0x8f010940` | `0x8fc91e18` | read; emulator | seen | same | [midi-usb](midi-usb.md) |
| `0x8497c7f0` | the key poster's at-once flag | u8 | with it set and the queue empty, the poster hands a key of the keyboard on at once while waiting on REC (2 or 5) | `0x8c0b2794` | read | read | same | [keys-input](keys-input.md) |

## Added by the guitar engine research (2026-11-24)

| Address | Name | Type, units, range | What it is | Written / read by | How found | Conf. | Source | In |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `0x119025a0` | the input block (who reads it in the synth) | 128 x i32 | On an amp slot the AMP path hands it to voice 0's render as the output too: the engine works on it in place, then the AMP path plays it as the synth (left = even words, right = odd) | `0x8d504a80`, `0x8f017b48` | read; emulator | seen | research/knowledge/os/audio.md | [audio](audio.md) |
| `0x119025a0` | the input block (from a stage at the master's input) | 128 x i32 | Still the block's input when a listening stage at `master_in` runs, after the synth: choir 1's whole analysis reads it there | choir 1's stage | emulator | seen | research/reports/2026-11-26-night/choir.md | [audio](audio.md) |
| `0x11902e10` | the AMP path's output peak | i32 Q31 | max(\|L\|, \|R\|) of the block after the effect | `0x8d504a80` | read | read | same | [audio](audio.md) |
| `0x11902e44` | TE's input switch | u32: 2 on, 0 off, 1 off with the ear source | The AMP path plays only at 2; the IN place adds the input to the bus only at 0; set to 2 by the mode switch on an amp slot **Corrected 2026-11-26 (deck v23 work): 0 is on, 2 is off** (1: on, with the out-in source). The emulator, stock (base only), line in at −12 dBFS: TE's input popup shows its jack icon after the write of 0 and its X after the write of 2; TE's own tape meter and the input level `0x11902e08` move only at 0; TE's mic toggle `0x8c0ce99c` writes 2 to switch off and 0 (or 1 with out-in) to switch on ([audio.md](audio.md), "TE's input switch, read again"). | `0x8d50439c` (ten callers), `0x8d504a80`, `0x11a0593a` | read; emulator `--watch` | seen | same | [audio](audio.md) |
| `0x119035e0` | the synth slots' engine knob words | 8 slots x 8 words (value << 16) | Copied by the AMP path into `0x11904754` for the render | `0x8d504a80` | read | read | same | [audio](audio.md) |
| `0x119062d8` | InputSynth's six voice objects | 6 x 52 bytes, L1 | First word the table `0x848cbaf8`; +4, +8 the volume's smoothed gain | `0x8f0183e0`, `0x8f017b48` | read; emulator (R0 of the render) | seen | same | [audio](audio.md) |
| `0x848c7560` | the engine factory's table by type word | u32[16] | 12 dsynth `0x8f01148e`, 14 amp `0x8f0114d0`, 15 `0x8f0114ec`; 9, 10 the default `0x8f011310` | `0x8f0112e8` | `ldrmem dump` | read | same | [audio](audio.md) |
| `0x848cbaf8` | InputSynth's voice table | u32[11] | +8 the render `0x8f017b48` | `0x8f0183e0` | `ldrmem dump` | read | same | [audio](audio.md) |
| `0x848cbb54` | the assert text `../src/dsp/synth/InputSynth.cpp:291 i >= 0 && i < kSynthVoiceCount` | string | names TE's amp engine | `0x8f018460` | `ldr_xref --string` | read | same | [audio](audio.md) |
| `0x84c11a48`, `0x84c11a50`, `0x84c11a68`, `0x84c11b8c`, `0x84c11ec0` | InputSynth's own state | bytes, objects, 2 x 16 KiB | a switch the render tests; state it works on; two objects built at the start; two buffers cleared at the start (meaning not read) | `0x8f017b48`, `0x8f018474` | read | read | same | [audio](audio.md) |

## Added by the guitar engine build (2026-11-24 night)

| Address | Name | Type, units, range | What it is | Written / read by | How found | Conf. | Source | In |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `0x2007e004` | SPORT0 A's receive DMA, ADDRSTART | MMR, an address | the buffer the receive DMA fills now; the SPORT thread hands its handler the other one | read by `0x8d4e61fa` | read; emulator | seen | research/knowledge/os/audio.md | [audio](audio.md) |
| `0x11b01d58` | the audio block handler's word | code address | the handler the SPORT thread calls once a block (`0x8c0d8c44`, set at the audio start-up through `0x8d4e62cc`) | `0x8d4e62fe`, `0x8d4e5e14`; read by `0x8d4e620a` | `fw_xref`; read | read | same | [audio](audio.md) |
| `0x840270c8` | the input fill's table by source | u32[4] | code of the four sources: mic, line, radio, USB | read by `0x8d505036` | `ldrmem dump` | read | same | [audio](audio.md) |
| `0x8401b040` | the line jack's state | u32, 0/1 | 1 with a cable in the line input | `0x8c0e11f8` | read; `--watch` | seen | same | [audio](audio.md) |
| `0x8400dfc8`, `0x8400dfd8` | the line jack's key records | 4 x u32 | {58, 1, 0, 0} (inserted) and {58, 0, 0, 0} (removed), posted to the key thread | read by the key thread's loop | `ldrmem dump`; read | read | same | [audio](audio.md), [keys-input](keys-input.md) |
| `0x8400e3ec`, `0x8400e408` | `Event: line jack inserted`, `Event: line jack removed` | strings | the key thread's log lines for the line jack | the key thread's loop | `fw_xref` | read | same | [audio](audio.md) |
| `0x11902e4c` | line in as mono | u8 | not 0: the fill puts line slot 2 (the left) into both sides | read by the fill's line case | read | read | same | [audio](audio.md) |
| `0x84c11a48` | InputSynth render's static guard | u8 | the guard byte of a function-local static (`0x84c11a50`, a follower made once); not a switch | `0x8fcc6cfe` / `0x8fcc6cf6` from `0x8f017b48` | read | read | research/knowledge/os/audio.md | [audio](audio.md) |
| `0x84c11a68`, `0x84c11b8c`, `0x84c11eb8` | InputSynth's objects | objects | the compressor (made by `0x8d503e14`), the stereo object (made by `0x8d507030`, halves at `0x84c11cb8` and `0x84c11db8`), the LFO's input follower's object | the render | read | read | same | [audio](audio.md) |
| `0x119035e0` | the synth sounds' knob words | 8 x 8 x u32 | slot s, knob k at `+32 s + 4 k`: the value (0..32767) in the high half; TE's knob law writes it; the AMP path copies it each block | `0x8d511d86` (knob law); read by the AMP path | `--watch` | seen | same | [audio](audio.md) |

## Added by the upstream survey (2026-11-26)

| Address | Name | Type, units, range | What it is | Written / read by | How found | Conf. | Source | In |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `0x848c5270` | note table A | u32[128] | Every played note's pitch is looked up here: keyboard, synth engines, synth sampler, play modes, arpeggio, sequencers (the drum side and the sketch sequencer have their own). Stock CRC-32 of its 512 bytes `0x492003fc` (record 235). hooligan333's tuning writes it only while that CRC holds, and stops when another writer changed it | tuning; read by every note | tuning's source; pitches measured on a unit within 1.5 cents | taken (hooligan333's tuning) | hooligan333/open-field-tuning `source/tuning.cpp` | [audio](audio.md) |
| `0x840b0bec` + slot × `0x102660` | a synth slot's sample pool | s16[529,200] | The slot's sample: 529,200 16-bit words (264,600 stereo frames). A file load writes from the 9th word and zeroes the rest; a drop or a recording writes only the frames it renders, from word 0. Stays while another engine plays the slot, and over a restart | the sampler, drops, loads; veffgranular reads it in place | read + a probe pack on one unit | taken (galfaroth's veffgranular) | galfaroth/open-field-veff `veffgranular/sampler_region.h` | [audio](audio.md) |
| sample object `+0xd768`, `+0xd76c`, `+0xd770` | frames, words, stereo | u32, u32, u8 | frames: 264,600 after a load, 264,608 in a slot never loaded; words: written only by a sound file's load (`0x8f0035c4`, `0x8f003624`), never by a drop or recording; stereo: 1 = interleaved | loads, drops | read | taken (galfaroth's veffgranular) | same | [audio](audio.md) |
| `0x84bdd8a8` (+0x88 read, +0x8c write) | the clipboard worker's queue | queue of 0x44-byte requests | Code 9 a synth drop, the slot at +0x1c; the two places are equal when the queue is empty; the poster `0x8f00b564` posts only then | the sampler's drop, base 39 | read | taken (galfaroth; open-field base 39) | DROP.md; `module/build_r17_sample.cpp` | [tape](tape.md) |
| `0x84bdd948`, `0x84bdd94c` | the lifted tracks | vector of words: begin, end | One word a lifted track | the lift | read | taken (open-field) | `module/build_r17_sample.cpp` | [tape](tape.md) |
| `0x84bdd9e4` | the clipboard's length | u32 frames | A drop puts in at most the slot's capacity; `0x8f009710()` answers it | the lift | read | taken (open-field, galfaroth) | same; veffgranular.cpp | [tape](tape.md) |
| `0x84bdda00` | the clipboard's copied-sound size | u32 | Not 0 while a copied sound is held (a drop then answers `OP1F_EMPTY`) | the lift key on a sampler page | read | taken (open-field) | `module/build_r17_sample.cpp` | [tape](tape.md) |
| `0x0802f73c`, `0x0802f0ac` | synth and drum slot holders | a word a slot | The holder's first word is the slot's object | the sound engine | read | taken (open-field) | same | [audio](audio.md) |
| `0x8d518598` | drum slot 0's pool | s16[] | The drum's sample pools begin here (the fill the atlas calls heap0) | the drum sampler | read | taken (open-field) | same | [audio](audio.md), [memory-map](memory-map.md) |
| `0x848d712c` | the count-in popup's beats left | int | The beats left as the popup's update last stored them (−1 idle); the draw prints 4 minus it | written `0x8fc5fc10`; read `0x8fc5fc28`, `0x8fc5fc64` | read; emulator | seen | research/meter/notes.md (v10); hooligan333/open-field-meter | [tempo-sync](tempo-sync.md) |
| `0x84ad0708` | the audio block counter | u16 | The firmware's count of audio blocks: 61 in 90 ms in the emulator (about 680 a second) | the audio thread; meter v10's beat hook (blocks in a row) | read; emulator (`peek`) | seen | hooligan333/open-field-meter; research/meter/notes.md (v10) | [tempo-sync](tempo-sync.md) |
| `0x84ad0708` | the audio block counter (seen from a voice) | u16 | moves exactly once between one block's synth-stage renders and the next (689 a second): a pack engine runs shared work once a block on its change | the moonshots' choir test pack (2026-11-26) | emulator | seen | research/moonshots/README.md | [audio](audio.md) |
| `0x84ad0708` | the audio block counter (choir 1) | u16 | choir 1's stage (master in, listening) records it at every call; its voices take the input themselves only when the stage's last count is more than one block old: never, in 41,840 renders | choir 1 (2026-11-26) | emulator | seen | research/reports/2026-11-26-night/choir.md | [audio](audio.md) |
| `0x86000000..0x88000000`, `0x88040000..0x8c000000` | the spare memory | 95.75 MiB | Unused by OS 1.7.3; base 41 hands packs' working memory out of it first | base 41+ | memprobe; open-field's source; our capture | proven (hooligan333's unit) | memory-map.md | [memory-map](memory-map.md) |
| `0x85000000..0x86000000` | N2's pack room | 16 MiB | Where the loader N2 places pack files | the loader N2 | profile | taken (open-field) + seen (emulator) | memory-map.md | [memory-map](memory-map.md) |

## Added by the deck + train performance work (2026-11-26 night)

| Address | Name | Type | What it is | Written / read by | How found | Conf. | Source | In |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `0x84c96580` | the screens registry's table | 86 x Screen* | What `0x8fc261fc` answers; entry 27 (`0x84c965ec`) is the tape screen `0x84c9fe58` | the GUI | read | read | scratchpad dt/ | [display](display.md) |
| `0x84c9fe58` | TapeScreen | object | +4 tape.svg's root, +0xf0 the tape style's object | the tape screen's code; deck v24 hides +4's root | read; emulator | read + seen | same | [ui-screens](ui-screens.md) |
| `0x848d9d88`, `0x848da998`, `0x848da6ec`, `0x848dada8` | class tables | tables | TapeScreen; the 4-track/vintage, cassette and mini-disc tape styles | the constructors | read | read | same | [ui-screens](ui-screens.md) |
| Screen + 0x11 | keeps its picture | u8 | Set: the render loop keeps the screen's static picture between frames; the tape screen's is 0 | `0x8fc25534` | read | read | same | [display](display.md) |

## Added by the base screen hold work (2026-11-26 night)

| Address | Name | Type | What it is | Written / read by | How found | Conf. | Source | In |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `0x84c9fdc0` | the view centre's second word | u32 | Written with the view at every frame by `0x8fc81b84` (from its step: 0 or a computed value); read back by it | `0x8fc81b84` | watch | seen | research/reports/2026-11-26-night/base-screenhold.md | [ui-screens](ui-screens.md) |
| `0x84c9ff2c` | TapeScreen + 0xd4: the view's target | float, s | Written by the 1st call at every frame; the 8th eases the view toward it | `0x8fc840b4`, `0x8fc81b84` | watch; read | seen | same | [ui-screens](ui-screens.md) |
| `0x84c9fff8` | the highlight ramp | animator | Its value at +4 (`0x84c9fffc`, deck's A_SEL_LEVEL); bounds `[0x84c9fdd8]` (low) and `[0x84ca0010]` (high); it runs at every frame | the tape render | watch; read | seen | same | [ui-screens](ui-screens.md) |
| `0x84c9fdd8`, `0x84ca0010` | the ramp's two bounds | int | Read by the render at every frame to turn the ramp back | the tape render | read | read | same | [ui-screens](ui-screens.md) |
| `0x84c9ffd0`, `0x84c9ffb4` | a second ramp; a paint pointer | animator; pointer | `0x8fc845c0`'s fade of a TE paint | `0x8fc845c0` | read | read | same | [ui-screens](ui-screens.md) |
| `0x84c9ff8c` | the tape meter's clip-hold time | u32 | Written at every frame by the 5th call `0x8fc820dc` (drawing state) | `0x8fc820dc` | watch | seen | same | [ui-screens](ui-screens.md) |

## Added by deck 25's IN meter (2026-11-27)

| Address | Name | Type | Meaning | Written / read by | How found | Conf. | Source | Topic |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `0x119015a0`..`0x119021a0` | the two received blocks, end to end | 768 × i32 | 128 frames of 6 words (mic 0/1, line 2/3, radio 4/5): the newest two blocks; deck 25 reads them from the display thread | the receive DMA; the fill; deck 25 | read; emulator | seen | research/reports/2026-11-26-night/deck-25.md | [audio](audio.md) |
| `0x849a90d0` | the USB input's block | 128 × i32 | The fill's second argument, a constant the audio block handler sets (`0x8c0d8f6a`); the USB case copies its 128 words | `0x8c0d8f6a`; the fill; deck 25 | read | read | same | [audio](audio.md) |
| `0x84a01670` | the radio's rising gain | Q31 | The fill's radio case multiplies by it and adds 0x2000 a frame (saturating); set to 0 at every block whose source is not the radio | the fill; deck 25 | read | read | same | [audio](audio.md) |
| `0x84ad0708` | the audio block counter (its writer) | u16 | +1 at the head of `0x11a05650` each block | `0x11a0567a`; deck 25, meter, choir | read | read | same | [audio](audio.md) |
| `0x11902e0c` | the input's held peak, switch not 0 | i32 Q31 | Keeps its last value while the switch is 1 or 2 (the meter, its only writer, is not called) | `0x8d504710` | read | read | same | [audio](audio.md) |
| `0x11904714` | engine type numbers (seen) | u32[8] | dsynth 12, amp 14, phase 8, string 4, drwave 3, cluster 5, vocoder 15 (the owner's slots, emulator dump) | the factory; deck 25 reads 14 and 15 | emulator | seen | research/reports/2026-11-26-night/deck-25.md | [audio](audio.md) |
| `0x11904714` | engine number of each synth slot: when it is written, and every number | u32[8] | The numbers, seen with each row of the engine list picked on one slot: fm 0, digital 1, dimension 2, dr.wave 3, string 4, cluster 5, pulse 6, sampler 7 (the sampler, snapshot and user rows), phase 8, dna 11, dsynth 12 (and every pack engine, riding it), voltage 13, amp 14, vocoder 15 (9 and 10 not seen). Written by TE's load at `0x8d4f7394` before the slot's knob words, so it already names the new sound's engine when the base tells a pack of the load or engine change (a frame later). guitar 5 writes its values only into a slot whose word reads 14 (amp) | the factory; guitar 5's `amp_sound` | emulator `--watch` | seen | research/reports/2026-11-27/guitar-5.md | [audio](audio.md) |
| `0x080226e8` | the OS heap's lock | handle (FreeRTOS) | Taken and given by each of the OS heap's three doors around the mspace call | `0x8d4e42a4`, `0x8d4e4324`, `0x8d4e43a4` | read | read | research/reports/2026-11-27/os-heap.md | [memory-map](memory-map.md) |
| `0x0802fef4` | an array of the display loop's (L2) | its words begin, end... (inferred a vector) | Grown by `0x8fc26628`; its buffer was one block of 245,768 bytes from screen 5's first show to the end of the session | `0x8fc26628` | the census | seen | same | [memory-map](memory-map.md) |

## Added by drumchop, the drum sampler (2026-11-27)

| Address | Name | Type | What | Who reads / writes | How found | Conf. | Source | Files |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `0x84a03cc8` | the drum kits' key records | 8 slots x 24 keys x 8 words (slot x 0x300 + key x 0x20) | +0 pitch, +4 start, +8 end (Q31 of the capacity), +0xc play mode (top 3 bits), +0x10 direction, +0x14 pan (bit 0 the A/B law), +0x18 attack, +0x1c gain | the drum sampler (its controller writes, the audio loop copies a voice's record each block); veffchop, drumchop write +4/+8/+0xc | galfaroth's probe on his unit | taken | third-party veffchop FINDINGS 5-6; os/drum-sampler.md | [drum-sampler](drum-sampler.md) |
| `0x11903560` | the drum voices' keys | u32[8] | the key (0..23) drum voice v plays | the audio loop; veffchop, drumchop (lazy taps) | galfaroth's probe | taken | veffchop lazy_tap.h | [drum-sampler](drum-sampler.md) |
| `0x119062d8` (drum) | the drum voices | 8 x 0x38 | +0x18 the play position (a frame, 11 bits behind the point, absolute in the sample), +0x2c not 0 while it sounds | veffchop, drumchop | galfaroth's probe | taken | same | [drum-sampler](drum-sampler.md) |
| `0x119062d8` (synth sampler) | the synth sampler's voices | 6 x 0x18 | +0x4 the sample holder, +0x8 the read position (frames, 12-bit fraction), +0xc/+0x10 loop in/out latched at the note's start, +0x16 the latched direction | the render `0x8f01a4e0` | read | read / inferred | this study (2026-12-01) | [synth-sampler](synth-sampler.md) |
| `0x11904754` (synth sampler) | the sampler render's eight words | Q31 x 8 | 0 start, 1 loop in, 2 loop out, 3 end (fractions of 264,600 frames); 4 direction, 5 tune, 6 fade, 7 gain (inferred) | the render | read / inferred | read | this study (2026-12-01) | [synth-sampler](synth-sampler.md) |
| `0x40998000` | the synth sampler's capacity in position units | constant | 264,600 x 4,096 | the render | read | read | this study (2026-12-01) | [synth-sampler](synth-sampler.md) |
| `0x8d518598` | the drum slots' sample pools | 1,764,000 halfwords a slot (0x35d540 bytes) | slot s at + s x 0x35d540 | the base (DRUM_POOLS) | open-field base 43 | taken | install-page/module/build_r17_sample.cpp | [drum-sampler](drum-sampler.md) |
| `0x080188f4` | the drum controller (singleton) | object, its table `0x8400ea30` | +0x8 the knob last clicked (-1 none, 0..3); +0x28 a page state 0..3 | the drum mode's key handlers; drumchop reads +0x8 | read | read | os/drum-sampler.md | [drum-sampler](drum-sampler.md) |
| `0x11902db0` | the key the drum page shows | u32 0..23 | the shared key handler's last key index; the drum handler makes the key's record from it | drumchop reads it | read | read | os/drum-sampler.md | [drum-sampler](drum-sampler.md) |
| `0x8400ebd4` | the drum knob handler's T-page table | 4 code words | where the knob handler jumps by the T page (`[controller + 0x28]` < 4): T1..T4's own knob code | the drum knob handler `0x8c0b7634` | `bfin_sweep` | read | os/drum-sampler.md | [drum-sampler](drum-sampler.md) |
| `0x8401f8a8` | names the keys copy looks up | strings | the names `0x8d4f4774` reads from the sound's tree: the type (`drum` or `dbox`) and the arrays it fills | `0x8d4f4774` | `ldrmem` dump | read | os/drum-sampler.md | [drum-sampler](drum-sampler.md) |

## Added by drumchop 5 (2026-11-28)

| Address | Name | Type, units, range | What it is | Written / read by | How found | Conf. | Source | In |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `0x080188a4` | the drum page's list mode | u32 0..5 | Which list the drum page's browser shows: 3 the sound list (shift + T1), 1, 0 and 2 others (FX/LFO/save, not traced); the browser's pick callback `0x8c0b6fa0` dispatches on it | written by the open routines `0x8c0b6f0c` (2), `0x8c0b7490` (3), `0x8c0b7538` (0), `0x8c0b75a8` (1) | `bfin_callers` | read | drumchop 5 work | [drum-sampler](drum-sampler.md) |
| `0x08023000` | the background worker's job list | list | Where the drum's pick (and its twins) hand their jobs (`0x8d4e8d80`); the worker runs them one at a time, in order | `0x8d4eb160`, `0x8d4eb200` | `bfin_sweep` | read | drumchop 5 work | [drum-sampler](drum-sampler.md) |
| `0x8401e850` | the drum pick job's table | 8 words | +0 `0x8d4e95c0`, +4 `0x8d4e95d6`, +8 `0x8d4eb7d8` (run), ... | `0x8d4eb160` | `ldrmem dump` | read | drumchop 5 work | [drum-sampler](drum-sampler.md) |

## Added by drumchop 6 (2026-11-28)

| Address | Name | Type, units, range | What it is | Written / read by | How found | Conf. | Source | In |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `0x11904734 + 4 slot` | a drum slot's engine type | u32: 9 the drum sampler, 10 dbox | The engine each drum sound plays; still 9 for a frame or more after a dbox pick (the worker builds dbox later) | read by the base's drum and cards units, drumchop 6 | base source; emulator e1, e8 | seen | `module/build_r21_drum.cpp` | [drum-sampler](drum-sampler.md) |

## Added by loom (2026-11-30): ENDLESS

| Address | Name | Type, units, range | What it is | Written / read by | How found | Conf. | Source | In |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `0x84ca99a4` + `0xcb28` x 0..3 | ENDLESS's sequence objects, synth | `0xcb28` bytes each, class word `0x8490aaf4` | copy 0 is the one recorded and played; layout in sequencers.md | the recorder, the player, the saver; seqbank, loom | emulator dumps | seen | research/reports/2026-11-30/endless-study.md | [sequencers](sequencers.md) |
| `0x84cdc644` + `0xcb28` x 0..3 | the same, drum | - | - | - | emulator dumps | seen | same | [sequencers](sequencers.md) |
| `0x84ca9814`, `0x84ca9818` | ENDLESS: a word a side, 0 in every dump | int | read by the object's getter; the copy's number (inferred) | - | read; dumps | inferred | same; seqbank's log line | [sequencers](sequencers.md) |
| `0x8400ebe4` | ENDLESS: the next note clears the sequence | byte | 1 after a recording ended (and at the start), 0 once a recording has begun | `0x8c0b8854`, `0x8c0b86c0`; loom zeroes it when the entry point is its own | read; dumps | seen | same | [sequencers](sequencers.md) |
| `0x84c9ba44` | ENDLESS's screen: a recording has begun | byte | while 0 and shift is held the big number shows 0 | `0x8fc663c8`; loom sets it | read; emulator (loom: the count shows) | seen | same | [sequencers](sequencers.md) |
| `0x84c9ba45` | ENDLESS's screen: switched on | byte | - | `0x8fc663b4` | read | read | same | [sequencers](sequencers.md) |
| `0x84d0f321` | ENDLESS held (HOLD) | byte | not 0: latched; the recorder takes no key | the red click; read by `0x8fc93b24`, endless midi, loom | read; endless midi | proven (endless midi on a unit) | same | [sequencers](sequencers.md) |
| `0x08018d2c` | the sequencers' controller | object, table `0x8401011c` | byte +9 the synth's sequencer on, +8 the drum's | `0x8c0c11b8` | read; endless midi | proven (+9) | same | [sequencers](sequencers.md) |
| `0x08018d38` | the seven sequencers' controllers | 7 words by id | ENDLESS's at +4: `0x8c25a628` (table `0x8400ec58`) | - | dump | seen | same | [sequencers](sequencers.md) |
| `0x08018ad8` | ENDLESS's controller: the keys held while recording | a vector: +4 begin, +8 end, +0xc room | key numbers | the recorder | read | read | same | [sequencers](sequencers.md) |
| `0x08018ae8` | ENDLESS's timings | 7 words: 96, 48, 32, 24, 16, 12, 8 | pulses a step | the blue knob, `0x8c0b8acc` | dump | seen | same | [sequencers](sequencers.md) |
| `0x08018960` | ENDLESS's euclidean table | 8-byte entries: a byte (3, 4, 5, 5, 5, 6, 7, 7 ...) and a pointer | the offset's most + 1 for an euclidean value | the white knob | dump | seen | same | [sequencers](sequencers.md) |
| `0x8400ef2c` | ENDLESS's turn table | 8 code addresses | by knob, 4..7 with shift; entry 5 is the common "nothing" exit | `0x8c0b8330` | dump | seen | same | [sequencers](sequencers.md) |
| `0x84d10b98`, `0x84d0f4ac` | ENDLESS's players, synth and drum | objects, class `0x8490b094` | +0x10 the step played, +8 / +9 bytes | the sequencer thread | seqbank; dump | seen | same | [sequencers](sequencers.md) |
| `0x84d10b98 + 0x10e8`, `0x84d0f4ac + 0x10e8` | ENDLESS's players: the notes sounding | up to 128 x { key, steps left, transposition }, count at +0x16e8 | what the player ends when a note's steps are over | the player | read (2026-11-30, loom 2) | read | research/knowledge/os/sequencers.md | [sequencers](sequencers.md) |
| `0x848c51ef`, `0x848c5470` | note off: a byte that holds notes, and a byte a note | bytes; `0x848c5470 + note` | with the first not 0, note off only sets the note's byte (inferred: the sustain pedal) | `0x8f008518` | read (2026-11-30) | inferred | same | [sequencers](sequencers.md) |
| `0x8401021c` | the record trim | i32 Q31 | The tape screen's red knob's value, 0 .. 0x7fffffff, 1/64 a detent; 0x60000000 (0.75) in the image's data, so 0.75 at every start: not saved, not written by CC 78; shown as the tape screen's red dot through the gains. What it does: audio.md, "the record trim: what it does" | `0x8c0c30ec` (read, write `0x8c0c3104`), `0x8c0c282a` (read): no others | dumps diffed; read; `fw_xref` | seen + read | research/knowledge/os/audio.md | [audio](audio.md) |
| `0x848ce550`, `0x848ce554` | the record gains, left and right | i32 Q31 | Made from the trim and the balance `0x849a8b60` (the larger is the trim), or set alike by MIDI CC 78; 0x60000000 each in the image. The audio thread multiplies by them in the synth and drum stages, the mix stage (what is heard), the ear path and the record resampler (x 2, onto the tape). DECK (lanes 105) reads them for its dot | written by `0x8c0c280c`, `0x8f010640`; read at `0x11a02bec`.., `0x11a03216`, `0x11a038f0`.., `0x11a040e0`, `0x11a04e4e`, `0x11a078e4`, `0x8d516ddc` | read; dumps | read + seen | research/knowledge/os/audio.md | [audio](audio.md) |
| `0x849a8b60` | the record balance | i32 Q31, signed, 0 centre | Shift + the red knob on the tape screen (`0x8c0c309c`, 0x08000000 a detent, saturating, stops at 0 when crossed); a left/right balance of the two record gains (positive lowers the left); shift + the red knob's click sets 0; not saved, 0 at a start | `0x8c0c309c`, `0x8c0c4748` write; `0x8c0c280c` reads | read | read | research/knowledge/os/audio.md | [audio](audio.md) |
| `0x84c6223c`, `0x84c62240` | the record resampler's running gains | i32 Q31 x 2 | The record gains as the tape write uses them, moved to the target within each block; a static with the guard byte `0x84c62234` | `0x11a078b4` | read | read | research/knowledge/os/audio.md | [audio](audio.md) |
| `0x84c66e14` | the record resampler's output | i32 stereo frames (up to 600) | What is added onto the tape this block: after the filter, the record gain and the x 2 | `0x11a078b4` writes, `0x11a07d30` reads | read | read | research/knowledge/os/audio.md | [audio](audio.md), [tape](tape.md) |
| `0x11905a78`, `0x11905ab8` | the record stage's history (the filter's window) | i32 stereo frames | The bus's last frames, x the tape level and the take's fade; new frames at `0x11905ab8` + 0x90 | `0x11a07aa4` writes, `0x11a078b4` reads (also `0x8f01e4b6`, `0x8f01fe30`: not read) | read | read | research/knowledge/os/audio.md | [audio](audio.md) |
| `0x848ce534`, `0x848ce536` | the take's fade, now and a block ago | i16 Q15 x 2 | 0x7fff from a take's start (0 when the byte `0x11905a70` is set); multiplies the bus with the tape level on the way to the tape | `0x11a07aa4`, `0x11a0800c` | read | read | research/knowledge/os/audio.md | [audio](audio.md), [tape](tape.md) |
| `0x848ce53c` | the record resampler's position fraction | i32, 1/64 frames | Kept between blocks | `0x11a078b4` | read | read | research/knowledge/os/audio.md | [audio](audio.md) |
| `0x84a01660`/`64`, `0x84a01668`/`6c` | the synth stage's and the drum stage's running record gains | i32 Q31 x 2 each | Ramp toward (level x record gain) in the synth stage and toward the record gains in the drum stage | `0x11a04e4e`, `0x11a038d0` | read | read | research/knowledge/os/audio.md | [audio](audio.md) |
| `0x11902da8` | the instrument through the selected track's strip | u8 | 1: the mix stage also applies the selected track's volume, mute and pan to the instrument bus and feeds its VU word | `0x8c0cead2`, `0x8c0ceae8` write; `0x11a02b84`, `0x11a02d18` read | read | read | research/knowledge/os/audio.md | [audio](audio.md) |
| `0x848c732c` | the CC handler's range pairs | u32 each: low 16 bits the low end, high 16 the high end, Q15 signed | +0 CC 7 (0 .. 0x7fff), +4 CC 10 (-0x4000 .. 0x4000), +0x14 CC 78 (0 .. 0x7fff) | `0x8f00f900` | read; the image's data | read | research/knowledge/os/audio.md | [midi-usb](midi-usb.md) |
| `0x84a01684` | the object of the stage on the bus while recording | object; 0x898 bytes of state a side | `0x8f0053a0`'s first argument | `0x11a05e42`, `0x11a05cee` | read | read | research/knowledge/os/audio.md | [audio](audio.md) |

## Added by the virtual tapes V0 and vtape 0 (2026-11-30)

| Address | Name | Type, units, range | What it is | Who uses it | How found | Conf. | Source | Topics |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `0x84020c4c` | the partition table | 16 x 20 bytes: name's address, start and size in 512 KiB units, a word, the open byte at +0x10 | A handle is an entry's index; tape N is entry N - 1 | `0x8d500438`..`0x8d501008`; vtape reads the names | read; vtape's start line | read + seen | tape.md "Virtual tapes" | [tape](tape.md), [files](files.md) |
| `0x848cffa0` | the tape code's four file modes | four texts of 4 bytes: `rb`, `ab`, `r+b`, `w+b` | What `fopen` `0x8fc22180` compares its mode with | `0x8fc22180` | `ldrmem dump` | read | files.md | [files](files.md) |
| `0x08023ac8` | yaffs's root object for relative paths | pointer | Handed to `yaffs_open_reldir` by the tape code's `fopen` | `0x8fc221d2` | read | read | files.md | [files](files.md) |
| `0x8401bba0`, `0x84021588` | the disk mode image's two handles | i32, -1 closed | The partition `usbdisk.img` as two pieces of code hold it | `0x8d4e4628`, `0x8d501120` | read | read | tape.md "Virtual tapes" | [midi-usb](midi-usb.md) |
| `0x849c14e0`, `0x849c1500`, `0x84021c5c` | the album recorder's handle, buffer and place | i32; a buffer; a byte (the side) with words at +4, +8, +0xc | Written by `0x8d502188` | the album's service | read | read | tape.md "Virtual tapes" | [audio](audio.md) |
| `0x848ce52c` | a word TE's NEW sets to 1 before its load | u32 | Set by the tape list's NEW handler right before `load_tape(slot, 1)`; what reads it was not looked for | `0x8c0d7ab6` | read | read | tape.md "Virtual tapes" | [tape](tape.md) |

## Added by vtape 1 (2026-11-30)

| Address | Name | Type, range | What it is | Written by | How found | Conf. | Source | Topic |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `0x8491bfe8` | the word TE's texts carry first | u32 | Loaded and handed along whenever the tape list copies a text into a vector (the text object's first word) | not read | read | read | tape.md "vtape 1" | [display](display.md) |
| `0x849a90a0` | the delete question's four keys | 4 bytes, 0 or 1 | One a track key, set while it is held in the tape list's delete question; all four run the delete | `0x8c0d87ae`, cleared at `0x8c0d7632` | read | read | tape.md "vtape 1" | [ui-screens](ui-screens.md) |
| `0x84013b50`, `0x84013b40` | the tape list's key tables | 4 code addresses each | T1..T4 and the four knob clicks in the list's state 0 | the image | read | read | tape.md "vtape 1" | [keys-input](keys-input.md) |
