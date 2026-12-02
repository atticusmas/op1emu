# Other facts (OS 1.7.3+0)

Facts that fit no topic file yet: the sequencers' objects, the engines' list, the Field's lineage from the OG OP-1's R246, OS versions and releases, and the list of other people's repositories already checked for Field facts (so nobody checks them again). Index: [README.md](README.md).

**Start here:**

- OS 1.7.3 is R246's code base (the OG OP-1's last firmware) moved to a new core and RTOS: 144 source files named in assert texts are in both; the metronome is R246's, moved. A firmware patch of R246 can be found again in 1.7.3 by its assert texts.
- Level 9's block (128 frames at 88,200 Hz, 6 voices) is the OG engine's; level 8's (64 frames at 44.1 kHz) the OG effect's. OG plugin source runs unchanged on the Field's ABI, but the OG's addresses are not on the Field.
- Sequencer screens: 48 ENDLESS, 51 PATTERN, 54 FINGER; the current-sequencer id words `0x84d1cccc` / `0x84d1ccd0`; layouts of PatternData (0x19c bytes), ENDLESS (0xcb28) and FINGER (0x754) are below (from hasis's private repo).
- About 60 of the 95 repositories in `third-party/` hold no Field firmware facts (OG OP-1 or other devices); the list below says which do.

## Sequencers (ids, objects, layouts)

| Address / file | Name | What it is and does | Type, units, range | How found | Conf. | Source | Used by | Date |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| - | PatternData (PATTERN) | 0x19c bytes; class word `0x8490c5e4` at +0; cells at +6: 16 steps x 24 keys, step-major, each a velocity 0..127 (key 0 = F, note 53); swing +0x188, length +0x18c (1..16), start +0x190 (0..15, start + length <= 16), play mode +0x194 (0..2); a "synth byte" at +0x198 tells the side; bg_saver dirty byte at +4. Synth object `0x84d20040`, drum `0x84d201dc`; getter `0x8fc9d988`; mark `0x8fca1ed2` after a write (shows, plays, saves) | struct | read (seqbank's docs/SEQ-FORMATS.md); proven by seqbank on the unit | taken | hasis field-packs (private) packs/seqbank/seqbank_core.h, packs/miditracks/mt_edit.h | seqbank, miditracks, cherd | - |
| - | ENDLESS object | 0xcb28 bytes; class `0x8490aaf4`; held-count word +0x18; five scalar words +0x1c (timing, swing, playmode 0..2, euclidean, euclidean_offset); steps from +0x30, 0x34 bytes a step: up to 4 notes of {note, length, velocity} words (12 bytes each), the step's note count at +0x30 of the step; step count +0xcb1c (at most 999); synth byte at +0xcb22. The player (`0x8fc93c14`) keeps its step index at +0x10. Write order matters: the player may be running (the count grows only over finished steps) | struct | read (SEQ-FORMATS.md) | taken | hasis field-packs (private) packs/seqbank/seqbank_core.h, seqbank_pack.cpp | seqbank | - |
| - | FINGER object | 0x754 bytes; class `0x8490c110`; 14 patterns of 64 cells from +0x10 (128 bytes each: {note, velocity}, 0xff = empty, empty velocity 127); lengths 14 words at +0x710 (1..32); swing +0x748; play mode +0x74c (0..2); synth byte at +0x750 | struct | read (SEQ-FORMATS.md) | taken | hasis field-packs (private) packs/seqbank/seqbank_core.h | seqbank | - |
| - | SKETCH data | points from +6, 6 bytes each (X u16 10 bits, Y u16 10 bits, a flag); the point count at +0x1c10; the post-load pass asserts x < NotePosCount (288) on every point; saved by the OS in op1.json "sequencers.sketch_synth.points" | struct | hasis (1.6.9 and 1.7.3 code) | taken | hasis field-packs (private) packs/cherd/cherd_pack.cpp | cherd | - |
| - | adding an eighth sequencer (CHERD 0.12) | five places of TE's: set_sequencer `0x8fc97914` for id 7 builds a PATTERN player object with TE's constructor in the pack's memory and a copy of PATTERN's table of functions (key down / up answer "not consumed", the tick is the pack's clock, stop silences it); the two controller getters `0x8c0c109c`, `0x8c0c1460` (a 7-slot table by id) answer PATTERN's controller for 7 (its screen pattern.svg); name <-> id `0x8fca1d84` / `0x8fca1d00` ("cherd" <-> 7); the synth list gets a "cherd" row with factory id 8 in its getter `0x8d4f1978`, and the menu callback word `0x84010144` selects 7. PATTERN's table is checked word by word against 1.7.3's first (seajay's garden.pack showed the way on 1.7.0) |  | hasis | taken | hasis field-packs (private) packs/cherd/cherd_pack.cpp | cherd | - |
| - | PlayerManager | active drum / synth player `0x84d1ccc0` / `0x84d1ccc4`; seq-enabled bytes `0x84d1ccc8` (drum) / `0x84d1ccc9` (synth); sketch player `0x84d1c7ec`, arp player `0x84d1dc44`, pattern player `0x84d203a4` (= drum pattern object + 0x1c8) |  | read | taken | hasis field-packs (private) common/addrs.h | cherd | - |
| - | seqbank's slot formats | ENDLESS: 5 words, u16 steps, then each step: u8 count 0..4, count x {u8 note, u8 velocity, u16 length}; FINGER: u8 pm, 3 x 0, word swing, 14 x u8 length, 2 x 0, then 14 patterns: u8 count 0..64, count x {u8 cell (step x 2 + hand), u8 note, u8 velocity}; PATTERN: 384 cells, words swing, length, start, pm (400 bytes) |  | hasis | taken | hasis field-packs (private) packs/seqbank/seqbank_core.h | seqbank, miditracks | - |
| `0x84d1cccc` / `0x84d1ccd0` | current sequencer id (synth / drum) | TE's ids 0..6: PATTERN 0, ENDLESS 1, FINGER 3 (others not named here); CHERD makes itself 7 | int | read | taken | hasis field-packs (private) packs/seqbank/seqbank_pack.cpp, packs/cherd/cherd_pack.cpp | seqbank, miditracks, cherd | - |
| - | TOMBOLA's physics: Box2D 2.0's broad phase | TE's tombola runs Erin Catto's Box2D (asserts name `../ext/Box2D/Source/Collision/b2BroadPhase.cpp`, `b2PolygonShape.cpp`): a sweep-and-prune broad phase of at most 512 proxies. The object (`this`, on the heap: `0x80033874` in the emulator's runs): proxies at +0x12014, 16 bytes each {u16 lowerBounds[2], u16 upperBounds[2] (indexes into the bounds), u16 overlapCount (0xffff = free), u16 timeStamp, ...}; the free list's head u16 at +0x14014; the bounds of axis 0 at +0x14016 and of axis 1 at +0x15816, 1,024 x 6 bytes each {u16 value (bit 0 clear = a lower bound), u16 proxyId, u16 stabbingCount}; the query's results (u16 ids) at +0x17016 and their count at +0x17418; the proxy count at +0x17434. A bound's stabbing count is the number of proxies whose lower index <= it < upper index. Functions: functions.md `0x8c064afc`..`0x8c065ec0` | struct | read (DestroyProxy and Query); memory dumps at each DestroyProxy in the emulator, checked against the invariant | seen | research/reports/2026-11-28/emulator-tombola.md; emulator-tombola/bin (b2check) | - | 2026-11-28 |
| - | the tombola's world is built at every start | Whatever sequencer is saved, the start makes all the sequencers, and the tombola's makes its world: 7 bodies' boxes go into the broad phase (a small one at (-1, -101)..(1, -99), then six that ring a hexagon about 5.3 across: the tombola's walls), then proxies are made and destroyed (22 DestroyProxy calls, up to 23 proxies) within 0.4 M instructions at 0.51 s (the invented disk) / 0.56 s. The call comes from `0x8c078fb6` (tombola's code) under `0x8fc99746` <- `0x8fc9986c` <- `0x8fc99a92`; `0x8fc99ad4` is the first instruction after all of it (passed once). With tombola saved as the synth sequencer more follows at once (34 DestroyProxy calls; from `0x8c07b098` under `0x8fc99834`). After that Box2D runs only while the tombola is the sequencer | - | the emulator's hooks at `0x8c065bb8` and `0x8c065030`, `--break` | seen | research/reports/2026-11-28/emulator-tombola.md | - | 2026-11-28 |
| key 38 + key 21 | the sequencer list and picking TOMBOLA | Shift + the sequencer key opens the list (screen 45's kind): ARPEGGIO, ENDLESS, FINGER, HOLD, PATTERN, SKETCH, TOMBOLA, the saved one marked. The blue knob moves a row per 4 detents and the sequencer under the cursor is made current as it passes (no confirm); it stops at the last row. The sequencer key then shows the sequencer's page. TOMBOLA's page: a hexagon turning, G-FORCE and BOUNCE at the top right, the turn's mark at the top left; each note played drops a ball in, a ball sounds its note when it hits a wall; the white knob opens the hexagon into six loose walls and the balls fall out; the mark at the top left went from a bar to "2" with the blue knob (3 detents) | keys, knob | emulator (`--input`, shots `unit/compare/emulator-tombola/tombola-play.png`) | seen | research/reports/2026-11-28/emulator-tombola.md | - | 2026-11-28 |

## Engines

| Address / file | Name | What it is and does | Type, units, range | How found | Conf. | Source | Used by | Date |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `0x8d4f3d6c` / `0x8d4f7334` | patch -> slot; set-patch |  |  | read | taken | hasis field-packs (private) common/addrs.h | - | - |
| `0x8fca7a38` | std::string compare | (std::string*, const char*) -> 0 if equal |  | read | taken | hasis field-packs (private) common/addrs.h | - | - |
| `0x8fca7c24` / `0x8fca7cb8` / `0x84d25644` | engine names | instr_types.cpp: name -> type and is-valid over a 16-entry table; "phase" is type 8 (Pd.cpp), voltage type 13 (Slump.cpp), dsynth slot 12 |  | read | taken | hasis field-packs (private) common/addrs.h | engines | - |

## The Field and the OG OP-1 (R246)

| Address / file | Name | What it is and does | Type, units, range | How found | Conf. | Source | Used by | Date |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| - | Shared source files | 144 source files named in assertion texts are in both (R246 names 255, 1.7.3 names 289): `VoiceCtl.cpp`, `Adsr.cpp`, `PlayerManager.cpp`, `TapeController.cpp`, `TapeScreen.cpp`, `TempoScreen.cpp`, `metronome.cpp`, `tape_c.cpp`, `audio_clipboard.cpp`, `Clips.cpp`, `fx_types.cpp`, `instr_types.cpp`, `KeyHandler.cpp`, `Screen.cpp`, `Raster.cpp`, `svg_loader.cpp`, `Font.cpp`, the engines `dsynth.cpp`, `Fm.cpp`, `DrWave.cpp`, `Cls.cpp`, `Dssd.cpp`, `St.cpp`, `Pd.cpp`, `Ptch.cpp`, `Slump.cpp`, `Pls.cpp`, `T10.cpp`, the libraries jsoncpp, Box2D, yaffs2, db2, rapidxml, agg | - | ff status: read; `og-port/tools/ldr_strings.py` over both LDRs | read | research/knowledge/firmware-facts.md | - | ≤ 2026-11-24 |
| - | Identical strings | 735 distinct strings of 5+ printable characters are in both | - | ff status: read; the same | read | research/knowledge/firmware-facts.md | - | ≤ 2026-11-24 |
| - | R246 only | VDK (the file `OP1_vdk.ldr`, `OP_Main.cpp`), sqlite's own files, `Iter.cpp`, `Mmmf.cpp`, `LanderScreen.cpp`, `BodeAudioEngine.cpp`, `nand.cpp`, `fat_manager.cpp` | - | ff status: read; the same | read | research/knowledge/firmware-facts.md | - | ≤ 2026-11-24 |
| - | 1.7.3 only | FreeRTOS (`bos-freertos.c`, `heap_4.c`, `queue.c`, `port.c`), eMMC (`emmc_partition.cpp`, `tape_chunks.cpp`), MTP, BLE and iAP2, `CS43131.cpp`, `Vocoder.cpp`, `DnaScreen.cpp`, `EqScreen.cpp`, `TapeSimulator.cpp`, `fract_test.cpp`, paths under `../src/dsp`, `../src/gui/screens`, `../blackfin-common` | - | ff status: read; the same | read | research/knowledge/firmware-facts.md | - | ≤ 2026-11-24 |
| - | The metronome is R246's, moved | R246's level setter `0x019de670` (asserts `level >= 0 && level <= 32768`, `metronome.cpp:115`) works out k = level × 80, the coefficient level × 655 + 163 and N = 100 − k, and stores them in its state at `0x01AADABC`. 1.7.3 asserts the same text at `metronome.cpp:211` (setter `0x8f00f284`) and does the same arithmetic with the same constants at sound 1's click start (`0x8f00ed24`..`0x8f00ed4c`, places M3/M4 above). Same algorithm, other place in the code, other compiler | - | ff status: read; R246: `bfin-elf-objdump` over its record `463_019da6c4`; 1.7.3: the meter work above | read | research/knowledge/firmware-facts.md | - | ≤ 2026-11-24 |
| - | Screens | 49 of R246's 61 `content/display` pictures have a 1.7.3 picture of the same name (tape, tempo, mixer, dsynth, fm, cls, pd, st, eq, master, tombola, …). R246's `iter.svg` and `mmmf.svg` (its hidden iter engine and filter effect, which every op1r / kennel engine and effect rides) are not on the Field | - | ff status: read; file lists | read | research/knowledge/firmware-facts.md | - | ≤ 2026-11-24 |
| - | What it means for a firmware patch of R246 | each hook can be found again in 1.7.3 by its assertion text, its source file and its constants, but no address, offset or byte pattern carries over: VDK → FreeRTOS, BF52x → BF70x memory map, another compiler | - | ff status: inferred; the above | inferred | research/knowledge/firmware-facts.md | - | ≤ 2026-11-24 |

Compared with TE's own OG firmware R246 (`og-port/fw/op1_246.op1`, from https://teenage.engineering/_software/op-1/op1_246.op1, SHA-256 `c5315218…13a9`, the hash op1r asks for). OG-only facts are in og-port's write-up. Marks as above. Lists of both firmwares' strings are in `og-port/scan/` (outside every repository).

*(ff, under "From the OG port study (og-port, 2026-11-24): the Field and the OG OP-1's R246")*

## OS versions and releases

| Address / file | Name | What it is and does | Type, units, range | How found | Conf. | Source | Used by | Date |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `-` | The owner's OS | OS 1.7.3+0 (`open-field-os.ldr`), bootloader 1000.1.1 | version | the capture's manifest; a draft issue | proven | unit/capture/2026-11-24-run2/manifest.json; research/master-fx-train.md | - | 2026-11-24 |
| `-` | Released Field firmwares archived | op1hacks' op1-field-fw-archive holds Field 1.1.2-1.4.5 (to 2023-03-29); dl-op-firmware-archive fetches older Field firmware from TE. Firmware binaries: never brought into any repository | - | catalogue | taken | research/existing-mods.md | - | 2026-11-23 |
| `-` | "The Field's firmware is encrypted" | ultralazr's MODDING.md (an OG guide) says the OP-1 Field, OP-Z and OP-XY use encrypted firmware, so its notes don't apply to them. (The OS file on the owner's unit is read here with `tools/` as plain LDR records, so whatever is encrypted, it is not the loaded image; see contradictions.md) | - | catalogue | taken (claim) | research/existing-mods.md | - | 2026-11-23 |
| `-` | Other Field custom firmwares | MAXVW's SilverTape Field (closed, unreleased: waveform / spectrum tape views, 8 mono tracks, master chain, per-track sends) and a second creator's (unreleased); everything released runs on open-field. No firmware facts published by either | - | dev videos, forum | taken | research/existing-mods.md; research/waveforms.md | - | 2026-11-23 |
| `-` | No public tape waveform on the Field | No public Field build draws the tape's waveforms; an unreleased lanes 88MPH build with waveforms (the owner's photo) and an unpublished "tape wave v8" pack (named in lanes 28's source, lines 45-47) exist | negative | searches | proven (negative, as of 2026-11-23) | research/waveforms.md | - | 2026-11-23 |
| `-` | hasis's repositories | `hasis/field-packs` (13 packs with sources) is gone since 2026-11-24 (404); `hasis/field-packs-releases` holds binaries only (snowtrain 17, wagons 13, beignet 2, TUNE 28, CHERD 37); the last public sources (commit 67c54f2) are kept in `third-party/hasis_field-packs/` | - | GitHub | taken | research/hasis-releases-2026-11-24.md; research/existing-mods.md | - | 2026-11-24 |

## Other people's repositories checked (one line each)

| Address / file | Name | What it is and does | Type, units, range | How found | Conf. | Source | Used by | Date |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 3030_op1-tape-extractor | some | repository: 3030_op1-tape-extractor; relevant?: some; why: Field `tape.json` + WAV reading (defaults, field names); OG `regn` chunk; a limits page (500 patches, "256 MB") | - | - | - | - | - | - |
| 365otg_OP1Field | some | repository: 365otg_OP1Field; relevant?: some; why: a user's Field guide page: shortcut list (inferred only) | - | - | - | - | - | - |
| acmanderson_op1-util | no | repository: acmanderson_op1-util; relevant?: no; why: moved elsewhere; OG sample packer | - | - | - | - | - | - |
| aiaaaa_vapora | no | repository: aiaaaa_vapora; relevant?: no; why: OG (Hundekraft) synth plugin | - | - | - | - | - | - |
| akivab_op1-loops | no | repository: akivab_op1-loops; relevant?: no; why: OG tape loops player in the browser | - | - | - | - | - | - |
| andrewralon_op1-lfo-hero | yes | repository: andrewralon_op1-lfo-hero; relevant?: yes; why: MIDI behaviour measured on a Field (CC 78, 90-92, 64, pitch bend, clock per sync mode, identity SysEx) | - | - | - | - | - | - |
| bagofwaffles_ferret | yes (bootloader) | repository: bagofwaffles_ferret; relevant?: yes (bootloader); why: te-boot's USB MIDI and dev-menu marker on the Field; the challenge and the TX-6 key reader deliberately not extracted | - | - | - | - | - | - |
| BertBrandstifter_op1-sdk | no | repository: BertBrandstifter_op1-sdk; relevant?: no; why: OG (R246) SDK; its addresses are the OG's | - | - | - | - | - | - |
| bkoszoru_ChoccyMod | no | repository: bkoszoru_ChoccyMod; relevant?: no; why: OG keybed hardware mod | - | - | - | - | - | - |
| bnjreece_awesome-te | no | repository: bnjreece_awesome-te; relevant?: no; why: a link list | - | - | - | - | - | - |
| Bombest-Audio_op1-fx | no | repository: Bombest-Audio_op1-fx; relevant?: no; why: desktop/MPC plugins imitating OP-1 effects (their own DSP) | - | - | - | - | - | - |
| brian3kb_digichain | little | repository: brian3kb_digichain; relevant?: little; why: exports Field drum kits and reads `tape.json` slices; no new format detail | - | - | - | - | - | - |
| coldsoldr_co-op | little | repository: coldsoldr_co-op; relevant?: little; why: OG patch librarian and OG firmware; Field "coming soon"; OG engine names | - | - | - | - | - | - |
| coldsoldr_op1-plugins | no | repository: coldsoldr_op1-plugins; relevant?: no; why: OG Opus plugins | - | - | - | - | - | - |
| coldsoldr_te-op1-cfw | no | repository: coldsoldr_te-op1-cfw; relevant?: no; why: README map of OG plugin branches | - | - | - | - | - | - |
| CrabbTech_op-bridge | yes | repository: CrabbTech_op-bridge; relevant?: yes; why: the most measured Field MIDI/USB/preset facts (channel filter, USB audio pairs, preset AIFC and JSON, drum kit encoding, armed recording) | - | - | - | - | - | - |
| daddytomsen_op1-hundekraft-kurzreferenz | no | repository: daddytomsen_op1-hundekraft-kurzreferenz; relevant?: no; why: OG Hundekraft reference (German) | - | - | - | - | - | - |
| DavidHanover_TYR8 | no | repository: DavidHanover_TYR8; relevant?: no; why: OG Hundekraft plugin | - | - | - | - | - | - |
| DavidHanover_UZ1 | no | repository: DavidHanover_UZ1; relevant?: no; why: OG Hundekraft plugin | - | - | - | - | - | - |
| displayname808hub_granularplus | no | repository: displayname808hub_granularplus; relevant?: no; why: OG op1r plugin (addresses are the OG's) | - | - | - | - | - | - |
| doo-nothing_sama | no | repository: doo-nothing_sama; relevant?: no; why: OG synth plugin | - | - | - | - | - | - |
| DPangerl_beiwagen | yes | repository: DPangerl_beiwagen; relevant?: yes; why: the Field as USB host (44.1 kHz only, USB mode 8, input on the selected track), proven on an FM-1 | - | - | - | - | - | - |
| dspaudio_orbit | no | repository: dspaudio_orbit; relevant?: no; why: M-VAVE FM-1 firmware | - | - | - | - | - | - |
| dwd-git-dev_tracklab-op1f | little | repository: dwd-git-dev_tracklab-op1f; relevant?: little; why: a scaffold of a level-9 engine; docs only, never run on a unit | - | - | - | - | - | - |
| eliawk_op1-puddle | no | repository: eliawk_op1-puddle; relevant?: no; why: OG kennel plugin | - | - | - | - | - | - |
| epixjava_op1REpackerGUI | no | repository: epixjava_op1REpackerGUI; relevant?: no; why: OG firmware repacker GUI | - | - | - | - | - | - |
| etcetc000_open-xy | little | repository: etcetc000_open-xy; relevant?: little; why: OP-XY SDK (BF707); the toolchain Field packs are built with; OP-XY addresses not the Field's | - | - | - | - | - | - |
| fungiboletus_op-moai | no | repository: fungiboletus_op-moai; relevant?: no; why: OG synth | - | - | - | - | - | - |
| galfaroth_open-field-veff | yes | repository: galfaroth_open-field-veff; relevant?: yes; why: veffbode, a level-8/10 effect pack: measured cycles, key numbers; names no firmware address | - | - | - | - | - | - |
| glenmurphy_op1nput | no | repository: glenmurphy_op1nput; relevant?: no; why: OG MIDI-to-keyboard tool | - | - | - | - | - | - |
| GosuBoy_OP1-DOOM | no | repository: GosuBoy_OP1-DOOM; relevant?: no; why: OG Doom port | - | - | - | - | - | - |
| HelloThisIsFlo_Waypoint | no | repository: HelloThisIsFlo_Waypoint; relevant?: no; why: no README; nothing Field-specific found | - | - | - | - | - | - |
| hugocornejo_op-1-field-counter | little | repository: hugocornejo_op-1-field-counter; relevant?: little; why: "the Field stores up to 500 patches" (TE spec) | - | - | - | - | - | - |
| Hundekraft_op1-workshop | no | repository: Hundekraft_op1-workshop; relevant?: no; why: OG firmware workshop | - | - | - | - | - | - |
| j3threejay_op1-mod | no | repository: j3threejay_op1-mod; relevant?: no; why: OG firmware patch | - | - | - | - | - | - |
| jnjosh_FieldTapeKit | yes | repository: jnjosh_FieldTapeKit; relevant?: yes; why: MTP on a Field 1.7.3 in depth: tape.json, tracks, names, folder rules, TE SysEx protocol, stalls | - | - | - | - | - | - |
| jujipaname_OP1midi | no | repository: jujipaname_OP1midi; relevant?: no; why: OG plugin (its addresses are the OG's) | - | - | - | - | - | - |
| kpllkpl_op1-mods | no | repository: kpllkpl_op1-mods; relevant?: no; why: empty "mods" | - | - | - | - | - | - |
| Kunstbanause_op1r-chimera | no | repository: Kunstbanause_op1r-chimera; relevant?: no; why: OG op1r plugin | - | - | - | - | - | - |
| LizardMan245_op1-mod-registry | no | repository: LizardMan245_op1-mod-registry; relevant?: no; why: OG mod name registry | - | - | - | - | - | - |
| LizardMan245_opus | no | repository: LizardMan245_opus; relevant?: no; why: OG mod suite | - | - | - | - | - | - |
| lucasdickey_op1-jam | no | repository: lucasdickey_op1-jam; relevant?: no; why: OG MIDI player app | - | - | - | - | - | - |
| Michun_op-1-field-sync-android-app | little | repository: Michun_op-1-field-sync-android-app; relevant?: little; why: Android MTP browser; only the USB vendor id | - | - | - | - | - | - |
| mitchivin_te-op1-field | no | repository: mitchivin_te-op1-field; relevant?: no; why: a 3D browser study of the Field; README and images only | - | - | - | - | - | - |
| mogglemoss_op1-field-live | little | repository: mogglemoss_op1-field-live; relevant?: little; why: Ableton script; one note that CTRL mode sent no CC in its test | - | - | - | - | - | - |
| nicolasfpauly_ploc | no | repository: nicolasfpauly_ploc; relevant?: no; why: OG Hundekraft synth | - | - | - | - | - | - |
| nvmsocool_op1-plugins | no | repository: nvmsocool_op1-plugins; relevant?: no; why: built OG plugin files | - | - | - | - | - | - |
| ooopeter_TRKLS | no | repository: ooopeter_TRKLS; relevant?: no; why: sample-library web tool; no Field format detail beyond the usual | - | - | - | - | - | - |
| op1emu_op1emu | no (OG) | repository: op1emu_op1emu; relevant?: no (OG); why: OG OP-1 emulator; NAND/yaffs2 notes for the OG | - | - | - | - | - | - |
| op1hacks_docs | no | repository: op1hacks_docs; relevant?: no; why: OG firmware docs | - | - | - | - | - | - |
| op1hacks_op1repacker | no | repository: op1hacks_op1repacker; relevant?: no; why: OG firmware repacker | - | - | - | - | - | - |
| palmcreekmusic-tech_field-companion | yes | repository: palmcreekmusic-tech_field-companion; relevant?: yes; why: TE guide-based key/knob functions per mode, COM screen, te boot, release notes (inferred) | - | - | - | - | - | - |
| pcppcp_op1 | little | repository: pcppcp_op1; relevant?: little; why: TE/Imaginando OG Ableton script: OG CTRL CC map (compared) | - | - | - | - | - | - |
| pcppcp_op1r | no | repository: pcppcp_op1r; relevant?: no; why: OG firmware patcher | - | - | - | - | - | - |
| pcppcp_op1r-src | no | repository: pcppcp_op1r-src; relevant?: no; why: OG firmware source (addresses are the OG's) | - | - | - | - | - | - |
| possan_op1-to-ableton-drumrack | no | repository: possan_op1-to-ableton-drumrack; relevant?: no; why: OG drum kit converter | - | - | - | - | - | - |
| putchdev_opn-1 | no | repository: putchdev_opn-1; relevant?: no; why: M-VAVE FM-1 firmware | - | - | - | - | - | - |
| Reverdy-Carrasco_green-field | some | repository: Reverdy-Carrasco_green-field; relevant?: some; why: a fork of open-field 0.12 with the four official packs' sources (covered by the open-field-packs agent); two older addresses (contradictions) | - | - | - | - | - | - |
| Reverdy-Carrasco_master-mod | yes | repository: Reverdy-Carrasco_master-mod; relevant?: yes; why: 14 places: Master page encoder dispatch, master compressor; picture sizes | - | - | - | - | - | - |
| Reverdy-Carrasco_save-mod | yes | repository: Reverdy-Carrasco_save-mod; relevant?: yes; why: mixer EQ / effect / compressor / M1-M2 / tape speed variables and functions, op1.json keys | - | - | - | - | - | - |
| robinmeier_op1microtonal | little | repository: robinmeier_op1microtonal; relevant?: little; why: writes Field drum patches (drum_version 2, mono, 12 s); no new detail | - | - | - | - | - | - |
| rrtramel_op1-field-skill | little | repository: rrtramel_op1-field-skill; relevant?: little; why: AI-vision catalogue of engine screens, self-declared partly wrong | - | - | - | - | - | - |
| SammiBabe666_-Sister-Opus-OP-1-Port | no | repository: SammiBabe666_-Sister-Opus-OP-1-Port; relevant?: no; why: OG plugin | - | - | - | - | - | - |
| SammiBabe666_OP-1_Plugin_videomaker | no | repository: SammiBabe666_OP-1_Plugin_videomaker; relevant?: no; why: OG plugin video tool | - | - | - | - | - | - |
| SammiBabe666_Op-1-accordion | no | repository: SammiBabe666_Op-1-accordion; relevant?: no; why: OG plugin | - | - | - | - | - | - |
| SammiBabe666_Project_1320_perc | no | repository: SammiBabe666_Project_1320_perc; relevant?: no; why: OG plugin | - | - | - | - | - | - |
| SammiBabe666_Project_Bloodmoon | no | repository: SammiBabe666_Project_Bloodmoon; relevant?: no; why: OG plugin | - | - | - | - | - | - |
| SammiBabe666_Project_Erdtree | no | repository: SammiBabe666_Project_Erdtree; relevant?: no; why: OG plugin | - | - | - | - | - | - |
| SammiBabe666_Project_Hollow_Saint | no | repository: SammiBabe666_Project_Hollow_Saint; relevant?: no; why: OG plugin | - | - | - | - | - | - |
| SammiBabe666_PROJECT-DRIFTMAKER | no | repository: SammiBabe666_PROJECT-DRIFTMAKER; relevant?: no; why: OG plugin stub | - | - | - | - | - | - |
| SammiBabe666_Rooms-inspo-from-Death-by-Audio-op-1-opus2 | no | repository: SammiBabe666_Rooms-inspo-from-Death-by-Audio-op-1-opus2; relevant?: no; why: OG Opus plugin | - | - | - | - | - | - |
| SammiBabe666_Studder-and-Reverb-port-to-Opus | no | repository: SammiBabe666_Studder-and-Reverb-port-to-Opus; relevant?: no; why: OG Opus plugin | - | - | - | - | - | - |
| SammiBabe666_The-Bronze-Choir | no | repository: SammiBabe666_The-Bronze-Choir; relevant?: no; why: OG plugin | - | - | - | - | - | - |
| sanchorelaxo_op1-web | no | repository: sanchorelaxo_op1-web; relevant?: no; why: OG studio front end (disk mode) | - | - | - | - | - | - |
| sanchorelaxo_sample-hub | no | repository: sanchorelaxo_sample-hub; relevant?: no; why: multi-device sample mover | - | - | - | - | - | - |
| schollz_teoperator | no | repository: schollz_teoperator; relevant?: no; why: OG / OP-Z patch maker (pre-Field formats) | - | - | - | - | - | - |
| seajaysec_garden-op1f | yes | repository: seajaysec_garden-op1f; relevant?: yes; why: level-6 sequencer pack: synth slot, play mode, key numbers, colours | - | - | - | - | - | - |
| seajaysec_loopback-op1f | yes | repository: seajaysec_loopback-op1f; relevant?: yes; why: 4 places; input/route/USB/speaker variables; input screen nodes | - | - | - | - | - | - |
| seajaysec_mtp1f-web | yes | repository: seajaysec_mtp1f-web; relevant?: yes; why: USB ids, MTP behaviour, SysEx into MTP with its firmware dispatch, the loader's pack checks, os.ldr record check | - | - | - | - | - | - |
| shutch42_OP1-Tape | no | repository: shutch42_OP1-Tape; relevant?: no; why: a Raspberry Pi tape clone (2022) | - | - | - | - | - | - |
| squarewave-studio_op1-mods | no | repository: squarewave-studio_op1-mods; relevant?: no; why: OG drum synth; mentions an OG design kit | - | - | - | - | - | - |
| ssimorka_duck-call | no | repository: ssimorka_duck-call; relevant?: no; why: OG Hundekraft effect | - | - | - | - | - | - |
| StreetShark123_op-1field | little | repository: StreetShark123_op-1field; relevant?: little; why: a learning app (guide for firmware 1.7.0); course text, no firmware facts | - | - | - | - | - | - |
| SuluCandles_OP-1_Field_Controller | some | repository: SuluCandles_OP-1_Field_Controller; relevant?: some; why: FL Studio script: the Field's CTRL CC constants | - | - | - | - | - | - |
| tacoe_OP1field | some | repository: tacoe_OP1field; relevant?: some; why: Ableton script: the Field's CTRL CC constants | - | - | - | - | - | - |
| thmsbfft_opatap-1 | no | repository: thmsbfft_opatap-1; relevant?: no; why: 2015 OG web toy | - | - | - | - | - | - |
| tylergrahamwambam-wq_Op1-plugins | no | repository: tylergrahamwambam-wq_Op1-plugins; relevant?: no; why: empty | - | - | - | - | - | - |
| ultralazr_op1-musica-obscura | no | repository: ultralazr_op1-musica-obscura; relevant?: no; why: OG modules | - | - | - | - | - | - |
| ultralazr_op1-oblique-strategies | no | repository: ultralazr_op1-oblique-strategies; relevant?: no; why: OG overlay | - | - | - | - | - | - |
| VolkerJunginger_OP-1 | no | repository: VolkerJunginger_OP-1; relevant?: no; why: OG plugins | - | - | - | - | - | - |
| vxsx_op-1-field-drum-utility | yes | repository: vxsx_op-1-field-drum-utility; relevant?: yes; why: Field drum patch format byte-identical to TE's drum utility | - | - | - | - | - | - |
| w011e_oxi-op1-router | no | repository: w011e_oxi-op1-router; relevant?: no; why: OP-1 MKI (OG) MIDI router | - | - | - | - | - | - |
| XmYx_opi1 | no | repository: XmYx_opi1; relevant?: no; why: OG re-implementation for Linux | - | - | - | - | - | - |

## Facts

| Address / file | Name | What it is and does | Type, units, range | How found | Conf. | Source | Used by | Date |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| - | Level 9's block is the OG engine's | 128 frames at 88,200 Hz, 6 voices, the unit's envelope and velocity after the render, a phase step of 2^32 a cycle: the same as R246's iter-slot engines (op1r `op1_engine_t`, Opus `struct opus_engine`). OG int16 → Q1.31 by `<< 16` | - | ff status: proven (host); the headers; og-port's host test | proven | research/knowledge/firmware-facts.md | - | ≤ 2026-11-24 |
| - | Level 8's block is the OG effect's | 64 frames at 44.1 kHz; OG FX are mono at the synth and drum (their bus is mono), stereo only on the master | - | ff status: read; the headers | read | research/knowledge/firmware-facts.md | - | ≤ 2026-11-24 |
| - | OG plugin source runs unchanged on the Field's ABI | op1r's fmbell, supersaw (engines), tape, stutter, reverb (effects), their C compiled as C++ with the packs' flags (bf707) against a copy of the op1r SDK whose R246 addresses point at a shim: outputs bit for bit the same as op1r's own host build (55,296 samples, 0 differ; a broken pitch fails 20,017) and the same in GDB's Blackfin simulator as on the Mac (CRCs) | - | ff status: proven (host, simulator); not on the unit; `og-port/tests/host_compare.py`, `sim_check.py` | proven | research/knowledge/firmware-facts.md | - | ≤ 2026-11-24 |
| - | The OG's addresses are not on the Field | R246 plugin code uses `0xFF80xxxx` (BF52x L1), `0xFFB0xxxx` (scratchpad), `0x01xxxxxx` (the OG's SDRAM) as immediates (kennel's format doc: "no relocation"); the Field maps none of them (L1 `0x118…`–`0x11b…`, L2 `0x08…`, DDR `0x8…`) | - | ff status: read: an unchanged OG binary faults on the Field; emulator/src/emu.c; kennel `docs/plugin-format.md` | read | research/knowledge/firmware-facts.md | - | ≤ 2026-11-24 |
| - | OG plugins run under the Field's firmware and base | `ogport.pack` (op1r's fmbell and supersaw as level 9 engines; tape, stutter, reverb as level 8 effects on delay, grid, spring; 13,060 bytes): placed, joined (3 names), listed (effects entries 17–19, engines 33–34); `synth 1 rides 'fmbell'`: 5,951 renders, 9,083 cycles at most, 7,745 on average, 0 over; `synth 3 rides 'tape'`: 2,996 calls, 45,744 at most, 44,122 on average, 0 over. The output (SPORT0 slots 0/1) has the played notes at their pitches: 440.0 Hz, 262.0 Hz, then a chord at 220.0 Hz strongest | - | ff status: seen in the emulator; not on the unit; og-port's copy of the emulator (`og-port/emu/`, runs `engine1`, `fx3`), the unit's image and disk | proven | research/knowledge/firmware-facts.md | - | ≤ 2026-11-24 |
| - | An OG effect picked from TE's own list | shift + T3 on synth 1, the blue knob: TE's effect list shows the packs' effects among its own, by name (AMP, CWO, DELAY, FAZER, GRID, MOTHER, NITRO, PHONE, PORTA, PUNCH, REVERB, SPRING, STUTTER, TAPE, …), **4 turn steps an entry**; each entry passed is picked at once (`effect: synth 1 rides 'porta'`, then `… rides nothing now: another effect was picked`). 32 steps from MOTHER: `synth 1 rides 'tape'`; fx train then also runs it as its wagon k1 (`chain synth: … k0 spring on | - | ff status: og-port emulator runs `walk`, `tape5` (shots in `runs/walk/out/shots`); k1 tape on 44861/46189`), i.e. hosted through level 8's list. The output after a 150 ms note: discrete repeats every 0.18–0.19 s decaying over ~4 s | seen | research/knowledge/firmware-facts.md | - | ≤ 2026-11-24 | - | - |
| - | The base keeps only `.sounds` entries it wrote | entries added by hand to `user/pf/.sounds` (another slot's effect or engine) are dropped at the start: `keeps: … 2 let go: their sound changed`; changing the values of an entry the base wrote, and that slot's `fx_type`, is kept | - | ff status: seen in the emulator (the check itself not read); the emulator runs `fx2`, `fx3` | seen | research/knowledge/firmware-facts.md | - | ≤ 2026-11-24 |
| `emulator/` | op1emu | an emulator of the whole OP-1 Field that boots the unit's own image on the owner's Mac: GDB 14.2's Blackfin instruction semantics (`core/bfin-sim.c`, GPL-3) with the Blackfin+ forms added, a memory map, the LDR loader, the CEC, the core timer, SEC, CGU, PINT2, CRC fills, SPORT0 with its DMA, the RTC word, CPLBs; devices answered at firmware functions (yaffs, RSI, I2C, keyboard controller, SPI flash, FM tune); the ROM library in C or the owner's ROM capture. Not in any git repository (`/emulator/` in `.git/info/exclude`); nothing in it touches the unit | tool | - | seen | emulator/README.md; research/emulator.md | all packs (testing) | 2026-11-24 |
| - | speed | 99.7 M instructions a second (M1 Max, one core) after: no trace text formatting (40 % of the time), -O3, profile-guided optimisation, LTO, dispatch tables, NOP slots passed by, a decoded-instruction cache (65,536 entries by address, invalidated per 4 KiB page written), dsp32alu's first-test table, hardware-loop work only at a loop's last instruction; byte-identical results at every step (boot log, frames, shots, 15.6 MB of sound). With the CPLB checks and the loop fix the build is 2.4 to 4 % behind in instructions a second (about 2.5 % the CPLB checking, which `--no-cplb` gives back) but level in unit time a host second: the same 2.2 G instructions now carry the unit to 27.60 s instead of 26.52 s (the loop fix took away cheap jumps) | M instr/s | bench | seen | research/emulator.md; emulator/Makefile | - | 2026-11-24 |
| - | the live view | `emulator/live.sh` / `live.command`: http://localhost:8020/; the device drawn, the screen live, keys/knobs by mouse or computer keyboard, sound through the browser, a WAV of the last 30 s, restart in under a second (the booted emulator forks a session per connection at the unit's 6.000 s: an APFS clone of the disk, the open files reopened). Real time on the idle tape screen (1.00x, paced), 0.90x while the tape plays (frames left out: 15 a second) | tool | live_test.mjs, page_test.mjs | seen | research/emulator.md; emulator/src/live.c; emulator/tools/live_server.py | - | 2026-11-24 |
| - | the live protocol | emulator to server: 'F' a frame (unit ms, 480 x 216 RGB565 row-major, only when changed, at most 120 a unit second), 'A' 8 blocks of sound (16-bit stereo), 'S' status JSON, 'L' a log line; server to emulator: `down N`, `up N`, `turn K S`, `quit`. Server to page: binary 0x01 + ms + zlib(frame); page to server: `{"t":"key"…}`, `{"t":"turn"…}`, `{"t":"reset"}` | protocol | code | read | emulator/src/live.c; emulator/tools/live_server.py | - | 2026-11-24 |
| - | the input script | `--input FILE`: `TIME_MS down\|up\|press KEY`, `TIME_MS turn KNOB STEPS`, `TIME_MS shot NAME`; press = down then up 80 ms later; times in ms of the unit's time; events go in at the main loop's next turn (every 8 ms) | format | code | read | emulator/src/hle_input.c; emulator/README.md | - | 2026-11-24 |
| - | debugging options | `--max N`, `--break PC`, `--trap LO:HI`, `--trace-from N`, `--watch LO[:HI]` (log writes into a range), `--mmr-all`, `--disk DIR`, `--frames MS`, `--json-keys` (every JSON member the firmware asks), `--log-call ADDR` (R0-R2 and the stack's 4th to 8th words of every call), `--rom-trace ADDR`, `--loop-mode N`, `--profile MS` (sample the task and PC every 65,536 instructions), `--rtc host\|now\|DATE`, `--dump-at MS DIR`, `--rom FILE`, `--no-cplb`, `--no-sport`, `--no-dcache`, `--audio-raw FILE`, `--exec-test`, `--decode-test`, `--self-test mult\|cplb`, `--rom-compare`, `--rom-call` | options | code | read | emulator/src/emu.c; emulator/README.md | - | 2026-11-24 |
| - | the disk | `tools/make_disk.py` builds `emulator/disk/` from the newest complete copy of the unit's disk (`unit/dump/<date>/storage-*` with its MANIFEST.tsv), or from the unit's listing with invented stand-ins (`--invented`); the tapes' audio from the owner's export onto `.emmc.img` (`tools/make_tapes.py`); `tools/sync_packs.py` brings newer versions of the same packs from the install page's local packs | tools | code | read | emulator/tools/make_disk.py; make_tapes.py; sync_packs.py | - | 2026-11-24 |
| - | what is invented | the state at entry; the CGU's starting values; the stand-in factory content (with `--invented`); the answers of the codec, the class-D, the keyboard controller (and its silence on most requests), the SPI flash (none) and the OTP serial; the TE at exactly 60 Hz; the CRC fill done at once (on the unit it takes time while the CPU waits); keys going in above the keyboard controller | - | the write-up | inferred | research/emulator.md | - | 2026-11-24 |
| - | what is not modelled | USB, MIDI, Bluetooth (nordic), the UARTs, the eMMC controller itself, timers, the radio's sound, the microphone and line in (silence), cacheability, cycle timing (one cycle an instruction) | - | the write-up | inferred | research/emulator.md | - | 2026-11-24 |
| - | the unit's capture kit | the capture of 2026-11-24 (`unit/capture/2026-11-24/` the ROM; `unit/capture/2026-11-24-run2/` L1, scratch, L2, DDR, a shot and 1,187 log lines, on the tape screen with the tape stopped at the unit's 79.8 s, zcap in zprobe's place) | data | zcap | proven | research/emulator.md | zcap | 2026-11-24 |
| - | public release plan | the owner's plan: bring your own firmware and unit files; GPL-3 because of bfin-sim.c; what must move out of the tree: the LDR, `disk/` and `.emmc.img`, `syms.txt` (names partly from the firmware's strings), `web/te_glyphs.json` (TE's glyph paths), the unit's pictures, `pgo/op1emu.profdata`, `tapes/`, `results/` | plan | the write-up | inferred | research/emulator.md | - | 2026-11-24 |
| - | the third-party OP-1 emulator | `third-party/op1emu_op1emu/gui/ui.json` (MIT): the original OP-1's key scan order, used for the Field's key numbers | reference | - | taken | research/emulator.md | - | 2026-11-24 |
| - | the toolchain's disassembler | `bfin-elf-objdump` 2.29.51 (from open-xy) prints the Blackfin+ 32-bit multiplies | tool | - | read | research/emulator.md | - | 2026-11-24 |
| `unit/capture/<date>/manifest.json` | A capture | `{"format": "op1f-capture", "version": 1, "firmware", "written", "tool", "spec", "files": [{path, bytes, kind, format, base?, size?, about?}]}`; numbers little-endian; files outside every repository | JSON | the kit's spec | read | research/unit-capture.md | emulator | 2026-11-24 |
| `events/stream.bin` | zcap's event stream | Records: u16 length (multiple of 4), u8 kind, u8 0, u64 CYCLES, u32 the task (`pxCurrentTCB`), the body. Kinds: 8 log (level, µs, line), 9 mark (1 first frame, 2 working memory, 3 every 600 frames, 4 a job, 5 a shot, 6 a request), 10 drop; with zcap-hooks 1 kb, 2 i2c, 11 i2c_rep, 3 spi_meta, 4 spi_read, 5 uart_rx; 6/7 part_read / part_write (version 1 only: caller, partition, offset, bytes, buffer, play-head samples << 6, tape mode and track) | binary | the kit's spec | read | research/unit-capture.md | emulator | 2026-11-24 |
| `mmr/<name>.bin` | A register snapshot | u32 count, u64 CYCLES, u32 0, then count × {u32 address (bit 0 set: 16-bit), u32 value} | binary | the kit's spec (never produced on the unit: the step froze it) | read | research/unit-capture.md | emulator | 2026-11-24 |
| `-` | zcap's INFO | magic `0x5041435a`, version 2, flags memory / refused / boot_full / sink / disk / tape_stopped, ring size, head, acked, records, dropped, boot_bytes, cycles, frames, job, missed | JSON (from the unit) | the unit's answers | proven | unit/capture/2026-11-24*/session.jsonl | zcap | 2026-11-24 |
| `-` | What ran on the unit | Run 1 (2026-11-24, ~13:48): boot and rom worked, mmr froze the unit. Run 2 (13:52): boot, memory (L1 A/B, scratch, L2), shot, ddr worked, nothing refused | - | the sessions | proven | unit/capture/2026-11-24*/session.jsonl; research/unit-capture.md | zcap | 2026-11-24 |
| emulator | tapes one block off | `emulator/tools/make_tapes.py` writes map block b at the partition's block b + 1, but the firmware reads block b at b << 17: in the emulator a run of blocks plays the chunk before, a lone block plays silence. A scratch copy written at b matched the owner's export everywhere | emulator only | comparison with the export | proven (emulator fault) | op1f-packs/deck/README.md; research/knowledge/lessons.md | deck checks | 2026-11-24 |
| emulator | timecode after an edit | Stock's timecode read 1:00:04 / 2:00:12 in the emulator where deck read 0:33:04 / 1:06:12: a mixed-mode multiply fault of the emulator; deck right | emulator only | comparison | proven (emulator fault) | research/knowledge/packs-status.md | deck | 2026-11-24 |
| emulator | `--watch` | slows the emulator about five times | - | use | seen | research/knowledge/lessons.md | - | 2026-11-24 |
| emulator | MIDI bridge | The capture kit's copy of the emulator hands MIDI lines to the dispatcher `0x8f010940` from the main thread's loop and answers `midi_out` into a file; the injected call returns to an unused boot ROM address (`0x0400ffe0`) | emulator | our test | seen | op1f-packs/tests/zcap_emulator/hle_cap.c | zcap | 2026-11-24 |
| emulator | CPLB install | In the emulator only the first entry of each CPLB table is installed (an emulator fault); the capture test installs the firmware's whole data table itself | emulator | our test | seen | op1f-packs/tests/zcap_emulator/hle_cap.c | zcap | 2026-11-24 |
| emulator | ROM in the emulator | The emulator answers the ROM's functions in rom.c and maps its tables at `0x04023000`..`0x04025000`; the rest of the 512 KiB is zeros there | emulator | our test | seen | op1f-packs/tests/zcap_emulator/hle_cap.c | zcap | 2026-11-24 |
| markers, lanes (hasis) | the loop flag misread | markers' "LOOP_ON" (`0x8fc23368`) only sets the crossfade flag; lanes reads the crossfade flag as loop on. deck v4's own comment repeated the mistake; v5 corrected it | - | read + the unit | proven | op1f-packs/deck/deck.cpp | deck | 2026-11-23 |
| miditracks (hasis) | silence on a MIDI track | A MIDI track's own mixer channel is zeroed to silence its old audio, so with that track selected the synth monitored through it is silent (workaround: MIDI tracks on 5–8 with 8 tracks) | - | the owner's unit | proven | research/knowledge/packs-status.md | miditracks | 2026-11-24 |
| markers (hasis) | notice box and flags | markers puts its notice box over x 296..471, y 0..31 and hangs its flags in one row at y 52 with poles to the ruler at y 72 when `op1f_lanes_active` answers 1 (lanes' LCARS view); markers 48+ calls `op1f_probe_midi` for every MIDI message before it looks at it | px | markers' code | taken | op1f-packs/deck/deck.cpp; op1f-packs/zcap/zcap_wire.h | deck, zcap | - |
| the owner's Mac | QoS of agent shells | Processes started from agent shells run in a lower macOS QoS band and land on the efficiency cores (the live emulator at 0.43–0.5× for the owner) | - | measured | proven | research/knowledge/lessons.md | - | 2026-11-24 |
| the owner's unit at capture | state | 2026-11-24 13:52, 79.8 s after its start: tape 7, 76.1 BPM, SPD +8, stopped, tape screen (deck 17); beignet the master effect; meter 8, zcap 2; working memory: deck 899,540 bytes at `0x800dd3c0`, zcap at `0x801ba000`, porta's 4,416 at `0x80e04ff8` | - | the unit's capture | proven | research/knowledge/firmware-facts.md (cross-checked with our recipes' sizes) | deck, zcap, amps | 2026-11-24 |
| `unit/capture/*/manifest.json` | capture format | {"format": "op1f-capture", "version": 1, "firmware": "OS 1.7.3+0 (open-field-os.ldr)", "written", "tool": "scripts/capture/capture.mjs, zcap.pack 1", "spec": "research/unit-capture.md, 'The capture's format'", "files": [{path, bytes, kind (events / memory / screen / session), format, base, size, about}]}. Formats named: zcap-stream-1 (zcap's little-endian records), jsonl (decoded), raw, raw-sparse (ddr.bin with ddr-pages.txt), fnv1a-pages (a u32 FNV-1a of each 4 KiB page's 1024 words), rgb565-480x256-columns, png | JSON | read | seen | `unit/capture/2026-11-24-run2/manifest.json` | zcap | 2026-11-24 |
| `unit/capture/2026-11-24/` | first unit capture | only the event stream (10,080 B), the ROM (512 KiB) and the partition table and its json | - | listing | seen | `unit/capture/2026-11-24/manifest.json` | zcap | 2026-11-24 |
| `unit/capture/2026-11-24-run2/` | the unit's full capture | L1 A/B, scratch, L2, DDR (sparse, 51,285 pages), partitions, a tape-screen shot, 5,204 records: 1,187 log lines and 4,017 marks (request 3,855, job 128, tick 31 (a = 600 frames, b a running count), first_frame, memory, shot `b` 27 = the screen id) | - | summary + events | proven | `unit/capture/2026-11-24-run2/events/summary.json` | zcap | 2026-11-24 |
| `unit/capture/2026-11-24-run2/session.jsonl` | session steps | one JSON a line: {mac_ms, info: {magic "5041435a" (the bytes of "ZCAP" little-endian), version 2, memory, refused, boot_full, sink, disk, tape_stopped, ring 8388608 (an 8 MiB record ring), head, acked, records, dropped, boot_bytes, cycles (the unit's CYCLES), frames, job, missed}}, {step: boot / memory / shot}, {memory: {file, lo, hi, bytes, refused, ms}} | JSONL | read | seen | `unit/capture/2026-11-24-run2/session.jsonl` | zcap | 2026-11-24 |
| `unit/capture/2026-11-24-emulator-zcap1-hooks/` | an emulator capture | the same format from the emulator with zcap's hooks: 973 records (kb 501, i2c 184, i2c_rep 52, part_read 67, spi_meta 1, marks 41, logs 127). I2C devices touched: 0x1a (codec, 187 transfers, 152 registers), 0x38 (class-D, 758), 0x11 (FM chip, 4,001), 0x33 (23, one register: a device not named elsewhere), 0x10 (MFi, 2). Keyboard-controller requests 0x33 (499, unanswered in the emulator), 0x73 (payload 03 10), 0x4c. part_read: partition 5 (tape 6) 8,781,824 B in 128 KiB reads with the play-head beside each | - | summary + events | seen | `unit/capture/2026-11-24-emulator-zcap1-hooks/events/summary.json` | zcap, emulator | 2026-11-24 |
| `unit/capture/2026-11-24-emulator-zcap2/` | a second emulator capture | 1,524 records (requests 1,133, logs 249, jobs 130 …), full memory files, a shot | - | summary | seen | `unit/capture/2026-11-24-emulator-zcap2/manifest.json` | zcap, emulator | 2026-11-24 |
| `unit/compare/` | side-by-side pictures | PNG comparisons and notes for packs: meter v5, v8, v9 (stock vs pack: tempo page, arm, level line, click dot, diff maps), deck-tefont (TE-font text against deck's, with `tefont-vs-deck/report.txt`: 39 strings at 0.75/1.5 scales, mean alpha difference 3.63 of 255), deck v15 / v19 (tracks recording/playing, edits, host previews; `stock-clip-rule-notes.txt` = firmware-facts' clip drawing rule), deck v20 (`notes.txt`: emulator runs of lifts, drops, slides, FREE), loop-to-tempo (sync modes 2/3/4, beat match vs free, grid origin) | PNG, text | listing + notes | seen | `unit/compare/` | meter, deck | 2026-11-24 |
| `unit/audio/` | recordings | three 24-bit stereo 44.1 kHz WAVs (stock vs cedar soft ×2, tines key-ups) | WAV | header | seen | `unit/audio/` | cedar, tines | 2026-11-23 |
| `unit/usb/` | USB descriptors | macOS ioreg and system profiler text of the unit in normal mode (vendor 0x2367, product 0x8102; serial left out of the notes) | text | read | seen | `unit/usb/` | - | 2026-11-24 |
| `unit/install-folder/` | the install's working folder | helper log and state, the disk listings before and after, `open-field-os.ldr` (= the disk's os.ldr), `open-field-pad.bin`, `os-1.7.3-yours.ldr` (the stock file), `packs/`, `plan.json`, `page.json`, and the 21 **stock** logs taken off the unit at install time (2026-09-07 .. 2026-11-22) | - | listing | seen | `unit/install-folder/` | install page | 2026-11-22 |
| `unit/backups/install-2026-11-22/` | backup | the owner's firmware backup and the same install records | - | listing | seen | `unit/backups/` | - | 2026-11-22 |
| `unit/shots/marker-move/contact.png` | markers' marker move | ten deck frames (960 × 1080 contact sheet) of "PRE MOVED", loop 1.1–14.1, timecodes 0:02:10..0:26:13 | PNG | viewed | proven | `unit/shots/marker-move/` | deck, markers | 2026-11-23 |
| `-` | TE's date names | Tapes, snapshots and saved sounds are named `YYYY-DDD#NN` (year, day of the year 001..366, a counter): e.g. snapshot presets `2025-296#01.json`, the tapes' labels in tape_index.json; format string `user/audio/preset_%s/snapshot/%s#%02i.raw` | text | listing | seen | `unit/dump/2026-11-24/storage-00010001/user/` | - | 2026-11-24 |
| `-` | user sound folders | `user/synth_presets/user1..user22` exist empty beside `user`: the owner's folders (TE says "you may create folders here" in MTP) | folders | listing | seen | `unit/dump/2026-11-24/storage-00010001/user/synth_presets/` | - | 2026-11-24 |
| `content/guide/` | built-in guide | one chapter of 12 pages (RGB565 run-length pictures, inferred) indexed by index.txt | - | read | seen | `unit/dump/2026-11-24/storage-00010001/content/guide/` | - | 2026-11-24 |
| `docs/firmware-interfaces.md` | open-field's page of firmware functions | 102 functions bound in open-field's sources, 50 described by subject (log, files, JSON, texts and memory, screens, keys), 52 listed with type and binding files only. Made by `tools/interfaces.py` from the sources and `profiles/op1f-1.7.3-interfaces.json` (which holds the same words: name, group, what, thread). | page | the page itself | taken | `docs/firmware-interfaces.md`, `profiles/op1f-1.7.3-interfaces.json` | - | - |
| `third-party/LaP0573_open-field-packs/firmware-interfaces.md` | Faust's page | 129 functions bound in Faust's sources, 33 described, 96 listed with type and files; made by the same tool from `firmware-interfaces.json`. | page | the page itself | taken | `third-party/LaP0573_open-field-packs/firmware-interfaces.md` | - | - |
| LDR records 307, 309 | 1.7.0 record numbers | Faust's comments place audio_clipboard.cpp / tape_c.cpp in record 307 and the USB/MTP code, the help and signal-flow screens and TapeScreen in record 309 of the 1.7.0 file (1.7.3's file has 313 records) | record index | comment (1.7.0 form) | inferred | `third-party/LaP0573_open-field-packs/8 tracks/build_d_clip.cpp`, `third-party/LaP0573_open-field-packs/8 tracks/build_d_mtp.cpp` | - | - |
| Faust's "sections 29.1, 30.1, 31.1" | his notes | sidechain's key-dispatch facts were read in sections of Faust's own notes, which are not published | reference | comment | - | `third-party/LaP0573_open-field-packs/sidechain/build_r4b_duck.cpp` | - | - |
| - | the effect list's order | The unit's own effect list shows its rows sorted by name in byte order; the factory catalog's fx_types order is another (delay..fazer as the enumeration) | - | Faust's R6b (M1) | taken (Faust's fx train) | `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp` | fx train (Faust) | - |
| - | the firmware's enumeration vs the catalog | Effect types 0..10 in the firmware: delay, grid, punch, phone, spring, mother, nitro, cwo, vocoder, terminal, fazer; LFO kinds 0..5: tremolo, value, random, element, midi, velocity (catalog ids = kind + 1) | - | Faust's code | taken (Faust's fx train, lfo) | `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp`, `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp` | fx train, lfo (Faust) | - |
| - | the master effect | The master has its own producer (index 1, storage `0x11906af8`, slot `0x84a03c88`, byte `0x84a0156c`) and runs on the stereo sums; fx train leaves it alone | - | Faust's read | taken (Faust's fx train) | `third-party/LaP0573_open-field-packs/fx train/build_h_fx.cpp` | - | - |
| - | sound slots | Eight synth slots and eight drum slots, each a record with a JSON document; sixteen in all | - | Faust's code | taken (Faust's fx train) | `third-party/LaP0573_open-field-packs/fx train/build_r6c_chain.cpp` | fx train, lfo (Faust) | - |
| - | open-xy | open-field's toolchain and `tooling/formats.py` come from the MIT project open-xy (commit `f10f6bd`) | - | docs | taken | `docs/build.md` | - | - |
| - | official update | an official TE update replaces open-field's firmware with the maker's; 1.7.0 units are updated with TE's own update first | - | docs | taken | `README.md`, `docs/guide.md` | - | - |
| - | factory reset key | the developer menu's `1` is a factory reset that erases recordings and sounds and asks nothing; `3` resets a calibration | - | docs | proven | `docs/guide.md` | - | - |
| markers 60 | `0x8f010940`, `0x8fc8265c`, `0x8fc22af0`, `0x8c0b2e7a` | pack (version): markers 60; firmware places: `0x8f010940`, `0x8fc8265c`, `0x8fc22af0`, `0x8c0b2e7a`; reads / calls: tape state, clip store, loop words, set position, loop setters, edit queue, lift-all / drop-all, undo records and maps, partition io, MIDI out, view and scale, frame buffer | - | - | - | - | - | - |
| miditracks 31 | `0x8c0b54ba`, `0x8c0b2e8a`, `0x8d505a1c`, `0x8f00a62c`, `0x8f00a870`, `0x8fc231a4`, `0x8fc2324c` | pack (version): miditracks 31; firmware places: `0x8c0b54ba`, `0x8c0b2e8a`, `0x8d505a1c`, `0x8f00a62c`, `0x8f00a870`, `0x8fc231a4`, `0x8fc2324c`; reads / calls: note funnel, Midi noteOn/Off, mutes and gains, clip store add / query, PATTERN / ENDLESS objects, file functions, set position | - | - | - | - | - | - |
| snap 6 | `0x8c0cd848`, `0x8c0cd9c4`, `0x8c0cddb0`, `0x8f008908`, `0x8f00872e`, `0x8c0b54b2` | pack (version): snap 6; firmware places: `0x8c0cd848`, `0x8c0cd9c4`, `0x8c0cddb0`, `0x8f008908`, `0x8f00872e`, `0x8c0b54b2`; reads / calls: note funnel, playhead, tempo, record state | - | - | - | - | - | - |
| recstart 11 | `0x8c0b2e9a` | pack (version): recstart 11; firmware places: `0x8c0b2e9a`; reads / calls: record state, input block, threshold, key queue | - | - | - | - | - | - |
| snowtrain 17 | `0x11a052e6`, `0x11a03e68`, `0x11a0829a` (only while 8 tracks is away) | pack (version): snowtrain 17; firmware places: `0x11a052e6`, `0x11a03e68`, `0x11a0829a` (only while 8 tracks is away); reads / calls: TE's effect slots, effect constructors, tape mixer, per-track buffers, json functions, heap | - | - | - | - | - | - |
| synthbus 1 | `0x11a052a2` | pack (version): synthbus 1; firmware places: `0x11a052a2`; reads / calls: the synth bus | - | - | - | - | - | - |
| autotune (TUNE) 27/28 | `0x11a057ee`, `0x11a052a2` (only while synthbus is away) | pack (version): autotune (TUNE) 27/28; firmware places: `0x11a057ee`, `0x11a052a2` (only while synthbus is away); reads / calls: input block, mic toggle / input state, the synth bus | - | - | - | - | - | - |
| lanes 28, cherd 37, seqbank 16, zprobe 5, wagons 13, beignet 2, clarinet 11, lilith 12 | none | pack (version): lanes 28, cherd 37, seqbank 16, zprobe 5, wagons 13, beignet 2, clarinet 11, lilith 12; firmware places: none; reads / calls: lanes: clip store, view, popups registry, input words; cherd: base level 5 only (1.7.3); seqbank: sequencer objects; zprobe: log sink, USB MIDI out, heap; wagons: tempo and tick counter; beignet: nothing | - | - | - | - | - | - |
| - | TE's web drum utility | `teenage.engineering/apps/drum-utility` exports Field drum kits; it pads every sound with trailing silence equal to its length and wedges on 24-bit input |  | vxsx's tests | taken (vxsx) | `third-party/vxsx_op-1-field-drum-utility/references/format.md` | - | 2026-06-20 |
| - | TE FieldKit | TE's desktop app reaches the Field through libusb (exclusive owner of the interface), sends the SysEx greet at every connect and the mode command to enter MTP |  | FieldTapeKit | taken | `third-party/jnjosh_FieldTapeKit/research/PROBE-NOTES.md` | - | 2026-11-17 |
| - | OP-1 original stock names (comparison) | OG engine `type` names: cluster, digital, dna, drwave, dsynth, fm, iter, phase, pulse, sampler, string, voltage; drum: drum, dbox; OG LFOs: bend, crank, element, midi, random, tremolo, value (the Field's list: random, element, midi, tremolo, value, velocity) |  | co-op's profile | inferred (OP-1 original) | `third-party/coldsoldr_co-op/web/src/core/profiles/op1-stock.ts` | - | 2026-11-22 |
| `0x80000000` | DDR is executable | the instruction CPLBs I3–I6 cover `0x80000000`..`0x8fffffff` (above), so code copied into working memory can run, after a data-cache flush and an instruction-cache invalidate of its lines | - | ff status: inferred (not tried); the CPLB table | inferred | research/knowledge/firmware-facts.md | - | ≤ 2026-11-24 |
| `0x84020c4c` | Raw eMMC partitions | table of 16 x 20 bytes at `0x84020c4c` (+4 start, +8 size in 512 KiB units, +0x10 open); tape N = partition N-1 at 4 GiB + (N-1) GiB, 1 GiB each | - | ff status: Read in the emulator's memory; `src/disk/emmc_partition.cpp`; read `0x8d5004bc` (partition, offset, len, buffer), RSI block functions `0x8c06004c`, `0x8c0600d8`, writes `0x8c060ad8`, `0x8c060b88` | read | research/knowledge/firmware-facts.md | - | ≤ 2026-11-24 |
| `0x8c0e3684` | i2c_transfer's arguments | `0x8c0e3684 (dev, reg, width, bytes, buffer, a5, a6, tx, a8)`: nine, six on the stack (`[FP+0x14]..[FP+0x28]` after its LINK); its first 8 bytes LINK, push, SP adjust | - | ff status: Read; the device `0x11` caller `0x8c0e10a8` passes (0x11, 0, width, count, buffer, 0, 1, R1, 3) | read | research/knowledge/firmware-facts.md | - | ≤ 2026-11-24 |

> **New facts go in [os/](os/README.md); this file is kept for its history.** The OS atlas (`research/knowledge/os/`, 2026-11-24) holds everything here, merged by topic with the other sources. Add new facts to the atlas's topic files, not here.

*(ff, under "General")*

Addresses and meanings found in the owner's own firmware (`unit/backups/install-2026-11-22/os-1.7.3-yours.ldr`), with how each was found. **Proved** means seen on the unit (a log or a screenshot). **Read** means read in the firmware with the tools in `tools/` (`bfin_sweep.py`, `ldr_xref.py`, `bfin_callers.py`) over the records in `research/meter/rec`. **Taken** means taken from another author's working pack.

*(ff, under "General")*

How to read the firmware: see [workflow.md](workflow.md#reading-the-firmware).

*(ff, under "General")*

All **read** in the owner's firmware unless marked; **proved in the emulator** means the firmware ran past it in `emulator/` (not on the unit).

*(ff, under "The processor and the boot (found while building the emulator, 2026-11-24; see ../emulator.md)")*

Same marks as above: **Read** in the owner's firmware, **proved in the emulator** = the firmware ran past it in `emulator/`, never on the unit.

*(ff, under "The processor and the boot (found while building the emulator, 2026-11-24; see ../emulator.md) / Devices, threads and keys (found while building the emulator, 2026-11-24, second part)")*

Same marks: **Read** in the owner's firmware (`bfin_sweep`, `ldr_xref`, `bfin_callers` over `research/meter/rec`), **seen in the emulator** = the firmware's own code did it in `emulator/` (not the unit).

*(ff, under "Found while building the capture kit (zcap, 2026-11-24; see ../unit-capture.md)")*

Marks: **Reference** = the ADSP-BF70x Blackfin+ Programming Reference (rev 1.0); **measured on the ROM** = the boot ROM's own code (the owner's capture) run in the emulator against rom.c (`op1emu --rom-compare`, `--rom-call`); **capture** = the unit's memory at 79.8 s (`unit/capture/2026-11-24-run2`).

*(ff, under "Found comparing the emulator with the unit's capture (2026-11-24; see ../emulator.md, "Fidelity against the unit")")*

**The tape engine's reads (2026-11-24, for os/tape.md)**: `0x8d500688 (partition, byte offset, bytes, buffer, track, segment, ...)`, called from `0x8fc21c96` (the tape cache's filler) with partition = tape − 1, offset = map[track][segment] << 17, 128 KiB, the buffer = the cache slot's data + track × 128 KiB (e.g. `0x8f621280`, `0x8f641280`, `0x8f681280` for tracks 0, 1, 3 of one slot); a partition entry at `0x84020c4c + 20 × partition` (+4 start, +8 size, both in 512 KiB units; +0x10 open); the offset and length are checked against the size (`<< 19`); an unaligned head or tail goes through a 4 KiB bounce buffer at `0x08023ae0` (L2); the sectors, start × 1024 + offset / 512, go to the RSI driver (`0x8c060fa8`, which calls the block reads `0x8c06004c`/`0x8c0600d8`). Seen in the emulator (proven by the audio landing right); read.

*(ff, under "From the OG port study (og-port, 2026-11-24): the Field and the OG OP-1's R246 / The Field and OG plugins (proven off the unit, og-port's prototype)")*

From Faust's open-field-packs (`third-party/LaP0573_open-field-packs/`) and open-field's interface pages, profiles, change list, methods and example profiles. OS 1.7.3 unless a row says otherwise.

*(faust-interfaces, under "")*

Method: a grep of every repository for Field firmware addresses (`0x8…`, `0x11[89ab]…`), "1.7.x", "Field", tape/MTP/SysEx words, then the READMEs and the relevant sources read. Nothing was run. Dates are each clone's last commit.

*(thirdparty, under "")*

## Open questions

- None recorded yet.

## Contradictions

See [contradictions.md](contradictions.md#open-field-and-other-authors-sources).

## Sources

- `docs/build.md`
- `docs/firmware-interfaces.md`
- `docs/guide.md`
- `emulator/Makefile`
- `emulator/README.md`
- `emulator/src/live.c`
- `emulator/tools/live_server.py`
- `emulator/tools/make_disk.py`
- hasis field-packs (private): third-party/hasis_field-packs (origin/main)
- `op1f-packs/deck/README.md`
- `op1f-packs/deck/deck.cpp`
- `op1f-packs/tests/zcap_emulator/hle_cap.c`
- `op1f-packs/zcap/zcap_wire.h`
- `packs/cherd/cherd_pack.cpp`
- `packs/miditracks/mt_edit.h`
- `packs/seqbank/seqbank_core.h`
- `packs/seqbank/seqbank_pack.cpp`
- `profiles/op1f-1.7.3-interfaces.json`
- `research/emulator.md`
- `research/existing-mods.md`
- `research/hasis-releases-2026-11-24.md`
- `research/knowledge/firmware-facts.md`
- `research/knowledge/lessons.md`
- `research/knowledge/packs-status.md`
- `research/master-fx-train.md`
- `research/unit-capture.md`
- `research/waveforms.md`
- `third-party/LaP0573_open-field-packs/8`
- `third-party/LaP0573_open-field-packs/firmware-interfaces.md`
- `third-party/LaP0573_open-field-packs/fx`
- `third-party/LaP0573_open-field-packs/lfo/build_i_lfo4.cpp`
- `third-party/LaP0573_open-field-packs/sidechain/build_r4b_duck.cpp`
- `third-party/coldsoldr_co-op/web/src/core/profiles/op1-stock.ts`
- `third-party/jnjosh_FieldTapeKit/research/PROBE-NOTES.md`
- `third-party/vxsx_op-1-field-drum-utility/references/format.md`
- `unit/audio/`
- `unit/backups/`
- `unit/capture/2026-11-24*/session.jsonl`
- `unit/capture/2026-11-24-emulator-zcap1-hooks/events/summary.json`
- `unit/capture/2026-11-24-emulator-zcap2/manifest.json`
- `unit/capture/2026-11-24-run2/events/summary.json`
- `unit/capture/2026-11-24-run2/manifest.json`
- `unit/capture/2026-11-24-run2/session.jsonl`
- `unit/capture/2026-11-24/manifest.json`
- `unit/compare/`
- `unit/dump/2026-11-24/storage-00010001/content/guide/`
- `unit/dump/2026-11-24/storage-00010001/user/`
- `unit/dump/2026-11-24/storage-00010001/user/synth_presets/`
- `unit/install-folder/`
- `unit/shots/marker-move/`
- `unit/usb/`

## The OG OP-1 and USB host, tapes on a drive (2026-11-30, the tapes and USB host study)

The web facts were gathered by a research agent and its saved pages checked by search for the quoted words; nothing of the OG was run.

| Address / file | Name | What it is and does | Type, units, range | How found | Conf. | Source | Used by | Date |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `og-port/fw/op1_246/OP1_vdk.ldr` | TE's last OG firmware has no USB host | R246's texts name only the device stack (`..\\ext\\smx_usbd\\XUSBD\\…`, `smxUSBD-Blackfin`, `smxUSBD MIDI initialization failed`, `smxUSBD MS initialization failed`, `MassStorage`, `OP-1 Disk`). No smxUSBH text, no host class driver. TE's release notes to #246 add no host either (#243: USB audio as a device) | - | `og-port/scan/r246_strings.json` searched; TE's downloads page (web) | read (the strings); taken (the notes) | research/reports/2026-11-30/tapes-and-usb-host.md | - | 2026-11-30 |
| `/tape/track_1.aif`..`track_4.aif`, `/album/side_a.aif`, `side_b.aif` | the OG's "tapes on USB" in TE's firmware is the disk mode | The OG is the drive: in COM, DISK makes it a mass-storage device whose FAT image (built from yaffs on NAND: `Creating FAT image, this takes a few minutes...`, `fat_manager.cpp`, `usb_ms_yaffs.cpp`, FatFs, libaiff 5.0) shows the four tape tracks and the album sides as AIFF files. TE's guide: 6 minutes at 44.1 kHz, 16 bits. There is one tape | files | R246's texts; TE's OG guide (web) | read; taken | research/reports/2026-11-30/tapes-and-usb-host.md | - | 2026-11-30 |
| - | the OG as a USB host exists in a mod: OPUS 2 beta 5 | LizardMan's OPUS for R246 (its guide, dated 2026-11-23): with a mini-USB OTG adapter (its ID pin, pin 4, grounded) the OG hosts a class-compliant MIDI keyboard, a FAT32 flash drive or a mouse. The drive holds sounds and numbered whole-unit backups (the tape, sounds, sequences, mixer, settings, plugins), and tape undo history (up to 50 steps). Limits it states: no hubs; the OP-1 runs on its battery while a device is in (no charging). It is backup and restore of the one tape, not tapes played from the drive. How it does host and FAT (its own stack or one found in R246) is not said in its guide and its sources were not read | - | https://opus-op1.pages.dev/guide/opus2-beta5.pdf, https://github.com/LizardMan245/opus, op-forums thread 32014 (web agent; the guide's saved text searched) | taken | research/reports/2026-11-30/tapes-and-usb-host.md | - | 2026-11-30 |
| - | the OG's chips | ADSP-BF524 (the bootloader's own words per the forum: BF524C2), Micron 4 Gbit SLC NAND (512 MB), 64 MB mobile SDRAM; VDK, yaffs2, sqlite3. The BF52x's USB block is the same family of dual-role core as the BF70x's. Micro Digital's public guide says its BF52x host driver has no isochronous transfers, no external hubs and one device | - | op-forums "Custom Firmware on the OP-1"; smxUSBH user's guide (web) | taken | research/reports/2026-11-30/tapes-and-usb-host.md | - | 2026-11-30 |
| - | TE ships host mass storage on a sibling | The TX-6's notes: 1.1.4 "usb mass storage disk record/playback for 24-bit 48 kHz stereo wav files", 1.3.0 "improve mass storage disk performance". So TE's field line has the class driver and a file system on a host port; the Field's 1.7.3 image was built without it. TE's Field notes and guide name only audio and MIDI as host classes; no report of anyone trying a drive on a Field was found, and no mod for more than eight tapes | - | https://teenage.engineering/downloads/tx-6, /downloads/op-1/field (web agent) | taken | research/reports/2026-11-30/tapes-and-usb-host.md | - | 2026-11-30 |
