# DUBPLATE changelog

## 0.9.2 (2026-12-06)

- **UPDRAFT, an eleventh style:** floating jungle at 155-174. The amen rebuilt as pattern data: the kick on 1 and 11, the snare on 5 and 13 with the amen's 8 and 10, its ghost snares written in and landing late, and a four-bar figure that moves a step or two a bar. Over it open pads held for many bars, a sparse warm sub, bells, mallets and flutes far back, and a drumless intro. It sits between ATMOS and DAYBREAK on the STYLE knob, in sky cyan, with a daylight scene of clouds drifting below the horizon.
- **No more going silent:** after a while of playing, the sound could stop for good while the screen and the load line went on, until a restart. A breakdown or a build sweeping the low-pass, with swung or late hits cutting the audio into short pieces, made the filter's corner glide overshoot, further each time, until the filter failed and the master's compressor held the whole mix at nothing. The glide now stops on its target, and a bad sample that still reaches the master is taken out and the filters before it start again.
- **Stop ends a fill:** stopped in the middle of a fill, the fill's other hits played when PLAY started the music again. Stop now ends the fill.
- **A tight ride in UPDRAFT:** the open hat plays the break's ride as a short ping, its metal over its noise, not a splash. A new style setting, `drums.ride.noise_pct`, sets the ride's noise against the kit's open hat.
- **Plucked strings:** Nylon and DARK PIZZ are now plucked strings in place of FM: the top dies before the body, every hit differs, muted notes are darker, open notes ring and now and then sound the octave harmonic, and a note struck twice strikes the string that still rings.
- **Pluck rate 1/2:** the Rate knob has a fifth setting past 1/16, a note every half bar. UPDRAFT's U02, U07 and U08 play their pluck at it, slow over the break.
- **No clicks from the effects:** HIPASS and the low-pass key switched their filter in and out, and the beat repeats and REVERSE cut their slices in 1.5 ms: on a sub, all of them popped. The filters now fade in and out and their corner slides smoothly, and the repeats fade each slice over 5 ms in an S curve.
- **MASTER knob:** the knob's old middle (the styles at about -12 LUFS) now sits at three quarters of the turn. The first three quarters are the quiet half of the old turn, so the knob's physical middle plays about 7 dB quieter; the last quarter drives the limiter as the old upper half did.
- **SPIRAL holds:** held while the tape echo's second head was sliding to a new place, SPIRAL faded away instead of building. The second head now holds still while SPIRAL is up and slides on after.

## 0.9.1 (2026-12-03)

- **FX menu:** unlatching SWEEP (F3) or SCRATCH (F#4 on the BEAT FX bank) turned the effect off but left its key lit. The key now goes dark.

## 0.9 (public beta, 2026-12-02)

DUBPLATE is dubstep firmware for the M-VAVE FM-1, a modification of DARK-1. 0.9 is the first public release, a beta:
tell us what you hear and what breaks ([issues](https://github.com/KyleWerle/DUBPLATE/issues)), and 1.0 follows from it.

- **Ten styles, ten pieces each,** in the knob's order: ROOTS, GHOST, MINIMAL, GRIME, DRILL, HEAVY, FOOTWORK, BATTLE, ATMOS and DAYBREAK. Each has its own drums, sub and bass, lead, plucks, pads and percussion, its own phrasing, drops and breakdowns.
- **Parts leave by their sequence:** the composer and the auto-DJ bring parts in and out by how many steps play, never by a mute or a filter. DROPOUT and TAPESTOP stay as short transitions.
- **The fills:** RUSH, DRAG, STUMBLE, DROPOUT, SPLIT and THIN, which leaves only the kick, snare and clap to the bar line. The FILL key on the SAVE map plays THIN.
- **Rolling drum slots:** the six drum slots refill from the style while they are not playing. A refill's kick, snare and clap come together from one written pattern, so the style's backbone stays; the hats, open hat and perc mix the style's figures and generate part of them. Each style sets a range for the generated share, and CHANGE roams it per piece. Pattern 1 keeps its kick, snare and clap and rolls its top: each auto-DJ round after a piece's first, and on half of FLIP's taps (the card's GROOVE row). A slot edited in the sequencer is never refilled.
- **Record every part:** the drums, the bass line, the lead, the pluck and the chords (PAD records one chord a bar as the piece's progression, and every part follows it). The keys play the part of the page they are on, in its own octave. REC takes over the screen with the take's window; the Play screen shows which parts hold recordings. A part played live is in hand: the composer's line for it yields until a phrase after the last note.
- **Notes from the keys take their step's accent,** as the composer's notes do: the drum step's level, the lead line's accent, the bass's role in the bar.
- **REC tapped twice** clears every recorded part and keeps recording. **REC held** clears the part of the page you are on and keeps recording.
- **Held keys write as the playhead passes:** a held lead note slides, a held bass note ties, a held pluck note rests.
- **The composer off** (the Composer knob on the SETTINGS page): every part is empty until you record it, and the harmony holds the home chord until you record a progression. FLIP and CHANGE change the sounds, and the auto-DJ arranges what you recorded: its sections, transitions and fills, with the drum fills and ghosts placed on your own hits.
- **The changed mark** beside the piece's name lights for every climb from the stored piece (FLIP, CHANGE and their new lines, the auto-DJ's key walk, refilled and rolled drum slots, a mood away from 50, edits), with how far the piece has moved.
- **The Play screen's knobs** are TEMPO, MIX, KEYS and STYLE. A style or piece turned while playing is browsed, locks after 2 seconds of rest and comes in on a 2-bar line (CUEING, LOCKED, IN n BARS). SAVE tapped while one is browsed takes it at once, for the next 2-bar line.
- **The auto-DJ** plays a set by itself, and is on from the first power-on. PERFORM is its panel: AUTO-DJ, LENGTH, CHANGE and SHAPE. Its sections keep to the four-bar phrase: a drop lands on a phrase's first bar.
- **HOME** out of the settings goes back to the home screen you were on.
- **FLIP and CHANGE** move each part inside the style's range. FLIP (F#5) lands on the next bar; CHANGE acts on every turn of the piece. ALGORITHM is the mood on every page.
- **The pressing:** each power-on presses a new record, so the same piece grows its own way. A saved piece keeps its pressing and replays exactly. SEL + SAVE saves from any page; the factory reset asks for a second SAVE.
- **SAVE stores what you hear:** FLIP's and CHANGE's sounds, knobs and new lines, the bass's figure pair for each set, the drum slots as they play, the key the auto-DJ walked to, and the mood folded into the piece (the mood goes back to 50). CHANGE's passing moves (drum rolls, lane holds, sit-outs) and a pattern held on its key in the sequencer are not stored.
- **The black keys** hold a sound-system set by family: THROW, SPIRAL and SPLASH (echo and space), SUB OUT and HIPASS (taking away), RPT 1/4, 1/8 and 1/16 (repeats), TAPESTP and SPIN BK (endings), and FLIP on F#5. Every effect starts on the press and its way out lands on the grid. The header names the held effect. While the player holds an effect, CHANGE's effect gives way, and the build's and the drop's repeat, tape stop and silent beat give way to a repeat, tape stop or spin the player plays. REV SWELL, FREEZE, SWEEP, RISER and RPT 1/16T are in the FX menu.
- **Its own screens:** a typeface drawn for DUBPLATE, a scene for each style, a turntable boot card, and the record label and FLIP card.
- **The output meter** along the scene's foot reads what leaves the box, after the style's level and the master knob: the bar is the loudness (averaged over 300 ms), a held segment is the peak, and 0 dB is the output's full scale. Over 0 dB the segments turn white, and the square at the end lights while the limiter takes more than 2 dB.
- **Mixed on buses:** each style's drums play through a drum bus (a transient shaper, then a clip from soft to hard), and DRILL's, GRIME's and HEAVY's bass through a bass bus. A look-ahead limiter at -1 dBFS only cleans up the peaks. With the master knob at its middle the styles play at about -12 LUFS, as loud as the records a DJ plays beside them (ATMOS lower). Under the middle the knob is a clean volume; over it, it drives the limiter.
- **The sub moves under the notes:** each style plays its own sub motion inside the bass. HEAVY and MINIMAL pulse, GHOST gates and bends, MINIMAL and GRIME dive, ROOTS swells, and ROOTS's notes start bright and close down to sub. DRILL, BATTLE, FOOTWORK, ATMOS and DAYBREAK keep a solid sub. The sidechain duck lets go later in HEAVY, MINIMAL, BATTLE and GHOST.
- **The Bass page** is Level, Sound, Sub move and Wobble, and draws the bar playing: the top's wobble above, the sub's moves below, each beat named, the playhead on the step. **Sub move** sets how much the sub moves, from a solid wall at 0 to the style's whole motion at 100, and SAVE keeps it with the piece. **Wobble** is the Bass LFO's depth.
- **Each style's mix** is balanced against records of its kind: the sub set per style, ROOTS's snare, hats and top brought up, MINIMAL's snare up, every part that plays heard in the mix, and a 12 Hz subsonic cut.
- **The USB audio at FIXED** takes the limiter's output, MASTER's volume left out (its drive above the middle still counts).

- **Installing:** the installer page checks the package's size and checksum before it writes, and after an interrupted install it resumes and waits for the FM-1 to restart and name itself. Going back to the stock firmware erases DUBPLATE's saves: save a backup first (the installer page, or `tools/fm1_backup.py`) and restore it after.
- **A save that fails says NOT WRITTEN,** also when it waits for a style change.

## Before DUBPLATE

DUBPLATE grew from DARK-1, which grew from PERF-1, HYP-1 and AMB-1. Their changes are in their own repositories:
[DARK-1](https://github.com/sparky480v/Dark-1) (with PERF-1's history) and [AMB-1](https://github.com/charlesvestal/fm1-amb).
