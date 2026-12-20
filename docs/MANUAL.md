# DUBPLATE

DUBPLATE turns the M-VAVE FM-1 into a bass music groovebox. Switch it on, press **PLAY**, and a piece plays by
itself: drums, a sub and bass, a lead, a pluck, pads and percussion, with its own drops and breakdowns. You do not
have to play a note. You steer: pick a style and a piece, let the auto-DJ run a set, FLIP the parts, throw effects,
mute and solo, play along on the keys, record your own parts into the piece, and save what you like. Switch the
composer off and a piece starts empty: you build it part by part, and the auto-DJ arranges what you recorded.

There are twelve styles with ten pieces each. Every style has its own sounds, its own phrasing and its own scene on the
screen. FLIP and CHANGE move each part inside the style's range, so a piece keeps moving and stays in its style.
Each power-on presses a new record: the same piece grows its own way, and a saved piece replays exactly.

This is version 0.9.1, a public beta. If something sounds wrong or breaks, report it (section 19 says how).

DUBPLATE is a fork of [DARK-1](https://github.com/sparky480v/Dark-1) by Polystellarflow, which is a
fork of PERF-1. The instrument underneath (the pages, the sequencer, the effects, the saves) comes from
there. DUBPLATE has its own music, sounds, screens, typeface and controls on the Play and Perform pages.

New to the FM-1? Read the [beginner's guide](https://github.com/KyleWerle/DUBPLATE/blob/main/docs/GUIDE.md) first. For every control on paper, print the
[quick manual](https://github.com/KyleWerle/DUBPLATE/blob/main/docs/QUICK.md).

## Contents

1. [Install](#1-install)
2. [Your first ten minutes](#2-your-first-ten-minutes)
3. [The panel](#3-the-panel)
4. [The screen](#4-the-screen)
5. [Styles and pieces](#5-styles-and-pieces)
6. [The pressing, saving and the factory reset](#6-the-pressing-saving-and-the-factory-reset)
7. [Play and Perform](#7-play-and-perform)
8. [FLIP and CHANGE](#8-flip-and-change)
9. [Sections: SAVE](#9-sections-save)
10. [Playing along](#10-playing-along)
11. [Effects](#11-effects)
12. [The sound pages](#12-the-sound-pages)
13. [The sequencer](#13-the-sequencer)
14. [Settings](#14-settings)
15. [Your own DX7 voices](#15-your-own-dx7-voices)
16. [The emulator](#16-the-emulator)
17. [Load and status logs](#17-load-and-status-logs)
18. [Troubleshooting](#18-troubleshooting)
19. [Credits](#19-credits)

---

## 1. Install

You can try DUBPLATE before you install it. The [emulator](https://kylewerle.github.io/DUBPLATE/emu/) runs the
same firmware in your web browser, with sound.

> Installing firmware is at your own risk. DUBPLATE has been tested on one FM-1. Anything stored on the FM-1 can
> be lost when the firmware is replaced: save a backup first (below), and keep your own copies of the `.syx` files
> you load.

### Installing DUBPLATE

1. Download `DUBPLATE-X.Y.fwsc` from the [latest release](https://github.com/KyleWerle/DUBPLATE/releases/latest),
   or use the package the installer page carries.
2. Open the [installer page](https://kylewerle.github.io/DUBPLATE/install/) in Chrome or Edge.
3. Connect the FM-1 straight to the computer with a USB cable that carries data. Some cables only charge.
4. Close any other program that uses the FM-1's MIDI port, such as a DAW.
5. When the browser asks, allow MIDI with SysEx. SysEx is the kind of MIDI message the installer uses.
6. Press **Save a backup** if the FM-1 has pieces you want to keep.
7. Press **Install**.

Do not unplug the cable or close the page while the installer writes. When the install is done, the FM-1 restarts
into DUBPLATE and the page checks the version it reports. The package carries its own update loader, so you can
install another firmware afterwards.

### Backing up and restoring

The **Back up and restore your pieces** card on the installer page protects what DUBPLATE has stored.

- **Save a backup** reads the saved pieces, the settings and the DX7 voices from the FM-1 and saves them to a
  file. Do this before you install anything. A change you did not save is not in the backup.
- **Restore the chosen backup** writes a backup file back to the FM-1, then the FM-1 restarts. It replaces what is
  stored. The restore checks the whole file before it writes, and takes only DUBPLATE backups.

If the screen says `SAVES LOCKED` / `BACK UP FIRST`, the saves on the FM-1 came from a later firmware. DUBPLATE
does not store over them. Save a backup, then decide.

### Going back to the stock firmware

**Back to the stock firmware**, at the bottom of the installer page, puts M-VAVE's own firmware back. The stock firmware
erases every piece saved in DUBPLATE. Save a backup first, and restore it after you install DUBPLATE again.

1. Download `FM-1.fwsc` from the link on the page (it is also on
   [m-vave.com/download](https://www.m-vave.com/download)).
2. Choose that file on the page. The page checks the file's SHA-256 and refuses any other file.
3. Connect the FM-1 and press **Install the stock firmware**.

### Update mode

In update mode the installer can write to the FM-1.

1. Hold **OCT-** and **OCT+** together while DUBPLATE runs.
2. After 2 seconds the screen counts down: `UPDATE MODE IN 3..`. Let go to cancel.
3. At 5 seconds the FM-1 goes into update mode.

If an install is cut off, the FM-1 stays in update mode until a write finishes. Press **Install** again.

### Safe mode

If DUBPLATE crashes twice in a row while it starts, the FM-1 starts in safe mode. The screen is black and says
`DUBPLATE SAFE MODE`. There is no sound, but USB works. Reinstall from the installer page, or press **PLAY** to try
again.

If DUBPLATE crashes while it runs, the next start shows `RESTARTED AFTER A CRASH` with an address. Note the
address if you report the crash.

### What protects an install, and what does not

The installer and safe mode cover a bad install of the app. They do not cover a damaged start-up sector or boot
loader, or power lost in the middle of a write. No hardware way in has been found for this chip. If the FM-1 does
not start but shows up on USB as `4C4A:8057`, the source has a last-resort rescue tool, `tools/fm1_rescue.py`. Read
[BUILDING.md](https://github.com/KyleWerle/DUBPLATE/blob/main/BUILDING.md) before you use it.

---

## 2. Your first ten minutes

![The Play screen](img/screen-play.png)

1. Switch the FM-1 on. The boot card shows a turntable and the piece it loads. When it says **PLAY TO DROP**,
   press **PLAY**. Any other button or key goes to the Play screen with the music stopped.
2. Turn **PRESETS** for the next piece. Turn the fourth knob (**STYLE**) for another style.
3. Press **HOME** to switch between the Play screen and PERFORM. On PERFORM, turn the first knob (**AUTO-DJ**)
   to the right. The auto-DJ plays a set by itself.
4. Press black key **F#5** to FLIP: on the next bar the parts change.
5. Turn **ALGORITHM** for the mood: left is chill, right is peak.
6. Play the white keys. They play the part on the third knob (**KEYS**) in the piece's scale.
7. Hold **SEL** and press **SAVE** to save the piece.

If you are lost, press **HOME**. Tap **SEL** for the list of shortcuts.

---

## 3. The panel

The FM-1 has 27 keys from **F3** to **G5**: sixteen white and eleven black.

| Control | Pressed or turned | Held |
|---|---|---|
| **MASTER** | Volume. | |
| **SELECT** | The next or last page. In the FX menu: the next bank. On a settings page: the next settings page. | |
| **ALGORITHM** | The mood, on every page (0 chill to 100 peak). | With **SEL**: the sound of the part on screen; on a drum page, the kit. |
| **PRESETS** | The next piece. While playing, the piece is cued and mixes in (section 5). | |
| **KNOB 1-4** | The four values of the page. | |
| **HOME** | The Play screen; again, PERFORM; again, the Play screen. Out of the FX menu or the settings: back to the one you were on. | The settings (section 14). |
| **ENV** | Pad, then Chords. | Its help card. |
| **LFO** | Bass, then Bass filter, then Bass line. | Its help card. |
| **EDIT** | Lead, then Lead line. | Its help card. |
| **ARP** | Pluck. | Its help card. |
| **SEQ** | Drums, then Kit, then Groove. In the sequencer: back to Drums. | The sequencer (section 13). |
| **GLO** | Global. | Mute and solo on the keys, tap tempo (section 10). |
| **SAVE** | The next section, on the next bar (section 9). | The section map on the keys. |
| **SEL** | The shortcut list. | A modifier (below). |
| **FX** | The effects menu, on and off (section 11). | |
| **PLAY** | Start and stop. | |
| **REC** | Record the part the keys play (section 10). Tap twice: clear every recording. | 1 s: clear the recording of the part the keys play. |
| **OCT- / OCT+** | The octave of the voice whose page is up; on other pages, the whole song's. In the sequencer: the lane. | Both for 5 s: update mode. |
| **White keys** | Play the KEYS part. | |
| **Black keys** | Hold an effect while the key is down. **F#5**: FLIP. | |

With **SEL** held:

| Press | What happens |
|---|---|
| **SEL** + **SAVE** | Save the piece, from any page. |
| **SEL** + **ALGORITHM** | The sound of the part on screen, or the kit on a drum page. |
| **SEL** + an FX key | That effect's settings page (FX menu open). |
| **SEL** + **GLO** | Remote: the FM-1's panel plays the emulator (stop the music first, section 16). |
| **SEL** + a white key 1-6 | In the sequencer: the pattern to edit. |
| **SEL** + a black key 1-6 | In the sequencer: copy this pattern there. |
| **SEL** + **KNOB 1-4** | In the sequencer: a Euclidean pattern, its rotation, the lane's probability, the lane's length. |
| **SEL** + **KNOB 4** | On Lead line: what a mutation changes. |

### Help cards and the shortcut list

![A help card](img/screen-help.png)

Hold **ENV**, **LFO**, **EDIT**, **ARP**, **GLO**, **OCT-** or **OCT+** for about a second. A card says what the
button does. A key, a turn or another button puts the card away.

![The shortcut list](img/screen-shortcuts.png)

Tap **SEL** and the shortcut list opens. It has six pages: Play and pieces, Find your way, Mute and solo, Keys and
REC, Sequencer, More. Turn **SELECT** for the next page. **SEL**, **HOME** or any other button closes the list.

---

## 4. The screen

The screen has three bands: a header at the top, the main area and the knobs at the bottom.

- **The header** names the page and its place in its group (`BASS 1/5`). On the Play screen it shows the style's
  tag, the key and scale, the piece's code and the tempo. `FX` shows while an effect is latched. Messages appear
  here: what a button did, or what is coming (`FLIP NEXT BAR`, `PIECE H02 CUEING`, `MIX IN 3`). While a black key
  holds an effect (section 10), the header names the effect in place of the style's tag or the page's name.
- **The climb mark** is a dot and five segments after the piece's code on the Play screen, and after the page's
  name on the other pages. It lights when **SAVE** would store something other than the stored piece (section 6).
  The segments show how far the piece has moved: one segment for a small change, all five for ten changes or more.
  A knob turned back to its stored value puts the mark out again.
- **The main area** shows the page's own picture: a filter curve, the drum lanes, the mixer's meters. A page
  without a picture of its own shows the style's scene.
- **The knob row** shows the four knobs' names and values. The knob you turn is lit for a moment. Above the knobs,
  a chain of tabs shows where you are: **T** tempo, **P** pad, **B** bass, **L** lead, **K** pluck, **R** drums,
  **S** space, **M** mix, **G** global.

### The Play screen

The Play screen is the first page and the one **HOME** goes to.

- **The section row** at the top names the section playing, the next section that is sure to start, and a timer
  of the bar's sixteen steps.
- **The parts row** runs along the top of the scene: PAD, BASS, LEAD, PLUCK, DRUMS. A part you recorded has a
  red dot. A part in your hand (section 10) has a frame in its colour.
- **The scene** is the style's picture. One thing in it moves to the music: rain on the water, a tube light, a
  train's windows, a dancer, snow, glints, a pirate signal, a sensor's sweep down a tunnel.
- **The chord sign** hangs under the parts row with the chord's name.
- **The label**: when a piece comes in, its record label shows its name, its code, its tempo and its key.

While REC records, the take covers the scene (section 10).

![Recorded parts on the Play screen](img/screen-play-recorded.png)

Each piece has a code: the style's letter and the piece's number, for example `H01` for HEAVY's first piece.

---

## 5. Styles and pieces

The table lists the styles in the order of the **STYLE** knob: a night from dusk to dawn and into the day, from ROOTS to TRACE.

| Style | Letter | What it is | Tempo |
|---|---|---|---|
| ROOTS | R | Deep dub: a clean sub held long with space between, a tight snare on 3, skanks and siren thrown into the echo. | 138-141 |
| GHOST | G | Ghost garage: skipping 2-step kicks, hats round the off-beat, a bass stepping off the root by semitones under a slow breathing filter, sub accents, minor ninth pads in crackle. | 115-130 |
| MINIMAL | M | Minimal half-step: one held sub note, hats on eighths, layers in and out every sixteen bars. | 135-140 |
| GRIME | E | Grime: hard-quantized 140, sparse syncopated kicks, a held square bass with room, string stabs, cold and dry. | 138-141 |
| DRILL | D | Chicago drill: half-time 140, long sliding 808s on the kicks, ratcheting hats, a hard snare on 3, a dark loop under. | 140-145 |
| HEAVY | H | Heavy half-step: kick on 1, 3 and 4, snare on 3, a distorted riff over a mono sub, dread intervals. | 138-142 |
| FOOTWORK | F | Minimal footwork: 3+3+2 kicks and claps, stuttering pitched perc, a deep held sub, low dark pads. | 158-162 |
| BATTLE | B | Battle juke: kick on 1, 6, 10 and 14, a hard clap on 4, a screaming acid line, a strange wobbling bass, dry. | 158-162 |
| ATMOS | A | Atmospheric: long pads in a wide reverb, a held sub, glass and bells far off, no drums. | 130-140 |
| UPDRAFT | U | Floating jungle: the amen rebuilt, its ghost snares written in and late, open pads held long, a sparse warm sub, bells and mallets far back. | 155-174 |
| DAYBREAK | Y | Dawn over the lake: bright major pads in the low mids, a soft house kick, swung hats, a small moving sub. | 120-130 |
| TRACE | T | Test tones in an empty tunnel: a clean sine sub at the bottom, clicks, bleeps and data at the top, little in between, and silence between the events. It plays quieter than the other styles. | 78-128 |

Each style has ten pieces. Each piece has a name, its own settings and six drum patterns. Some styles start with
a few of their own effects latched on (vinyl, tape, pump or phaser).

### Choosing a piece or a style

- **PRESETS** chooses the piece.
- **STYLE**, the fourth knob on the Play screen, chooses the style. A new style plays its piece of the same number.
  The knob goes round: one click right from TRACE is ROOTS, and one click left from ROOTS is TRACE.

![A piece cued](img/screen-cue.png)

When the music is stopped, the choice comes in at once. While the music plays, a turn only browses:

1. Turn **PRESETS** or **STYLE**. The screen shows the choice and says `CUEING`.
2. Let the knob rest. After 2 seconds the choice locks (`LOCKED`). Or tap **SAVE**: the choice locks at once. That
   tap does not queue a section.
3. With the composer on, the piece or the style mixes in (below). With the composer off (section 10), the choice
   comes in on the next 2-bar line, one to three bars after it locks. The label counts down: `IN 3 BARS`.

![A piece locked](img/screen-cue-locked.png)

Turn again to choose another. Turn back to what plays to cancel (`STAYS`).

![The style picker](img/screen-style.png)

### The mix

With the composer on, a new piece comes in the way a DJ mixes one record into another. The piece playing goes into
its OUTRO, and the new piece's parts come over a group at a time, each group on a 4-bar phrase line. The hats and
the perc come first. The bass comes on the middle line, and the key comes with the bass: the scale, the root and
the chords. The kick, the snare and the clap come last. The pad, the lead and the pluck each come on a line of
their own. Until the key comes over, an incoming pad, lead or pluck plays only the notes that both keys share, so
the two pieces do not clash.

The tempo glides to the new piece's tempo a bar at a time. Two tempos more than 12 BPM apart do not glide: the mix
goes through the old piece's breakdown and build in place of the OUTRO, and the tempo jumps on the drop. The new
piece lands on its groove A after an OUTRO, or on the drop after a breakdown. The shared settings (swing, the sends
and the buses) switch when the new piece lands.

The header follows the mix on every screen. `MIX IN 3`, framed, counts the bars to the phrase line where the mix
starts. Then `MIX>H07 3/6` names the incoming piece and how many of its six groups have come over, on a chip that
fills from left to right as the mix runs and is full on the landing. On a page with a long name the chip says `MIX`
alone. On the Play screen, a part's name lights in the mix's colour once its part has come over. The section line
under the header counts down to the landing: `OUTRO > A IN 12`, or the build and the drop after a breakdown. A take
that REC records (section 10) stops when a mix starts.

![A mix waiting for its phrase line: MIX IN 3](img/screen-mix-in.png)

![A mix running: three of six groups over, the landing in 12 bars](img/screen-mixing.png)

A new style mixes in the same way, with its piece of the same number. Each group plays in the new style from the
line where it comes over: the bass brings the new style's effects (vinyl, tape, pump, phaser) with the key. The
header, the scene and the colours stay the old style's until the new piece lands. A style turned during a mix
sends the mix there, as a piece cued does: the mix goes on into that style's piece of the number it was going to,
the groups not yet over come in the new style, and the ones over change on the landing. Turned back to the style
playing, the mix goes home into its piece. After the landing, the auto-DJ mixes between the new style's pieces.

To mix in a piece or a style by hand:

1. Turn **PRESETS** or **STYLE** while the music plays.
2. Let the knob rest for 2 seconds, or tap **SAVE**. The choice locks.
3. Wait for the next 4-bar phrase line. The mix starts there and runs as many bars as **LENGTH** on PERFORM
   (section 7), at least 8 and at most 32.

A piece or a style you cue replaces a mix that has not started yet, the auto-DJ's or your own. A style cued during
a mix waits until the mix lands, then mixes in. During a style mix, PRESETS chooses among the new style's pieces.

During a mix:

- Tap **FLIP** (F#5) to bring the next group over on the next bar, the earliest planned first: `BASS NEXT BAR`.
  Each tap brings one more. When every group is over or on its way, FLIP works as it does anywhere.
- Tap **REC** to record into the incoming piece. The part the keys play comes over at once, and the take goes into
  the new piece. The bass brings the key with it.
- Cue another piece to send the mix there. The groups that have not come over come from the newest piece. The
  groups already over stay until the landing, and then they change over too. If they had brought their key, the
  key changes a second time. The tempo glides from where it is to the newest piece's tempo.
- A key held over the key moment rings at its old pitch until you let it go. The next key plays the new key.
- Tap **SAVE** to cut: every group not yet over comes over on the next bar, and the new piece plays alone.
- **SEL** + **SAVE** (on Global, **SAVE** alone) stores nothing, because two pieces play. The screen says
  `NO SAVE` / `MIXING`.
- **STOP** finishes the mix at once. The new piece is then the piece, and **PLAY** starts it from its top.

PERFORM shows the mix as a junction. The incoming piece's line leaves the route where the mix starts, runs under
it and joins it where the new piece lands. Each group is a dot on that line at its bar, filled when it has come
over, and the bass's dot names the key it brings. The meters of the tracks that have come over light in yellow.

![PERFORM during a mix: the incoming line, the key it brings, the bass in 3 bars](img/screen-perform-mixing.png)

### Power-on

At power-on, DUBPLATE goes to the style and piece you saved last. If you never saved a piece, it starts on a piece
of ROOTS, the first style on the knob, chosen at random.

---

## 6. The pressing, saving and the factory reset

### The pressing

Each power-on presses a new record. A piece that is not saved grows its own way each time: its fills, ghost notes
and variations are new. Stop and **PLAY** again, and the piece starts again from the top of the same pressing.
Choose another piece, and that piece gets a new pressing.

A saved piece keeps its pressing. Every time you load it, from **PLAY** it plays its own fills, ghosts and
variations again, exactly. FLIP and CHANGE after that are still new each time.

### Saving a piece

Hold **SEL** and press **SAVE**, on any page. On the Global page, **SAVE** alone saves too. The header says
`STORED` and the piece's code. Saving does not work while the FX menu is open. Saving does not work during a mix
either, because two pieces play (section 5): the screen says `NO SAVE` / `MIXING`.

The piece is saved as you hear it. The sounds, knob moves and new lines that FLIP and CHANGE made become its own:
a new lead or pluck line, a new chord walk and the bass's new figures. The save also stores the chords heard, the
bass's figures (a pair for each of its two sets), the six drum patterns as they play, refills and rolls too
(section 13), your recordings (section 10) and its pressing. Each style keeps its own ten pieces. While the music
plays, the sound dips for a moment during the write.

- **The mood** (section 7) goes into the piece. The settings the mood moves are stored as you hear them, and the
  mood goes back to 50, so the piece sounds the same after the save and after a power-off.
- **The key** is the key you hear. If the auto-DJ walked the key to a new piece (**Key** on WALK, section 7), the
  piece is stored in that key. The drop's key change belongs to the drop and is not stored.

A save leaves out what passes:

- CHANGE's drum rolls and the parts it sits out.
- A value CHANGE holds on a lane for a part. The save stores the value the lane goes back to, and the hold plays on
  until the next turn.
- A pattern you hold with **SEL** and its white key in the sequencer (section 13). The save stores the pattern that
  comes back when you let go.

The climb mark (section 4) follows what a save stores. It lights for FLIP's and CHANGE's sounds, knobs and new lines,
a refilled or rolled drum pattern, a mood away from 50 and a key the auto-DJ walked to. When the mark is out,
**SAVE** has nothing new to store.

### The factory reset

The factory reset puts the piece on screen back to its factory settings.

1. Press **GLO** for the Global page.
2. Hold **SEL** and **SAVE** together. After a moment the header says `KEEP HOLDING: FACTORY`.
3. After 1.5 seconds the header asks `FACTORY?` / `SAVE AGAIN: YES`. Let go.
4. Press **SAVE** again within 3 seconds to confirm.

Any other button, or no answer, cancels (`FACTORY CANCELLED`). After the reset the piece gets a new pressing.

---

## 7. Play and Perform

**HOME** switches between two screens: the Play screen and PERFORM.

### The Play screen's knobs

| Knob | What it does |
|---|---|
| **TEMPO** | Beats per minute, 56 to 190. |
| **MIX** | A fader between the parts: 50 is the full mix, left fades to the tonal parts alone, right to the drums alone. It stays when you change the piece and is not saved with a piece. |
| **KEYS** | The part the keys play: PLUCK, PAD, LEAD, BASS or DRUMS (section 10). |
| **STYLE** | The style (section 5). |

### PERFORM: the auto-DJ's panel

![PERFORM](img/screen-perform.png)

PERFORM draws the piece's plan as a route over the scene. The line runs a bar a step, in the colours of the
sections it passes. Where a section starts there is a station with its name. A fill, a special or a FLIP is a
square on its bar. What lands on the next bar waits in a frame that closes to it. Under the route are the eight
tracks' meters, the effects that are on, the part the keys play and the mood.

| Knob | What it does |
|---|---|
| **AUTO-DJ** | Right: on. Left: off. A new FM-1 starts with it on. |
| **LENGTH** | How long a groove runs before the auto-DJ moves on: 8, 16, 32, 64 or 128 BARS. A mix you start by hand runs as many bars, at least 8 and at most 32 (section 5). |
| **CHANGE** | How much CHANGE does on each turn, 0 to 100 (section 8). |
| **SHAPE** | How big the breakdown is: 0 is four bars, 50 about half the groove, 100 as long as the groove. |

With the auto-DJ on, the sections run by themselves on the bar clock: a groove with a fill or the next part now
and then, a drum fill or a THIN on the bar before it ends, then a breakdown, a build and the drop, or a shorter way
on. The sections keep to phrases of four bars: a groove counts from a phrase's first bar, a breakdown runs as long as puts
the drop on a phrase's first bar, and a short cut ends the groove early so its drop lands there too. To keep the auto-DJ in
the section that plays, hold **SAVE** and press that section's key (section 9). Press it
again to let go.

A round is one groove and its way on. With the composer on, each round's groove starts with new hats, open hat and
perc on pattern 1, over the same kick, snare and clap (section 13). A piece's first groove plays its own pattern 1.

With **Pieces** on (below), each piece rolls how many rounds it gets when it comes in. In the piece's last round,
the groove ends into a mix with the next piece (section 5). Three mixes in four go through the OUTRO; the fourth
goes through the breakdown and build. The auto-DJ picks the next piece at random and plays every piece of the style
before it repeats one. With **Pieces** OFF, the auto-DJ never changes the piece.

Parts leave and come back by their sequence, never by a mute. A part that leaves plays only its quarter notes for
a bar, then rests; it comes back the same way, over two bars. Notes keep their tails. The drop and **PLAY** bring
every part to its place at once. Your own mutes (section 10) and the effects stay mutes.

The auto-DJ has four more settings on the AUTO DJ settings page (section 14):

| Knob | What it does |
|---|---|
| **Pieces** | How many rounds a piece gets before the auto-DJ mixes in the next: OFF, SHORT (1-2 rounds), MID (2-4) or LONG (4-8). The knob shows the range in bars at the current **LENGTH**: MID at 16 BARS shows `32-64`, and `1K` is 1024 bars. |
| **Ramp** | The tempo climbs over a piece's rounds: OFF, +2, +4, +8 or +12 BPM. |
| **Intro** | A slow build from **PLAY**: OFF, 1, 2, 4 or 8 minutes. |
| **Key** | The key at the drop: SAME, +2, +3, +5 or +7 semitones, or WALK (each new piece a fourth or a fifth on). |

### The mood

**ALGORITHM** sets the mood on every page, from 0 (chill) to 100 (peak). At 50 the piece plays as it is. Toward
peak the lead, the pluck and the hats get busier and brighter, the bass opens and the drums drive harder; toward
chill they thin out and the reverb grows. The mood moves what the engine hears, not the piece's own settings, and
the knobs on the pages keep showing the piece's values. A save folds the mood into the piece and sets the mood to
50 (section 6).

TRACE plays its pad as a copy of a copy, and there the mood also steps the pad through its levels of wear. At 50 the
pad plays at the piece's own level. Toward chill it steps toward the clean pad; toward peak it steps toward the
most worn copy, with more drive, a coarser grain on the chord's harmonics and a darker top. The pad stays
on the chord at every level. The floor (a faint noise under the mix) and the vinyl's crackle rise and fall with the
wear.

---

## 8. FLIP and CHANGE

FLIP and CHANGE change the music inside the style. Each style has a range for each part, and the changes stay in
it. They swap a drum's kit or a part's sound for another from the style's pool, send knobs gliding to new places,
give a part a new line, or thin a few parts out for a while. None of it touches the saved piece until you save. A
new piece starts clean. A part you recorded (section 10) is yours: FLIP and CHANGE leave its notes alone. A part in
your hand keeps its sound and its knobs too. With the composer off, FLIP and CHANGE change only sounds, knobs and
accents (section 10).

### FLIP

![FLIP](img/screen-flip.png)

Press black key **F#5** while the music plays. On the next bar the flip lands, and the screen turns a record over
and lists what changed. Tap **F#5** up to three times before the bar to stack two or three flips (`X2 NEXT BAR`,
`X3 NEXT BAR`). In a breakdown or a build, a flip also changes the build and the drop to come.

Each flip that lands has an even chance to give pattern 1 new hats, open hat and perc over the same kick, snare and
clap (section 13). The card then shows `GROOVE` / `NEW TOP`.

**F#5** is FLIP on every page where the keys play, in the FX menu and on the SAVE map. It does nothing in the
sequencer, or with **SEL** or **GLO** held.

### CHANGE

CHANGE works on every turn: each time the section or the part changes. The **CHANGE** knob on PERFORM sets how
much it does. At 0 it does nothing. Toward 100 it makes up to two changes on a turn, one more on the way back into
the groove from a breakdown or a build, and never more than three. The turn out of the intro makes no change, so a
piece starts as itself. While a piece is cued, CHANGE waits.

![The CHANGE settings page](img/screen-change.png)

The CHANGE settings page (section 14) sets what CHANGE may touch. CHANGE may always give a part a new line, unless
the line is frozen.

| Knob | Values | What it does |
|---|---|---|
| **Tone** | OFF, SOUNDS, KNOBS, BOTH | New sounds, knobs moving on, or both. |
| **Drums** | OFF, PATTERNS, + ROLLS | Another drum pattern, and a few rolls with it. |
| **Parts** | OFF, ON | Parts thin out and sit out for a while (`PARTS SIT OUT`). |
| **Effects** | OFF, 75+, ON | An effect now and then: never, only when CHANGE is 75 or more, or always. |

---

## 9. Sections: SAVE

A piece runs through sections. **SAVE** moves it on.

### Tap SAVE

Each tap queues the next section on the ring for the next bar: INTRO, A, B, C, BREAK, BUILD, DROP, OUTRO. The drop
comes only out of a breakdown or a build: in a groove the ring skips DROP and goes to OUTRO. The header says the
section and `NEXT BAR`. When a groove goes into a breakdown, the back half of its last bar is a THIN (below), so
the breakdown comes as a release.

During a mix (section 5), a tap cuts to the new piece: every part not yet over comes over on the next bar, and the
new piece plays alone. The header says the piece and `NEXT BAR`.

### Hold SAVE: the map

![The SAVE map](img/screen-savemap.png)

Hold **SAVE** and the keys become a map. Press a key while you hold **SAVE**.

| Keys | What they do |
|---|---|
| White keys **F3** to **C4** | The sections: INTRO, A, B, C, BREAK, BUILD, DROP, OUTRO, on the next bar. The key of the section that plays holds the auto-DJ there (`HOLD`); press it again to let go. |
| Black keys **F#3** to **G#4** | The fills, on the next bar: FILL (the style's pick), RUSH, DRAG, STUMBLE, DROPOUT, SPLIT, NO KICK. |
| White key **G4** | THIN, on the next bar: from the half bar or the last beat to the bar line, only the kick, the snare and the clap play, so the downbeat lands bigger. |
| **A#4**, **C#5**, **D#5** | The specials: RISER (8 beats), SPIN BK, BRAKE. |
| **F#5** | FLIP. |

---

## 10. Playing along

### The keys

On every page where the keys play, the sixteen white keys play one part in the piece's scale, from the root up.
Each part plays in its own register: the bass low, the pad and the lead in the middle, the pluck high.

The part the keys play follows the page. On a part's pages (**ENV**, **LFO**, **EDIT**, **ARP**, **SEQ** and the
sequencer) the keys play that part, and the **KEYS** knob on the Play screen shows it. On the Play screen, turn
**KEYS** to choose the part: PLUCK, PAD, LEAD, BASS or DRUMS. The other pages keep the part that was chosen. The
KEYS part stays when you change the piece.

With DRUMS, the first seven white keys play the kick, snare, clap, closed hat, open hat, perc and a higher perc.
The next seven play the same drums with the percs higher still.

The keys have no velocity. A note from the keys takes the accent of the step it falls on, as the composer's own
notes do: a drum hit takes the step's level, a lead note the line's accent, a pluck note the step's level, and a
bass note the role of its place in the bar. A recorded note plays back with the accent of its step.

The keys do not play in the FX menu, in the sequencer, or on the Steps, Lead steps and Pluck steps pages. There the
white keys choose steps.

### The black keys

The black keys hold the sound-system effects on the whole mix while you hold them, in four families:

| Keys | Family | Effects |
|---|---|---|
| **F#3**, **G#3**, **A#3** | Echo and space | THROW, SPIRAL, SPLASH |
| **C#4**, **D#4** | Taking away | SUB OUT, HIPASS |
| **F#4**, **G#4**, **A#4** | Repeats | RPT 1/4, RPT 1/8, RPT 1/16 |
| **C#5**, **D#5** | Endings | TAPESTP, SPIN BK |
| **F#5** | | FLIP |

An effect starts the moment its key goes down. The way out lands on the grid.

- **THROW** sends the mix above the low end into the tape echo. After you let go, the echo rings on and falls back.
- **SPIRAL** climbs the echo toward self-oscillation. A limit holds it, so it never runs away. After you let go, it
  falls back over a few echoes.
- **SPLASH** sends the snare and the clap hard into the reverb. The rest of the mix stays dry.
- **SUB OUT** cuts the low end below 120 Hz. After you let go, the low end comes back on the next beat.
- **HIPASS** lets go in 25 ms, so the bass lands on the beat you let go on.
- **RPT 1/4**, **RPT 1/8** and **RPT 1/16** loop the last whole quarter, eighth or sixteenth before the press, so the
  loop sits on the grid.
- **TAPESTP** winds down. After you let go, the music comes back on the next beat.
- **SPIN BK** spins once per press. On a long hold it stays silent after the spin.

While a black key holds an effect, the header names it (section 4). SPIRAL, SPLASH and SUB OUT are on the black
keys only. FREEZE, SWEEP, RISER, REV SWELL and RPT 1/16T are in the FX menu (section 11).

You come first. While you hold an effect, on a black key, in the FX menu or on the SAVE map, CHANGE's effect stops
and no new one starts. The build's and the drop's own moves (a stutter's repeat, a tape stop, a silent last beat)
give way to a beat effect you play, such as a repeat, a tape stop or a spin.

### A part in your hand

When you play a part on the keys, the part is in your hand. From the next bar line the composer's own line for that
part rests, and you play in its place. With the drums, only the lane you play steps aside: play the snare, and the
composer's kick, hats and perc play on.

The part stays in your hand until four bars after the bar of your last note. Then the composer's line comes back
over two bars. While a part is in your hand, FLIP, CHANGE and the auto-DJ leave its sound, its knobs and its place
in the mix alone. A part you recorded plays your recording on while it is in your hand.

The parts row on the Play screen frames each part in your hand (section 4).

### The arp

The KEYS settings page (section 14) has an arp for the KEYS part. Turn **Arp** to a pattern and hold a chord: the
arp plays it.

| Knob | What it does |
|---|---|
| **Arp** | OFF, or a pattern: UP, DOWN, UP-DOWN, DOWN-UP, UP&DOWN, PLAYED, RANDOM, WALK, CONVERGE, DIVERGE, THUMB, PINKY, SKIP, CLIMB, STAIRS, CHORD, OCTAVES. |
| **Hold** | ON: notes ring on after you let go, until the next keys. |
| **Rate** | How fast the arp steps: 1/32 to 1/4. |
| **Range** | How many octaves it climbs: 1 to 4. |

![The KEYS settings page](img/screen-keys.png)

### REC: record a part

Every part records. A take writes what you play into the piece, on the nearest sixteenth.

| Part | What a take records |
|---|---|
| LEAD | Notes over the lead's **Length** (Lead line page). A held key holds its note: the steps it passes slide on. |
| PLUCK | Notes over the pluck's loop, up to 64 steps. A held key rests the steps it passes, so its note rings. |
| BASS | One bar of sixteen steps. A note is kept as its distance from the chord's root, so the line follows the chords. A note lasts as long as you hold its key. |
| PAD | The chord progression, one chord a bar. The lowest key you hold names the chord: the scale's chord on that note. Every part follows the progression, and the chord walk stops. |
| DRUMS | Hits into the pattern that plays. |

To record a take:

1. Choose the part: open its page, or turn **KEYS** on the Play screen.
2. Press **REC**. While the music plays, a count-in fills the bar before, and recording starts on the next bar
   line. If the music is stopped, press **PLAY** to start the recording.
3. Play the keys.
4. Press **REC** again to stop. The header says `STOPPED` / `THE PART KEEPS IT`.

A take follows the keys. If you open another part's page or turn **KEYS** during a take, the take records into that
part from there on. One take can build a whole pattern across parts.

Each part has its own first-take rule:

- A lead, pluck or bass with no recording starts empty when the count-in ends. A later take adds to it.
- The drums always add. With the composer off, a first drum take starts from six empty patterns.
- A first pad take starts from the chords you just heard, as many bars as the Chords page's **Loop** (2, 4 or 8),
  else four. With the composer off, it starts on the home chord.
- A chord that you press in the last eighth of a bar is the next bar's chord.

The parts a take records into are in your hand while the take runs and for four bars after it stops. A recorded part
is yours: FLIP and CHANGE leave its notes alone. A save stores the recordings with the piece (section 6).

### The take on the screen

![Recording](img/screen-rec.png)

From the count-in until you press **REC** again, the take covers the scene on the Play screen. Red means recording.

![The count-in](img/screen-rec-countin.png)

- **The count-in** counts the bar before in four beats; the last beat is red. It says what the take does:
  `STARTS EMPTY`, `ADDS` or `A CHORD A BAR`.
- **The lead, the pluck and the bass** show their notes on rows, the highest at the top. A pluck loop longer than a
  bar has `BAR` marks.
- **The drums** show the six lanes of the pattern that plays.
- **The pad** shows the chord that plays in large letters, and the progression's bars in boxes. The bar that plays
  has a red frame.

![A drum take](img/screen-rec-drums.png)

What this take recorded is lit in the part's colour. What the part held before is dim. The red line is the
playhead.

On every other page the take folds to a band at the top of the main area: `REC` (or `COUNT-IN` and the beat), the
part, and its window as a strip of steps.

![The take as a band on the Lead page](img/screen-rec-band.png)

The SAVE map, the shortcut list and the mix on **GLO** show no take.

### Clearing recordings

Clearing changes only the piece that plays. The stored piece keeps its recordings until you save.

- **Hold REC** for 1 second to clear the part the keys play. The part goes back to the composer (`CLEARED`; with the
  composer off the part empties at once and stays empty), and recording goes on at once; with no take going, one starts, with no count-in. The first
  key you play into the part starts it again as a first take. Stop before that, and the composer keeps it. For a cleared progression, the chord walk goes on from the chord that plays.
- **Tap REC twice** within a third of a second to clear every part: the lead and pluck lines, the drums, the bass
  line and the progression. The header says `ALL CLEARED` / `SAVE TO KEEP IT`. Recording goes on at once, with no count-in, and each part
  starts again as a first take.

Do not stop a take and start the next one in quick succession. Two taps of **REC** within a third of a second clear
every recording.

### The composer off

The composer off gives you a blank canvas. Every part is empty until you record into it, and the box still shapes
the sound and the form around what you play.

1. Hold **HOME** for the SETTINGS page.
2. Turn the third knob, **Composer**, to OFF.

From the next bar line no part plays: no drums, no bass, no lead, no pluck, and the pad is silent. The harmony holds
the home chord until you record a progression. Record into the parts (above), and each recorded part plays. **SAVE**
stores what you recorded. The Composer setting is yours, not the piece's: it holds for every piece and across
power-off.

With the composer off:

- **FLIP and CHANGE** change sounds and knobs. A drum move gives your recorded drums new accents. They write no
  notes.
- **The auto-DJ** plays its whole form over what you recorded, even over nothing: the sections, the breakdowns, the
  builds, the drops and the fills. It brings your parts in and out by their sequence, as it does the composer's. It
  does not change to another piece, and CHANGE does not thin parts out.
- **A piece or a style you choose** comes in on the next 2-bar line, without a mix (section 5).
- **The fills** aim at your snare and clap hits: RUSH, DRAG, STUMBLE, DROPOUT and SPLIT play on them. With no snare
  or clap recorded, a fill plays on your busiest lane. With no drums recorded, there is no fill. THIN plays as
  always.
- **Ghost notes** fall only next to your own hits. The Ghosts knob (Feel page) scales them.
- **The composer's extras** stay off: drum drift, the lead's answer, Slice, Chain and the lanes' Sources. A
  **Density** above 50 adds no hits.

### Mute, solo and tap tempo

![The mix on the keys](img/screen-mix.png)

Hold **GLO** and press keys. Each white key mutes a track, and the black key above it solos the track.

| Keys | Track |
|---|---|
| **F3** / **F#3** | Kick |
| **G3** / **G#3** | Hats |
| **A3** / **A#3** | Snare |
| **C4** / **C#4** | Perc |
| **D4** / **D#4** | Bass |
| **F4** / **F#4** | Lead |
| **G4** / **G#4** | Pad |
| **A4** / **A#4** | Pluck |
| **C5** / **C#5** | The four drums together |
| **D5** | Every track back |
| **G5** | Tap tempo: tap it two or more times in time. |

The screen shows the keys while you hold **GLO**, with the load line at the top right (section 17). With the
auto-DJ on, it also shows where the auto-DJ is.

---

## 11. Effects

Press **FX** to open the effects menu. While it is open, each key is an effect.

- **Hold** a key: the effect plays while you hold it.
- **Tap** a key (let go within a quarter of a second): the effect latches on. Tap it again to turn it off.
- Close the menu with **FX**, **HOME** or a page button. Latched effects play on, and the **FX** button blinks.

An effect starts the moment its key goes down, and the way out lands on the grid, as on the black keys (section
10). A repeat loops the last whole step of its grid. TAPESTP comes back on the next beat. SPIN BK and BRAKE play
once per press. REV SWELL, a reversed swell, ends on a beat.

Turn **SELECT** in the menu for the next bank. The four knobs are the FX knobs: **Filter** (low-pass to the left,
high-pass to the right, off in the middle), **Crush**, **Throw** and **Wash**.

### Bank 1: FX

![The FX bank](img/screen-fx.png)

| Key | Effect | Key | Effect | Key | Effect |
|---|---|---|---|---|---|
| **F3** | SWEEP | **D4** | WAH | **B4** | M:SNARE |
| **F#3** | GATE 16 | **D#4** | FLANGER | **C5** | M:PERC |
| **G3** | RING MOD | **E4** | REVERSE | **C#5** | RISER |
| **G#3** | GATE 8 | **F4** | TAPESTP | **D5** | THROW |
| **A3** | FREEZE | **F#4** | TAPE | **D#5** | VINYL |
| **A#3** | GATE PAT | **G4** | M:KICK | **E5** | FILL |
| **B3** | REV SWELL | **G#4** | ROLL | **F5** | LOWPASS |
| **C4** | TALK | **A4** | M:HATS | **F#5** | FLIP |
| **C#4** | PHASER | **A#4** | PUMP | **G5** | HIPASS |

VINYL plays a record's surface: pops that come in bursts and calms as a real record's do, most of them quiet and
now and then a loud one with a duller thump, over fine dust and a faint hiss. Its settings page sets the level, the
crackle (how many pops a second), the hiss and the tone.

`M:` keys mute a drum while held or latched. The colours group the effects: repeats cyan, filters green, gates and
the pump yellow, mutes red, colour effects pink, transport moves orange, builds violet.

### Bank 2: BEAT FX

![The BEAT FX bank](img/screen-fx-beat.png)

The beat repeats from slow to fast on **F3** to **C4** (RPT 1/2, 1/4, 1/6, 1/8, 1/16, 1/32, 1/8T, 1/16T), then
SCATTER, BRAKE, SPIN BK, HALFTIME and SCRATCH. The drum mutes sit where they are in bank 1, with REVERSE and TAPESTP.
**C#5** to **F5** are drum rolls: HAT ROLL, HAT TRIP, SN ROLL, FLAM, DBL KICK.

### Bank 3: FLEX BEAT

![The FLEX BEAT bank](img/screen-fx-flex.png)

Each key plays a pattern that rearranges the beat: repeats, reverses, skips, swaps, stutters, a tresillo and more.
One pattern plays at a time.

### Effect settings

![An effect's settings page](img/screen-fx-edit.png)

With the menu open, hold **SEL** and press an effect's key: its settings page opens. The effect plays while the page
is up, so you hear it as you edit (an effect that only plays while a key is held needs a key held). Turn
**SELECT** for the next settings page. **FX** closes the page.

On the GATE PAT page the white keys are the gate's steps, and the knobs set the pattern, its length, the tracks it
closes and its depth.

---

## 12. The sound pages

Each part has a group of pages. Its button opens the group, and each press goes to the next page in it. From
another page, the button goes back to the page you had open in that group. **SELECT** walks through every page in
order.

Some pages are Advanced: they show only when **Advanced** is on (section 14). With Advanced off, the buttons and
**SELECT** skip them.

**SEL** + **ALGORITHM** steps through the part's sounds on any of its pages. On a drum page it changes the whole
kit. On the pad, bass, lead and pluck pages, **OCT-** and **OCT+** move that part's octave.

### Pad (ENV)

| Page | Knob 1 | Knob 2 | Knob 3 | Knob 4 |
|---|---|---|---|---|
| Pad | Level | Bright | Sound | Detune |
| Pad env (Advanced) | Attack | Hold | Release | Rest |
| Pad LFO (Advanced) | Rate | Depth | Shape | Target |
| Chords | Chord | Voicing | Chorus | Loop |

![The Pad page](img/screen-pad.png)

### Bass (LFO)

| Page | Knob 1 | Knob 2 | Knob 3 | Knob 4 |
|---|---|---|---|---|
| Bass | Level | Sound | Sub move | Wobble |
| Bass filter | Type | Cutoff | Reso | Env amt |
| Bass env (Advanced) | Trigger | Attack | Decay | Amount |
| Bass LFO (Advanced) | Rate | Depth | Shape | Target |
| Bass line | Mode | Length | Move | Glide |

The Bass page draws the bar playing as the style plans it: the top's wobble above, the sub below, each beat's move
named under its lane, and the part of the bar already played lit.

Wobble sets how far the top's wobble opens the filter (or moves its Bass LFO target). It is the Bass LFO page's Depth,
and at 0 the wobble stops.

Sub move sets how much the sub moves under the notes: its pulses, dives, swells, gates and ROOTS's filter close (each
note starts bright and closes to sub). At 100 the sub moves as the style has it; at 0 it is a solid wall. An octave
drop plays whole from 50 up. The piece saves it. DRILL, BATTLE, FOOTWORK, ATMOS and DAYBREAK keep a solid sub, so the
knob does nothing there.

![The Bass page](img/screen-bass.png)

### Lead (EDIT)

| Page | Knob 1 | Knob 2 | Knob 3 | Knob 4 |
|---|---|---|---|---|
| Lead | Level | Cutoff | Reso | Env mod |
| Lead env (Advanced) | Decay | Accent | Slide | Sound |
| Lead line | Density | Length | Range | Mutate |
| Lead answer (Advanced) | Answer | Every | Direction | Sync |
| Lead steps (Advanced) | Step | Note | Octave | Frozen |

On Lead steps, a white key chooses the step and the knobs edit it. An edit freezes the line, so the composer and
CHANGE leave it as it is.

![The Lead page](img/screen-lead.png)

### Pluck (ARP)

| Page | Knob 1 | Knob 2 | Knob 3 | Knob 4 |
|---|---|---|---|---|
| Pluck | Level | Sound | Density | Octave |
| Pluck 2 (Advanced) | Decay | Style | Rate | Range |
| Deja vu (Advanced) | Pluck vu | Loop | Leaps | Motif |
| Pluck steps (Advanced) | Step | Note | Octave | Frozen |

Rate sets how often the pluck plays: 1/4, 3/16, 1/8 or 1/16, and past 1/16, 1/2, a note every half bar.

FOG PIANO is a felt piano, the last of the pluck's sounds: a soft hammer, a muted top and a short warm body. How hard
a note plays changes its level, its brightness, how fast the hammer strikes and how long the note rings. A soft note
is a dark tone that blooms in; a hard one is brighter and rings longer. **SEL** + **ALGORITHM** comes to FOG PIANO
after your own DX7 voices. FLIP and CHANGE bring it only in a style that has it in its pool.

![The Pluck page](img/screen-pluck.png)

### Drums (SEQ)

| Page | Knob 1 | Knob 2 | Knob 3 | Knob 4 |
|---|---|---|---|---|
| Drums | Level | Drive | Swing | Pattern |
| Links (Advanced) | K>Bass | S>Pad | H>Acid | P>Clock |
| Kit | Kick | Snare | Hats | Perc |
| Groove | Lane | Density | Source | All dens |
| Steps (Advanced) | Lane | Ratchet | Push | Level |
| Feel (Advanced) | Ghosts | Accents | Pad comp | Humanize |
| Phrase (Advanced) | Chain | Slice | Time | Cond |

On Steps, a white key chooses the step.

![The Drums page](img/screen-drums.png)

### Space, mix and global

The Space and Mix pages are on the **SELECT** dial only. Global is on **GLO**.

| Page | Knob 1 | Knob 2 | Knob 3 | Knob 4 |
|---|---|---|---|---|
| Space | Echo | Reverb | Size | Motion |
| Reverb | Type | Damping | Echo time | Amount |
| Comp/Limit (Advanced) | Ratio | Thresh | Make-up | Ceiling |
| Mixer | Track | Level | Pan | Send |
| Global | Root | Scale | Tune | Chord len |

![The Space page](img/screen-space.png)

![The Mixer page](img/screen-mixer.png)

![The Global page](img/screen-global.png)

On the Mixer, **Track** chooses a layer and the other knobs set its level, its place and its send. Global holds the
song's root, its scale, the tuning and how long a chord lasts.

The Scale knob has eighteen twelve-tone modes, then seven microtonal scales. A microtonal scale tunes each note a few
cents off the twelve-tone note, counted from the root, so the chords and the lines play as before on notes tuned
another way. The tuning turns with the root: a key change keeps it. Every voice plays the tuning, the drums' tuned
notes too. MIDI out sends the nearest twelve-tone note. The header and the piece's label show a scale by its
three-letter tag.

| Scale | Tag | What it is | Notes, in cents from the root |
|---|---|---|---|
| Just maj | JMA | A major scale in pure ratios (1, 9/8, 5/4, 4/3, 3/2, 5/3, 15/8). The thirds and sixths are still and clean. | 0, 204, 386, 498, 702, 884, 1088 |
| Just min | JMI | A minor scale in pure ratios (1, 9/8, 6/5, 4/3, 3/2, 8/5, 9/5). | 0, 204, 316, 498, 702, 814, 1018 |
| Septimal | SEP | Ratios with 7 in them (1, 8/7, 7/6, 4/3, 3/2, 14/9, 7/4): a wide second, a narrow minor third, a low seventh. | 0, 231, 267, 498, 702, 765, 969 |
| Rast | RAS | A maqam: the third and the seventh are neutral, a quarter tone between major and minor. | 0, 200, 350, 500, 700, 900, 1050 |
| Bayati | BAY | A maqam: the second is a quarter tone flat, between a minor and a major second. | 0, 150, 300, 500, 700, 800, 1000 |
| Slendro | SLE | A gamelan tuning: five nearly equal steps to the octave. | 0, 240, 480, 720, 960 |
| Pelog | PEL | A gamelan tuning: seven unequal steps, small and large. | 0, 120, 270, 540, 670, 785, 950 |

In a pure-ratio scale, some chords that stack thirds have a fifth or a third a little off. That beat is part of the
tuning's sound. In a mix, the tuning comes over with the key, on the bass's line: until then the incoming parts play
in the tuning of the piece that plays.

---

## 13. The sequencer

![The sequencer](img/screen-seq.png)

Hold **SEQ** for the sequencer: six lanes (KICK, SNARE, CLAP, HAT, OPEN, PERC) of sixteen steps. Tap **SEQ** to go
back to the Drums page.

1. Press **OCT-** or **OCT+** to choose the lane.
2. Tap a white key to turn a step on or off.
3. Turn the knobs for the lane's **Level**, **Tune** and **Decay**, and the **Pattern** to edit.

| Press | What happens |
|---|---|
| A black key 1-6 (**F#3** to **F#4**) | The lane plays that pattern's lane, from the next bar. |
| Black key 7 (**G#4**) | The lane follows the piece's pattern again. |
| **SEL** + a white key 1-6 | The pattern to edit. A tap keeps it; held, it plays only while the key is down. |
| **SEL** + a black key 1-6 | Copy this pattern there. |
| **SEL** + **KNOB 1** | The lane as a Euclidean pattern: that many hits in sixteen. |
| **SEL** + **KNOB 2** | Turn the Euclidean pattern round. |
| **SEL** + **KNOB 3** | How likely a hit is to sound. |
| **SEL** + **KNOB 4** | The lane's length. |

### The six patterns roll

A piece has six drum patterns, and they roll. When the drums leave a pattern, the piece fills that pattern anew from
the style's own figures.

- **The spine** of a refill, its kick, snare and clap, comes together from one pattern the style wrote, so the
  style's backbone stays: HEAVY's halftime snare, FOOTWORK's 3+3+2, DAYBREAK's four on the floor.
- **The top**, its hats, open hat and perc, mixes the style's figures, and part of it is generated. Each style sets
  the generated share's range, and CHANGE moves the share inside it for each piece: ROOTS 0 to 15 percent, GHOST 10
  to 35, MINIMAL 15 to 45, GRIME 0 to 20, DRILL 15 to 40, HEAVY 5 to 25, FOOTWORK 20 to 50, BATTLE 10 to 40, ATMOS
  20 to 60, UPDRAFT 10 to 35, DAYBREAK 10 to 30, TRACE 0 to 10.

A refill keeps the pattern's role: pattern 4, the breather, has no hats, open hat or clap, and pattern 6, the build,
rolls.

Pattern 1, the core groove, never refills. Its top rolls instead: with the auto-DJ on, each round's groove after a
piece's first starts with new hats, open hat and perc on pattern 1 (section 7), and FLIP gives it a new top half the
time (section 8). Pattern 1's spine stays.

Some patterns never refill or roll:

- A pattern you edited in the sequencer. The edit keeps the pattern, and a save stores that.
- A pattern a lane still plays from.
- Every pattern, when the drums are recorded or the composer is off.

A save stores the patterns as they play, refills and rolls too, and they become the piece's own (section 6). A
refill or a roll you did not save goes when you choose another piece: the piece comes back with the patterns it
last saved.

---

## 14. Settings

Hold **HOME** for the settings. Turn **SELECT** for the next settings page. Each page says in plain words what its
knobs do. **FX** or **HOME** closes the settings.

The settings pages are part of the same walk as the effects' settings pages. From SETTINGS, **SELECT** to the right
goes to USB & MIDI, CHANGE, KEYS and FLEX; to the left it goes to AUTO DJ, then the effects' pages.

![The SETTINGS page](img/screen-settings.png)

| Page | Knob 1 | Knob 2 | Knob 3 | Knob 4 |
|---|---|---|---|---|
| SETTINGS | **Saver**: the screen goes dark when left alone while playing (OFF, 1, 3 or 10 MIN) | **Advanced**: ON shows every page | **Composer**: ON, the style's parts play. OFF, every part is empty until you record into it, and the harmony holds the home chord (section 10) | **Sync**: the MIDI clock to follow (AUTO, INT, USB, TRS; see MIDI below) |
| AUTO DJ | **Pieces** | **Ramp** | **Intro** | **Key** (section 7) |
| USB & MIDI | **Level**: the USB audio's volume follows MASTER (KNOB) or stays FIXED (the limiter's output; MASTER's drive over three quarters of its turn still counts) | **MIDI out**: send the notes over USB | **Lights**: the keys light to the music | **Voices**: which set of thirty DX7 voices plays (DX or DY) |
| CHANGE | **Tone** | **Drums** | **Parts** | **Effects** (section 8) |
| KEYS | **Arp** | **Hold** | **Rate** | **Range** (section 10) |
| FLEX | **Quant**: when a FLEX BEAT pattern starts (OFF, BEAT, BAR) | **Mode**: ONE SHOT or LOOP | **Mix** | |

![The AUTO DJ settings page](img/screen-autodj.png)

![The USB & MIDI settings page](img/screen-usb-midi.png)

### What is kept across power-off

- A saved piece is written at once.
- Tune, MIDI out and Composer are written two seconds after your last change.
- The settings pages, the effects' settings and whether the auto-DJ is on are kept with the settings.

A change to a piece that you did not save is lost when you choose another piece or switch off.

### MIDI

DUBPLATE follows MIDI clock on USB or the TRS jack. The header's tempo reads **EXT** and the master's BPM, and the
swing and the echo keep that tempo too.

- The master's start plays from the top on its first beat. Its stop stops, and its continue goes on from the same place.
- **PLAY** while the master runs waits for the master's next bar (`NEXT BAR`, the **PLAY** light blinks). **PLAY** again
  cancels the wait.
- When the clock goes silent on AUTO, the sequencer plays on at the master's last tempo for 10 seconds, then at the
  piece's own. On USB and TRS the sequencer stops, and goes on when the clock is back.

**Sync**, knob 4 on the SETTINGS page (hold **HOME**), chooses the clock:

| Sync | What it follows |
|---|---|
| AUTO | The input whose clock comes first, USB or TRS |
| INT | No clock: the piece's own tempo, always |
| USB | The clock on USB, and nothing else |
| TRS | The clock on the TRS jack, and nothing else |

On USB and TRS the sequencer runs on that clock alone. Until it comes, the header reads **EXT** `--` and **PLAY** waits
(`NO CLOCK`). The keys play with or without it.

A note in on channel 1 adds or removes that note from the scale.

---

## 15. Your own DX7 voices

The DX7 was Yamaha's classic FM synth, and many of its sounds are free online as `.syx` files. DUBPLATE plays the
DX7 voices you load on the pluck, after its built-in sounds. Choose them with the pluck's **Sound** knob, or **SEL**
+ **ALGORITHM** on the Pluck page.

1. Open the [installer page](https://kylewerle.github.io/DUBPLATE/install/) and find **Load DX7 voices**.
2. Choose one or more `.syx` files. The voices in them are listed.
3. Tick the voices you want and press **Send the chosen voices**.

**Clear the loaded voices** empties the slots. A MIDI librarian can also send a DX7 SysEx dump to the FM-1's USB
MIDI port. The header says what happened: `DX7 VOICES` with the count, `BAD CHECKSUM` or `NOT TAKEN`.

The [editor](https://kylewerle.github.io/DUBPLATE/editor/) edits the parameters and DX7 voices in the browser.

---

## 16. The emulator

The [emulator](https://kylewerle.github.io/DUBPLATE/emu/) runs the real DUBPLATE firmware in your web browser,
compiled to WebAssembly.

- Drag a knob up or down, or scroll over it.
- Click buttons and keys. To hold a button, Shift-click (or right-click) it, and click again to let go.
- **New start** switches it off and on. **Forget stored** clears what the browser keeps.

| Computer key | FM-1 control |
|---|---|
| Space | **PLAY** |
| Enter | **REC** |
| Esc | **HOME** |
| V / L / C / P | **ENV** / **LFO** / **EDIT** / **ARP** |
| M | **SEQ** (hold for the sequencer) |
| O | **GLO** |
| N | **SEL** |
| ` | **FX** |
| B | **SAVE** |
| Z / X | **OCT-** / **OCT+** |
| Up / Down | **SELECT** |
| Q to I, A to K | White keys 1-8, 9-16 |
| 1 to 0, - | Black keys 1-11 |

A held computer key is a held button: hold M for the sequencer, or N with another key for a **SEL** shortcut. The
other knobs have no letter: use the mouse, or press Tab to a knob and turn it with the arrow keys.

### Playing it from the FM-1 (remote)

The FM-1's own panel can play the emulator.

1. Connect the FM-1 by USB.
2. Open the emulator in Chrome, Edge or Firefox, switch it on and press **Connect MIDI**.
3. Stop the music on the FM-1. Hold **SEL** and press **GLO**.

The FM-1 goes quiet and shows `REMOTE`. Every button, key and knob plays the emulator, and the emulator's lights
come back to the panel. Press **SEL** + **GLO** again to get the FM-1 back. It comes back stopped.

### Any other controller

A MIDI keyboard, or an FM-1 on M-VAVE's firmware, plays the emulator's keys by pitch, folded into F3 to G5. For
its other controls, press **MIDI learn**, click a control on the emulator, then move the control you want.

---

## 17. Load and status logs

Read this if the sound crackles, or if you want to report a problem.

Hold **GLO**: the load line shows `CPU nn XR n` at the top right.

| You see | It means |
|---|---|
| CPU nn | How hard the FM-1 works to make the sound, in percent. |
| XR n | How many dropouts there have been. Each one is a click or a stutter. |
| C2 nn | The second processor helps, and is nn percent busy. |
| C1 | The second processor stopped after a fault. Switch off and on to bring it back. |
| S1, S2 | The FM-1 eases off to keep up. The sound is a little thinner, not broken. |

To record a status log in the browser:

1. Connect the FM-1 by USB and open the [installer page](https://kylewerle.github.io/DUBPLATE/install/).
2. Find **Live status** and press **Start**.
3. Play the piece that crackles for a minute.
4. Press **Save CSV** and attach the file to your bug report.

From a computer, `tools/fm1log.py` records the same log (`pip install mido python-rtmidi`).

---

## 18. Troubleshooting

**No sound.**
Check **MASTER**, and that the music plays (**PLAY**). Then check:

- The **MIX** fader on the Play screen. At one end only the drums or only the tonal parts play.
- A track may be muted: hold **GLO** to see.
- A latched effect can silence things. The header shows `FX` while one is latched.
- A part's level may be at 0. Each part's first page has its level on knob 1, and the Mixer shows them all.
- ATMOS has no drums.
- Remote silences the FM-1 on purpose (section 16).
- With **Composer** OFF (section 14), only the parts you recorded play.

**The music does not start after the boot card.**
Press **PLAY**. A button or key other than **PLAY** on the boot card goes to the Play screen with the music stopped.

**A turn of PRESETS or STYLE does nothing.**
While the music plays, the choice waits: 2 seconds of rest, then a mix from the next 4-bar phrase line (with the
composer off, the next 2-bar line). During a mix, a new style sends the mix there (section 5).

**I want to write my own parts, not only steer the style's.**
Turn **Composer** OFF: hold **HOME**, and turn knob 3. Every part is empty until you record it, and the auto-DJ
still arranges what you record (section 10).

**How do I delete a recording?**
Hold **REC** for 1 second to clear the part the keys play, or tap **REC** twice fast to clear every part. Then hold
**SEL** and press **SAVE** to store the piece without it (section 10).

**The composer's part stops when I play along.**
The part is in your hand (section 10). The composer's line comes back four bars after your last note.

**FLIP says `PLAY FIRST`.**
FLIP works only while the music plays.

**A short dip in the sound when you save.**
That is normal. While the FM-1 writes, the music fades out and back in. Do not switch off during the dip.

**My changes vanished.**
Only a saved piece is kept (section 6).

**`SAVES LOCKED` / `BACK UP FIRST`.**
The saves on the FM-1 came from a later firmware. Save a backup on the installer page (section 1).

**The installer does not find the FM-1.**
Use Chrome or Edge and a USB data cable. Close any DAW that uses the FM-1's MIDI port. Allow MIDI with SysEx.

**The installer offers an old version.**
Hard-refresh the page: Ctrl+F5, or Cmd+Shift+R on a Mac.

**An install was cut off.**
Run it again. The FM-1 stays in update mode until an install finishes.

**`UPDATE MODE IN 3..` appeared.**
You held **OCT-** and **OCT+** together. Let go before the countdown ends.

**The buttons or knobs do not match their labels.**
Run the hardware calibration. Hold **OCT-** and **OCT+** while you switch the FM-1 on, then follow the screen.

**MIDI notes change my scale.**
Notes in on channel 1 add and remove notes from the scale. Send on another channel.

**Crackles or dropouts.**
Look at the load line (section 17) and record a status log for a minute. Send it with the style, the piece and the
tempo.

---

## 19. Credits

**Bug reports and ideas:** [open an issue](https://github.com/KyleWerle/DUBPLATE/issues). The source is at
<https://github.com/KyleWerle/DUBPLATE>. Say the version (on the boot card), the style and piece, and what you did.

DUBPLATE is a fork of [DARK-1](https://github.com/sparky480v/Dark-1) by Polystellarflow. DARK-1 is a
fork of PERF-1 by deamonSLINKY, a fork of HYP-1 by RedtailWorks, itself a fork of
[AMB-1](https://github.com/charlesvestal/fm1-amb) by Charles Vestal.

The platform (USB, update loader, storage, installer) is [Felucca](https://github.com/hugelton/Felucca) by Leo
Kuroshita (@kurogedelic), Hügelton Instruments, by way of X0X and FoMni. The panel calibration is Felucca's. The
boot guard, knob acceleration and help cards came from X0X.

The six-operator FM engine, the DX7 voices and the second-core work are from **Melodee** by Kerem Kilic (Ellic
Studio), after **Dexed** by Pascal Gauthier, on MSFA by Raph Levien (Google). FM synthesis itself was invented by
**John Chowning** at Stanford University.

The plate reverb follows **Jon Dattorro**'s design. The Ladder bass filter is after **Robert Moog**'s ladder; the
state-variable filters are **Hal Chamberlin**'s and **Vadim Zavalishin**'s; the saw waves are antialiased with
PolyBLEP, after **Vesa Välimäki** and **Antti Huovilainen**.

What is known about the FM-1's hardware comes from the [FM-1-RE](https://github.com/AL-255/FM-1-RE) work. The rescue route uses
[FM-1-transporter](https://github.com/kurogedelic/FM-1-transporter)'s protocol and kagaimiq's jl-uboot-tool. The idea
of an FM-1 emulator in the browser comes from [Groove OS](https://www.groove-os.com/).

[LICENSING.md](https://github.com/KyleWerle/DUBPLATE/blob/main/LICENSING.md) has the full chain of credit. Licence: GPL-3.0-only, no warranty. M-VAVE and FM-1
are trademarks of their owners; Yamaha and DX7 are trademarks of Yamaha Corporation. DUBPLATE is not affiliated with M-VAVE.
