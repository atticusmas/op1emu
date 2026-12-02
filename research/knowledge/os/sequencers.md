# The sequencers: ENDLESS in depth (OS 1.7.3+0)

TE's sequencers as the firmware keeps them: the one controller of the sequencers' screen, the seven sequencers' own controllers, and ENDLESS read through: its screen (48, `endless.svg`), its recorder, its sequence object, its player, its knobs and its file. Started 2026-11-30 for loom (`op1f-packs/loom`: ENDLESS with a step back and a bank; research/reports/2026-11-30/endless-study.md). Earlier sequencer facts are in [other.md](other.md), [ui-screens.md](ui-screens.md) ("The sequencer screens"), [tempo-sync.md](tempo-sync.md) and [audio.md](audio.md) (the base's own sequencer places).

**Start here:**

- **ENDLESS's sequence is one object a side**, `0xcb28` bytes, first word `0x8490aaf4`: `0x8fc93348()` answers the one of the mode the unit is in (synth `0x84ca99a4`, drum `0x84cdc644` seen). +0x18 how many notes are held while recording; +0x1c five words: timing, swing, play mode, euclidean, its offset; +0x30 up to 999 steps of 0x34 bytes: four notes of three words (semitone from F, signed; length in steps; velocity; all ones where there is no note), then the step's note count (0: a rest); +0xcb1c the step count.
- **The recorder writes behind the last step and nowhere else.** Shift + a note key adds a step with that note (more keys while one is held join the step, up to four); shift + `>>` (key 37) adds an empty step and makes every held note one step longer (alone: a rest; with a key held: a tie); shift + `<<` (key 36) drops the last step. The first note or rest after shift went down clears the sequence (the byte `0x8400ebe4`), shift + `<<` does not.
- **The screen's big number is the step count** (white), the step being played while it plays, and red while shift is held: 0 until a recording has begun (the byte `0x84c9ba44`), then the count.
- **A pack can edit a step in the middle with one word**: lower the count to the step, and the unit's own recorder, sound and screen work there; the steps behind stay in the object, uncounted, until the count is put back (loom). Writing whole sequences under a running player: hasis's order (seqbank), proved on units.
- **Free on ENDLESS's screen**: shift + the green knob (the turn table's entry 5 does nothing), the clicks of the blue, green and white knobs (only the red click, key 57, is read: HOLD), the help key. A knob's click is preceded by the knob's raw press (61..64) in the events a pack is offered.
- ENDLESS's knobs keep their own values (six parameter objects in its controller): after writing the object's five words call `0x8c0b8acc(controller)`, as the screen does when it opens, or the next turn starts from the knob's old place.
- The unit saves the sequence into `user/op1.json` (`sequencers.endless_synth`, `endless_drum`) about a second after `0x8fca1ed2(object)`.

## The sequencers' controller and the seven sequencers

| Address | What | Detail | How found | Conf. | Used by | Date |
| --- | --- | --- | --- | --- | --- | --- |
| `0x08018d2c` | the one controller of the sequencers' screen | table `0x8401011c`; +4 = 7 (the mode's id while a sequencer screen is up); byte +9 the synth's sequencer switched on, byte +8 the drum's (the choice by the mode word `0x84d21088`: 0 the synth). It hands every event on to the picked sequencer's own controller, and shift + key, key up and turns only while that side's switch is on | read (`0x8c0c1000` its "is on", `0x8c0c10e8` / `0x8c0c1120` / `0x8c0c1158` the three hand-ons); hooligan333's endless midi (tried on a unit) | read; proven for +9 (endless midi) | loom, endless midi | 2026-11-30 |
| `0x08018d38` | the seven sequencers' own controllers | seven words, by sequencer id: `0x8c1fc9c0`, `0x8c25a628` (ENDLESS, id 1), `0x08018d94`, `0x8c25a540`, `0x8c25a6f8`, `0x8c25a748`, `0x8c25a838` in the emulator's dump | dump; `0x8c0c109c` reads it by the id `0x8fc97818()` answers | seen | loom, endless midi | 2026-11-30 |
| `0x84d1cccc`, `0x84d1ccd0` | the picked sequencer's id, synth and drum | PATTERN 0, ENDLESS 1, FINGER 3 (seqbank) | hasis's seqbank; loom's emulator runs | taken; seen (1 for ENDLESS on both sides) | loom, seqbank, endless midi | 2026-11-30 |
| `0x8c0c1240` | the screen entered | calls the picked controller's slot +0x1c, then switches that side's sequencer ON (`0x8c0c11b8(this, 1)`) unless its argument is 10. So the sequencer key from another screen always leaves the sequencer on; the key again on its screen toggles (`0x8c0c1224`) | read; emulator (first press: on; second: SEQ OFF) | read; seen | loom's soak script | 2026-11-30 |
| `0x8c0c11b8` | switch a side's sequencer on or off | (this, on): writes the byte (+9 synth, +8 drum), calls the controller's slot +0x28, then four notice functions (`0x8fc977c0`, `0x8fc68224`/`0x8fc6818c` the SEQ OFF notice, `0x8fc3554c`/`0x8fc34e8c`) | read | read | - | 2026-11-30 |
| - | the sequencer list (shift + sequencer) | rows on the drum: ARPEGGIO, ENDLESS, FINGER, PATTERN, SKETCH, TOMBOLA; on the synth HOLD between FINGER and PATTERN. One row per four detents of the blue knob; the choice is kept at once (`seq: the choice of sequencers kept: synth 'endless', drum 'endless'`, the base's line); the sequencer key then opens the picked one's screen, switched on | emulator shots (scratch run g1, g2) | seen | loom's soak | 2026-11-30 |

## ENDLESS's controller (table `0x8400ec58`, object `0x8c25a628`)

| Slot | Function | What it does | How found | Conf. |
| --- | --- | --- | --- | --- |
| +0x0c | `0x8c0b85ee` (this, key record) | A key without shift. Keys under 38: not taken. 38 (shift going down): asks the player `0x8fc93da8`, stops what plays (the player's slot +0x1c) and sets the player's byte +8. 57 (the red click): HOLD on or off, when the sequence has steps (`0x8fc93e38`). Nothing else is read: the blue, green and white clicks (54..56) and help are free | read; emulator (clicks 54..56 and help change nothing) | read; seen |
| +0x10 | `0x8c0b8700` (this, key record) | **The recorder: a key with shift.** Nothing while HOLD is on (`0x8fc93b24`, the byte `0x84d0f321`). Key 36: `0x8fc9292c` (drop the last step). Key 37: begin, then `0x8fc92708` (a new step). A note key (`0x8fc9f7be` says so): the key onto the controller's own list of held keys (`0x08018ad8`: +4 begin, +8 end, +0xc room), begin, `0x8fc92804(object, key, velocity)`, then the note is sounded: key to semitone `0x8fc9f9e4`, the note record `0x8f007d68`, note on `0x8f008388` | read; emulator; hooligan333's notes | read; seen |
| +0x14 | `0x8c0b8964` | a key up: the note off, the key off the lists | read (its callers of `0x8fc92674`, `0x8f008518`) | read |
| +0x18 | `0x8c0b8330` (this, knob, turn) | The knobs, through the table `0x8400ef2c` of eight entries (4..7 are the knobs with shift): 0 timing, 1 swing, 2 euclidean, 3 hold (a turn), 4 shift + blue (two bytes of the object, +0xcb20 / +0xcb21: an icon pair in place of the timing; not followed further), **5 shift + green: nothing**, 6 shift + white (the euclidean's offset), 7 shift + red (the play mode, 0..2) | read; emulator shots (scratch run s2) | read; seen |
| +0x1c | `0x8c0b8b94` | the screen entered: the knobs' values from the object (`0x8c0b8acc`), the player's byte +9 = 1 | read | read |
| +0x20 | `0x8c0b8898` | the recording ends (shift up, the screen left): every held key's note ended, the held list emptied, `0x8c0b8854`, the player's byte +9 = 0 | read; emulator (the next shift shows 0 again) | read; seen |
| +0x24 | `0x8c0b7ebc` | answers 0x30: its screen is 48 | read | read |
| +0x28 | `0x8c0b7f10` (this, on) | switched on or off: the screen's byte `0x84c9ba45`, `0x8fc977c0`; off: the player's slot +0x1c | read | read |
| - | `0x8c0b86c0` | "a recording begins": the screen's byte `0x84c9ba44` = 1; when the byte `0x8400ebe4` is set, clear the whole sequence (`0x8fc929fa`) and reset the byte. Called before a note and before a rest, not before a delete | read; emulator (shift + `<<` after a new shift drops one step and clears nothing) | read; seen |
| - | `0x8c0b8854` | "a recording ended": `0x8400ebe4` = 1, `0x84c9ba44` = 0, and **when no step holds a note (`0x8fc92638`) the whole sequence is cleared** | read | read |
| - | `0x8c0b8acc` (this) | **the six knob values set from the object**: timing by a search of the table `0x08018ae8` (96, 48, 32, 24, 16, 12, 8), swing, euclidean, the offset (its most from the table `0x08018960`), the play mode, HOLD from `0x8fc93b24`. Each through the parameter's setter `0x8c0b6900(parameter, value)`, which calls `0x8c053a50` with a text when the value is outside the parameter's least and most | read; emulator (scratch run t3: a slot's timing shown, and four detents of blue went on from it) | read; seen |

The six parameters lie in the controller at +0x08 (timing), +0x28 (swing), +0x48 (euclidean), +0x68 (offset), +0x88 (play mode), +0xa8 (hold), 0x20 bytes each, table `0x8400e7e4`: +0x0c units a value (4 for timing, play mode and hold, 1 for the others), +0x10 the position (value x units), +0x14 the least, +0x18 the most. Seen: timing 0..24 (index 0..6 x 4), swing 20..80, euclidean 0..47, offset 0..2 at euclidean 1 and 0..4 at 3, play mode 0..8 (0..2 x 4), hold 0..4. A turn is added by `0x8c0b67c8(parameter, turn)`, which answers not 0 when the value changed; the value is position / units (`0x0402058c`, the ROM's divide).

## ENDLESS's sequence object (class word `0x8490aaf4`, `0xcb28` bytes)

| Offset | What | Type, range | How found | Conf. |
| --- | --- | --- | --- | --- |
| +0x00 | the class word `0x8490aaf4` (table: `0x8fc935c0`, `0x8fc93648`, `0x8fc92bc8`) | - | dump; seqbank | seen |
| +0x08..+0x14 | pointers to the note records held down while recording (into the last step) | up to 4 | read (`0x8fc92804`, `0x8fc92674`) | read |
| +0x18 | how many are held | 0..4 | read; seqbank (`EN_HELD_COUNT`) | read |
| +0x1c | timing | pulses of the 96-a-beat clock: 96, 48, 32, 24, 16 (shown 1/16T at the start of the owner's disk), 12 (1/32), 8 (1/32T) | dump; the table `0x08018ae8`; `op1.json` | seen |
| +0x20 | swing | 50 = none; 20..80 (the knob's range) | dump; shots | seen |
| +0x24 | play mode | 0..2 | read (entry 7 of the turn table); seqbank | read |
| +0x28 | euclidean | 0..47 | read (`0x8fc92a44`), dump | seen |
| +0x2c | the euclidean's offset | set by `0x8fc92a44` from the table `0x84ca982c` | read | read |
| +0x30 + 0x34 x step | a step: four notes x { semitone (signed; 0 = F, the lowest key; endless midi stores any), length in steps (1; a tie makes it 2, 3, ...), velocity (0..127) }, all ones in an unused place; +0x30 the step's note count, 0..4 (0: a rest) | words | read (`0x8fc92804`, `0x8fc92708`); dumps after scripted entry (a chord tied: two notes of length 2) | proven (emulator) |
| +0xcb1c | the step count | 0..999 | read; dumps; seqbank | proven (emulator) |
| +0xcb20, +0xcb21 | two bytes the shift + blue turn sets (an icon pair shows in place of the timing) | bytes | read; shot | read; meaning open |
| +0xcb22 | 1 in the synth's objects, 0 in the drum's | byte | dump; seqbank (`synth_byte`) | seen |
| +0xcb24 | 0..3: which of four copies | word | dump | seen |

- **Four copies a side.** The dump holds eight such objects, `0xcb28` apart from `0x84ca99a4`: four of the synth (`0x84ca99a4`, `0x84cb64cc`, `0x84cc2ff4`, `0x84ccfb1c`), four of the drum (`0x84cdc644`, `0x84ce916c`, `0x84cf5c94`, `0x84d027bc`), all loaded alike from the one `endless_synth` / `endless_drum` of the file. Only copy 0 changed under recording; the words `0x84ca9814` (synth) and `0x84ca9818` (drum), 0 in every dump, are read by the getter and look like the copy's number (seqbank logs them as "endless slots"). What picks another copy was not found (negative: no key or knob of the screen in the emulator runs changed them).
- The getter `0x8fc93348` builds the objects at its first call (bytes `0x84ca981c`, `0x84ca9824` say "made"): call it only once ENDLESS's screen has been up (the unit has called it by then).

## The recorder's functions (the object's)

| Address | Signature | What it does | Conf. |
| --- | --- | --- | --- |
| `0x8fc92708` | (object) | **A new step**: nothing at 999; the step at the count made empty (four notes all ones, count 0), the count + 1, every held note's length + 1; `0x8fca1ed2` | read; proven in the emulator by the model replay (loom's soak A1: 235 holds of shift) |
| `0x8fc92804` | (object, key, velocity) | **A note**: with no note held, a new step first; then into the last step unless it has four notes, four are held, or the semitone is there already: the note { semitone, 1, velocity }, the step's count + 1, the record onto the held list, held + 1; `0x8fca1ed2` | read; proven (the same) |
| `0x8fc9292c` | (object) | **The last step dropped**: held = 0, the count - 1, the dropped step's note count 0 (its notes stay in memory); `0x8fca1ed2` | read; proven (the same) |
| `0x8fc929fa` | (object) | **Clear**: every counted step's note count 0, the count 0, held 0 | read |
| `0x8fc92638` | (object) -> 0 / 1 | does any counted step hold a note | read |
| `0x8fc92674` | (object, key) | a held key's record off the held list | read |
| `0x8fc92a44` | (object, euclidean) | the euclidean set, its offset from the table | read |
| `0x8fc93348` | () -> object | the object of the mode the unit is in | read; proven (seqbank on units; loom in the emulator) |
| `0x8fca1ed2` | (object) | "to be saved": the unit writes `user/op1.json` about a second later (seen: the file holds the edit 2 s after) | seqbank; emulator |

## The player

| Address | What | How found | Conf. |
| --- | --- | --- | --- |
| `0x8fc93c14` | () -> the player of the mode the unit is in: `0x84d10b98` the synth's, `0x84d0f4ac` the drum's (class `0x8490b094`, `0x16ec` bytes apart) | read; seqbank | read; seen |
| player +0x10 | the step it plays (compared with the object's count at five places of the tick, `0x8fc94472`..`0x8fc94522`) | read; seqbank | read |
| player +0x08, +0x09 | bytes: +8 set at shift's down, +9 = 1 while the screen is up (`0x8fc93b38`) | read | read |
| `0x84d0f321` | HOLD (ENDLESS held): not 0 while on; `0x8fc93b24` reads it. The recorder takes no key then | read; endless midi | proven (endless midi on a unit) |
| - | shift going down stops the player; the sequence does not play while shift is held | read (`0x8c0b85ee`) | read |

### The player's notes, and how a step is sounded (2026-11-30, read for loom 2)

| Address | What | Detail | How found | Conf. | Used by |
| --- | --- | --- | --- | --- | --- |
| player +0x10 | the step it plays, **-1 while it stands** | set to -1 by the stop `0x8fc941a8` (with +0x0c = -1, +0x14 = 0, +0xfbc = 0 and the byte `0x84d0f320` = 0); 0..count-1 while a key (or HOLD) plays the sequence. So "is ENDLESS playing, and which step" is one read | read; emulator (loom 2's lit step: shots `unit/compare/loom-v2/`) | read; seen | loom 2 (the lit step of SHOW STEPS) |
| player +0x10e8 | the notes it has sounding | up to 128 entries of 12 bytes: the key it was played from (a step's semitone), the steps it still sounds, the player's transposition when it began; the count at +0x16e8 | read (`0x8fc94534`, `0x8fc93fec`) | read | - |
| `0x8fc94534` (player) | a step played | for each note of the step: the note record `0x8f007d68(key, velocity)` with key = the step's semitone (the synth: plus the transposition `0x8fc9f1f0(player + 0xfc0)` answers), and when the record's note is 0..127, note on `0x8f008388(note, velocity, third, fourth, 0, 0, 0)` (the drum: the fifth argument is the transposition, the key is the semitone alone); then the entry onto the list at +0x10e8 | read | read | loom 2 (a step heard is begun the same way) |
| `0x8fc93fec` (player) | once a step: the notes that are over | every listed note's steps - 1; at 0: the note record again (velocity 0) and `0x8f008b84(note, velocity, third, fourth)`, the entry taken off the list (the last moved into its place) | read | read | - |
| `0x8fc94164` (player) | everything sounding ended | every listed length set to 0, then `0x8fc93fec` | read | read | - |
| `0x8fc941a8` (player) | the stop (the player's slot +0x1c; shift going down calls it) | `0x8fc94164`, then the words above | read | read | - |
| `0x8f008b84` | a note ended, four arguments | (note, velocity, third, fourth) -> `0x8f008518(note, velocity, third, fourth, 0, 0)` | read | read | - |
| `0x8c0b8700` (the recorder) | how a recorded key is sounded | key to semitone `0x8fc9f9e4`, the note record `0x8f007d68(semitone, the key record's velocity)`, then `0x8f008388(note, velocity, third, fourth, 0, 0, 0)` | read | read | loom 2 |
| `0x8f007d68` | the note record | (key, velocity) -> { note, velocity, third, fourth } through P0: note = key + 53 (the lowest F), the third word's low byte 1, the fourth 0 on the drum (mode word 1); the synth's branch (`0x8f007db8`) was not read through (the octave is counted there). First 72 bytes CRC-32 `06092be1` | read; emulator (a step of semitone 4 heard as the key plays it) | read; seen | loom 2, the base |
| `0x8f008518` | note off, inside | a note outside 0..127: nothing. The byte `0x848c51ef` not 0: only the byte `0x848c5470 + note` = 1 is set (inferred: the sustain pedal holds the note). Else by the mode word: the synth's `0x8f007e18`, the drum's `0x8f0076e0`, then out over MIDI (`0x8fc919c8`) unless the last argument says no. The bytes +16..+80 of note on (`0x8f008398`, CRC-32 `d4f55495`) and note off (`0x8f008528`, `9dd63d22`) are what loom 2 holds them by: the base's jump stands at their first 8 bytes, and hasis's packs detour 10 | read | read | loom 2 |
| - | velocities in ENDLESS's steps | the owner's own sequence holds 31, 17, 38, 15 (the Field's keys are struck soft or hard); a key pressed in the emulator records 127. The player hands a step's velocity to the note record: a step's velocity is heard | dump (`op1.json` and memory, loom 2's run tA) | seen | loom 2 (shift + white on a step) |

- **A pack can sound a step without being a sequencer of the base's**: the three functions above, called as the recorder calls them (loom 2, from its input function on the key thread for the begin; the end from the next key or from its frame function a quarter second later). `op1f_note_on` is not for this: it plays only for the card whose sequencer is chosen. In the emulator the note is heard (audio written with `--audio-raw`: a burst of about 0.4 s at each walk). **Not tried on a unit**: a note ended from the display thread is the open point (the base's comment says the firmware's note functions run on whatever thread asks, and one may interrupt another).
- **A knob pushed in and turned**: the base hands a pack the push (key 61..64: blue, green, white, red) as a down and an up, and the turns between; the firmware makes no click when the knob was turned (emulator: `down 63`, `turn 2 3`, `up 63`: no key 56 followed). Taken turns do not reach ENDLESS (its euclidean stayed). Free on ENDLESS's screen: loom 2's transpose.
- **Shift + a knob's click** (54..56 with shift) is free on ENDLESS's screen too (the recorder reads 36, 37 and note keys only): loom's insert (55) and undo (54).
- **TE's own text entry** exists only inside the sound browser (T1 NAME on a sound or folder, [ui-screens.md](ui-screens.md)): it belongs to that screen's controller and ends in the sound database's rename. No call that edits a text for another screen was found (negative, 2026-11-30: looked for it for loom 2's slot names; the editor's code was not read through). loom 2 names a slot from fifteen fixed words instead.

## The screen (48, `endless.svg`, 13,535 bytes, CRC-32 `52a6e4b8`)

| Part | What | Conf. |
| --- | --- | --- |
| `timing` (top left) | the timing as text (1/16T, 1/16, 1/32, 1/32T ...), dim until the blue knob moves | seen |
| `newdots` (under it) | circles `e11`..`e410`: four columns, ten rows, 12.5 px apart from (7.5, 35): the euclidean pattern over the steps, lit `#A2A4A6`, unlit `#231E1E` | seen |
| `stepcount` (the middle) | the big number: digits about 140 px tall, x 116..368, y 40..180, stroke `#CDD0C2`, red `#E52817` while shift is held | seen |
| `hold_…`, `swing` (top right) | the HOLD tag (red when on) and under it the swing in percent, or OFF | seen |
| `playmodes` (right) | the play mode's arrow: `fwd`, `rev`, `pingpong`, `rnd` | seen |
| `shiftkey`, `crank` | the shift + blue icons | seen |
| - | nothing is drawn below y 181: the bottom 35 px are free (loom paints the sequence there and sets its bank's words there) | measured on shots |
| `0x84c9ba44`, `0x84c9ba45` | the screen's two bytes: "a recording has begun" (set by `0x8fc663c8`), "switched on" (`0x8fc663b4`) | read; emulator (loom sets the first and the count shows) |

## The file

`user/op1.json`, `sequencers.endless_synth` and `endless_drum`: `timing`, `swing`, `playmode`, `euclidean`, `euclidean_offset`; `steps` a list with one entry a step: `[note, length, note, length, ...]` or `null` for a rest; `velocity` the same shape with one number a note. `sequencer.synth_sequencer` / `drum_sequencer` name the picked sequencer. Seen written about a second after an edit. **An empty sequence is written as `"steps": null, "velocity": null`**, not as empty lists (seen 2026-11-30, loom 2's soak C3: the drum's sequence with 0 steps in memory; a checker that zips the two lists must take null).

## What loom does with it (2026-11-30)

- **The entry point**: while shift is held and the green knob has turned, loom writes the object's count: the step the entry point stands on. The unit's recorder then writes there (the count is lowered by one right before the key reaches it when the step is to be replaced), its screen shows the step, and the steps behind stay in the object. Shift's up (seen first by the pack: the base's `OP1F_SEEN` on its down) puts the count back before the unit's "nothing but rests: clear" looks. loom zeroes `0x8400ebe4` and sets `0x84c9ba44` when the entry point becomes its own.
- **A window to know**: while shift is held with the entry point inside, the unit's own saver may write `op1.json` with the lowered count (a note recorded marks the object). The full sequence is written again at shift's up. Only a power cut while shift is held could keep the short one.
- **The bank**: slots are files of loom's own (`user/pf/loom/synth-01.lme` ...), written and read by the frame function; a slot is written into the object in hasis's order, then `0x8c0b8acc` sets the knobs.
- Not used: the recorder's own functions are never called by loom (the unit calls them for the keys loom lets through).
- **loom 2** (2026-11-30): a step walked onto is sounded with the three note functions (above); the lit step of SHOW STEPS is the player's +0x10; the transpose adds to every note's semitone inside the interrupt mask (kept inside -48..72 so that key + 53 stays a MIDI note); a step's velocity is the third word of each of its notes; undo keeps two packed copies of the sequence in working memory and writes one back in hasis's order. Slot names are a byte of the slot's file (the sixth; loom 1 wrote 0 there).

## Open

- What selects among the four copies of the object a side, and what `0x84ca9814` / `0x84ca9818` count.
- The shift + blue mode (the bytes +0xcb20 / +0xcb21, the player's `0x8fc93baa`, the `shiftkey` / `crank` icons): looks like a mode where the blue knob steps the sequence by hand; not followed.
- `0x8c053a50` (called with a text when a parameter's value is out of range, and by the object's functions on impossible counts): an assert or only a log line? loom never passes a value outside the knobs' ranges.
- The other six sequencers' objects (seqbank has FINGER's and PATTERN's layouts: [other.md](other.md)).
