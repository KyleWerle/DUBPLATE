"""What each key of a style's file means, by its path in the file. The generator writes these into dk_styles.h and
docs/PRESETS.md; `just style NAME` prints them with the style's values."""

DOCS = {
    # ---------------------------------------------------------------------------------------------- identity ---
    "name": "The style's name on the screen: capitals, 8 characters at most. The file is the name in lower case (grime.toml).",
    "index": "The style's number in saves, tables and tests, from 0. A saved piece keeps its style by this number: do not "
             "change it for an existing style. A new style takes the next number.",
    "letter": "The letter of the style's piece ids (E01 .. E10).",
    "knob": "The style's place on the STYLE knob, from 1. The order tells a night from dusk to dawn: ROOTS at the canal lock, "
            "GHOST's warm garage, MINIMAL's stairwell, cold and hard through GRIME and DRILL to HEAVY's dread, a second wind at "
            "160 (FOOTWORK, BATTLE), the lake with no drums (ATMOS), the float over it (UPDRAFT), the daylight (DAYBREAK), and "
            "past the day the test tones in the empty tunnel (TRACE). The knob wraps.",
    "drumless": "true: the style composes no drums (no patterns, fills, ghosts, variations or drop hits). The player's "
                "recording and the performance effects still play.",
    "about": "One line: what the style is, its tempo band last. The web page and the manual show it.",
    "tempo": "The tempo band [lowest, highest] in BPM. FLIP moves the tempo a step or two inside it and bounces at its ends.",
    "slow": "The lanes on the slow clock, at half the drums' speed: bass (the line's phrases, held figures, phrase ends and "
            "strikes, and the sub's motion; not a line on the kicks, the player's line or the keys), wobble (the bass's "
            "motion bank and its LFO), pluck. A slow bar is two drum bars, its sixteenths on the even drum sixteenths; a "
            "drop on a slow bar's second half starts a new one. Left out: none.",
    "base": "Parameter = value pairs, applied over the engine's defaults before each piece's own values: levels, effects, "
            "envelopes, LFOs, drum levels. A key is an engine parameter without its P_ (amb.h), or LV_ and a lane for the "
            "lane's level (LV_KICK .. LV_PERC), DE_ and a lane for its decay.",

    # ------------------------------------------------------------------------------------------------ pieces ---
    "piece": "The style's ten pieces, in order (E01 .. E10). Each piece is one place in the style, and its slot matches its "
             "role: the piece's drum patterns come from its slot (amb.c en_piece_pats_g).",
    "piece.title": "The piece's title: the screen's piece messages and the style picker. The id (E01) stays on the "
                   "4-character readouts.",
    "piece.note": "What the piece is, for the people who build it. The firmware ignores it.",
    "piece.set": "Parameter = value pairs this piece alone sets, applied last, over the style's base and the piece's row: "
                 "the keys as in base (TIME = 1 for half time, LLEN3 = 7 for a lane on its own length, LV_KICK = 0). "
                 "Few, for what the row cannot say. May stay out.",
    "piece.tempo": "BPM.",
    "piece.key": "The key: C .. B, sharps (C#, not Db).",
    "piece.mode": "The scale: a name from the engine's list (ionian, dorian, phrygian, aeolian, harm min, blues min ..).",
    "piece.chord": "The chord kind: triads, 7ths, 9ths, sus, dub, fourths, 6/9, sus2, fifths ..",
    "piece.pad_sound": "The pad, by name (pools.pad).",
    "piece.bass_sound": "The bass, by name (pools.bass).",
    "piece.lead_sound": "The lead line (the acid track), by name (pools.lead).",
    "piece.pluck_sound": "The pluck, by name (pools.pluck): the plain sounds in mixed case, the FM voices in capitals.",
    "piece.kick_kit": "The kick's kit, by name (pools.kick).",
    "piece.snare_kit": "The snare and clap's kit, by name (pools.snare).",
    "piece.hat_kit": "The hats' kit, by name (pools.hat).",
    "piece.perc_kit": "The perc's kit, by name (pools.perc).",
    "piece.bass_line": "How the bass plays: hold (one note held), root (the root on bass.root_steps), kick (on the kicks), "
                       "riff (bass.bank, or bass.riff when the bank is empty), or eighths, off-beat, walk.",
    "piece.pad_level": "The pad's level, 0-100.",
    "piece.lead_level": "The lead line's level, 0-100. 0: no lead (and no bass expansion: bass.arrangement).",
    "piece.bass_level": "The bass's level, 0-100.",
    "piece.drive": "The drums' drive, 0-100.",
    "piece.reverb": "The reverb send, 0-100.",
    "piece.echo": "The echo send, 0-100.",
    "piece.lead_density": "The lead line's notes, 0-100.",
    "piece.pluck_density": "The pluck's notes, 0-100.",
    "piece.evolve": "How far the piece changes over time, 0-100.",
    "piece.drift": "Bars a chord, where the piece sets its own (0: the style's, chords.bars).",
    "piece.octave": "The bass an octave up (1) or down (-1) from the style's base BASSOCT.",
    "piece.wobble": "The bass's wobble depth, where the piece sets its own (0: the style's).",
    "piece.pluck_rate": "The pluck's rate, where the piece sets its own (style: the style's, pluck.rate).",

    # ------------------------------------------------------------------------------------------------- pools ---
    "pools": "The sounds a style may play, the pieces and FLIP alike, each picked by ear on the listening page "
             "(tools/sounds/sound_page.py) after it is measured alone (tools/sounds/sound_metrics.py). \"Name (rare)\": a "
             "touch, not a staple: FLIP takes it one time in three it comes up, and one piece of the style at most starts on it.",
    "pools.pluck": "The plucks, 12 at most. A pool spans the families (woods and blocks, strings, keys, bells and metal, "
                   "droplets, soft voices, short stabs), short against long, dark against bright. Plucks that put much of "
                   "their attack above 4 kHz stay out of every pool. FOG PIANO, the felt piano, comes into FLIP's and "
                   "CHANGE's draws only through a pool that lists it (its own or a kin style's).",
    "pools.pad": "The pads, 12 at most. The pads sound much alike (all dark, none reaching 4 kHz): the pool spreads the "
                 "pieces over more of them.",
    "pools.bass": "The basses, 12 at most.",
    "pools.bass_never": "The basses the style never takes, not even from its kin.",
    "pools.lead": "The lead line's sounds, 12 at most.",
    "pools.kick": "The kick kits, 12 at most.",
    "pools.snare": "The snare and clap kits, 12 at most.",
    "pools.hat": "The hat kits, 12 at most. The hats differ in decay and brightness more than in character.",
    "pools.perc": "The perc kits, 12 at most: a knock, a bright slap and a metal at least.",
    "pools.kin": "The styles a short pool borrows from, in order, until it holds 12. A borrowed sound is always rare.",

    # ------------------------------------------------------------------------------------------------ chords ---
    "chords": "The chord habits.",
    "chords.tonic": "The pull back to the home chord.",
    "chords.cadence_every": "A cadence every n chords.",
    "chords.cadence_to": "The degree a cadence goes to (0: the home chord).",
    "chords.back": "1: a move straight back to the chord before is allowed.",
    "chords.bars": "Bars a chord.",
    "chords.raised_dominant": "1: the dominant is raised (major).",
    "chords.moves": "The moves: [from degree, to degree, weight], 8 at most; degrees from 0 (the home chord).",
    "chords.stay_pct": "The chance (%) the home chord holds for another round of bars at its end.",

    # ------------------------------------------------------------------------------------------------- drums ---
    "drums.patterns": "The style's step banks, one list a lane, each step string 16 sixteenths (x a hit). A piece's six "
                      "patterns take their steps from the banks by its slot and the pattern; the first pattern is the "
                      "style's core, the last a fill or build.",
    "drums.ghost_snare": "Steps where a soft snare may sound that the pattern lacks.",
    "drums.ghost_kick": "Steps where a soft kick may sound that the pattern lacks.",
    "drums.step_mods": "The style's step tricks: soft_offhat, accent_backbeat, accent_one, late_snare, hat_roll, "
                       "ghost_hats, flam_perc, accent_offhat; drill_hats (the hats ratchet off the bounce: a triplet on 5, "
                       "a 1/32 pair on 10, four 1/64s on 13, a six-hit roll on 15); stutter (footwork's: the perc in "
                       "triplets on 3 and 11, a 1/32 pair on 14, the clap doubled on 13); late_kick (the kick about 19 ms "
                       "behind the hats); soft_snare (full on 3, soft on its other steps); accent_three (the half-time backbeat: the snare on 3 accented); written_ghosts (a written snare on a "
                       "ghost_snare step plays as a ghost, so a pattern holds its own ghosts).",
    "drums.variation": "How the groove varies bar to bar (drums/groove.inc var_bar).",
    "drums.variation.perc_ghost_steps": "Steps where the perc may ghost.",
    "drums.variation.hat_ghost_steps": "Steps where the hats may ghost.",
    "drums.variation.ghost_pct": "The chance (%) of a ghost on those steps.",
    "drums.variation.drop_pct": "The chance (%) a hat, a perc or (half as often) an off-beat kick drops out.",
    "drums.variation.fill_end_pct": "The chance (%) of a fill at a phrase's end.",
    "drums.variation.fill_any_pct": "The chance (%) of a fill in any other bar.",
    "drums.variation.sibling_pct": "The chance (%) the phrase's 2nd or 3rd bar plays a sibling pattern.",
    "drums.variation.new_main_pct": "The chance (%) of another main pattern after a drop.",
    "drums.variation.pair_kick_out": "The kick steps the second bar of each pair leaves out (a two-bar figure from one bar).",
    "drums.variation.kick_out_fill_pct": "The share (%) of the style's fills that take the kick out for the bar instead "
                                         "of a snare gesture.",
    "drums.variation.figure_pct": "The chance (%) a phrase plays the four-bar figure: the 2nd and 4th bars on the piece's two "
                                  "siblings, every lane with them (the snare too), in place of sibling_pct's swaps. 0: none.",
    "drums.kick_accent": "The kick's accents (groove.inc kick_place_vel, drums.inc kick_role).",
    "drums.kick_accent.phrase_pct": "The chance (%) a phrase's first kick is a pressure hit, deep and round; kit: the "
                                    "kit family's own chance.",
    "drums.kick_accent.arrive": "1: the first kick after a bar or more without one is a pressure hit (an arrival).",
    "drums.kick_accent.pair_pct": "The level (%) of the second bar of each pair.",
    "drums.kick_accent.loose_ms": "How far (ms) each kick may land late of the grid, each hit its own amount.",
    "drums.kick_accent.intro_pct": "The intro's kick level (%; 0: as written).",
    "drums.duck": "The kick's duck.",
    "drums.duck.depth_pct": "Its depth (% of the kit's own; 100: as the kit has it).",
    "drums.bus": "The drum bus: the drums as the difference they make to the mix, shaped, then clipped. The reverb and echo "
                 "sends stay off the bus. All 0: the bus is off.",
    "drums.bus.punch_db": "The shaper on the hits' fronts (dB at most, -12 .. 12): the fast envelope over the slow one.",
    "drums.bus.body_db": "The shaper on the hits' tails (dB at most, -12 .. 12; under 0 the tails shorten).",
    "drums.bus.clip_db": "The clip's threshold, in dB under a loud kick on the bus (0: no clip).",
    "drums.bus.hard_pct": "The clip's shape: 0 a soft curve (a rational tanh), 100 a hard clip.",
    "drums.bus.out_db": "The bus's level after the clip (dB).",
    "drums.duck.release_ms": "How long it takes to let go (ms to e^-4; 0: three sixteenths).",
    "drums.perc_bars": "Where the perc plays in a piece's bars of four: a weight each for all, all but the 2nd, the 1st and "
                       "3rd, the 2nd and 4th, the 4th alone; then the share (%) of the steps off the beat that are ghosts.",
    "drums.roam_lanes": "The drum lanes FLIP and CHANGE may thin or fill, hold on another pattern, or play on some bars only.",
    "drums.mix_fader": "The tracks on the drums' side of the MIX fader.",
    "drums.ride": "The open-hat lane as a ride (drums/sequencer.inc hat_fire): the kit's own open hat, not choked by the closed hat, ringing "
                  "longer. Left out: an open hat the closed one chokes.",
    "drums.ride.tail_pct": "The ride's tail against the kit's open hat (%). 0: no ride.",
    "drums.ride.noise_pct": "The ride's noise against the kit's open hat (%): under 100 the metal rings out as a ping, over it a wash.",
    "drums.late_ms": "The drums' feel (groove.inc lane_late): how late (ms) each lane lands, the same every hit and every "
                     "bar, so the groove repeats one feel; the swing and Humanize add theirs on top. 0: on the grid.",
    "drums.late_ms.kick": "How late (ms) every kick lands, and with it the beat: the bass, the lead, the pluck and the pad's "
                          "stabs land as late (groove.inc beat_late). kick_accent.loose_ms adds each kick's own amount, and "
                          "a bass note struck with the kick waits for it.",
    "drums.late_ms.snare": "The snare's and the clap's (ms): above the kick's it drags, below it pushes.",
    "drums.late_ms.hat": "The closed and the open hat's (ms).",
    "drums.late_ms.perc": "The perc's (ms).",
    "drums.late_ms.ghost": "How late (ms) a ghost snare lands at most, each its own amount from 40 % of it up, on top of the "
                           "snare's. 0: with the snare.",

    # -------------------------------------------------------------------------------------------------- bass ---
    "bass.root_steps": "The root's rhythm, for the pieces whose bass_line is root.",
    "bass.riff": "The riff, for the pieces whose bass_line is riff when the bank is empty: its steps and a note a hit.",
    "bass.bank": "The bass's bank of bar figures (lines/bass.inc bl_plan). home plays in every part but B; answer plays in B (none: "
                 "the home figures); turn ends a phrase. A figure: its steps and a note a hit, in semitones from the "
                 "chord's root, snapped to the scale unless bass.bank_snap is off; \"-\" is a rest (the note before stops there). A figure of three hits "
                 "or fewer holds each note to the next; a figure with a rest holds each note to the next hit or rest.",
    "bass.bank_snap": "How the bank's notes meet the scale: scale (a note outside it falls to the scale note below) "
                      "or off (the semitones as written, whatever the mode: the semitone under the root, the flat second; "
                      "in a minor scale a note on the key's major third still falls to the scale, so the key stays minor).",
    "bass.changes": "The weights of the bank's phrase changes (lines/bass.inc bl_make): thinned to the beats, held long, the "
                    "second half up an octave (lift), an octave flick into the next bar (pickup), pushed a sixteenth late "
                    "(shift), the second half resting.",
    "bass.fall_s": "How long a held note's top takes to fall to a third, in seconds (0: the line's own 0.43 s).",
    "bass.drone": "The drone's long notes, in a piece whose chord holds 16 bars or more (drift over 95).",
    "bass.drone.chance_pct": "The chance (%) a phrase outside part B opens on the root held two bars or more.",
    "bass.drone.most_bars": "The most bars it holds (4: the whole phrase).",
    "bass.layers": "The bass's two layers: the clean sub and the driven, filtered top.",
    "bass.layers.sub_db": "The sub's level (dB).",
    "bass.layers.top_db": "The top's level (dB).",
    "bass.layers.sine_drive": "The sine sounds' (Sub, Void) drive against their own (1.0: the sound's).",
    "bass.layers.sine_h2_pct": "The sine sounds' second harmonic before the drive (%).",
    "bass.layers.top_lowcut_hz": "The top's low cut (Hz): under it the sub plays alone.",
    "bass.loudness_db": "How loud each bass sound plays in this style, in dB against the style's median sound. A sound "
                        "swapped in (NEW BASS, FLIP, CHANGE) plays at the piece's own sound's loudness. Measured, not set by "
                        "ear: `just bass-loud`, then tools/measure/bass_loud.py.",
    "bass.roles": "The bass notes' roles (lines/bass_line.inc bl_shape).",
    "bass.roles.ghosts": "Ghost notes a bar.",
    "bass.roles.restrikes": "Times a bar the top is struck again under a held note.",
    "bass.roles.level_spread_db": "A riff's top level across its notes (dB).",
    "bass.roles.cutoff_spread_oct": "A riff's cutoff across its notes (octaves).",
    "bass.roles.sub_under_db": "How far (dB) the sub plays under its accents: the bank's notes on the 1 and those an "
                               "octave or more under the root take the whole sub, the others this much less (0: every "
                               "note the whole sub).",
    "bass.phrase_end": "The gesture on the last beat of a 4-bar phrase: a weight each for up (an octave or a fifth), dive "
                       "(an octave down over 150 ms) and sub_out (the sub gone for the beat), and the phrases that end with "
                       "one (%).",
    "bass.arrangement": "Where the bass's expansion (the lead track's voice) and the top's strikes play: the parts and the "
                        "share of phrases (%). Both come and go by phrase.",
    "bass.bus": "The bass bus: the bass (sub and top together, not the lead) clipped before the mix. All 0: off.",
    "bass.bus.clip_db": "The clip's threshold, in dB under a loud bass note (0: no clip).",
    "bass.bus.hard_pct": "The clip's shape: 0 a soft curve (a rational tanh), 100 a hard clip.",
    "bass.bus.out_db": "The bus's level after the clip (dB).",
    "bass.width_pct": "The bass's stereo above 250 Hz (%): its top, decorrelated, as the side. The sub stays mono and a "
                      "mono sum is unchanged. 0: the bass in the middle.",
    "bass.motion": "The bass's wobble (lines/bass.inc bm_step): bars of four beats, each beat a shape and a cycle restarted on the "
                   "beat (\"rise 1/8\"; shapes sine, tri, rise, fall, gate, dip, or none for the Shape knob's; cycles knob, "
                   "1/4, 1/8, 1/8t, 1/16, 1/2). home plays in every part but B, answer in B, turn ends a phrase. The lift is a "
                   "fill in the bass: end and any are its chance (%) in a phrase's last bar and in any other, oct how far the "
                   "filter opens (tenths of an octave), res the resonance (%), code the cycle during it (0: the beat's).",
    "bass.sub_motion": "The sub motion (bass.inc sm_step): the bass's own sub moving, apart from the wobble: bars of four beats, each beat a move and "
                       "its length (\"dive 1/8\"; moves dive, bend, drop, swell, fade, dip, gate, pulse, or hold; lengths 1/16, 1/8, "
                       "1/4, 1/2, bar). A dive falls from above into the note, a bend goes down and back, a drop plays the "
                       "octave below: these wait for the beat's next note. A swell rises in, a fade falls out (held until the "
                       "next note), a dip falls and comes back, a gate drops every other sixteenth, a pulse ducks the sub "
                       "and lets it back up every cycle (its length) through the beat. home plays in every "
                       "part but B, answer in B, turn ends a phrase. depths: dive_st and bend_st in semitones (tenths), "
                       "swell_db, fade_db, dip_db, gate_db, pulse_db; close_oct and close_ms, the dub bass's bloom: every note "
                       "starts its filter at the piece's cutoff and closes it close_oct octaves (tenths) under over about close_ms, "
                       "until the next note (with or without bars). No bars: the sub is a solid wall.",

    # -------------------------------------------------------------------------------------------------- lead ---
    "lead.expansion": "The lead track as the bass line's expansion (lines/expansion.inc ax_step): mode free (its own 303 line), lock "
                      "(with the bass's notes), answer (in the bass's rests) or over (moving while the bass holds); how far "
                      "its cutoff follows the bass's wobble (%), its resonance (%), and in free the chance (%) a phrase "
                      "locks to the bass.",
    "lead.answers": "The lead line's phrases when its Answer knob is on Style (song/tick.inc ac_phrase): A B A and a turnaround; a "
                    "weight for each answer.",
    "lead.lengths": "The lengths (steps) FLIP and CHANGE may give the lead line.",

    # ------------------------------------------------------------------------------------------- pluck, pad ---
    "pluck.rate": "The pluck's rate: 1/4, 3/16, 1/8, 1/16 or 1/2.",
    "pluck.width_pct": "The pluck's stereo spread, % of its family's width.",
    "pluck.dynamics": "The pluck's level by a note's role, in dB under the loudest (lines/pluck.inc cm_role_vel): the first note of "
                      "the 8-bar phrase, of any other bar, on the bar's middle, on a beat, an eighth, a sixteenth, a ghost; "
                      "ghost_pct: how often another note is a ghost.",
    "pluck.articulation": "The pluck's articulations (%): open (the first note rings longer), mute (a note between the beats "
                          "damped short), twice (a note on the beat struck again a thirty-second later, softer).",
    "pluck.sparse": "A sparse, expressive pluck and its steady tone (lines/pluck.inc cm_role_vel, voices/steady.inc). Every "
                    "key is 0 by default: off. The table may stay out.",
    "pluck.sparse.soft_db": "How far under its role's level (pluck.dynamics) a note plays unless it is loud, dB: each soft "
                            "note draws between half of it and all of it. 0: off. FOG PIANO answers the spread in its "
                            "brightness, attack and decay as well as its level.",
    "pluck.sparse.loud_pct": "With soft_db: how often a note keeps its role's full level, %: the occasional loud note among "
                             "the soft ones.",
    "pluck.sparse.tone_pct": "The steady tone: the chance, %, that a bar line with none sounding starts one. One held sine "
                             "at the harmonic nearest 10.63 kHz of a pad note (of FOG PIANO's last note where it played in "
                             "the bar before). On the pluck's track, dry, in the middle. 0: none.",
    "pluck.sparse.tone_bars": "How long a steady tone sounds, bars (0: 4).",
    "pluck.sparse.tone_db": "How far under the pluck's level a steady tone sits, dB.",
    "pad.stab_steps": "The pad's own stab rhythm when its sound stabs (Comp: Auto).",

    # ------------------------------------------------------------------------------------------- arrangement ---
    "arrangement.breakdown": "What a breakdown keeps (kick, hat: 1 keeps), the build's bars (2 at least), how far the pad "
                             "rises (%), and dub (1: the breakdown keeps the snare on 3 into the echo, the sub out until "
                             "the drop).",
    "arrangement.breakdown.bass": "The bass in a breakdown: held (no new notes; the note sounding and the drone hold on), "
                                  "falls (the note sounding fades by the style's fall, the drone lets go), out (the note "
                                  "sounding is let go on the breakdown's first step, the drone lets go). May stay out (held).",
    "arrangement.open": "The opening: Play from the top, and the style or one of its pieces coming in while playing, plays the "
                        "INTRO part for this many bars, then drops into A. The Intro setting, when on, takes its place. May "
                        "stay out (no opening).",
    "arrangement.open.bars": "The opening's bars (0: none, the jam starts in A).",
    "arrangement.open.entry": "How the groove comes in after the opening: slam (the drop's hit on the one), roll (a snare "
                              "roll through the opening's last beat, then the drop's hit) or either (each opening picks "
                              "one, half and half).",
    "arrangement.intro_order": "Where each track starts in the Intro setting's fade (and a BLOOM drop's), in hundredths of its "
                               "length; 0: in from the start. May stay out (the hats, the perc, the kick, the snare, the bass, "
                               "the pluck, the lead).",
    "arrangement.moves": "The builds and the drops the style may play; the engine picks one of each, never the last one twice.",
    "arrangement.parts": "The groove's parts on SAVE: each leaves some tracks out and plays a pattern (keep: the one "
                         "playing). A: the piece's first pattern, all in; B another with a layer out; C the contrast.",

    # ------------------------------------------------------------------------------------------------- space ---
    "space.fx": "The style's latched effects (app/pool.c genre_fx): tape wow, flutter, drive, dull; vinyl level, crackle, hiss, "
                "tone; pump depth, release, every, target. default: the engine's.",
    "space.latched": "The effects latched on: vinyl, tape, pump, phaser.",
    "space.echo_times": "The echo times FLIP may pick.",
    "space.reverb_types": "The reverb types FLIP may pick.",
    "space.pan_pct": "The side parts' places, for width round a centred bass, kick and snare (lines/harmony.inc AUX_PAN): each part "
                     "keeps one place, nothing moves over time and nothing alternates hit by hit. A place is a gain on each "
                     "side, so the mono sum stays the sound. 0 or left out: the part where it always sits.",
    "space.pan_pct.hat": "The hats' place, % of the way out: below 0 left, above 0 right; the closed and the open hat together.",
    "space.pan_pct.perc": "The perc's place, % of the way out: below 0 left, above 0 right.",
    "space.pan_pct.pad": "How much wider (%) the pad's four voices sit than their usual places; the voices hold them (the "
                         "pad's motion does not move them).",

    # -------------------------------------------------------------------------------------------------- copy ---
    "copy": "The copy pad, its pump and space, the floor, and what MOOD moves (fx/copy.inc). The piece's Wear (nz_color, 0 .. 7) "
            "is how worn the copy is: MOOD moves it on a style that names it below. Left out: all off.",
    "copy.levels": "How many levels of light digital distortion the pad has (0: none, the pad as it is; 1 .. 5). Wear picks one: 0 "
                   "the clean pad, 7 the last. Each level drives the pad a little harder (odd harmonics), holds it at a coarser "
                   "harmonic of the chord's root and closes its low-pass further: darker, and still on the chord's harmonics. "
                   "Wear also brings the vinyl's crackle in: off at 0, its whole rate and level at 7.",
    "copy.pump_pct": "How far the kick pushes the pad down (%; 0: no pump): down in 3 ms, held 50 ms, back in about 80 ms.",
    "copy.reverb": "What feeds the reverb: all (each part's send, as everywhere) or pad (the pad alone: the drums, the bass, the "
                   "lead, the pluck, the vinyl and the echoes stay dry).",
    "copy.floor": "The floor: softly tilted noise (1.5 to 7.5 kHz, nearly mono) into the master before the compressor. on: its "
                  "level follows Wear: off at 0, then rising evenly in dB from -80 dBFS to -61.5 at 7, where its part above 6 kHz reaches -65 dB.",
    "copy.mood": "The parameter MOOD moves in this style on top of MOOD's own list (none: only that list), by mood_swing.",
    "copy.mood_swing": "How far MOOD moves it: minus this at 0 (CHILL), plus this at 100 (PEAK), in the parameter's own steps.",

    # -------------------------------------------------------------------------------------------------- roam ---
    "roam": "Where FLIP and CHANGE may move each knob in this style: [lo, hi]. An offset that would leave the range bounces "
            "back in, so a value travels without settling at an end. Usually the spread of the ten pieces widened by 8-15. "
            "lo = hi: the knob stays put. A player's value outside the range widens it.",

    # ----------------------------------------------------------------------------------------------- signals ---
    "signals": "Test-signal voices that take over tracks' own hits and notes (voices/signals.inc): sines, impulses, noise and "
               "data, all dry, each event on one of five fixed places. Left out: every track plays its kit or synth. The "
               "composer's hits on a lane the signals play come from a plan rolled for each 16 bars, one thing changing at "
               "each 4-bar block, each event with its own presence against the lane's Density (50: 0.6); the part, the "
               "break, fills, THIN and the lane's level and probability gate them as they gate written hits. Hits the "
               "player plays or records play as written.",
    "signals.width_pct": "How far apart the five places sit (%): 0 all in the middle, 100 the outer two hard left and right.",
    "signals.kick": "KICK: kit, or sine (a short sine falling 3.2 times to its note in 22 ms, a click on its attack).",
    "signals.pulse_pct": "KICK: the pulse, a thud at the kick's note near 50 Hz with no sweep (with kick = kit too). The "
                         "composer's: the kick's written hits stay kicks, and the plan puts a few more kicks off the beats "
                         "(22 % of those steps) and the pulse on 60 % of the beats and 12 % of the rest, where no kick plays. "
                         "A hit the player plays: the pulse this share of the time (%).",
    "signals.hats": "HATS: kit, or clicks: the closed hat's lane plays clicks (a damped sine, 20 dB down in 0.7 ms), each step "
                    "with a place, a brightness and a level of its own that hold until the piece's hats change; the "
                    "composer's clicks are a euclidean k of 16 (3 to 9; a shorter lane, as many to its length) at a turn, "
                    "a block nudging k or the turn, turning a step's ratchet over or swapping its presence; the open "
                    "hat's lane plays very short high-passed noise, left and right in turn.",
    "signals.click_lo_hz": "The clicks' brightness, lowest (Hz). The kick's click sits 60 % of the way up.",
    "signals.click_hi_hz": "The clicks' brightness, highest (Hz).",
    "signals.ratchet_steps": "The closed hat's steps whose click comes again a 32nd later, on the mirrored place, 2 dB softer.",
    "signals.snare": "SNARE: kit, or bursts: the snare's and the clap's lanes play band-passed noise, its centre a harmonic of "
                     "the kick's note, Q 3-12, 20-120 ms. The composer's snare: bursts on 18 % of the steps, softer.",
    "signals.burst_lo_hz": "The bursts' centre, lowest (Hz).",
    "signals.burst_hi_hz": "The bursts' centre, highest (Hz).",
    "signals.perc": "PERC: kit, or data: fsk (a square keyed by a shift register, uneven baud, band-passed), morse (the "
                    "piece's fixed pattern, a unit a 32nd), a data burst built like a cracked file (repeated bytes, "
                    "padding, payload, silence), or the dial (the piece's eight two-tone digits, one a step). The "
                    "composer's: each kind 2 to 4 events in 16 bars at steps of their own, the piece's own kind (its perc "
                    "kit's number mod 4: fsk, morse, data, dial) at the lane's density, the others at a twentieth of it "
                    "times their weight, one event at a time. A hit the player plays picks a kind by the weights, the "
                    "piece's own four times as heavy, and fades the last out. Pitches are the scale's notes nearest "
                    "the signals' own.",
    "signals.fsk": "The data kit's weight for fsk.",
    "signals.morse": "... for morse.",
    "signals.data": "... for a data burst.",
    "signals.dial": "... for the dial. All four 0: equal.",
    "signals.lead": "LEAD: synth, or bleeps: the lead line's notes play as short sines (30-150 ms), each with a click a fifth "
                    "above it; the line's MIDI notes go out as the synth's do.",
    "signals.bleep_high_pct": "The share of bleeps (%) in the high world, a harmonic of the note at 8-12 kHz; the rest sit "
                              "in the mid pool, the note's octave between 440 and 2600 Hz.",
    "signals.bleep_flip_pct": "The share of bleeps (%) that jump a fifth halfway.",
    "signals.high_line_bars": "The high line: a quiet sine at the kick note's harmonic nearest 10.63 kHz, held for this many "
                              "bars and silent for as many (where the lead plays), its eight segments each present "
                              "(-52 dBFS), half (-66) or nearly gone (-80). 0: none.",
    "signals.loose_pct": "How loose the composer's signal events sit (%): each plays late by its own share of this, up to "
                         "0.35 of a step at 100, the same each time it comes round. The written kick stays on the grid.",
}
