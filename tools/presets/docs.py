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
            "160 (FOOTWORK, BATTLE), the lake with no drums (ATMOS), the daylight (DAYBREAK). The knob wraps.",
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
                   "their attack above 4 kHz stay out of every pool.",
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
    "drums.variation": "How the groove varies bar to bar (dubplate/groove.inc var_bar).",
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
    "drums.ride": "The open-hat lane as a ride (engine/sequencer.inc hat_fire): the kit's own open hat, not choked by the closed hat, ringing "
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
    "bass.bank": "The bass's bank of bar figures (dubplate/bass.inc bl_plan). home plays in every part but B; answer plays in B (none: "
                 "the home figures); turn ends a phrase. A figure: its steps and a note a hit, in semitones from the "
                 "chord's root, snapped to the scale unless bass.bank_snap is off; \"-\" is a rest (the note before stops there). A figure of three hits "
                 "or fewer holds each note to the next; a figure with a rest holds each note to the next hit or rest.",
    "bass.bank_snap": "How the bank's notes meet the scale: scale (a note outside it falls to the scale note below) "
                      "or off (the semitones as written, whatever the mode: the semitone under the root, the flat second; "
                      "in a minor scale a note on the key's major third still falls to the scale, so the key stays minor).",
    "bass.changes": "The weights of the bank's phrase changes (dubplate/bass.inc bl_make): thinned to the beats, held long, the "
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
    "bass.roles": "The bass notes' roles (engine/bass_line.inc bl_shape).",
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
    "bass.motion": "The bass's wobble (dubplate/bass.inc bm_step): bars of four beats, each beat a shape and a cycle restarted on the "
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
    "lead.expansion": "The lead track as the bass line's expansion (dubplate/expansion.inc ax_step): mode free (its own 303 line), lock "
                      "(with the bass's notes), answer (in the bass's rests) or over (moving while the bass holds); how far "
                      "its cutoff follows the bass's wobble (%), its resonance (%), and in free the chance (%) a phrase "
                      "locks to the bass.",
    "lead.answers": "The lead line's phrases when its Answer knob is on Style (engine/tick.inc ac_phrase): A B A and a turnaround; a "
                    "weight for each answer.",
    "lead.lengths": "The lengths (steps) FLIP and CHANGE may give the lead line.",

    # ------------------------------------------------------------------------------------------- pluck, pad ---
    "pluck.rate": "The pluck's rate: 1/4, 3/16, 1/8, 1/16 or 1/2.",
    "pluck.width_pct": "The pluck's stereo spread, % of its family's width.",
    "pluck.dynamics": "The pluck's level by a note's role, in dB under the loudest (engine/pluck.inc cm_role_vel): the first note of "
                      "the 8-bar phrase, of any other bar, on the bar's middle, on a beat, an eighth, a sixteenth, a ghost; "
                      "ghost_pct: how often another note is a ghost.",
    "pluck.articulation": "The pluck's articulations (%): open (the first note rings longer), mute (a note between the beats "
                          "damped short), twice (a note on the beat struck again a thirty-second later, softer).",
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
    "space.fx": "The style's latched effects (ui.c genre_fx): tape wow, flutter, drive, dull; vinyl level, crackle, hiss, "
                "tone; pump depth, release, every, target. default: the engine's.",
    "space.latched": "The effects latched on: vinyl, tape, pump, phaser.",
    "space.echo_times": "The echo times FLIP may pick.",
    "space.reverb_types": "The reverb types FLIP may pick.",
    "space.pan_pct": "The side parts' places, for width round a centred bass, kick and snare (engine/harmony.inc AUX_PAN): each part "
                     "keeps one place, nothing moves over time and nothing alternates hit by hit. A place is a gain on each "
                     "side, so the mono sum stays the sound. 0 or left out: the part where it always sits.",
    "space.pan_pct.hat": "The hats' place, % of the way out: below 0 left, above 0 right; the closed and the open hat together.",
    "space.pan_pct.perc": "The perc's place, % of the way out: below 0 left, above 0 right.",
    "space.pan_pct.pad": "How much wider (%) the pad's four voices sit than their usual places; the voices hold them (the "
                         "pad's motion does not move them).",

    # -------------------------------------------------------------------------------------------------- roam ---
    "roam": "Where FLIP and CHANGE may move each knob in this style: [lo, hi]. An offset that would leave the range bounces "
            "back in, so a value travels without settling at an end. Usually the spread of the ten pieces widened by 8-15. "
            "lo = hi: the knob stays put. A player's value outside the range widens it.",
}
