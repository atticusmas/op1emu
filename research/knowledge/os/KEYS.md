# KEYS: the master key reference (OS 1.7.3+0, the owner's pack set)

What every key does on each screen of the owner's unit, and how to send it with zprobe. Written for a person or an agent driving the unit by `scripts/zprobe/probe9_cli.mjs`. Index: [README.md](README.md). The deep sources (key numbers, the key thread, addresses): [keys-input.md](keys-input.md).

**Read the three traps first** ("Traps", below). They are why this page exists: on 2026-11-30 mixer + T3 was sent to switch the master effect off, and it did not.

## Tags

- **[owner]**: the owner said it. Ground truth.
- **[unit]**: seen on the owner's unit (a zprobe shot, `unit/spot/<date>/shots/`).
- **[emu]**: seen in the emulator on 2026-11-30 with the owner's pack set and the master on train (MOTHER, NONE, NONE, BEIGNET); runs `emulator-parity/runs/keysref-1` to `keysref-4`, all RUN-OK; shots in `unit/compare/keys-ref-2026-11-30/` (sheets `sheet-run1.png` .. `sheet-run4.png`).
- **[guide]**: TE's OP-1 field guide (the PDF linked from teenage.engineering/guides/op-1, read 2026-11-30).
- **[pack]**: the pack's README or source, or the gesture registry (`research/reports/2026-11-28/gestures-registry-all.md`, `scripts/gestures/te.json`). Read, not tried today.
- **unverified**: no source settles it. Do not rely on it.

## Words

- **Knobs** (encoders), left to right: **blue, ochre (tan), grey, orange**. zprobe numbers them **1 to 4** (`turn 1 ..` is blue). The emulator's input scripts number them 0 to 3.
- **Tap a knob** = press and let go without turning (the firmware makes a "click", keys 54..57). **Hold a knob** = keep it pressed (0.4 s or more for fx train).
- **Mode keys**: synth, drum, tape, mixer. **T1..T4**: the four keys under the screen.
- **Stock** = TE's own behaviour. **Pack** = added by one of the owner's packs (it says which).

## The owner's pack set

Newest unit start with the loader's lines (`unit/logs/door-2026-11-30_17-31-21/log_2026-11-30_16.41.13_0.txt`): base 50, 8 tracks 14, amps 10, cedar 13, drumchop 5, fx train 22, gangsa 6, guitar 6, hide engines 3, lanes 105, loom 1, loopback 5, markers 96, master mod 1, meter 13, organ 7, oud 6, pong 10, recstart 15, save mod 5, speedlock 6, stretch 3, wagons 1802, watchdog 23, wave 9, zprobe 9. Changed later that day (`unit/spot/2026-11-30/keys.log`): lanes back to 104, wagons 1804, watchdog 24, cedar 10 for the freeze tests. **loopend is not on the unit** (its install at 17:19 got no answer). No lfo, no vu.

## zprobe: how to send a key

Run from the repository's root, with the channel the owner's unit listens on:

```bash
export PROBE_CH=4
node scripts/zprobe/probe9_cli.mjs key mixer
```

| What | Command | Notes |
| --- | --- | --- |
| tap a key | `key <name> [ms]` | Held for 60 ms by default. |
| hold a key | `hold <name> <ms>` | Up to 60000 ms. |
| knob turn | `turn <1-4> <steps>` | Positive = the value goes up. At most 64 a call. |
| knob turn with shift | `turn <1-4> <steps> shift` | A turn with shift held is a different turn to TE. |
| knob tap | `key k1` .. `key k4` | The firmware's click: blue, ochre, grey, orange. |
| knob hold | `hold k1 700` | Press held 0.7 s. In the emulator the same down/up held the lamp wagon's knob and switched the master effect (**[emu]**). Not yet tried by zprobe on the unit. |
| a combination | `seq <file>` | One step a line: `down shift`, `wait 200`, `key t3`, `wait 400`, `up shift`. |
| screenshot | `shot <file.png>` | 480 x 216. |
| the unit's log | `log 200` | |

**Key names** (the source, `NAMES` in `probe9_cli.mjs`): `help metro synth drum tape mixer t1 t2 t3 t4 lift drop rec play stop left right shift k1 k2 k3 k4 seq output`, the keyboard `f3 f#3 .. e5` or `n1 .. n24`, or a number 0..64. There is **no name** for the number keys 1..8, the input (mic) key, split, or COM.

**Words after a key**: `allow-rec` (REC is refused without it), `any` (for keys whose meaning zprobe does not know: `output` = 44, `seq` = 21, the number keys 45 46 47 16..20, split 12, input 43), `v=1..127` (velocity, keyboard keys).

### Silent failures and refusals

- **An unknown command does nothing and says nothing.** `node probe9_cli.mjs press 5` or `node probe9_cli.mjs mixer` prints the usage line and exits with 0: no key is sent. `press` is a step of the emulator's scripts, not of zprobe. The commands are only `hello shot log key hold turn seq drive confirm selftest`. Always check that the next shot changed. Tonight's 21:56:06 attempt left the synth page on screen (`mfx-1-page.png`, `mfx-2-after.png`); that fits a command that was never sent (inferred).
- **A bad line in a `seq` file stops the whole file before anything is sent** (the file is read whole first). That one is safe.
- **`#` starts a comment in a `seq` file**, so `key f#3` there becomes `key f` and the file is refused. Use `n2` (the second key from the left) for sharps in scripts. On the command line `key f#3` works.
- **`key 61`..`64` (the raw knob presses) are not knob taps.** A tap is `k1`..`k4`. In the emulator a raw press never opened a pack's options; the click did ([keys-input.md](keys-input.md), "The settings by zprobe's keys").
- **Big turns.** One event of more than 31 steps can overflow the firmware's 16-bit turn ([keys-input.md](keys-input.md)). The settings script `to-watchdog.txt` uses `turn 1 64` and reached the last row, so zprobe may split it: **unverified**. For a list, turn in small steps and take a shot.
- **Lists move 4 steps a row** (TE's lists: the settings, the effect list). fx train's wagons move **1 step an effect** (**[emu]**, idle-soak report).
- **Refused**: every key while the base's install card is up (only `confirm` then); REC without `allow-rec`; a key of unknown meaning without `any`. These print an error and exit 1.

## Traps

1. **T3 means a different thing on every page of the mixer.**
   - On the **levels page** (T1): **shift + T3 mutes or unmutes tape track 3**. It does not touch the effect (**[guide]**, **[emu]**: the mute byte of track 3 went to 1, then back to 0; the "97" of track 3 goes dim).
   - On the **master effect page**: T3 again switches the master effect on or off. That is stock, without a train (**[guide]**). With the master on train, T3 opens the train or the lamp wagon's page instead (below).
   - On the **train page**: **T3** opens the page of the wagon under the lamp (TE's own effect page, with its FX ON / FX OFF card); **holding T3 about 0.5 s** opens the saved trains ("NO PRESETS", LOAD RENAME SAVE DELETE). The owner calls that list the presets (**[owner]**: "if you press t3 while on the wagons page it opens the presets"; **[emu]** run 2 `m07`). A hand's press lasts longer than zprobe's 60 ms, so a hand gets the list more often.
   - On the **out page** (T4): shift + T3 does nothing (**[emu]** run 4).
   - **On the saved-trains list, T3 loads the highlighted train** (**[pack]**). Leave the list with a mode key, not T3.
2. **Switching an effect on or off is a toggle.** Stock: T3 on a sound's effect page (T4 on its LFO page) switches it, and the card says FX ON or FX OFF (LFO OFF). Entering the page also shows FX OFF when it is off, which looks like a toggle but is not (**[emu]**: "FX OFF" each time, master byte unchanged). Never press T3 "once more to be sure": take a shot, and read the card.
3. **The mixer comes back on its last page.** From another mode, the mixer key shows the page you left. If you left it on the master effect, you get **TE's master effect page** (MOTHER's grid, with its FX card), not the train (**[emu]** run 1 `k12`, run 4 `p03`). Pressed inside the mixer, the mixer key goes to the levels page. **On the train page, the mixer key leaves the train on screen but moves the mixer under it to levels; the next T3 then shows the levels page** (**[emu]** run 3 `n05`, `n06`; the same as the unit's `mfx-4-after.png`).

Smaller ones:

- **T4 on the master's train page opens the master out page** (DRIVE, RELEASE, MASTER), not a wagon (**[unit]** `mfx-6-beignet-off.png`, **[pack]**). T1 and T2 likewise leave the train for the levels and EQ pages.
- **A tap of a knob on the train opens that wagon's page; a hold switches it.** A tap that was meant to be a hold opens the effect's page (the train closes). Come back with T3.
- **Turning the blue knob in TE's effect list may change the effect as you pass.** Unverified for the effect list; TE's drum list does load what the cursor passes. Do not scroll the master's list unless you mean to change the master effect.
- **8 tracks takes the mixer key held**: a long press of the mixer key shows tracks 5-8 while held (**[pack]**). zprobe's 60 ms `key mixer` is a tap.
- **shift + PLAY while armed records backward** (TE's own reverse). recstart waits for shift to come up before it starts a take (**[pack]**, keys-input.md).
- **Number keys held about 2 to 4 s save a snapshot** of the sound, and shift + drop randomises it. Never on the owner's sounds.
- **COM's T4 is MTP, shift + T4 disk mode.** Never send either (the owner's limits).

## Screens

The base logs `input: screen N is shown` at each change; useful when a shot is not enough. Screens seen today: 39 mixer levels, 40 EQ, 41 master out, 18 TE's master effect page (MOTHER), 45 TE's effect list, 77 a pack's page (the train), 23 synth (cedar), 27 tape, 42 tempo.

### Any screen

| Key | Does | Kind | Source |
| --- | --- | --- | --- |
| synth, drum, tape, mixer | That mode's screen, on its last page | stock | [guide], [emu] |
| shift + synth / shift + drum | The sound back to its saved preset (discards changes) | stock | [guide] |
| shift + tape | The tape browser | stock | [guide] |
| shift + mixer | The sound path (signal flow) screen; again: back | stock | [guide] |
| metro | The tempo screen; pressed in time: tap tempo | stock | [guide] |
| shift + metro | meter's page (time signature); again closes it | meter | [pack] |
| help (held) | TE's help bubbles; on the tape screen markers' keys (below) | stock / markers | [guide], [pack] |
| shift + help | TE's user guide | stock | [guide] |
| input (no zprobe name) | Input on/off; shift + input: the input screen | stock | [guide] |
| shift + output (`output any`) | The COM screen; T1 there: the settings | stock | [guide], keys.log |
| sequencer (`seq any`) | Sequencer on/off; shift + seq: the sequencer list | stock | [guide] |
| REC held + PLAY or a key | Records on the selected track | stock | [guide] |
| REC held, tape stopped | WAITING: INPUT: sound over the threshold starts the take (a key too) | recstart | [pack] |
| shift + REC | Armed; stock starts on PLAY or MIDI; recstart also on a key or sound | stock + recstart | [guide], [pack] |
| PLAY / STOP | Tape play / stop (always active); STOP stopped: to the loop's in | stock | [guide], keys-input.md |
| shift + PLAY | Plays in reverse (armed: records backward) | stock | [guide] |
| shift + STOP | The tape grid's level (tape screen only) | stock | [guide] |
| tape held + left / right | Undo / redo | stock | [guide] |
| lift / drop / split | Tape edits (in synth/drum: lift keeps the sound, drop recalls it) | stock | [guide] |
| shift + lift / drop / split | Lift all / merge drop / join; shift + drop in synth or drum randomises the sound | stock | [guide] |

### Synth

| Key | Does | Kind | Source |
| --- | --- | --- | --- |
| T1 | The engine page | stock | [guide] |
| shift + T1 | The engine and preset list | stock | [guide] |
| T2 | The envelope; shift held there: play mode | stock | [guide] |
| T3 | The effect page; again there: effect on/off (FX ON / FX OFF card) | stock | [guide], [emu] 2026-11-28 (keys-input.md) |
| T3, sound on train | The train page; T3 there: the lamp wagon's page; hold T3 0.5 s: saved trains | fx train | [pack] |
| shift + T3 | The effect list (train is a row); blue scrolls, T3 picks | stock | [guide] |
| T4 | The LFO page; again: LFO on/off | stock | [guide] |
| shift + T4 | The LFO list | stock | [guide] |
| left / right | Octave down / up | stock | [guide] |
| 1..8 | Load that slot's sound; shift + n: its list; held: snapshot save | stock | [guide] |
| knobs | The engine's (cedar: blue cutoff, shift + blue wave; organ, wave, oud, gangsa have their own) | packs | [pack] |

### Drum

As synth, with: T1 the drum engine, T2 the drum envelope (attack, gain, release, timing), shift + 1..8 the kit list (press the key again to confirm). drumchop (on its engine page): drop puts the lifted tape cut in and shows CHOP; orange tap the CHOP view, shift + orange tap snaps the key's in/out (**[guide]**, **[pack]**).

### Tape

| Key | Does | Kind | Source |
| --- | --- | --- | --- |
| T1..T4 | Select track 1..4; held: solo | stock | [guide], [pack] |
| shift + T1..T4 | Mute / unmute track 1..4 | stock | [pack] |
| tape held + T1..T4 | Select track 5..8 (hold the T: solo) | 8 tracks | [pack] |
| tape held + shift + T1..T4 | Mute / unmute track 5..8 | 8 tracks | [pack] |
| tape held + blue | The selected track's volume | 8 tracks | [pack] |
| 1..8 | Tape tricks: loop in, loop out, loop on/off, break, reverse, chop, memo 1, memo 2 | stock | [guide] |
| left / right | Rewind / forward; shift: previous / next beat marker | stock | [guide] |
| blue | Scrub; shift: slide a take | stock | [guide] |
| ochre | Loop out; shift: loop in | stock | [guide] |
| grey | Tape speed; shift: speed % | stock | [guide] |
| grey held 0.7 s, tape stopped | LOCK SPEED popup | speedlock | [pack] |
| shift + grey held 0.7 s | STRETCH TO popup | stretch | [pack] |
| orange | Record level; shift: record pan | stock | [guide] |
| help held + a key | markers: set a marker on that key; help + shift + key clears it | markers | [pack] |
| help + left / right | markers: previous / next marker | markers | [pack] |
| shift + a marked key | Cue there (twice fast: jump; held 0.5 s: loop it) | markers | [pack] |
| help + orange turn | lanes' height zoom (8 / 4 / 2 / 1 tracks) | lanes | [pack] |

### Mixer (the master's train in place, as on the owner's unit)

| Key | Does | Kind | Source |
| --- | --- | --- | --- |
| mixer, from another mode | The mixer's last page (TE's master effect page if left there) | stock | [emu] |
| mixer, inside the mixer | The levels page (on the train: the train stays, levels under it) | stock | [emu] |
| T1 | Levels: knobs set track 1..4 levels, shift + knob pans, knob tap mutes, shift + tap centres the pan | stock | [guide], [pack] |
| **shift + T1..T4 (levels page)** | **Mute / unmute track 1..4** | stock | [guide], [emu] |
| mixer held | Tracks 5..8 while held (their knobs, mutes) | 8 tracks | [pack] |
| T2 | EQ (low, mid, high, amount) | stock | [guide], [emu] |
| T3 (from levels, EQ or out) | The master's train page | fx train | [unit], [emu] |
| shift + T3 (master effect page) | TE's master effect list (TRAIN highlighted) | stock | [emu] run 4 |
| shift + T3 (train page) | TE's master effect list | stock + fx train | [emu] run 1 |
| T4 | Master out: master mod's knobs are blue DRIVE, ochre RELEASE, grey L, orange R; shift + grey/orange L and R together | stock + master mod | [unit], [pack] |

### The master's train page (fx train 22)

| Key | Does | Kind | Source |
| --- | --- | --- | --- |
| T3 tap | TE's page of the wagon under the lamp (the master's own effect, MOTHER here); T3 there: back to the train | fx train | [emu] |
| T3 held 0.5 s | Saved trains list: blue scroll, blue tap or T3 load, ochre rename, grey save, orange held delete | fx train | [owner], [emu], [pack] |
| T1 / T2 / T4 | Leave to levels / EQ / out | fx train | [unit], [pack] |
| knob turn | Choose that wagon's effect (1 step an effect) | fx train | [pack], [emu] |
| knob tap | That wagon's page (a pack's effect: its own page); T3 back | fx train | [emu], [pack] |
| **knob held 0.4 s** | **Couple / uncouple that wagon. On the lamp wagon this switches the master effect itself on or off** | fx train | [emu] run 2 |
| shift + knob turn | Move the wagon one step along the train | fx train | [pack] |
| shift + knob tap / hold | Random settings / starting settings | fx train | [pack] |
| shift + T3 | TE's master effect list | stock | [emu] |

How to read the page: a coupled wagon's rail is bright and its picture lit (MOTHER's UFO beam shows); an uncoupled one is drawn dim (**[emu]** run 2 `m02` against `m03`). The lamp wagon is the one carrying the master's own effect: on the owner's unit the **grey** one (MOTHER, `m2` in the log), in the emulator's disk the blue one. The log's `chain master` line names both (recipe 1).

### Effect pages (a sound's or the master's)

The four knobs are the effect's, as TE draws them. T3 leaves (with a train: back to the train). Packs' effects (wagons: BOOST, GATE, FREEZE, TAPE, BEIGNET and others): on BEIGNET's page **help** opens BEIGNET's presets list (blue scroll and tap to load, T3 back); amps adds AMP and PORTA (MODEL GAIN TONE CAB; TRIM LOW HIGH TAPE) (**[pack]**).

### Tape list (shift + tape)

| Key | Does | Kind | Source |
| --- | --- | --- | --- |
| blue turn | Steps the TYPE column (STUDIO 4-TRACK, VINTAGE 4-TRACK, PORTA 4-TRACK), each with its own list on the right (REELS / TAPES); it does not move the highlight in the reels and loads nothing. `turn 1 4` a step; two `turn 1 -4` in a row moved one step only once (take a shot after each) | stock | [unit] 2026-12-01 `m04-vtape-list*.png` |
| T1 / T2 / T3 / T4 | NAME / LOAD / NEW / DELETE (the bottom row). Never T2..T4 in a spot check | stock | [unit] shot, [pack] vtape |
| tape | Leaves the list for the tape screen | stock | [unit] 2026-12-01 |

The key that moves the highlight through the reels is not settled here (not tried).

### Tempo screen (metro)

Blue: BPM (shift: fine). Ochre: sync mode (free, beat match, MIDI, PO sync; shift + ochre in PO sync: 1/16). Grey: tape speed. Orange: metronome level; tap orange: its sound. Left / right: nudge the tempo. T1..T4 leave for the mode's pages. shift + metro: meter's page (blue: the time signature) (**[guide]**, **[pack]**). **tempo snap 1** (on the unit 2026-12-01): a tap of the blue knob (`key k1`), the tape stopped, opens its LISTENING popup; it listens to the loop, or with no loop to the take under the head (about 8 s for 95 s of take on the unit), then shows SNAP TO ...? or, with no beat, closes the popup itself and sets nothing (**[unit]** `m05-tempo-*.png`). A second tap sets the reading; any other key leaves it. Never press metro to leave: in time it taps the tempo.

### Settings (COM → T1)

shift + output: COM. T1: the settings. Blue picks the row (KEYBOARD .. PACKS, 4 steps a row), the other knobs the values. On PACKS: ochre picks the pack, **ochre tap (`k2`) opens its options**, the orange knob flips an on/off option (about 8 counts: `turn 4 4` from off), T1 goes back. **Never T4 or shift + T4 on COM** (MTP, disk mode). (**[guide]**, keys.log, keys-input.md.)

## Recipes

Each is a `seq` file (save it outside the repository's tracked files, or in `unit/spot/<date>/`) run with `node scripts/zprobe/probe9_cli.mjs seq <file>`. Take the shot named, and compare.

### 1. Switch the master effect on or off (the master on train)

**First read which wagon is which, from the log** (`log 400`, the newest line):

```text
chain master (on train): s0 m2 order 0123 | k0 none off | k1 none on | k2 mother off | k3 beignet on
```

`mN` is the lamp wagon (0 blue, 1 ochre, 2 grey, 3 orange): the master's own effect, whose hold is TE's master effect switch. `kN <effect> on/off` says whether each wagon is coupled. That is the owner's unit on 2026-11-30 (every start from 19:16 to 21:11): the lamp is on the **grey** wagon, MOTHER, already **off**; **BEIGNET on the orange wagon is the one still playing**. So "master effect off" there means `hold k4 700` (BEIGNET), and `hold k3 700` would switch MOTHER back **on**. (**[unit]** log lines in `unit/logs/door-2026-11-30_21-16-29/`; the emulator's disk has MOTHER on blue, `m0`.)

```text
key mixer
wait 600
key t1
wait 600
key t3
wait 1200
shot unit/spot/DATE/shots/master-1-train.png
hold k4 700        # the orange wagon (BEIGNET on the owner's unit); the lamp wagon for TE's own switch

wait 1200
shot unit/spot/DATE/shots/master-2-after.png
```

`key mixer` then `key t1` gives a known start (levels) whatever page the mixer kept. Expect the train ("MASTER" at the top). Replace `k1` by the knob of the wagon you mean (above). After the hold, the wagon turns lit when coupled, dim when not. The log's next `chain master (on train)` line says `on` or `off` for it. (**[emu]** run 2: the emulator's `down 54` / `up 54` 0.8 s apart on the lamp wagon wrote TE's master effect byte 1, then 0 on the second hold, and the log went `k0 mother on`, then `off`; the zprobe `hold kN 700` itself not yet tried on the unit.) **Do not use shift + T3 on the levels page for this: it mutes track 3.**

Without a train on the master (stock): `key mixer`, `key t1`, `key t3` (the master effect page and its card), then `key t3` once more toggles it; read the FX ON / FX OFF card in a shot.

### 2. Open the master effect's own page

```text
key mixer
wait 600
key t1
wait 600
key t3
wait 1200
key k3             # the lamp wagon's knob: grey on the owner's unit (m2), blue in the emulator
wait 1200
shot unit/spot/DATE/shots/master-fx-page.png
```

Expect TE's page of the master's own effect (MOTHER: DISTANCE, GATE, COLOR, MIX) with its FX ON / FX OFF card for a moment. `key t3` goes back to the train. (**[emu]** run 2 `m05`, run 1 `k04`.) `key t3` on the train in place of the knob tap gives the same page (**[emu]** run 1), but a long T3 gives the saved trains instead.

### 3. Switch one wagon on or off on the master's train

Open the train as in recipe 1, then hold that wagon's knob: `hold k2 700` (ochre), `hold k3 700` (grey), `hold k4 700` (orange). Shot after. An uncoupled wagon goes quiet and is drawn dim; a wagon that would go over the budget stays uncoupled and FULL shows for a second (**[pack]**).

### 4. Pick an effect for a wagon

Open the train, then turn that wagon's knob one step at a time with a shot between:

```text
turn 4 1
wait 800
shot unit/spot/DATE/shots/wagon-pick.png
```

1 step an effect (**[emu]**). A grey name means it does not fit the budget: the wagon keeps its old effect. Turn on to one that fits.

### 5. Open a sound's effect page

```text
key synth
wait 800
key t3
wait 1200
shot unit/spot/DATE/shots/sound-fx.png
```

Expect the effect page with its FX card, or the train page if the sound rides train (then a tap of the lamp wagon's knob for its page; the log's `chain synth` line names the lamp as `mN`). **Do not press T3 again** unless you mean to switch the effect (no train) or to leave the page (train).

### 6. Arm the tape and stop it

**Not allowed in spot checks** (the owner's rule: never REC). Only on the owner's word, on the scratch tape:

```text
key tape
wait 800
down shift
wait 200
key rec allow-rec
wait 300
up shift
wait 800
shot unit/spot/DATE/shots/armed.png
key stop
```

Shift must be up before PLAY or anything that starts the take, or the take runs backward. With recstart, an armed tape also starts on a key or on sound over the threshold.

### 7. Settings → PACKS → a pack's options

The script used on 2026-11-30 (`unit/spot/2026-11-30/to-watchdog.txt`, then `key k2`):

```text
down shift
wait 150
key output 120 any
wait 300
up shift
wait 800
key t1
wait 800
turn 1 64
wait 500
turn 2 64
wait 500
turn 2 -1
wait 600
key k2
wait 1000
shot unit/spot/DATE/shots/pack-options.png
```

`turn 1 64` puts the left column on PACKS (the last row); `turn 2 64` puts the right one on the last pack; `turn 2 -1` moved it to WATCHDOG on 2026-11-30. For another pack, step the ochre knob with a shot after each turn. Leave with `key t1`, then a mode key. Settings are off limits in spot checks unless the owner asked for that option.

## What is not settled

- What tonight's 21:56 keys changed on the unit. MOTHER was already off in every start from 19:16 to 21:11, so the 21:56:57 note "mixer + T3 toggled the MOTHER wagon off" is unlikely: in the emulator neither T3 nor the mixer key switches a wagon. No log after 21:56 is in `unit/logs/` yet: read the next `chain master` line.

- Whether the owner's "go to the mixer page then shift t3" was meant for the levels page (where it mutes track 3) or the master effect page (where it opens the master's list). The shot after tonight's try (`mfx-7-shift-t3.png`) shows the train page, which neither path gives in the emulator. **Check the unit's levels page for a dim track 3**; if it is dim, track 3 was muted at 21:58 (shift + T3 there toggles it back).
- Whether zprobe's `hold kN 700` acts like a hand's hold on the unit (seen only with the emulator's own key events).
- Whether a zprobe `turn` of more than 31 steps is split or overflows.
- Whether the blue knob in TE's effect list changes the effect as it passes.
