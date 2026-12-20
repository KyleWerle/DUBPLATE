<!-- footer: DUBPLATE quick manual · full manual: kylewerle.github.io/DUBPLATE/manual/ · GPL-3.0-only -->

# DUBPLATE quick manual

<p class="lead">Four pages of what to press. The full manual, with screenshots and more detail, is at <b>https://kylewerle.github.io/DUBPLATE/manual/</b>; if the two disagree, trust the full manual. The 27 keys run from <code>F3</code> to <code>G5</code>: sixteen white, eleven black.</p>

<div class="cols">

**What it is.** DUBPLATE turns the M-VAVE FM-1 into a bass music groovebox. Twelve styles of ten pieces each play by themselves: drums, sub and bass, lead, pluck, pads and percussion, with their own drops and breakdowns and their own scene on the screen. You steer: choose the style and piece, run the auto-DJ, FLIP the parts, throw effects, mute and solo, play along, save. A modification of DARK-1 by Polystellarflow. GPL-3.0-only, no warranty.

## Install

1. **Try it first.** The emulator at https://kylewerle.github.io/DUBPLATE/emu/ runs the same firmware in your browser.
2. **Open the installer**, https://kylewerle.github.io/DUBPLATE/install/, in Chrome or Edge. Plug the FM-1 straight in with a USB *data* cable. Close any DAW. Allow MIDI with SysEx.
3. **Press Save a backup** to keep the pieces on the FM-1.
4. **Press Install.** Do not unplug or close the page while it writes. The FM-1 restarts into DUBPLATE.
5. **To go back**, use "Back to the stock firmware" with M-VAVE's `FM-1.fwsc`; it erases saves, so back up first.

**Update mode.** Hold **OCT-** and **OCT+** for 5 s. From 2 s the screen counts `UPDATE MODE IN 3..`; let go to cancel. **Safe mode.** Two crashes in a row while starting give `DUBPLATE SAFE MODE`, with USB on: reinstall, or press **PLAY** to try again.

</div>

## The panel

| Control | Tap / turn | Hold | With SEL held |
|---|---|---|---|
| **MASTER** | Volume. | | |
| **SELECT** | The next page. FX menu: the bank. Settings: the next page. Shortcut list: its next page. | | |
| **ALGORITHM** | The mood, 0 chill to 100 peak, on every page. | | The sound of the part on screen (drum pages: the kit). |
| **PRESETS** | The piece. Playing: browsed, locks after 2 s, mixes in from a 4-bar line. | | |
| **KNOB 1-4** | The page's four values. FX menu: Filter, Crush, Throw, Wash. | | Sequencer: Euclid, rotate, chance, length. Lead line, knob 4: what mutates. |
| **OCT- / OCT+** | An octave: on the pad, bass, lead, pluck pages that part, elsewhere the song. Sequencer: the lane. | Both 5 s: update mode. | |
| **HOME** | Play; again PERFORM; again Play. Leaves the FX menu. | 0.7 s: the settings. | |
| **ENV** | Pad; again Chords. | 0.9 s: help card. | |
| **LFO** | Bass; again Bass filter, Bass line. | 0.9 s: help card. | |
| **EDIT** | Lead; again Lead line. | 0.9 s: help card. | |
| **ARP** | Pluck. | 0.9 s: help card. | |
| **SEQ** | Drums; again Kit, Groove. Sequencer: back to Drums. | 0.4 s: the sequencer. | |
| **GLO** | Global. **SAVE** here saves. | Keys: mute, solo, tap tempo. | Remote (stopped). |
| **SAVE** | The next section, on the next bar. Browsing: take the choice. | 0.4 s: the map on the keys. | Save the piece, any page. On Global, 1.5 s: factory reset (asks). |
| **SEL** | The shortcut list (6 pages). | A modifier. | |
| **FX** | The effects menu on and off. | | |
| **PLAY** | Start and stop. On the boot card: drop the needle. | | |
| **REC** | Record the KEYS part; again, stop. Twice fast: clear every part. | 1 s: clear the KEYS part. | |
| White keys | Play the KEYS part in the scale. Sequencer: the 16 steps. Step pages: choose a step. | | Sequencer, 1-6: the pattern. |
| Black keys | Hold a sound-system effect. **F#5**: FLIP. Sequencer: the lane's pattern (1-6; 7: follow). | | Sequencer, 1-6: copy here. |

With Advanced on (hold **HOME**, knob 2), the buttons and **SELECT** also reach every Advanced page (page 6).

---

## Play and Perform

<div class="cols">

**HOME** switches between the Play screen and PERFORM.

**The Play screen** shows the section row (the section now, the next one sure to start, a step timer), the style's scene with one thing moving to the music, the five parts in a row (a red dot: recorded; a frame: in hand), and the chord on a sign. When a piece comes in, its record label shows its name, code, tempo and key. A code is the style's letter and the number: `H01`.

| Knob | Play |
|---|---|
| 1 **TEMPO** | 56-190 BPM. |
| 2 **MIX** | 50 the full mix; left: the tonal parts alone; right: the drums alone. Not saved with a piece. |
| 3 **KEYS** | What the keys play: PLUCK, PAD, LEAD, BASS, DRUMS. |
| 4 **STYLE** | The style. Playing: browsed, locks, mixes in from a 4-bar line. |

**PERFORM** draws the plan as a route over the scene: a bar a step, a station where a section starts, a square for a fill, a special or a FLIP, and what lands on the next bar in a closing frame. Under it: the eight tracks' meters, the effects on, the KEYS part, the mood.

| Knob | PERFORM: the auto-DJ |
|---|---|
| 1 **AUTO-DJ** | Right on, left off. |
| 2 **LENGTH** | A groove's length: 8, 16, 32, 64, 128 bars. |
| 3 **CHANGE** | How much CHANGE does, 0-100. |
| 4 **SHAPE** | The breakdown: 0 four bars, 50 half the groove, 100 as long. |

**The auto-DJ** runs the sections on the bar clock: a groove, a fill on its last bar, then a breakdown, build and drop, or a shorter way on. Hold **SAVE** and press the section that plays to hold it there (`HOLD`); again to let go. The AUTO DJ settings page adds **Pieces** (rounds before the next piece: OFF, SHORT 1-2, MID 2-4, LONG 4-8), **Ramp** (+2 to +12 BPM over the rounds), **Intro** (a slow build from PLAY, 1 to 8 min), **Key** (the drop's key: SAME, +2, +3, +5, +7, WALK).

**FLIP** (**F#5**, playing only). On the next bar the flip lands: new sounds or kits, knobs gliding to new places, a new line, layers sitting out. Tap up to three times before the bar to stack flips. In a breakdown or build it also changes the build and drop to come. The screen turns a record over and lists the changes.

**CHANGE** acts on every turn (a new section or part): up to two changes, one more on the way back into the groove, never more than three. The turn out of the intro is left alone. The CHANGE settings page chooses what it may touch: **Tone** (OFF, SOUNDS, KNOBS, BOTH), **Drums** (OFF, PATTERNS, + ROLLS), **Parts** (sit out: OFF, ON), **Effects** (OFF, 75+, ON). A new line it may always make, unless the line is frozen.

**FLIP and CHANGE stay in the style.** Each style has a range for each part. Nothing they do touches the saved piece until you save; a new piece starts clean; a recorded part is left alone.

**Mood** (**ALGORITHM**): toward peak the lead, pluck and hats get busier and brighter, the bass opens and the drums drive; toward chill they thin out and the reverb grows. 50 leaves the piece as it is. On TRACE it also steps the copy pad through its levels of wear, and the floor and the crackle follow.

</div>

---

## Styles, pieces and saving

| Style | Code | What it is | BPM |
|---|---|---|---|
| ROOTS | R | A clean sub held long, a tight snare on 3, skanks and siren thrown into the echo. | 138‑141 |
| GHOST | G | Skipping 2-step kicks, lazy shuffled drums, a bass stepping off the root by semitones, sub accents, minor ninth pads in crackle. | 115‑130 |
| MINIMAL | M | One held sub note, hats on eighths, layers in and out every sixteen bars. | 135‑140 |
| GRIME | E | Hard-quantized 140, sparse syncopated kicks, a held square bass with room, string stabs. | 138‑141 |
| DRILL | D | Half-time 140, long sliding 808s on the kicks, ratcheting hats, a hard snare on 3, a dark loop under. | 140‑145 |
| HEAVY | H | Kick on 1, 3 and 4, snare on 3, a distorted riff over a mono sub, dread intervals. | 138‑142 |
| FOOTWORK | F | 3+3+2 kicks and claps, stuttering pitched perc, a deep held sub, low dark pads. | 158‑162 |
| BATTLE | B | Kick on 1, 6, 10 and 14, a hard clap on 4, a screaming acid line, a wobbling bass, dry. | 158‑162 |
| ATMOS | A | Long pads in a wide reverb, a held sub, glass and bells far off, no drums. | 130‑140 |
| UPDRAFT | U | The amen rebuilt, late ghost snares, open pads held long, bells far back. | 155‑174 |
| DAYBREAK | Y | Bright major pads in the low mids, a soft house kick, swung hats, a small moving sub. | 120‑130 |
| TRACE | T | Test tones: a clean sine sub, clicks, bleeps and data, silence between. Quieter than the rest. | 78‑128 |

<div class="cols">

**Choosing.** **PRESETS** the piece, **STYLE** (Play, knob 4) the style, in the table's order and round, a style its piece of the same number. Stopped: at once. Playing: a turn browses (`CUEING`), locks after 2 s or **SAVE** (`LOCKED`) and mixes in (composer off: on a 2-bar line); turn back to cancel (`STAYS`).

**The mix.** Composer on: a piece or a style mixes in from the next 4-bar line (`MIX IN 3`) over **LENGTH** (8-32 bars), the new parts over the OUTRO a group a line (`MIX>H07 3/6`), the key with the bass. **FLIP** brings the next group, **REC** records into the new piece, a new cue retargets; **SAVE** cuts; **STOP** ends it; no saves.

**Power-on** goes to the style and piece you saved last; if none, a random ROOTS piece. The boot card shows a turntable while the piece loads, then **PLAY TO DROP**: **PLAY** starts the music, any other button goes to the Play screen stopped.

**The pressing.** Each power-on presses a new record: an unsaved piece grows its own fills, ghosts and variations. Stop and **PLAY** again: it starts again from the top of the same pressing. Another piece: a new pressing. The drum slots roll: a slot the drums leave fills again from the style, its kick, snare and clap one written pattern. Pattern 1 rolls only its hats and perc: each auto-DJ round, and half of FLIPs. Not an edited slot, recorded drums or the composer off.

**Saving.** **SEL** + **SAVE** on any page (on Global, **SAVE** alone). Not while the FX menu is open. The piece is saved as heard: FLIP's and CHANGE's sounds, knobs and lines, the chords, the drum slots as they play, the key heard, the mood (then back to 50), the recordings and its pressing; not CHANGE's passing rolls, holds and sit-outs. A dot after the piece's name, with up to five bars, shows how far it is from the stored piece. A saved piece replays exactly from **PLAY** at every load. Each style keeps its own ten. The sound dips for the write.

**Factory reset.** On Global, hold **SEL** + **SAVE** 1.5 s until `FACTORY?` / `SAVE AGAIN: YES`, let go, press **SAVE** within 3 s. Any other button cancels.

**`SAVES LOCKED`** / **`BACK UP FIRST`**: the saves came from a later firmware. Save a backup on the installer page.

</div>

---

## Sections, keys and recording

<div class="cols">

**Tap SAVE**: the next section on the ring, on the next bar: INTRO, A, B, C, BREAK, BUILD, DROP, OUTRO. The drop only out of a breakdown or a build; in a groove the ring skips to OUTRO.

**Hold SAVE**, then press keys: the map.

| Keys | Hold SAVE |
|---|---|
| `F3` `G3` `A3` `B3` `C4` `D4` `E4` `F4` | INTRO, A, B, C, BREAK, BUILD, DROP, OUTRO. The section playing: HOLD. |
| `F#3` `G#3` `A#3` `C#4` `D#4` `F#4` `G#4` | Fills: FILL, RUSH, DRAG, STUMBLE, DROPOUT, SPLIT, NO KICK. |
| `G4` | Fill: THIN (only the kick, the snare and the clap at the bar's end). |
| `A#4` `C#5` `D#5` | Specials: RISER (8 beats), SPIN BK, BRAKE. |
| `F#5` | FLIP. |

**The keys.** The white keys play the KEYS part in the scale from the root up. On a part's pages they play that part, and KEYS follows. DRUMS: kick, snare, clap, hat, open hat, perc, a higher perc; the next seven again with higher percs. Not in the FX menu, the sequencer or the step pages.

**The black keys** hold an effect while down.

| Keys | Effects |
|---|---|
| `F#3` `G#3` `A#3` | Echo and space: THROW, SPIRAL, SPLASH. |
| `C#4` `D#4` | Taking away: SUB OUT, HIPASS. |
| `F#4` `G#4` `A#4` | Repeats: RPT 1/4, 1/8, 1/16. |
| `C#5` `D#5` | Endings: TAPESTP, SPIN BK. |
| `F#5` | FLIP. |

Each starts on the press; the way out lands on the grid. The header names it.

**The arp** (KEYS settings page): **Arp** (OFF or 17 patterns), **Hold** (notes ring on), **Rate** (1/32 to 1/4), **Range** (1-4 octaves). Hold a chord and it plays.

**REC** records the KEYS part: playing, after a count-in to the next bar; stopped, from **PLAY**. The take covers the Play screen (other pages: a band at the top) with the part's window, this take's notes lit. Each note lands on the nearest sixteenth with its step's accent: the lead over its length, the pluck over its loop, the drums in the pattern playing, the bass over a bar from the chord's root, the pad a chord a bar (the lowest key) into the progression. On another part's page, or with KEYS turned, the take goes on into that part. A first lead, pluck or bass take starts empty, the pad from the chords heard; later takes add. **REC** again stops. Hold **REC** 1 s: the KEYS part back to the composer, still recording. Tap **REC** twice: every part cleared, the take going on; the stored piece keeps its recordings until you save.

**In hand.** A part you play, and a part a take writes into, is in hand: from the next bar the composer's line for it rests (drums: that lane alone), until four bars after your last note.

**Composer** (SETTINGS, knob 3) **OFF**: every part is empty until you record it, and the harmony holds the home chord until you record chords. FLIP and CHANGE change sounds, knobs and the drums' accents, never notes. The auto-DJ runs its sections over your recordings and loads no new piece. The fills and ghosts follow your drums. It takes effect at the next bar.

**Hold GLO**, then press keys: the white key mutes a track, the black key above it solos.

| Keys | Track | Keys | Track |
|---|---|---|---|
| `F3`/`F#3` | Kick | `F4`/`F#4` | Lead |
| `G3`/`G#3` | Hats | `G4`/`G#4` | Pad |
| `A3`/`A#3` | Snare | `A4`/`A#4` | Pluck |
| `C4`/`C#4` | Perc | `C5`/`C#5` | All drums |
| `D4`/`D#4` | Bass | `D5` | All back |
| | | `G5` | Tap tempo |

</div>

---

## The FX menu

<div class="cols">

**FX** opens and closes the menu; **HOME** or a page button also leaves it. Each key is an effect. **Tap** (let go within 0.25 s) to latch it on; **hold** to play it while the key is down. Tap a latched key to turn it off. Latched effects keep going after the menu closes: the **FX** button blinks and `FX` shows in the header. **SELECT** steps through three banks. The knobs: **Filter** (low-pass left, high-pass right, off in the middle), **Crush**, **Throw**, **Wash**.

**Settings pages.** **SEL** + a key opens that effect's page; **SELECT** walks the pages; **FX** closes. The effect plays while its page is up (some need a key held). Each page names its knobs; Gate pattern also takes its steps on the white keys.

### Bank 1: FX

| Key | Effect | Key | Effect | Key | Effect |
|---|---|---|---|---|---|
| `F3` | SWEEP | `D4` | WAH | `B4` | M:SNARE |
| `F#3` | GATE 16 | `D#4` | FLANGER | `C5` | M:PERC |
| `G3` | RING MOD | `E4` | REVERSE | `C#5` | RISER |
| `G#3` | GATE 8 | `F4` | TAPESTP | `D5` | THROW |
| `A3` | FREEZE | `F#4` | TAPE | `D#5` | VINYL |
| `A#3` | GATE PAT | `G4` | M:KICK | `E5` | FILL |
| `B3` | REV SWELL | `G#4` | ROLL | `F5` | LOWPASS |
| `C4` | TALK | `A4` | M:HATS | `F#5` | FLIP |
| `C#4` | PHASER | `A#4` | PUMP | `G5` | HIPASS |

### Bank 2: BEAT FX

| Key | Effect | Key | Effect | Key | Effect |
|---|---|---|---|---|---|
| `F3` | RPT 1/2 | `D4` | SCATTER | `B4` | M:SNARE |
| `F#3` | RPT 1/4 | `D#4` | BRAKE | `C5` | M:PERC |
| `G3` | RPT 1/6 | `E4` | SPIN BK | `C#5` | HAT ROLL |
| `G#3` | RPT 1/8 | `F4` | HALFTIME | `D5` | HAT TRIP |
| `A3` | RPT 1/16 | `F#4` | SCRATCH | `D#5` | SN ROLL |
| `A#3` | RPT 1/32 | `G4` | M:KICK | `E5` | FLAM |
| `B3` | RPT 1/8T | `G#4` | REVERSE | `F5` | DBL KICK |
| `C4` | RPT 1/16T | `A4` | M:HATS | `F#5` | FLIP |
| `C#4` | | `A#4` | TAPESTP | `G5` | |

### Bank 3: FLEX BEAT

Each key a pattern that reworks the beat, from BT REPT on `F3` to HALF GAP on `G5` (`F#5` is FLIP). The FLEX settings page: **Quant** (OFF, BEAT, BAR), **Mode** (ONE SHOT, LOOP), **Mix**.

</div>

---

## The sound pages

Each part's button opens its group; each press goes to the next page; from elsewhere it returns to the page you last used there. **SELECT** walks every page in order. Space and Mix are on the dial only. Pages marked **A** show only with Advanced on. **SEL** + **ALGORITHM** steps through the part's sounds (drum pages: the whole kit).

| Page | Button | Knob 1 | Knob 2 | Knob 3 | Knob 4 |
|---|---|---|---|---|---|
| Play | HOME | Tempo | Mix | Keys | Style |
| Pad | ENV | Level | Bright | Sound | Detune |
| Pad env **A** | ENV | Attack | Hold | Release | Rest |
| Pad LFO **A** | ENV | Rate | Depth | Shape | Target |
| Chords | ENV | Chord | Voicing | Chorus | Loop |
| Bass | LFO | Level | Sound | Sub move | Wobble |
| Bass filter | LFO | Type | Cutoff | Reso | Env amt |
| Bass env **A** | LFO | Trigger | Attack | Decay | Amount |
| Bass LFO **A** | LFO | Rate | Depth | Shape | Target |
| Bass line | LFO | Mode | Length | Move | Glide |
| Lead | EDIT | Level | Cutoff | Reso | Env mod |
| Lead env **A** | EDIT | Decay | Accent | Slide | Sound |
| Lead line | EDIT | Density | Length | Range | Mutate |
| Lead answer **A** | EDIT | Answer | Every | Direction | Sync |
| Lead steps **A** | EDIT | Step | Note | Octave | Frozen |
| Pluck | ARP | Level | Sound | Density | Octave |
| Pluck 2 **A** | ARP | Decay | Style | Rate | Range |
| Deja vu **A** | ARP | Pluck vu | Loop | Leaps | Motif |
| Pluck steps **A** | ARP | Step | Note | Octave | Frozen |
| Drums | SEQ | Level | Drive | Swing | Pattern |
| Links **A** | SEQ | K>Bass | S>Pad | H>Acid | P>Clock |
| Kit | SEQ | Kick | Snare | Hats | Perc |
| Groove | SEQ | Lane | Density | Source | All dens |
| Steps **A** | SEQ | Lane | Ratchet | Push | Level |
| Feel **A** | SEQ | Ghosts | Accents | Pad comp | Humanize |
| Phrase **A** | SEQ | Chain | Slice | Time | Cond |
| Space | dial | Echo | Reverb | Size | Motion |
| Reverb | dial | Type | Damping | Echo time | Amount |
| Comp/Limit **A** | dial | Ratio | Thresh | Make-up | Ceiling |
| Mixer | dial | Track | Level | Pan | Send |
| Global | GLO | Root | Scale | Tune | Chord len |

**Scale** (Global): 18 twelve-tone modes, then 7 microtonal scales, each note tuned off the twelve-tone note: `JMA` Just maj and `JMI` Just min (pure ratios), `SEP` Septimal (ratios with 7), `RAS` Rast and `BAY` Bayati (quarter tones), `SLE` Slendro and `PEL` Pelog (gamelan). Every voice plays the tuning; MIDI out sends the nearest twelve-tone note.

<div class="cols">

**Step pages** (Lead steps, Pluck steps, Steps): a white key chooses the step, the knobs edit it. An edit to a lead or pluck step freezes the line.

**The screen.** The header names the page and its place in the group (`BASS 1/5`), or on Play the style, key and scale, piece code and tempo; messages show there too. The tab chain above the knobs: **T** tempo, **P** pad, **B** bass, **L** lead, **K** pluck, **R** drums, **S** space, **M** mix, **G** global.

</div>

---

## The sequencer and the settings

<div class="cols">

**The sequencer** (hold **SEQ**): six lanes (KICK, SNARE, CLAP, HAT, OPEN, PERC) of sixteen steps. Tap **SEQ** for Drums again.

| Press | Sequencer |
|---|---|
| **OCT-** / **OCT+** | The lane. |
| White key | A step on or off. |
| Knobs | Level, Tune, Decay, Pattern (to edit). |
| Black key 1-6 | The lane plays that pattern's lane, from the next bar. |
| Black key 7 (`G#4`) | The lane follows the piece again. |
| **SEL** + white 1-6 | The pattern to edit; tap keeps it, held plays it while down. |
| **SEL** + black 1-6 | Copy this pattern there. |
| **SEL** + knob 1-4 | Euclidean hits, rotation, chance, lane length. |

**The settings** (hold **HOME**): **SELECT** walks the pages (right: USB & MIDI, CHANGE, KEYS, FLEX; left: AUTO DJ, the effects'), **FX** or **HOME** closes.

| Page | Knobs |
|---|---|
| SETTINGS | **Saver** (OFF, 1, 3, 10 MIN: the screen goes dark while playing), **Advanced** (ON: every page), **Composer** (OFF: you record every part), **Sync** (the MIDI clock followed: AUTO, the first to come; INT, none; USB; TRS). |
| AUTO DJ | Pieces, Ramp, Intro, Key (page 2). |
| USB & MIDI | **Level** (KNOB: USB audio follows MASTER; FIXED: the limiter's output), **MIDI out**, **Lights** (keys light to the music), **Voices** (DX or DY: the thirty built-in DX7 voices). |
| CHANGE | Tone, Drums, Parts, Effects (page 2). |
| KEYS | Arp, Hold, Rate, Range (page 4). |
| FLEX | Page 5. |

**Help cards.** Hold **ENV**, **LFO**, **EDIT**, **ARP**, **GLO**, **OCT-** or **OCT+** for 0.9 s. **Tap SEL** for the shortcut list; **SELECT** turns its six pages; any button closes it.

**What is kept across power-off.** Saved pieces (written at once). Tune and MIDI out (2 s after a change). Composer. The settings pages, the effects' settings, and whether the auto-DJ is on. Unsaved changes to a piece are lost with another piece or power-off.

**MIDI in** (USB or TRS): clock and start/stop drive the grid; channel 1 notes add or remove a note from the scale.

</div>

---

## The computer side

<div class="cols">

**The emulator** (kylewerle.github.io/DUBPLATE/emu/) is the real firmware in WebAssembly. Drag or scroll the knobs; Shift-click or right-click a button to hold it. The computer keyboard plays the panel too (Space PLAY, Enter REC, Q-I and A-K the white keys).
**Remote.** With the music stopped, **SEL** + **GLO** on the FM-1: its panel plays the emulator over USB MIDI (Connect MIDI in the emulator first). **SEL** + **GLO** again to come back, stopped. Any other MIDI keyboard plays the emulator's keys; **MIDI learn** maps its other controls.

**Your own DX7 voices** play on the pluck, after its built-in sounds. On the installer page: **Load DX7 voices**, choose `.syx` files, tick the voices, **Send the chosen voices**. The editor page (kylewerle.github.io/DUBPLATE/editor/) edits parameters and DX7 voices.

**Backups.** Installer page, **Back up and restore your pieces**: **Save a backup** (pieces, settings, DX7 voices) and **Restore the chosen backup** (checked first, DUBPLATE backups only).

**The load line** (hold **GLO**): `CPU nn` how hard the FM-1 works, `XR n` dropouts heard, `C2 nn` the second core's load, `C1` it stopped, `S1`/`S2` easing off to keep up. To report crackles: installer page, **Live status**, **Start**, play a minute, **Save CSV**.

### Troubleshooting

- **No sound:** MASTER; PLAY; the MIX fader at one end; a mute (hold GLO); a latched effect (`FX` in the header); a part's level at 0; ATMOS has no drums; Remote.
- **Nothing after the boot card:** press **PLAY**.
- **The installer does not find the FM-1:** Chrome or Edge, a data cable, no DAW, allow SysEx. An old version offered: hard-refresh (Ctrl+F5).
- **The buttons do not match their labels:** hold **OCT-** + **OCT+** while switching on for the hardware calibration.

### Credits and licence

DUBPLATE modifies DARK-1 by Polystellarflow, which modifies PERF-1 by deamonSLINKY, a fork of HYP-1 (RedtailWorks) and AMB-1 (Charles Vestal). Platform: Felucca by Leo Kuroshita (Hügelton Instruments), by way of X0X and FoMni. FM engine: Melodee by Kerem Kilic, after Dexed and MSFA. Full credits: LICENSING.md. Source and issues: github.com/KyleWerle/DUBPLATE. GPL-3.0-only, no warranty. M-VAVE and FM-1 are trademarks of their owners; DUBPLATE is not affiliated with M-VAVE.

</div>
