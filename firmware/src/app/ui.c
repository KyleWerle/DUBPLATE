/* SPDX-License-Identifier: GPL-3.0-only */
/* HYP-1 UI: the panel and the screen. Part of the unity build (after gfx.c and project.c); the host
 * simulator includes it too.
 *
 *   SELECT         the pages, in order
 *   HOME           Play (tempo, mix, the part the keys play, style); again, PERFORM, the auto-DJ's panel (on,
 *                  the groove's length, how much changes, how big the breakdown); again, Play. Held: the settings
 *   ENV            Pad, then Pad env, Pad LFO, Chords (each press the next)
 *   LFO            Bass, then Bass filter, Bass env, Bass LFO, Bass line
 *   EDIT           Acid, then Acid env, Acid line, Acid answer, Acid steps
 *   ARP            Pluck, then Pluck 2, Deja vu, Pluck steps
 *   SEQ            Drums, then Links, Kit ...; held, the sequencer (six lanes, sixteen steps)
 *   GLO            Global (root, scale, tune, chord length); Mixer and Space are on the SELECT dial only.
 *                  On Global, SAVE stores the piece as it is (patterns and all); held, the piece goes
 *                  back to its factory settings and out of the store. Held: the mixer on the keys (white
 *                  keys mute, black keys solo, G5 tap tempo)
 *   KNOB 1-4       the page's four values (in the sequencer: the lane's level, tune, decay; the pattern)
 *   FX             the effects menu, on and off: while it is on, each key is an effect while held.
 *                  SAVE held is lock mode: each key tapped locks its effect on (or, locked, off again),
 *                  one at a time or together; keys held as SAVE goes down lock too. A locked effect's
 *                  key tapped (no SAVE) turns that one off; closing FX lets them all go. SAVE tapped
 *                  alone still steps the sections
 *   SAVE           tapped: the next section on the ring (INTRO, A, B, C, BREAK, BUILD, DROP, OUTRO), on the next bar;
 *                  held: a map on the keys, the white keys the sections (and THIN), the black keys the fills and the specials
 *                  (on Global: the piece stored, above)
 *   OCT- / OCT+    the octave (3 down .. 3 up) of the voice whose page it is (pad, drone, acid); on any
 *                  other page, the whole song's; in the sequencer, the lane
 *   keys           the scale (each adds or removes its note); in the sequencer, the sixteen white keys
 *                  (the lower row) are the lane's steps: lit where it hits, tapped to turn a hit on or off
 *   SEL            shift, held: ALGORITHM the sound of the part on screen (on the drums' pages the kit); an FX
 *                  key, its settings; in the sequencer, white keys 1-6 the pattern, black keys 1-6 copy the
 *                  pattern there, OCT- clears the drum's lane, OCT+ puts back the piece's own. Tapped: the shortcuts
 *   PLAY           play / stop         REC  FREEZE       F#5  FLIP
 *   ALGORITHM      the mood (0 chill .. 100 peak) on every page; the scale is on Global
 *   PRESETS        the piece (01 .. 10); while playing, on the next bar
 *
 * Each piece has its own settings and six drum patterns. Power-on starts on a piece at random, as it was
 * stored, or its factory settings nudged a little if it never was (project_start). A store is written
 * at once (store_now: playing, the music hushes around the write); the theme, Tune and MIDI out two
 * seconds after a change. */
#include "../dsp/fastmath.h"

/* --------------------------------------------------------------- pages --- */
enum { V_TEMPO, V_PAD, V_PADENV, V_PADLFO, V_CHORDS, V_DRONE, V_DRFILT, V_DRENV, V_DRLFO, V_DRBASS, V_ACID, V_ACENV, V_ACLINE, V_ACANS, V_ACSTEP, V_CMEL, V_CMEL2, V_CMVU, V_CMSTEP,
       V_DRUMS, V_LINKS, V_KIT, V_DDRIFT, V_GROOVE, V_STEPS, V_FEEL, V_PHRASE, V_SPACE, V_REVERB, V_MASTER, V_MIXER, V_GLOBAL, V_JAM, NDIAL, V_SEQ = NDIAL, V_PERF, NVIEWS };   /* V_PERF: the second home screen */
static const char *const VIEW_NAME[NVIEWS] = {"Tempo", "Pad", "Pad env", "Pad LFO", "Chords", "Bass", "Bass filter", "Bass env",
                                              "Bass LFO", "Bass line", "Lead", "Lead env", "Lead line", "Lead answer", "Lead steps", "Pluck", "Pluck 2", "Deja vu", "Pluck steps", "Drums", "Links", "Kit", "Drum drift", "Groove", "Steps", "Feel", "Phrase", "Space", "Reverb", "Comp/Limit", "Mixer", "Global", "Jam",
                                              "Sequencer", "Perform"};
/* the knobs of each page: a parameter, or one of these (the sequencer's: the lane's) */
enum { K_LVL = 200, K_BFT, K_TUNE, K_DEC, K_MXT, K_MXL, K_MXP, K_MXS, K_GRT, K_GRD, K_GRS, K_GRA, K_ACT, K_ACD, K_STR, K_STP, K_STV, K_PCOND, K_ASTY, K_ASNO, K_ASOC, K_PSNO, K_PSLV, K_GENRE, K_SCALE, K_MIX, K_DJ, K_KEYS, K_DJLEN, K_SHAPE, K_SUBM, K_NONE, K_FXF, K_FXC, K_FXT, K_FXW };   /* K_GENRE: the style, K_SCALE: the piece's scale on Global; K_MIX: the MIX fader; K_DJ: the auto-DJ off / on; K_KEYS: the part the keys play; K_DJLEN, K_SHAPE: the auto-DJ's groove length and SHAPE; K_FX*: the FX menu's own knobs */
static const char *const FXK_LABEL[4] = {"Filter", "Crush", "Throw", "Wash"};

/* the FX edit pages (SEL + FX walks them; FX alone is the performing menu, or closes): each effect's settings on
 * the four knobs, the effect itself held on while the page is up, so it is heard as it is edited. K_FXP + 4 *
 * page + knob. The gate's pattern is on the white keys, as the sequencer's steps. */
enum { K_FXP = K_FXW + 1 };
enum { KN_PLAIN, KN_PRESET, KN_LEN, KN_TGT, KN_PTGT, KN_NAME, KN_SEC, KN_RANGE, KN_PAR, KN_NONE };   /* KN_RANGE: 2 .. n; KN_PAR: an engine parameter (idx), the dial pages' knob code; KN_NONE: no knob */
#define NFXP 25
static const char *const RATE_NAME[7] = {"1/2", "1/4", "1/6", "1/8", "1/16", "1/32", "1/64"};          /* the roll's rates */
static const char *const RTIME_NAME[4] = {"1/2 BEAT", "1 BEAT", "2 BEATS", "4 BEATS"};         /* beats at each rate */
static const char *const PRATE_NAME[5] = {"1/2", "1/4", "1/8", "1/16", "KICK"};                        /* the pump's period, in notes */
static const char *const SSIZE_NAME[3] = {"1/32", "1/16", "1/8"};                               /* the scatter's slice */
static const char *const HSPEED_NAME[3] = {"X1.5", "X2", "X4"};                                 /* half time: how much slower */
static const char *const SWRATE_NAME[7] = {"8 BARS", "4 BARS", "2 BARS", "1 BAR", "1/2", "1/4", "1/8"};              /* the sweep's period */
static const char *const SWTYPE_NAME[3] = {"LOW", "HIGH", "BAND"};
static const char *const SREVERY_NAME[4] = {"1/4", "1/8", "1/16", "1/32"};                      /* the scratch's period */
static const char *const SREACH_NAME[4] = {"1/16", "1/8", "1/4", "1/2"};                         /* how much of the past it works */
static const char *const SSTYLE_NAME[2] = {"BABY", "PULL"};
static const char *const FGRAIN_NAME[4] = {"1", "2", "3", "4"};                                  /* the freeze's grains */
static const char *const RVLEN_NAME[3] = {"1/2 BEAT", "1 BEAT", "2 BEATS"};                      /* the reverse swell */
static const char *const LFO_SHAPE_NAME_UI[6] = {"SINE", "TRIANGLE", "SAW", "SQUARE", "S&H", "DRIFT"};
static const float ETIME_BEATS_UI[6] = {0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 4.0f};
static const char *const TKR_NAME[5] = {"2 BARS", "1 BAR", "1/2", "1/4", "1/8"};              /* talk: the vowels' period */
static const char *const FXQ_NAME[3] = {"OFF", "BEAT", "BAR"};                                   /* Flex Beat: when it starts */
static const char *const FXM_NAME[2] = {"ONE SHOT", "LOOP"};
enum { JV_PLUCK, JV_PAD, JV_ACID, JV_BASS, JV_DRUMS, NJV };   /* the jam voice: what the keys play on Jam, Play and PERFORM */
#define JV_TONE() (ui.jam_voice < JV_DRUMS ? ui.jam_voice : JV_PLUCK)   /* the voice for what only a voice with notes has (its sound, its decay, the arp) */
static const char *const JV_NAME[NJV];
static const char *const JM_NAME[8];
static const char *const JO_NAME[5];
static const char *const SAVER_NAME[4] = {"OFF", "1 MIN", "3 MIN", "10 MIN"};                  /* the screensaver: left alone this long while playing */
static const char *const LIGHTS_NAME[2] = {"OFF", "SHOW"};                                       /* the keys' lights on the visualizers */
static const char *const USBL_NAME[2] = {"KNOB", "FIXED"};
static const char *const VOICES_NAME[2] = {"DX", "DY"};                                          /* the thirty built-in DX7 voices: Melodee's set, or the human-made one */
static const char *const RPP_NAME[25] = {"-12", "-11", "-10", "-9", "-8", "-7", "-6", "-5", "-4", "-3", "-2", "-1", "0",
                                         "+1", "+2", "+3", "+4", "+5", "+6", "+7", "+8", "+9", "+10", "+11", "+12"};   /* the repeat's pitch, semitones reached over four beats held */
static const char *const RPG_NAME[4] = {"FULL", "3/4", "HALF", "1/4"};                              /* the repeat's gate: the part of the slice that sounds */
static const char *const RPR_NAME[3] = {"OFF", "BEAT", "BAR"};                                      /* the repeat's slip refresh */                                       /* the USB audio's level: the master knob's, or fixed (a recording that does not move with the knob) */
static const char *const KEYSET_NAME[6] = {"SAME", "+2", "+3", "+5", "+7", "WALK"};             /* the drop's key change, in semitones; WALK: each new piece a fourth or a fifth on */
static const char *const SCQ_NAME[2] = {"AT ONCE", "NEXT BAR"};                                  /* when a scene comes */
static const char *const DJG_NAME[5] = {"8 BARS", "16 BARS", "32 BARS", "64 BARS", "128 BARS"};   /* the auto-DJ's groove */
static const char *const PIECES_NAME[4] = {"OFF", "SHORT", "MID", "LONG"};   /* a new piece after a rolled count of rounds (dj_piece: 0 off, else dj_rounds + 1); shown in bars */
static const uint8_t DJ_ROUNDS_LO[3] = {1, 2, 4}, DJ_ROUNDS_HI[3] = {2, 4, 8};   /* SHORT, MID, LONG: the rounds a piece gets, rolled when it comes in */
static const char *const RAMP_NAME[5] = {"OFF", "+2 BPM", "+4 BPM", "+8 BPM", "+12 BPM"};        /* the tempo's climb over a piece's rounds */
static const uint8_t RAMP_BPM[5] = {0, 2, 4, 8, 12};
static const char *const INTRO_NAME[5] = {"OFF", "1 MIN", "2 MIN", "4 MIN", "8 MIN"};             /* the slow progression from Play */
static const uint16_t INTRO_S[5] = {0, 60, 120, 240, 480};
static const char *const ONOFF_NAME[2] = {"OFF", "ON"};
static const char *const CHDR_NAME[3] = {"OFF", "PATTERNS", "+ ROLLS"};   /* the CHANGE page's Drums: off, another pattern, a pattern and a few rolls */
static const char *const CHFX_NAME[3] = {"OFF", "75+", "ON"};   /* the CHANGE page's Effects: never; once its amount is 75 or more; always */
static const char *const CHTONE_NAME[4] = {"OFF", "SOUNDS", "KNOBS", "BOTH"};   /* the CHANGE page's Tone: new sounds (bit 0), knobs moving on (bit 1) */
static const char *const ARP_NAME[18] = {"OFF", "UP", "DOWN", "UP-DOWN", "DOWN-UP", "UP&DOWN", "PLAYED", "RANDOM", "WALK", "CONVERGE", "DIVERGE", "THUMB", "PINKY", "SKIP", "CLIMB", "STAIRS", "CHORD", "OCTAVES"};
static const char *const ARPR_NAME[8] = {"1/32", "1/16T", "1/16", "1/8T", "1/8", "1/8.", "1/4T", "1/4"};
static const char *const ARPRG_NAME[4] = {"1 OCT", "2 OCT", "3 OCT", "4 OCT"};
static const uint8_t ARDEC_V[5] = {10, 30, 50, 70, 90};
static const uint8_t ARLV_V[4] = {30, 50, 70, 100};
static const struct {
    const char *name;
    uint8_t bit;                        /* the effect (FX_*) held on while the page is up */
    uint8_t hold;                       /* it is heard only while a key is held (a roll and a riser go on and on) */
    struct {
        const char *label;
        uint8_t kind, idx;              /* KN_*; the setting (EN_FXS_*) */
        const char *const *names;       /* KN_NAME: its names (a setting 0 .. n - 1) */
        uint8_t n;
    } c[4];
} FXP[] = {
    {"GATE", FX_GATEX, 0, {{"Pattern", KN_PRESET, 0, 0, 0}, {"Length", KN_LEN, EN_FXS_GX_LEN, 0, 0},
                           {"Targets", KN_TGT, 0, 0, 0}, {"Depth", KN_PLAIN, EN_FXS_GX_DEPTH, 0, 0}}},
    {"PHASER", FX_PHASER, 0, {{"Rate", KN_PLAIN, EN_FXS_PH_RATE, 0, 0}, {"Depth", KN_PLAIN, EN_FXS_PH_DEPTH, 0, 0},
                              {"Feedbk", KN_PLAIN, EN_FXS_PH_FB, 0, 0}, {"Mix", KN_PLAIN, EN_FXS_PH_MIX, 0, 0}}},
    {"FLANGER", FX_FLANGER, 0, {{"Rate", KN_PLAIN, EN_FXS_FL_RATE, 0, 0}, {"Depth", KN_PLAIN, EN_FXS_FL_DEPTH, 0, 0},
                                {"Feedbk", KN_PLAIN, EN_FXS_FL_FB, 0, 0}, {"Mix", KN_PLAIN, EN_FXS_FL_MIX, 0, 0}}},
    {"VINYL", FX_VINYL, 0, {{"Level", KN_PLAIN, EN_FXS_VN_LEVEL, 0, 0}, {"Crackle", KN_PLAIN, EN_FXS_VN_CRACK, 0, 0},
                            {"Hiss", KN_PLAIN, EN_FXS_VN_HISS, 0, 0}, {"Tone", KN_PLAIN, EN_FXS_VN_TONE, 0, 0}}},
    {"TAPE", FX_TAPE, 0, {{"Wow", KN_PLAIN, EN_FXS_TP_WOW, 0, 0}, {"Flutter", KN_PLAIN, EN_FXS_TP_FLUT, 0, 0},
                          {"Drive", KN_PLAIN, EN_FXS_TP_DRIVE, 0, 0}, {"Dull", KN_PLAIN, EN_FXS_TP_DULL, 0, 0}}},
    {"ROLL", FX_ROLL, 1, {{"From", KN_NAME, EN_FXS_RL_START, RATE_NAME, 7}, {"To", KN_NAME, EN_FXS_RL_END, RATE_NAME, 7},
                          {"Each", KN_NAME, EN_FXS_RL_TIME, RTIME_NAME, 4}, {"Swell", KN_PLAIN, EN_FXS_RL_SWELL, 0, 0}}},
    {"PUMP", FX_PUMP, 0, {{"Depth", KN_PLAIN, EN_FXS_PM_DEPTH, 0, 0}, {"Release", KN_PLAIN, EN_FXS_PM_REL, 0, 0},
                          {"Every", KN_NAME, EN_FXS_PM_RATE, PRATE_NAME, 5}, {"Targets", KN_PTGT, 0, 0, 0}}},
    {"RISER", FX_RISER, 1, {{"Time", KN_SEC, EN_FXS_RS_TIME, 0, 0}, {"Filter", KN_PLAIN, EN_FXS_RS_FILT, 0, 0},
                            {"Wash", KN_PLAIN, EN_FXS_RS_WASH, 0, 0}, {"Echo", KN_PLAIN, EN_FXS_RS_ECHO, 0, 0}}},
    {"SCATTER", FX_SCATTER, 1, {{"Chaos", KN_PLAIN, EN_FXS_SC_CHAOS, 0, 0}, {"Reverse", KN_PLAIN, EN_FXS_SC_REV, 0, 0},
                                {"Slice", KN_NAME, EN_FXS_SC_SIZE, SSIZE_NAME, 3}, {"Slices", KN_RANGE, EN_FXS_SC_LEN, 0, 8}}},
    {"BRAKE", FX_BRAKE, 1, {{"Time", KN_PLAIN, EN_FXS_BR_TIME, 0, 0}, {"Spinbk", KN_PLAIN, EN_FXS_BR_BACK, 0, 0},
                            {"Return", KN_PLAIN, EN_FXS_BR_RET, 0, 0}, {"Dull", KN_PLAIN, EN_FXS_BR_DULL, 0, 0}}},
    {"HALFTIME", FX_HALF, 1, {{"Speed", KN_NAME, EN_FXS_HF_SPEED, HSPEED_NAME, 3}, {"Slide", KN_PLAIN, EN_FXS_HF_SLIDE, 0, 0},
                              {"", KN_NONE, 0, 0, 0}, {"", KN_NONE, 0, 0, 0}}},
    {"SWEEP", FX_SWEEP, 0, {{"Every", KN_NAME, EN_FXS_SW_RATE, SWRATE_NAME, 7}, {"Depth", KN_PLAIN, EN_FXS_SW_DEPTH, 0, 0},
                            {"Reso", KN_PLAIN, EN_FXS_SW_RESO, 0, 0}, {"Type", KN_NAME, EN_FXS_SW_TYPE, SWTYPE_NAME, 3}}},
    {"SCRATCH", FX_SCRATCH, 1, {{"Every", KN_NAME, EN_FXS_SR_EVERY, SREVERY_NAME, 4}, {"Reach", KN_NAME, EN_FXS_SR_REACH, SREACH_NAME, 4},
                                {"Style", KN_NAME, EN_FXS_SR_STYLE, SSTYLE_NAME, 2}, {"", KN_NONE, 0, 0, 0}}},
    {"FREEZE", FX_FREEZE, 1, {{"Size", KN_PLAIN, EN_FXS_FZ_SIZE, 0, 0}, {"Spread", KN_PLAIN, EN_FXS_FZ_SPREAD, 0, 0},
                              {"Grains", KN_NAME, EN_FXS_FZ_GRAINS, FGRAIN_NAME, 4}, {"", KN_NONE, 0, 0, 0}}},
    {"REV SWELL", FX_RVSWELL, 1, {{"Length", KN_NAME, EN_FXS_RV_LEN, RVLEN_NAME, 3}, {"Mix", KN_PLAIN, EN_FXS_RV_MIX, 0, 0},
                                  {"", KN_NONE, 0, 0, 0}, {"", KN_NONE, 0, 0, 0}}},
    {"RING MOD", FX_RING, 0, {{"Tone", KN_PLAIN, EN_FXS_RM_FREQ, 0, 0}, {"Mix", KN_PLAIN, EN_FXS_RM_MIX, 0, 0},
                              {"", KN_NONE, 0, 0, 0}, {"", KN_NONE, 0, 0, 0}}},
    /* the performing settings: no effect on this page (31), and the settings are the UI's (uiv) */
    {"AUTO DJ", 63, 0, {{"Pieces", KN_NAME, 0, PIECES_NAME, 4}, {"Ramp", KN_NAME, 16, RAMP_NAME, 5},
                        {"Intro", KN_NAME, 17, INTRO_NAME, 5}, {"Key", KN_NAME, 4, KEYSET_NAME, 6}}},   /* (the groove's length and SHAPE: PERFORM's knobs) */
    {"SETTINGS", 63, 0, {{"Saver", KN_NAME, 5, SAVER_NAME, 4}, {"Advanced", KN_NAME, 49, ONOFF_NAME, 2}, {"Composer", KN_PAR, P_BLANK, 0, 0},
                         {"", KN_NONE, 0, 0, 0}}},   /* the settings most people want (HOLD HOME); the others are on the pages after it.
                                                      * Composer off: every part empty until the player records into it (the player's, kept) */
    {"FLEX", 62, 0, {{"Quant", KN_NAME, EN_FXS_FX_QUANT, FXQ_NAME, 3}, {"Mode", KN_NAME, EN_FXS_FX_MODE, FXM_NAME, 2},
                     {"Mix", KN_PLAIN, EN_FXS_FX_MIX, 0, 0}, {"", KN_NONE, 0, 0, 0}}},
    {"TALK", FX_TALK, 0, {{"Every", KN_NAME, EN_FXS_TK_RATE, TKR_NAME, 5}, {"Depth", KN_PLAIN, EN_FXS_TK_DEPTH, 0, 0},
                          {"Reso", KN_PLAIN, EN_FXS_TK_RESO, 0, 0}, {"Mix", KN_PLAIN, EN_FXS_TK_MIX, 0, 0}}},
    {"WAH", FX_WAH, 0, {{"Sens", KN_PLAIN, EN_FXS_WH_SENS, 0, 0}, {"Range", KN_PLAIN, EN_FXS_WH_RANGE, 0, 0},
                        {"Reso", KN_PLAIN, EN_FXS_WH_RESO, 0, 0}, {"Mix", KN_PLAIN, EN_FXS_WH_MIX, 0, 0}}},
    {"REPEAT", FX_RPT2, 1, {{"Pitch", KN_NAME, EN_FXS_RP_PITCH, RPP_NAME, 25}, {"Decay", KN_PLAIN, EN_FXS_RP_DECAY, 0, 0},
                            {"Gate", KN_NAME, EN_FXS_RP_GATE, RPG_NAME, 4}, {"Refresh", KN_NAME, EN_FXS_RP_REFRESH, RPR_NAME, 3}}},   /* the eight repeat keys' page (fx_page_of maps them all here) */
    {"USB & MIDI", 63, 0, {{"Level", KN_NAME, 12, USBL_NAME, 2}, {"MIDI out", KN_PAR, P_MIDI, 0, 0}, {"Lights", KN_NAME, 6, LIGHTS_NAME, 2}, {"Voices", KN_NAME, 13, VOICES_NAME, 2}}},
    {"CHANGE", 63, 0, {{"Tone", KN_NAME, 18, CHTONE_NAME, 4}, {"Drums", KN_NAME, 19, CHDR_NAME, 3}, {"Parts", KN_NAME, 20, ONOFF_NAME, 2}, {"Effects", KN_NAME, 21, CHFX_NAME, 3}}},   /* what CHANGE may touch on a turn (a line it always may) */
    {"KEYS", 63, 0, {{"Arp", KN_NAME, 28, ARP_NAME, 18}, {"Hold", KN_NAME, 26, ONOFF_NAME, 2}, {"Rate", KN_NAME, 29, ARPR_NAME, 8}, {"Range", KN_NAME, 30, ARPRG_NAME, 4}}},   /* the KEYS part's arp: hold a chord and it plays */
};
/* the gate's patterns (the loop's length in sixteenths; a pattern of 12 or 10 against the bar of 16 is a polymeter),
 * the last "CUSTOM": the keys' own. euc: a Euclidean pattern of that many hits instead of pat. And its targets. */
#define NGXP 13
#define NTGT 11
static const struct {
    const char *name;
    uint16_t pat;
    uint8_t len, euc;
} GX_PRE[NGXP] = {
    {"3-3-3", 0x5249, 16, 0}, {"TRES", 0x0049, 8, 0}, {"OFFBT", 0x4444, 16, 0}, {"EUC 5", 0, 16, 5},
    {"EUC 7", 0, 16, 7},      {"EUC 9", 0, 16, 9},    {"WALTZ", 0x0111, 12, 0}, {"CHOP", 0x0F0F, 16, 0},
    {"SPARSE", 0x0101, 16, 0}, {"DENSE", 0xEEEE, 16, 0}, {"DOTTED", 0x0249, 12, 0}, {"5 / 10", 0x0155, 10, 0},
    {"CUSTOM", 0, 16, 0}};
static const struct {
    const char *name;
    uint8_t mask;                       /* a bit a track (EN_TR_*) */
} GX_TGT[NTGT] = {{"NO DRUMS", 0xF0}, {"PAD", 0x40}, {"BASS", 0x10}, {"LEAD", 0x20}, {"DRUMS", 0x0F},
                    {"HATS", 0x02}, {"KICK", 0x01}, {"ALL", 0xFF}, {"NO KICK", 0xFE}, {"KICK+BASS", 0x11}, {"PLUCK", 0x80}};
static const uint8_t VIEW_KNOB[NVIEWS][4] = {
    {P_TEMPO, K_MIX, K_KEYS, K_GENRE},               /* the Play screen: the MIX fader, the part the keys play, the style */
    {P_PAD, P_BRIGHT, P_PADTONE, P_DETUNE},
    {P_PE_ATK, P_PE_HOLD, P_PE_REL, P_PE_REST},
    {P_PL_RATE, P_PL_DEPTH, P_PL_SHAPE, P_PL_DEST},
    {P_CHORD, P_VOICING, P_PL_CHO, P_CH_LOOP},     /* the harmony together, the pad's chorus, and how many chords repeat (Root is on Global, Drift on PERFORM) */
    {P_BASS, P_DR_INST, K_SUBM, P_DL_DEPTH},        /* the bass: its level, its sound, how much its sub moves (the piece's, stored with it), how much its top wobbles (the Bass LFO's Depth) */
    {K_BFT, P_DR_CUT, P_DR_RES, P_DE_AMT},          /* the bass filter: its type (the piece's, else the sound's), cutoff, resonance, the envelope's amount */
    {P_DE_TRIG, P_DE_ATK, P_DE_DEC, P_DE_AMT},
    {P_DL_RATE, P_DL_DEPTH, P_DL_SHAPE, P_DL_DEST},
    {P_BL_MODE, P_BL_LEN, P_BL_MOVE, P_BL_GLIDE},   /* the drone as a bass line: its mode, how long a note holds, how much it moves, its glide */
    {P_ACID, P_AC_CUT, P_AC_RES, P_AC_ENV},
    {P_AC_DEC, P_AC_ACC, P_AC_SLIDE, P_AC_WAVE},
    {P_AC_DENS, P_AC_LEN, P_AC_RANGE, P_AC_MUT},
    {K_ACT, P_AC_EVERY, K_ACD, P_AC_CHANCE},       /* the answer: its kind, how often (in bars, or before a drum change), which way (one value with the kind: P_AC_RESP), bar or loop */
    {K_ASTY, K_ASNO, K_ASOC, P_AC_LOCK},           /* the acid's steps: the step chosen (a white key): its kind, its note, its octave; and whether the line is frozen (held, and stored with the piece) */
    {P_CM_LVL, P_CM_SND, P_CM_DENS, P_CM_OCT},
    {P_CM_DEC, P_CM_STYLE, P_CM_RATE, P_CM_RANGE},
    {P_CM_VU, P_CM_LOOP, P_CM_LEAP, P_CM_MOTIF},   /* deja vu: how often a pluck note is the one the loop heard last time, the loop's length, leaps, and the motif (how often a bar develops the phrase's first bar) */
    {K_PSLV, K_PSNO, P_CM_OCT, P_CM_LOCK},         /* the pluck's steps, laid out as the acid's: the step chosen (a white key): its kind (rest, soft, note, accent), its note (the chord's
                                                    * tones, low to high); the pluck's octave; and whether the line is frozen (held, and stored with the piece) */
    {P_PULSE, P_DRIVE, P_SWING, P_PATTERN},
    {P_LK_KICK, P_LK_SNARE, P_LK_HAT, P_LK_PERC},
    {P_KIT_KICK, P_KIT_SNARE, P_KIT_HAT, P_KIT_PERC},
    {P_DD_CHANGE, P_DD_EVERY, P_DD_POOL, P_DD_MUTATE},
    {K_GRT, K_GRD, K_GRS, K_GRA},                  /* the groove: a lane chosen, its density, the pattern it plays, and all lanes' density */
    {K_GRT, K_STR, K_STP, K_STV},                  /* the steps: the lane, and the step chosen (a white key): its ratchet, its push, its level */
    {P_GHOST, P_ACCENT, P_PAD_COMP, P_HUMAN},      /* the feel: the genre's ghost notes, how much accents and ghosts count, the pad's comping rhythm, looseness */
    {P_CHAIN, P_SLICE, P_TIME, K_PCOND},           /* the phrase: a chain of patterns, a slice permutation, half or double time, and the lane chosen's condition */
    {P_ECHO, P_REVERB, P_SIZE, P_MOTION},          /* the space: the echo, the reverb and its size, and Motion (the slow wobble round the knobs' values) */
    {P_RV_TYPE, P_RV_DAMP, P_ETIME, P_RV_X},       /* the reverb's own page: its type, damping, the echo's time, and the type's amount (the predelay: the piece's) */
    {P_MC_RATIO, P_MC_THR, P_MC_MAKE, P_ML_CEIL},   /* the master bus: compressor and limiter */
    {K_MXT, K_MXL, K_MXP, K_MXS},                  /* the mixer: a layer chosen, its level, its place, its send (the level is also on the layer's own page) */
    {P_ROOT, K_SCALE, P_TUNE, P_DRIFT},            /* global: the song's root, its scale, the tuning, how long a chord lasts (the style is on the Play screen; MIDI out is on the USB & MIDI settings page) */
    {K_NONE, K_NONE, K_NONE, K_NONE},              /* Jam: its knobs are the FXP table's last page (view_knob) */
    {K_LVL, K_TUNE, K_DEC, P_PATTERN},
    {K_DJ, K_DJLEN, P_EVOLVE, K_SHAPE},            /* perform, the auto-DJ's panel: on, how long a groove runs, how much changes, how big the breakdown */
};
static const char *const KNOB_LABEL[NVIEWS][4] = {
    {"Tempo", "Mix", "Keys", "Style"},
    {"Level", "Bright", "Sound", "Detune"},
    {"Attack", "Hold", "Release", "Rest"},
    {"Rate", "Depth", "Shape", "Target"},
    {"Chord", "Voicing", "Chorus", "Loop"},
    {"Level", "Sound", "Sub move", "Wobble"},
    {"Type", "Cutoff", "Reso", "Env amt"},
    {"Trigger", "Attack", "Decay", "Amount"},
    {"Rate", "Depth", "Shape", "Target"},
    {"Mode", "Length", "Move", "Glide"},
    {"Level", "Cutoff", "Reso", "Env mod"},
    {"Decay", "Accent", "Slide", "Sound"},
    {"Density", "Length", "Range", "Mutate"},
    {"Answer", "Every", "Direction", "Sync"},
    {"Step", "Note", "Octave", "Frozen"},
    {"Level", "Sound", "Density", "Octave"},
    {"Decay", "Style", "Rate", "Range"},
    {"Pluck vu", "Loop", "Leaps", "Motif"},
    {"Step", "Note", "Octave", "Frozen"},
    {"Level", "Drive", "Swing", "Pattern"},
    {"K>Bass", "S>Pad", "H>Acid", "P>Clock"},
    {"Kick", "Snare", "Hats", "Perc"},
    {"Change", "Every", "Pool", "Mutate"},
    {"Lane", "Density", "Source", "All dens"},
    {"Lane", "Ratchet", "Push", "Level"},
    {"Ghosts", "Accents", "Pad comp", "Humanize"},
    {"Chain", "Slice", "Time", "Cond"},
    {"Echo", "Reverb", "Size", "Motion"},
    {"Type", "Damping", "Echo time", "Amount"},
    {"Ratio", "Thresh", "Make-up", "Ceiling"},
    {"Track", "Level", "Pan", "Send"},
    {"Root", "Scale", "Tune", "Chord len"},
    {"Voice", "Keys", "Octave", "Answer"},
    {"Level", "Tune", "Decay", "Pattern"},
    {"Auto-DJ", "Length", "Change", "Shape"},
};
/* the buttons that lead to pages: each to a group, pressed again the next page in it */
static const struct {
    uint8_t btn, first, n;
} GROUP[] = {
    {B_HOME, V_TEMPO, 1}, {B_ENV, V_PAD, 4}, {B_LFO, V_DRONE, 5}, {B_EDIT, V_ACID, 5}, {B_ARP, V_CMEL, 4}, {B_SEQ, V_DRUMS, 8}, {B_GLO, V_GLOBAL, 1},
};
#define NGROUP (int)(sizeof GROUP / sizeof GROUP[0])

static const char *const LANE_SHORT[EN_NLANE] = {"KICK", "SNARE", "CLAP", "HAT", "OPEN", "PERC"};
#define LANE_COL(l) ((l) == 0 ? RGB(255, 160, 60) : (l) == 1 ? RGB(255, 220, 60) : (l) == 2 ? RGB(255, 120, 220) : \
                     (l) == 3 ? RGB(80, 200, 255) : (l) == 4 ? RGB(150, 225, 255) : RGB(190, 140, 255))

/* the FX menu (FX on): each key an effect while it is held. Two banks, the SELECT dial between them. The first: the
 * beat repeats, reverse, tape stop, the drums' mutes (kick, hats, snare, perc), the throw, the fill, the filters, the
 * gates (1/16, 1/8, a pattern), the phaser, the flanger, the tape, the roll (it speeds up), the pump, the riser,
 * vinyl; one spare. The second, the beat effects: the scatter, the brake, the spin-back, half time (and the mutes
 * again). The other tracks' mutes and every solo are on GLO held (MIXK). */
#define FX_NONE 63                     /* a spare key: no effect (the engine's bit 63 is never used) */
#define DICE_KEY 25                    /* F#5, the top black key: the dice, on every screen that plays (dice_key) */
static uint8_t fx_bank;                /* 0 .. 2: the effects, the beat effects, Flex Beat */
static const uint8_t KEY_FX[3][NKEYS] = {
    {FX_SWEEP, FX_GATE16, FX_RING, FX_GATE8, FX_FREEZE, FX_GATEX, FX_RVSWELL,          /* F3 F#3 G3 G#3 A3 A#3 B3 */
     FX_TALK, FX_PHASER, FX_WAH, FX_FLANGER, FX_REV,                                   /* C4 C#4 D4 D#4 E4 */
     FX_STOP, FX_TAPE, FX_MUTE_KICK, FX_ROLL, FX_MUTE_HATS, FX_PUMP, FX_MUTE_SNARE,    /* F4 F#4 G4 G#4 A4 A#4 B4 */
     FX_MUTE_PERC, FX_RISER, FX_THROW, FX_VINYL, FX_FILL,                              /* C5 C#5 D5 D#5 E5 */
     FX_LP, FX_NONE, FX_HP},                                                           /* F5 F#5 G5 */
    {FX_RPT2, FX_RPT4, FX_RPT6, FX_RPT8, FX_RPT16, FX_RPT32, FX_RPT8T,                 /* the repeats together, slow to fast: F3 .. B3 */
     FX_RPT16T, FX_NONE, FX_SCATTER, FX_BRAKE, FX_SPIN,                                /* C4 (the last repeat) C#4 D4 D#4 E4 */
     FX_HALF, FX_SCRATCH, FX_MUTE_KICK, FX_REV, FX_MUTE_HATS, FX_STOP, FX_MUTE_SNARE,  /* F4 F#4 G4 G#4 A4 A#4 B4 (the mutes where they are on the first page) */
     FX_MUTE_PERC, FX_HATROLL, FX_HATTRIP, FX_SNROLL, FX_FLAM,                         /* C5 .. E5: the drum rolls */
     FX_DBLKICK, FX_NONE, FX_NONE},
    {FX_FLEX, FX_FLEX, FX_FLEX, FX_FLEX, FX_FLEX, FX_FLEX, FX_FLEX,                    /* Flex Beat: a pattern on each key (FLEX_PAT), F3 .. G5 */
     FX_FLEX, FX_FLEX, FX_FLEX, FX_FLEX, FX_FLEX, FX_FLEX, FX_FLEX, FX_FLEX,
     FX_FLEX, FX_FLEX, FX_FLEX, FX_FLEX, FX_FLEX, FX_FLEX, FX_FLEX, FX_FLEX, FX_FLEX, FX_FLEX, FX_FLEX, FX_FLEX}};
/* the Flex bank: every key is the one engine bit (FX_FLEX); the pattern each plays is a number (en_flex_select), so a bank can hold any number of them */
static const uint8_t FLEX_PAT[NKEYS] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26};
static const char *const FLEX_LABEL[EN_NFLEX] = {"BT REPT", "HF REPT", "BT REV", "SKIP", "TRANCE", "GATE 8", "DOUBLE", "SHUFFLE", "BCK-FWD",
                                                 "ROLL OUT", "BUILD", "SCRATCH", "DROPOUT",
                                                 "JUMP BK", "HALVES", "SWAP", "MIRROR", "LAG", "SLOWMO", "SKIP 3", "STUT UP", "STUT DN", "TRESILLO",
                                                 "OFFBEAT", "CUT 4", "REV 8", "HALF GAP"};
static const char *const FX_LABEL[EN_NFX] = {
    [FX_RPT2] = "RPT 1/2", "RPT 1/4", "RPT 1/6", "RPT 1/8", "RPT1/16", "RPT1/32", "REVERSE", "TAPESTP",
    "M:KICK", "M:HATS", "M:SNARE", "M:PERC", "LOWPASS", "HIPASS",
    "GATE 16", "GATE 8", "GATE PAT", "THROW", "FILL", "PHASER", "FLANGER", "TAPE", "ROLL", "PUMP", "RISER", "VINYL",
    "SCATTER", "BRAKE", "SPIN BK", "HALFTIME", "SWEEP", "SCRATCH", "FREEZE", "REV SWELL", "RING MOD", "RPT 1/8T", "RPT1/16T",
    "FLEX", "SUB OUT", "SPIRAL", "SPLASH", "", "", "", "", "", "", "", "", "", "", "", "TALK", "WAH", "HAT ROLL", "HAT TRIP", "SN ROLL", "FLAM", "DBL KICK",
    [FX_NONE] = ""};
/* every kind of effect its own colour (the same in every theme, so a key is found by its colour as well as its name):
 * repeats cyan, filters green, gates and the pump yellow, the drums' mutes red, the colour effects pink, the transport
 * moves (reverse, stops, scatter) orange, the builds violet */
#define KC_REPEAT RGB(80, 200, 255)
#define KC_FILTER RGB(120, 255, 130)
#define KC_GATE RGB(255, 220, 60)
#define KC_MUTE RGB(255, 96, 96)
#define KC_COLOR RGB(255, 120, 220)
#define KC_MOVE RGB(255, 160, 60)
#define KC_BUILD RGB(190, 140, 255)
#define KC_FLEX RGB(110, 240, 200)
#define REC_RED RGB(255, 52, 52)                /* recording, and nothing else */
static uint16_t fx_color(int fx)
{
    if (fx == FX_FLEX)
        return KC_FLEX;
    switch (fx) {
    case FX_RPT2: case FX_RPT4: case FX_RPT6: case FX_RPT8: case FX_RPT16: case FX_RPT32: case FX_RPT8T: case FX_RPT16T:
    case FX_HATROLL: case FX_HATTRIP: case FX_SNROLL: case FX_FLAM: case FX_DBLKICK: return KC_REPEAT;
    case FX_LP: case FX_HP: case FX_SWEEP: case FX_SUBOUT: return KC_FILTER;
    case FX_GATE16: case FX_GATE8: case FX_GATEX: case FX_PUMP: return KC_GATE;
    case FX_MUTE_KICK: case FX_MUTE_HATS: case FX_MUTE_SNARE: case FX_MUTE_PERC: return KC_MUTE;
    case FX_PHASER: case FX_FLANGER: case FX_TAPE: case FX_VINYL: case FX_RING: case FX_TALK: case FX_WAH: return KC_COLOR;
    case FX_RISER: case FX_ROLL: case FX_FILL: case FX_THROW: case FX_SPIRAL: case FX_SPLASH: case FX_RVSWELL: return KC_BUILD;
    default: return KC_MOVE;
    }
}
static inline uint64_t fxbit(int k) { return KEY_FX[fx_bank][k] == FX_NONE ? 0u : FXB(KEY_FX[fx_bank][k]); }
static inline int key_flex(int k) { return fx_bank == 2 && KEY_FX[2][k] == FX_FLEX ? FLEX_PAT[k] : -1; }   /* the Flex pattern a key plays here, -1: not a Flex key */
static inline uint32_t h32(uint64_t x) { return (uint32_t)(x ^ x >> 32); }   /* a 64-bit mask, for the hashes */

/* GLO held, the keys: every track's mute and solo, latched (en_trk). A code: 0..7 mute a track (EN_TR_*),
 * 8..15 solo it, 16 / 17 mute / solo the four drums together, 18 mutes and solos back, 29 tap tempo; -1 nothing. */
static const int8_t MIXK[NKEYS] = {
    0, 8, 1, 9, 2, 10, -1,                 /* F3 .. B3: kick, hats, snare (the white key mutes, the black key above it solos) */
    3, 11, 4, 12, -1,                      /* C4 .. E4: perc, bass */
    5, 13, 6, 14, 7, 15, -1,               /* F4 .. B4: acid, pad, pluck */
    16, 17, 18, -1, -1, -1, -1, 29};       /* C5 .. G5: the four drums together, every track back; G5 tap tempo */
static const char *const MIX_NAME[8] = {"KICK", "HATS", "SNARE", "PERC", "BASS", "LEAD", "PAD", "PLUCK"};
/* the white keys, in order: the sequencer's steps; the black keys, in order */
static const uint8_t WHITE_KEY[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static const uint8_t BLACK_KEY[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};
#define TAP_MS 250u                    /* an FX key let go within this: latched; held longer: only played */
#define SEQ_HOLD 400u                  /* SEQ held this long: the sequencer */
#define MAP_HOLD 400u                  /* SAVE held this long: the map on the keys */
#define HELP_HOLD 900u
#define KIT_QUIET 3000u                /* anything left unwritten: this long after a change, while stopped */
#define GLOB_QUIET 2000u               /* the theme, Tune, MIDI out: written this long after a change */
#define FACTORY_HOLD 1500u             /* SEL + SAVE held this long on Global: the factory reset asked */
#define FACTORY_ASK 3000u              /* how long the question waits for SAVE to confirm it */

/* ---------------------------------------------------------------- themes --- */
/* six palettes for the screen (Global > Theme; the look is the same in all of them): a ground, its panel and lines, the text, an accent for what is
 * happening now, a primary for the music in three shades (the pad and the chord; the acid; the drone),
 * the drums' colour, and a colour for the sections and freeze. Each layer has a dark tint for shapes at rest. */
typedef struct {
    uint16_t bg, panel, line, dim, text, acc, pad, pad_t, acid, acid_t, bass, bass_t, pulse, pulse_t, frost, pluck;
} theme_t;
static const theme_t THEMES[EN_NTHEME] = {
    /* Crimson: warm black, bone, crimson, lime, pink; ember is for "now" (the playhead, the knob you touched) */
    {RGB(20, 14, 12), RGB(42, 30, 27), RGB(78, 56, 49), RGB(166, 140, 126), RGB(244, 232, 200), RGB(255, 212, 71),
     RGB(242, 230, 196), RGB(86, 78, 62), RGB(182, 242, 60), RGB(60, 80, 22), RGB(224, 52, 79), RGB(84, 22, 32),
     RGB(255, 143, 143), RGB(88, 52, 52), RGB(150, 210, 255), RGB(111, 224, 210)},
    /* Synth (0.14.18): demon synthwave: a night sky, crimson to magenta neon, a banded sun on the horizon behind the sigil. */
    {RGB(12, 3, 24), RGB(28, 6, 32), RGB(69, 18, 63), RGB(154, 95, 134), RGB(255, 233, 242), RGB(255, 225, 74),
     RGB(192, 140, 255), RGB(60, 36, 96), RGB(182, 255, 46), RGB(50, 80, 16), RGB(255, 47, 95), RGB(84, 16, 36),
     RGB(255, 138, 61), RGB(88, 44, 24), RGB(150, 210, 255), RGB(62, 240, 255)},
    /* Acid: black, a 303's yellow-green, hot pink */
    {RGB(12, 13, 10), RGB(30, 34, 24), RGB(52, 60, 40), RGB(140, 152, 118), RGB(236, 242, 222), RGB(255, 60, 160),
     RGB(196, 255, 40), RGB(54, 72, 16), RGB(240, 255, 120), RGB(70, 80, 30), RGB(120, 200, 30), RGB(40, 62, 14),
     RGB(210, 220, 190), RGB(56, 62, 46), RGB(255, 90, 180), RGB(110, 230, 240)},
    /* Ice: deep navy, cyan, a cold pink */
    {RGB(10, 16, 28), RGB(22, 34, 54), RGB(38, 56, 84), RGB(120, 150, 186), RGB(226, 240, 255), RGB(255, 84, 130),
     RGB(0, 200, 255), RGB(10, 56, 84), RGB(120, 228, 255), RGB(26, 70, 96), RGB(40, 130, 230), RGB(16, 44, 82),
     RGB(196, 216, 236), RGB(48, 64, 86), RGB(255, 120, 160), RGB(255, 196, 110)},
    /* Ember: black-brown, red, amber */
    {RGB(20, 12, 10), RGB(40, 24, 20), RGB(70, 40, 34), RGB(170, 130, 116), RGB(250, 232, 220), RGB(255, 176, 32),
     RGB(255, 46, 66), RGB(92, 20, 26), RGB(255, 110, 90), RGB(96, 38, 32), RGB(200, 40, 40), RGB(72, 18, 18),
     RGB(230, 200, 186), RGB(82, 56, 50), RGB(255, 200, 80), RGB(110, 220, 200)},
    /* Phosphor: a green screen's black, its green, a brighter green */
    {RGB(6, 14, 8), RGB(14, 32, 18), RGB(26, 58, 32), RGB(80, 160, 96), RGB(170, 255, 190), RGB(220, 255, 120),
     RGB(60, 255, 120), RGB(14, 70, 30), RGB(150, 255, 170), RGB(24, 76, 40), RGB(30, 190, 90), RGB(10, 56, 26),
     RGB(120, 220, 140), RGB(20, 52, 28), RGB(240, 255, 140), RGB(200, 240, 150)},
};
static const theme_t *th = &THEMES[0];
#define K_BG (th->bg)
#define K_PANEL (th->panel)
#define K_LINE (th->line)
#define K_DIM (th->dim)
#define K_TEXT (th->text)
#define K_ACC (th->acc)
#define K_PAD (th->pad)
#define K_PAD_T (th->pad_t)
#define K_ACID (th->acid)
#define K_ACID_T (th->acid_t)
#define K_BASS (th->bass)
#define K_BASS_T (th->bass_t)
#define K_PULSE (th->pulse)
#define K_PULSE_T (th->pulse_t)
#define K_FROST (th->frost)

uint32_t ui_splash_ms = 3200u;           /* the boot cards: RedtailWorks, then HYP-1 (the host's tests set 0) */

#define NWK 53                           /* the knobs FLIP and CHANGE move (W_KNOB) */
#define NWQ 15                           /* the sequence settings FLIP and CHANGE pick (W_SEQ) */
static struct {
    uint8_t view, last_dial;
    uint8_t home_v;                      /* the home screen last on (V_TEMPO, Play; V_PERF, Perform): HOME out of the FX menu and the settings goes back to it */
    uint32_t btn, keys, btn_used;
    uint32_t enc_t[NE];
    uint8_t enc_run[NE];               /* detents in the current quick run, per knob (accel) */
    uint32_t down_t[NB];               /* when each button went down */
    uint32_t turn_t;                   /* the last knob turn */
    uint8_t help;                      /* a button's card is up: the button + 1 */
    uint8_t save_held;                 /* SAVE held long enough (or with a key): the map, and no step of the ring on letting go */
    uint8_t save_map, save_q;          /* SAVE held: the map on the keys; the section queued by tapping (ring place + 1) until its bar comes */
    uint8_t dj_hold;                   /* HOLD: the auto-DJ stays in this section (its ring place + 1) until the player moves on */
    uint32_t save_bar, sp_until;       /* the bar the section was queued in; the special's end (ms) */
    uint8_t sec_ask;                   /* a section the UI asked the engine for (EN_CMD_* + 1) until its bar comes: the engine takes it a block later */
    uint32_t sec_ask_bar;              /* the bar it was asked in */
    uint64_t sp_mask;                  /* the special playing (SAVE + a black key): its effect, held until sp_until */
    uint8_t seq_held;                  /* SEQ held long enough: the sequencer opened this hold */
    uint8_t fx_menu;                   /* the FX menu is on: the keys are effects, the knobs the FX knobs */
    int8_t fxk[4];                     /* the FX knobs' values (filter -50..50, crush, throw, wash): not stored */
    uint8_t grp_last[8];               /* the page last on in each button's group (a button from elsewhere returns there) */
    uint8_t fx_page;                   /* with the FX menu on: 0 the keys, 1.. an effect's edit page (FXP) */
    uint8_t fxs[EN_NFXS];              /* the effects' settings (en_fxs), mirrored; stored (settings_save) */
    uint8_t gx_preset, gx_tgt, pm_tgt; /* the gate: its pattern's name (NGXP - 1: the keys' own); its targets; the pump's */
    uint16_t gx_pat;                   /* the gate's pattern: bit s, step s open */
    uint8_t trk_m, trk_s;              /* the tracks muted and soloed (GLO held, the keys): a bit a track, not stored */
    uint32_t tap_t[4];                 /* tap tempo: the last taps */
    uint8_t tap_n;
    uint8_t dj_on, dj_len, dj_piece;   /* the auto-DJ: on; its groove length (8 .. 128 bars, DJ_LEN); Pieces: 0 off, else dj_rounds + 1 */
    uint8_t dj_shape;                  /* SHAPE (0..100): how big the arc, the odds of how a groove ends and its breakdown's length */
    /* the change routine behind FLIP and CHANGE (wander_fire): its settings for the change it is making, and what it has put on the piece */
    uint8_t w_amt;                     /* how much (subtle, medium, wild) */
    uint8_t w_kits, w_voices, w_knobs, w_layers;   /* and what it may change: the drum kits, the sounds, the knobs, the layers */
    uint8_t ch_snd, ch_drum, ch_parts, ch_fx;   /* the CHANGE page: sounds; drums (off, patterns, + rolls); parts sitting out; effects */
    uint8_t ch_sec, ch_part;           /* the section and part last bar: a turn is where either changes */
    uint8_t w_mute, w_prev;            /* the layers it sits out (a MIX bit each); the categories seen last frame (w_cat) */
    uint16_t w_n;                      /* bars since the last change */
    uint32_t w_rng, w_t;               /* its dice; the glide's clock */
    uint8_t w_dice;                    /* FLIP or CHANGE has put something on the piece: it stays until another piece */
    uint8_t lines_moved;               /* FLIP or CHANGE wrote a lead or pluck line, a chord walk or bass figures since the load or SAVE */
    int8_t w_off[NWK], w_tgt[NWK];     /* each wandering knob: the offset now, and where it is going (W_KNOB) */
    uint64_t w_fast, w_down;           /* each wandering knob: FLIP sent it (it glides two steps a tick); CHANGE drifts it down (else up) */
    int16_t w_ovr[8];                  /* each wandering sound: the one playing instead of the piece's (-1: the piece's own) (W_SND) */
    int16_t w_seq[NWQ];                /* the sequence settings playing instead of the piece's (-1: its own) (W_SEQ) */
    int16_t ch_seqv[NWQ];              /* the ones CHANGE set for this part only (ch_seqm): what was there before */
    uint16_t ch_seqm;
    uint8_t ch_now;                    /* CHANGE is making its changes (not FLIP) */
    uint16_t own_pats[EN_NPAT][EN_NLANE];   /* the piece's own drums, kept at the first lend (own_ok) so a lend can bring them back */
    uint8_t own_ok;
    uint8_t flip_taps;                 /* FLIPs pooled for the next bar */
    uint8_t key_set, key_on, sec_last; /* the drop's key change (0 same, 1 +2, 2 +3, 3 +5, 4 +7); it is on; the section last seen */
    uint8_t mix;                       /* the MIX fader (K_MIX): 0 the tonal parts alone .. 50 the full mix .. 100 the drums alone (en_mix) */
    uint8_t eu_n[EN_NLANE], eu_r[EN_NLANE];   /* the sequencer's Euclid tricks: each lane's hits and rotation, as last set */
    uint8_t flex_last;                 /* the Flex Beat pad pressed last (0..14) */
    uint8_t flex_lock;                 /* the Flex pattern that is latched (with the one FX_FLEX bit in fx_lock) */
    uint8_t flex_cur;                  /* the pattern the engine was last told to play (en_flex_select) */
    uint8_t saver, lights, saver_on;   /* the STAGE page: the screensaver (off, 1, 3, 10 minutes), the key lights (off, show); it is on */
    uint8_t usb_fixed;                           /* the USB page: 1, the USB audio at a fixed level, not the master knob's */
    uint8_t fm_dy;                               /* the Settings page's Voices: 1, the DY set stands in for the DX voices (kept in set_t.usb's bit 1) */
    uint8_t adv;                                 /* Advanced: the pages and screens most people never need are shown (set_t.flags's bit 5) */
    uint32_t saver_t;
    uint8_t vox_dirty;                 /* the player's DX7 voices changed: written when you leave them alone a moment (voices_save) */
    uint8_t set_dirty;                 /* the effects' / performing settings changed: written when you leave them alone a moment */
    uint32_t fx_open_t;                /* when the FX menu was opened (a second tap soon after goes to the settings) */
    uint8_t fx_lastpg;                 /* the edit page of the effect key pressed last */
    uint8_t mix_trk;                   /* the mixer page's layer: pad, drone, acid, pluck, drums (0..4) */
    uint8_t gr_all;                    /* the groove page's all-lanes density, as last set */
    int8_t pat_key;                    /* a pattern key (SEL + white 1-6) held: a tap keeps the pattern, a hold plays it only while down */
    uint8_t pat_rev, pat_held, pat_up; /* the pattern to go back to (+1), the one held, and the key let go after a hold */
    uint32_t pat_t;
    uint8_t jam_voice, jam_mode, jam_oct;   /* the keys: the KEYS part (JV_*), the keys' mode (scale; chords, harp unused), the octave (0..4: -2..+2) */
    uint8_t jam_n[NKEYS], jam_vc[NKEYS], jam_note[NKEYS][4];   /* what each key is sounding, to let go */
    uint8_t jam_hold;                  /* the arp's Hold (keys let go ring on until the next ones) */
    uint8_t jst_arm;                             /* live record's count-in: recording starts at the next bar line */
    uint8_t jst_line, jst_rec, jst_s, jst_pos;   /* REC: the line (0 pluck, 1 acid), recording, the step written last, the playhead last seen */
    uint32_t jst_pt, jst_dt;             /* when the playhead moved last, and how long a sixteenth takes (ms) */
    uint8_t rec_keys, rec_fresh, rec_parts;   /* REC records the keys (not the dots page's line); the parts (JV_* bits) whose line empties when the take starts, and those it writes into */
    uint8_t blank_wiped;                         /* the parts (JV_* bits) cleared with the composer off: the composer's again when it comes on */
    uint8_t rec_hint;                    /* REC held: the hold is counting to a clear */
    uint32_t rec_tap_t;                  /* the last REC tap (a second one soon after clears every part) */
    uint16_t take_ac, take_dr[EN_NLANE];   /* the steps this take wrote: the lead's, each drum lane's */
    uint32_t take_cm[2];                 /* (the pluck's, its 64 slots) */
    uint16_t take_bl;                    /* (the bass line's) */
    uint8_t take_pr;                     /* the progression's bars this take set */
    uint8_t hd_key, hd_part, hd_note;    /* the held key a take is writing (its index + 1; 0 none), its part and its note */
    uint8_t hd_s, hd_at, hd_acc;         /* the step it went down on, the last step it holds, its accent (the lead's) */
    uint16_t roll_own[EN_NPAT][EN_NLANE];   /* the drum slots' rolling window: a refilled slot's own pattern, as loaded or last saved */
    uint8_t rolled;                      /* the slots refilled (bits; bit 0: pattern 1's top rolled) */
    uint8_t roll_fresh;                  /* pattern 1 as loaded, its first groove not begun: the auto-DJ's next round keeps it */
    uint8_t roll_due;                    /* a round begun: pattern 1's top rolls on its groove's first bar */
    uint32_t roll_n;                     /* the refills so far this piece (the stream's count) */
    uint8_t arp_snd, arp_dk, arp_lv, arp_tn, arp_mode, arp_rate, arp_range, arp_gate, arp_swing, arp_ratch, arp_rest, arp_jump;   /* the arp (pattern; rate; range -1; gate; swing; ratchet -1; rests; octave jumps) */
    uint8_t ap_n, ap_note[8], ap_on_n, ap_on[4], ap_cur_n, ap_cur[4], ap_vc, ap_pos, ap_pend;   /* the arp's notes (as played), what sounds now, the step's notes */
    int32_t ap_tick, ap_base;
    uint32_t ap_t0, ap_bar_ms, ap_bar_seen, ap_rng;
    uint8_t lt_n, lt_note[8], lt_vc[8];   /* Hold: the notes ringing on */
    uint8_t jv_tr[32], jv_w;              /* the keys' trail: the last 32 notes played (the pitch), by hand or by the arp */
    uint8_t dv_n, dv_lane[8], dv_step[8], dv_orig[8];   /* CHANGE's drum rolls: the steps marked this part (put back at the next turn) */
    uint8_t far;                                 /* the climb mark: how far the piece is from the one stored, 0 (the same) .. 5 (climb_tick) */
    uint32_t dv_rng;
    uint8_t af_last;                   /* CHANGE's effect on a turn: the last one, its mask, the bar it ends */
    uint64_t af_mask;
    uint32_t af_end;
    uint64_t fx_hand;                  /* the effects the player holds (keys down, a SAVE special): CHANGE's effect gives way to them */
    uint16_t bk_held;                  /* the black keys holding effects (HOME_FX), a bit a key */
    uint8_t bk_named;                  /* the black key the header names while any is held: the latest pressed of those held */
    uint8_t mood;                      /* the mood macro, 0 (chill) .. 100 (peak); 50 leaves the piece as it is */
    uint8_t dj_phase;                  /* groove 0, breakdown 1, build 2 */
    uint8_t fill_q;                    /* the drum fill asked for the next bar line (FILL_NAME's kind + 1), FILL_NOW added while it plays */
    uint8_t dj_rounds, dj_ramp, intro; /* the SET page: Pieces' length (0 SHORT, 1 MID, 2 LONG), the tempo's climb over a piece, the intro (kept in set_t.usb's bits 3 ..) */
    uint8_t dj_nr;                     /* the rounds this piece gets (rolled from dj_rounds when it comes in) */
    uint8_t dj_round;                  /* the round the piece is in (from 0) */
    int8_t dj_toff;                    /* the ramp: BPM on the piece's tempo now (never stored) */
    int8_t dj_gstep, dj_shoff, dj_eoff;   /* the arc (dj_arc): this round's groove a step from the player's, SHAPE and CHANGE's amount moved */
    uint16_t dj_order;                 /* the pieces played since the round of pieces began (bit i: piece i) */
    uint8_t dj_walk;                   /* the root walk (Key: WALK): semitones on the piece's root */
    uint16_t dj_n;                     /* bars in the phase */
    uint8_t dj_way, dj_blen;           /* how this groove ends (DJ_WAY_*), and its breakdown's bars */
    uint8_t dj_parts;                  /* the phrases of this groove that open in its next part (bit p: its bar 8p) */
    uint8_t dj_fk;                     /* the fill planned for this groove's last bar (FILL_NAME's kind + 1), so the plan can name it */
    uint64_t fx_mask;                  /* the effects held (and locked), as last sent */
    uint64_t fx_lock;                  /* the effects latched on */
    uint32_t lock_keys;                /* keys that turned a latched effect off: not played while they're held */
    uint32_t fx_tap;                   /* FX keys down that may yet be a tap (a latch) */
    uint32_t fx_down_t[NKEYS];
    uint8_t lane;                      /* the sequencer's lane (OCT- / OCT+) */
    uint8_t stp;                       /* the Steps page's step (a white key) */
    uint8_t astp;                      /* the Acid steps page's step (a white key) */
    uint8_t pstp;                      /* the Pluck steps page's */
    uint8_t as_off[16], as_oct[16];    /* its working copy of the line while it is edited (the engine takes the edits a chunk later) */
    uint16_t as_gate, as_acc, as_slide;
    uint32_t as_t;                     /* when it was last edited */
    uint8_t save_global;               /* SAVE went down on Global: the piece is stored when it comes up */
    uint8_t store_wait;                /* a store while playing: the music fading out to write it (store_tick) */
    uint8_t store_kind;                /* and what: 0 the piece's, 1 the settings, 2 the globals (quiet_write) */
    uint32_t store_t;
    char store_msg[12];
    uint8_t factory_done;              /* SEL + SAVE held on Global: the factory reset asked (no store on letting go) */
    uint8_t save_fact;                 /* SAVE went down on Global with SEL held: a store, or held on, the factory reset asked */
    uint32_t fact_ask_until;           /* the factory reset asked: SAVE before this confirms it; anything else, or the time, drops it */
    uint32_t shift_keys;               /* keys pressed while SEL (shift) was held: not notes, not effects */
    uint8_t piece_q;                   /* a piece chosen by hand while playing: its number + 1 */
    uint8_t genre_q;                   /* a style chosen while playing (STYLE, GLO + PRESETS): its number + 1 */
    uint32_t piece_t, genre_t;         /* when the choice was last turned: it locks after SEL_REST_MS of rest */
    uint32_t piece_at, genre_at;       /* the bar a locked choice comes in on (sel_land_bar); 0 while it is not locked */
    uint8_t shift_hint;                /* SEL held alone: its hint shown this hold */
    uint8_t scm, scm_pg;               /* 1.0.5: the shortcut menu (SEL tapped, or held and let go): open until SEL, HOME or any button; SELECT turns its pages */
    uint8_t splash, theme;             /* the boot cards are up (2: the HYP-1 card); the theme drawn */
    uint32_t boot_t, act_t;
    char msg[2][24];
    uint32_t msg_until;
    int8_t touched;                    /* the knob turned last (0..3), shown bright for a moment */
    uint32_t touch_until;
    uint32_t frame;
    uint32_t sig[3];                   /* what each band shows: redrawn when it changes */
} ui;

static void say(const char *a, const char *b)
{
    uint32_t i;
    for (i = 0; i < 23u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1300u;
}
void ui_say(const char *a, const char *b) { say(a, b); }

static void itoa_u(uint32_t v, char *b)
{
    char t[12];
    int n = 0;
    do {
        t[n++] = (char)('0' + v % 10u);
        v /= 10u;
    } while (v);
    while (n)
        *b++ = t[--n];
    *b = 0;
}

int ui_dirty(void) { return project_pending(); }
int ui_dj_on(void) { return ui.dj_on; }


static int pool_count(uint32_t p)
{
    int n = 0, i;
    for (i = 0; i < 12; i++)
        n += (int)(p >> i & 1u);
    return n;
}
static const uint8_t KEY_SH[6] = {0, 2, 3, 5, 7, 0};   /* the drop's key change: semitones up (WALK: none) */
#define KEY_WALK 5
static int sound_root(void)                     /* the root that sounds: the piece's, or while the drop's key change is on, moved up (the keys, the ring and JAM follow it) */
{
    return (proj.par[P_ROOT] + ui.dj_walk + (ui.key_on ? KEY_SH[ui.key_set % 6] : 0)) % 12;
}
static uint32_t pool_abs(void)                 /* the pool as absolute pitch classes */
{
    uint32_t p = proj.pool, r = (uint32_t)sound_root();
    return ((p << r) | (p >> (12u - r))) & 0xFFFu;
}
static const char *mode_name(void)
{
    return proj.pool == EN_MODE_POOL[proj.par[P_MODE]] ? EN_MODE_NAME[proj.par[P_MODE]] : "Custom";
}

/* GLO held (not with SEL): the keys mute and solo the tracks. Shown from a short hold, or at once on a key. */
static int mix_show(void)
{
    return (ui.btn >> B_GLO & 1u) && !(ui.btn >> B_SEL & 1u) &&
           ((ui.btn_used >> B_GLO & 1u) || plat_ms() - ui.down_t[B_GLO] >= 400u);
}
static int mix_state(int k)
{
    int c = MIXK[k];
    if (c < 0)
        return 0;
    if (c < 8)
        return ui.trk_m >> c & 1u;
    if (c < 16)
        return ui.trk_s >> (c - 8) & 1u;
    return c == 16 ? (ui.trk_m & 15u) == 15u : c == 17 ? (ui.trk_s & 15u) == 15u : 0;
}
static void knob_set(int k, int v);
static void trk_send(void);
static void wander_release(int p);
static void wander_send(int p);
static void wander_state_clear(int mask);
static int knob_get(int k);
static void knob_range(int k, int *lo, int *hi);
static void set_mode(int m);
static void knob_text(int k, char *b);
static int mixing(void);
static int style_ahead(void);
static int mx_flip(void);
static void genre_fx(int g);
static void tap_tempo(void)                    /* four taps or so: the tempo from their average */
{
    const uint32_t now = plat_ms();
    if (ui.tap_n && now - ui.tap_t[(ui.tap_n - 1) & 3u] > 2000u)
        ui.tap_n = 0;                          /* too long since the last: a new count */
    ui.tap_t[ui.tap_n & 3u] = now;
    ui.tap_n++;
    if (ui.tap_n >= 2) {
        const int n = ui.tap_n < 4 ? ui.tap_n : 4;
        const uint32_t last = ui.tap_t[(ui.tap_n - 1) & 3u], first = ui.tap_t[(ui.tap_n - n) & 3u];
        const uint32_t bpm = (60000u * (uint32_t)(n - 1) + (last - first) / 2u) / (last - first);
        char t[12];
        knob_set(P_TEMPO, (int)bpm);
        itoa_u((uint32_t)proj.par[P_TEMPO], t);
        say("TEMPO", t);
    } else {
        say("TAP TEMPO", "TAP AGAIN");
    }
}
static const uint8_t DJ_LEN[5] = {8, 16, 32, 64, 128};
static int dj_g(void)                          /* this round's groove: the player's length, or a step shorter or longer (dj_arc) */
{
    const int k = (int)(ui.dj_len % 5u) + ui.dj_gstep;
    return DJ_LEN[k < 0 ? 0 : k > 4 ? 4 : k];
}
#define DJ_G() (dj_g())
static int dj_shape_now(void)                  /* this round's SHAPE: the player's, moved by dj_arc */
{
    const int v = ui.dj_shape + ui.dj_shoff;
    return v < 0 ? -v : v > 100 ? 200 - v : v;
}
enum { DJ_WAY_FULL, DJ_WAY_SHORT, DJ_WAY_BUILD, DJ_WAY_ON };   /* how a groove ends: see dj_choose */
static int dj_break_len(int g)
{
    const int b = 4 + (g - 4) * dj_shape_now() / 100;   /* SHAPE 0: four bars, 50: about half the groove, 100: as long */
    return b < 4 ? 4 : b & ~1;
}
static int dj_break_bars(void)                 /* this breakdown's bars: the way chosen, else the usual */
{
    return ui.dj_blen ? ui.dj_blen : dj_break_len(DJ_G());
}
static int dj_groove_end(int g)                /* the groove's bars: a short cut keeps its length and ends the groove early, so the drop after it is a phrase's
                                                * first bar */
{
    const int cut = ui.dj_way == DJ_WAY_SHORT ? ui.dj_blen : ui.dj_way == DJ_WAY_BUILD ? ui.dj_blen + en_build_bars() : 0;
    return g - cut % 4;
}
static int dj_full_bars(int blen, int pb)      /* a full breakdown begun on phrase bar pb: as long as puts the drop on a phrase's first bar (its build's
                                                * bars after it) */
{
    return blen + (4 - (pb + blen + en_build_bars()) % 4) % 4;
}
static void dj_roll_rounds(void);
static void dj_switch(int on)                  /* the auto-DJ on or off (GLO + F5, the Play screen's third knob), its count from the start */
{
    ui.dj_on = (uint8_t)on;
    dj_roll_rounds();
    ui.dj_hold = 0;
    ui.dj_phase = 0;
    ui.dj_n = 0;
    ui.dj_round = 0;
    ui.dj_way = DJ_WAY_FULL;
    ui.dj_blen = 0;
    ui.dj_parts = 0;
    ui.dj_fk = 0;
    ui.dj_gstep = ui.dj_shoff = ui.dj_eoff = 0;   /* (the arc starts at the player's settings) */
    ui.dj_order = 0;
    ui.roll_due = 0;
    if (ui.dj_toff) {                          /* (the ramp's tempo off) */
        ui.dj_toff = 0;
        wander_send(P_TEMPO);
    }
    if (ui.dj_walk) {                          /* (the root walk's key back to the piece's) */
        ui.dj_walk = 0;
        en_set(P_ROOT, proj.par[P_ROOT]);
    }
    ui.set_dirty = 1;                          /* on or off is kept (settings_save) */
    ui.sig[0] = ui.sig[1] = ui.sig[2] = 0;       /* every band drawn again: the frame comes or goes */
    say("AUTO-DJ", on ? "ON" : "OFF");
}
static void mix_key(int k)
{
    int c = MIXK[k];
    uint8_t *m = &ui.trk_m, *s = &ui.trk_s;
    if (c < 0)
        return;
    if (c < 8) {
        *m ^= (uint8_t)(1u << c);
        say(*m >> c & 1u ? "MUTE" : "UNMUTE", MIX_NAME[c]);
    } else if (c < 16) {
        *s ^= (uint8_t)(1u << (c - 8));
        say(*s >> (c - 8) & 1u ? "SOLO" : "UNSOLO", MIX_NAME[c - 8]);
    } else if (c == 16 || c == 17) {          /* the four drums together: all on, or (all on already) all off */
        uint8_t *x = c == 16 ? m : s;
        *x = (*x & 15u) == 15u ? (uint8_t)(*x & ~15u) : (uint8_t)(*x | 15u);
        say(c == 16 ? ((*x & 15u) ? "MUTE" : "UNMUTE") : ((*x & 15u) ? "SOLO" : "UNSOLO"), "ALL DRUMS");
    } else if (c == 18) {
        *m = *s = 0;
        say("ALL TRACKS", "BACK");
    } else if (c == 29) {
        tap_tempo();
    }
    trk_send();
}

/* the MOOD macro (the PERFORM screen, the ALGORITHM dial): 0 chill .. 100 peak, 50 leaves the piece as it is. Each setting listed
 * moves by its share of the distance from 50: the engine is given the moved value; the piece (proj.par) and the screens keep their
 * own. SAVE stores the moved values as the piece's and sets the mood back to 50. A setting turned by hand while the mood is off 50
 * is moved the same way. */
static const struct {
    uint8_t p;
    int8_t d;                                  /* the change at 0 (minus this) and at 100 (plus this) */
} MOOD[] = {{P_AC_DENS, 30}, {P_AC_CUT, 25}, {P_LANE_LVL(3), 25}, {P_LANE_LVL(4), 20}, {P_LANE_LVL(5), 25}, {P_BRIGHT, 20},
            {P_CM_DENS, 25}, {P_CM_LVL, 20}, {P_CM_DEC, -15}, {P_DR_CUT, 20},  {P_DRIVE, 20},  {P_REVERB, -15},     {P_ECHO, -10},        {P_EVOLVE, 20},       {P_PULSE, 10}};
#define NMOOD (int)(sizeof MOOD / sizeof MOOD[0])
/* -------------------------------------------------- THE CHANGE ROUTINE --- */
/* What FLIP and CHANGE do to the music (DARK-1's Wander, without its own timer): swap a drum's kit or a part's sound; send some
 * knobs gliding to new places; sit a few layers out. Nothing it does touches the stored piece: its sounds and knob offsets sit
 * on top of the piece, like Mood, and a new piece starts clean (SAVE makes them the piece's own). The player's own mutes stay. */
#define WK_TEMPO (NWK - 1)                     /* the last: the tempo, kept the player's (FLIP and CHANGE leave it; the auto-DJ's ramp rides on it) */
#define NWR WK_TEMPO                           /* the knobs that roam their style's ranges (en_roam) */
#define NWS 8
static const uint16_t W_KNOB[NWK] = {P_BRIGHT, P_DETUNE, P_PE_ATK, P_PE_HOLD, P_PE_REL, P_PL_DEPTH, P_PL_RATE, P_MOTION,   /* the pad */
                                     P_DR_CUT, P_DR_RES, P_DE_DEC, P_BL_LEN, P_BL_MOVE, P_BL_GLIDE,                      /* the bass */
                                     P_AC_CUT, P_AC_DENS, P_AC_RES, P_AC_ENV, P_AC_DEC, P_AC_SLIDE,                      /* the lead */
                                     P_CM_DENS, P_CM_DEC, P_CM_VU, P_CM_MOTIF, P_CM_LEAP,                                /* the pluck */
                                     P_DRIVE, P_LK_KICK, P_LK_SNARE, P_LK_HAT, P_SWING, P_GHOST, P_HUMAN,                /* the drums and their feel */
                                     P_DENS, P_DENS1, P_DENS2, P_DENS3, P_DENS4, P_DENS5,                                /* the lanes the style lets move (DK_LANE_ROAM) */
                                     P_REVERB, P_ECHO, P_SIZE, P_SEND, P_SEND1, P_SEND2, P_SEND3, P_SEND4,               /* the space */
                                     P_PAN, P_PAN1, P_PAN2, P_PAN3, P_PAN4,
                                     P_DR_GEN,                                                                           /* the drum slots' generated share */
                                     P_TEMPO};
_Static_assert(sizeof ui.w_off == NWK && sizeof ui.w_tgt == NWK && NWK <= 64, "an offset for every wandering knob");
static const uint16_t W_SND[NWS] = {P_KIT_KICK, P_KIT_SNARE, P_KIT_HAT, P_KIT_PERC, P_PADTONE, P_DR_INST, P_AC_WAVE, P_CM_SND};
enum { WQ_BASS, WQ_PLUCK, WQ_PATTERN, WQ_ANSWER, WQ_AC_LEN, WQ_LSRC, WQ_COND = WQ_LSRC + EN_NLANE, WQ_ETIME = WQ_COND + 2, WQ_RV_TYPE };   /* (the conditions: the open hat's and the perc's) */
static const uint16_t W_SEQ[NWQ] = {P_BL_MODE, P_CM_STYLE, P_PATTERN, P_AC_RESP, P_AC_LEN, P_LSRC, P_LSRC1, P_LSRC2, P_LSRC3, P_LSRC4, P_LSRC5, P_COND4, P_COND5,
                                    P_ETIME, P_RV_TYPE};
_Static_assert(WQ_RV_TYPE + 1 == NWQ, "a sequence setting for each slot");
/* FLIP and CHANGE take a part's sound from the style's pool (en_sound_pool), never the one playing; the piece's own counts as going
 * home. A rare sound (Clang, Shiver: old school, not overused) is taken one time in three it comes up. The Sound knobs still reach
 * every sound. */
static int pool_size(int p)                      /* the style's pool for sound parameter p: 0 when the part has none */
{
    int n = 0;
    while (en_sound_pool(p, proj.genre, n) >= 0) /* (-1 past the pool's end) */
        n++;
    return n;
}
static int sound_from_pool(int p, int cur, uint32_t r)
{
    const int n = pool_size(p);
    int k, v, rare;
    for (k = 0; k < n; k++) {
        v = en_sound_pool(p, proj.genre, (int)((r + (uint32_t)k) % (uint32_t)n));
        rare = v & EN_POOL_RARE;
        v &= ~EN_POOL_RARE;
        if (v == cur || (rare && (r >> 12) % 3u))
            continue;
        return v == proj.par[p] ? -1 : v;
    }
    return -1;
}
/* The tree of seeds, the UI's part (amb.h). With a root, the UI's streams start from it and every climb reseeds what it touches
 * from the climb stream. Root 0 is DUBPLATE without a root: the streams at their constants, the climbs on the clock.
 * Two roots: the session's (this power-on's, with the core) feeds every climb; the streams' root is the playing piece's pressing
 * (THE PRESSING, below). So a saved piece replays its own streams, and every climb after its load is still new. */
static uint64_t sess_root, seed_root;
static uint32_t stir, climbs;                    /* each control event's tick folded in; the climbs since the root was set */
#define DJ_SEED 0x9E3779B9u
static uint32_t dj_rng = DJ_SEED;                /* the auto-DJ's dice */
void ui_root(uint64_t root)
{
    sess_root = seed_root = root;
    stir = climbs = 0;
    dj_rng = root ? (uint32_t)en_mix64(root, EN_SD_DJ) | 1u : DJ_SEED;
    ui.w_rng = ui.ap_rng = 0;                    /* (each starts from the root at its first draw) */
    en_root(root);
    project_press(root);                         /* (the power-on piece, unless it is saved: the session's pressing) */
}
static void stir_in(void)                        /* a control event: its exact tick into the stir */
{
    stir = (stir ^ plat_ticks()) * 2654435761u;
    stir ^= stir >> 15;
}
static uint32_t root_seed(uint32_t label, uint32_t clock)   /* a UI stream's start: from the root and its label; root 0: from the clock */
{
    return seed_root ? (uint32_t)en_mix64(seed_root, label) | 1u : clock;
}
static uint64_t climb64(uint32_t label)          /* a climb: the session's root, the stir, the climbs so far, the lane it reseeds; counts one */
{
    const uint64_t c = en_mix64(en_mix64(en_mix64(sess_root, stir), climbs++), label);
    return c ? c : 1u;
}
static uint32_t climb(uint32_t label) { return (uint32_t)climb64(label) | 1u; }
static void climb_engine(uint32_t label, int clock)   /* a climb into the engine's shared stream; root 0: the clock's low 16 bits
                                                       * where the clock stirred it (clock 1), nothing where it did not */
{
    if (sess_root)
        en_seed(climb(label));
    else if (clock)
        en_seed(plat_ms() & 0xFFFFu);
}
/* THE PRESSING: the streams' root a piece's material came from, kept with the piece when it is saved (project.c). A saved piece
 * taken up reseeds every stream from its pressing, and the engine counts the time hashes' bars from there, so from its load it
 * plays its own fills, ghosts and variations again. A piece not saved, and a regrow, is a climb: a new pressing, every stream
 * reseeded from it, which a save then keeps. A piece saved before pressings were kept gets one from the session's root and its
 * place, the same at every load until the power goes. Root 0: no pressings, the climbs as they were. */
static void press(uint64_t p)
{
    seed_root = p;
    ui.w_rng = ui.ap_rng = 0;
    en_root(p);
    project_press(p);
}
static uint64_t saved_pressing(void)             /* the playing piece's own pressing (0: not saved) */
{
    uint64_t p;
    if (!project_saved(proj.piece))
        return 0;
    p = project_saved_pressing(proj.piece);
    if (!p)
        p = en_mix64(sess_root, (uint64_t)EN_SD_PRESS << 8 | (uint64_t)proj.genre << 4 | proj.piece);
    return p ? p : 1u;
}
static void piece_press(uint32_t label, int clock)   /* a piece taken up (EN_SD_PIECE) or regrown; clock: as climb_engine's */
{
    uint64_t p;
    if (!sess_root) {
        climb_engine(label, clock);
        return;
    }
    p = label == EN_SD_PIECE ? saved_pressing() : 0;
    press(p ? p : climb64(label));
}
void ui_press_start(void)                        /* power-on, after ui_root: the start piece's own pressing, if it is saved */
{
    const uint64_t p = sess_root ? saved_pressing() : 0;
    if (p)
        press(p);
}
static void play_seed(void)                      /* PLAY: no climb; with a root the piece plays from its pressing again, as a record from
                                                  * the top, whatever its streams drew while stopped (the press is in the stir) */
{
    if (!sess_root)
        en_seed(plat_ms() & 0xFFFFu);
    else
        press(seed_root);
}
static int32_t enc_read(int role)               /* an encoder's detents; a turn stirs */
{
    const int32_t d = plat_enc(role);
    if (d)
        stir_in();
    return d;
}

static const uint8_t W_PCT[3] = {15, 30, 60};          /* how far a knob moves at a time, in percent of its range (subtle, medium, wild) */
static uint32_t w_rnd(void)
{
    uint32_t x = ui.w_rng ? ui.w_rng : 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    ui.w_rng = x;
    return x;
}
static int composer_off(void) { return proj.par[P_BLANK] != 0; }   /* SETTINGS' Composer off: every part empty until the player records into it */
static int w_cat(void)                           /* the categories on, as bits: 1 kits, 2 sounds, 4 knobs, 8 layers (none sit out with the composer off) */
{
    return (ui.w_kits ? 1 : 0) | (ui.w_voices ? 2 : 0) | (ui.w_knobs ? 4 : 0) | (ui.w_layers && !composer_off() ? 8 : 0);
}
/* Each knob roams its style's range (en_roam; the tempo its band), widened to the piece's own value: a move is a step from where the
 * knob is, and a step past an end bounces back in, so a value travels without settling at an end, and SAVE (which makes the value the
 * piece's) never walks it out of the style. */
static int w_range(int i, int base, int *lo, int *hi)   /* knob i's range for a piece's value base: 0 when the knob stays put in this style */
{
    if (!en_roam(proj.genre, W_KNOB[i], lo, hi))
        return 0;
    if (base < *lo)
        *lo = base;
    if (base > *hi)
        *hi = base;
    return 1;
}
static int w_bounce(int v, int lo, int hi)
{
    if (hi <= lo)
        return lo;
    while (v < lo || v > hi)
        v = v < lo ? 2 * lo - v : 2 * hi - v;
    return v;
}
static int w_knob_val(int i, int base)           /* knob i's value now: the piece's, with FLIP's and CHANGE's offset, inside its range */
{
    const en_param_t *pi = en_param_info(W_KNOB[i]);
    int lo, hi, v = base + ui.w_off[i];
    if (w_range(i, base, &lo, &hi))
        v = w_bounce(v, lo, hi);
    return v < pi->lo ? pi->lo : v > pi->hi ? pi->hi : v;
}
/* knob i sets off for a new place (it glides there: wander_tick): up to span either way from where it is now; one time in home (0:
 * never) back to the piece's own value instead */
static void w_move(int i, int span, int home)
{
    const int base = proj.par[W_KNOB[i]];
    int lo, hi;
    if (!w_range(i, base, &lo, &hi))
        return;
    if (span < 1)
        span = 1;
    if (home && (int)(w_rnd() >> 8) % home == 0)
        ui.w_tgt[i] = 0;
    else
        ui.w_tgt[i] = (int8_t)(w_bounce(base + ui.w_off[i] + (int)(w_rnd() >> 8) % (2 * span + 1) - span, lo, hi) - base);
}
static int w_part_of(int p)                      /* the part a sound or knob shapes (EN_TR_*), -1 for the shared ones */
{
    switch (p) {
    case P_KIT_KICK: return EN_TR_KICK;
    case P_KIT_SNARE: return EN_TR_SNARE;
    case P_KIT_HAT: return EN_TR_HATS;
    case P_KIT_PERC: return EN_TR_PERC;
    case P_PADTONE: case P_BRIGHT: case P_DETUNE: case P_PE_ATK: case P_PE_HOLD: case P_PE_REL: case P_PL_DEPTH: case P_PL_RATE: case P_MOTION:
        return EN_TR_PAD;
    case P_DR_INST: case P_DR_CUT: case P_DR_RES: case P_DE_DEC: case P_BL_LEN: case P_BL_MOVE: case P_BL_GLIDE: return EN_TR_DRONE;
    case P_AC_WAVE: case P_AC_CUT: case P_AC_DENS: case P_AC_RES: case P_AC_ENV: case P_AC_DEC: case P_AC_SLIDE: return EN_TR_ACID;
    case P_CM_SND: case P_CM_DENS: case P_CM_DEC: case P_CM_VU: case P_CM_MOTIF: case P_CM_LEAP: return EN_TR_PLUCK;
    default: return -1;
    }
}
static int w_in_hand(int p)                      /* p shapes a part the player has in hand: FLIP, CHANGE and the auto-DJ leave it */
{
    const int t = w_part_of(p);
    if (p >= P_DENS && p < P_DENS + EN_NLANE)
        return en_hand_lanes >> (p - P_DENS) & 1u;
    return t >= 0 && (en_hand >> t & 1u);
}
static int w_free(int i)                         /* knob i may move: a frozen pluck keeps its character, a part in hand its shape */
{
    const int p = W_KNOB[i];
    return !((p == P_CM_VU || p == P_CM_MOTIF || p == P_CM_LEAP) && proj.par[P_CM_LOCK]) && !w_in_hand(p);
}
static int w_span(int i, int pct)                /* pct percent of knob i's range in this style */
{
    int lo, hi;
    return w_range(i, proj.par[W_KNOB[i]], &lo, &hi) ? (hi - lo) * pct / 100 : 0;
}
#define W_LIVE (ui.w_dice)                     /* FLIP or CHANGE has put something on the piece (until another piece) */
static int wander_val(int p, int v)              /* the engine's value of a parameter: the piece's, with what FLIP and CHANGE have put on it */
{
    int i;
    if (!W_LIVE)
        return v;
    for (i = 0; i < NWS; i++)
        if (W_SND[i] == p)
            return ui.w_ovr[i] >= 0 ? ui.w_ovr[i] : v;
    for (i = 0; i < NWQ; i++)
        if (W_SEQ[i] == p)
            return ui.w_seq[i] >= 0 ? ui.w_seq[i] : v;
    for (i = 0; i < NWK; i++)
        if (W_KNOB[i] == p && ui.w_off[i])
            return w_knob_val(i, v);
    return v;
}
static int mood_val(int p, int v);
static void wander_release(int p)                /* the player turned a knob a FLIP was moving: it is theirs now */
{
    int i;
    for (i = 0; i < NWS; i++)
        if (W_SND[i] == p)
            ui.w_ovr[i] = -1;
    for (i = 0; i < NWQ; i++)
        if (W_SEQ[i] == p) {
            ui.w_seq[i] = -1;
            ui.ch_seqm &= (uint16_t)~(1u << i);   /* (and the next turn leaves it alone) */
        }
    for (i = 0; i < NWK; i++)
        if (W_KNOB[i] == p)
            ui.w_off[i] = ui.w_tgt[i] = 0;
}
static void wander_send(int p)                   /* a parameter to the engine as it is now (the piece's, FLIP's and CHANGE's, the mood's) */
{
    en_set(p, mood_val(p, proj.par[p]));
}
static void trk_send(void)                       /* the player's mutes, and the layers CHANGE sat out (they thin out, never muted) */
{
    en_trk(ui.trk_m, ui.trk_s);
    en_sitout(ui.w_mute);
}
static void wander_state_clear(int mask)         /* forget what FLIP and CHANGE did (1 kits, 2 sounds and FLIP's sequences and lines, 4 knobs, 8 layers); nothing is sent */
{
    int i;
    if (mask & 1)
        for (i = 0; i < 4; i++)
            ui.w_ovr[i] = -1;
    if (mask & 2) {
        for (i = 4; i < NWS; i++)
            ui.w_ovr[i] = -1;
        for (i = 0; i < NWQ; i++)
            ui.w_seq[i] = -1;
        ui.ch_seqm = 0;
        ui.lines_moved = 0;
    }
    if (mask & 4) {
        for (i = 0; i < NWK; i++)
            ui.w_off[i] = ui.w_tgt[i] = 0;
        ui.w_fast = 0;
    }
    if (mask & 8)
        ui.w_mute = 0;
    if ((mask & 7) == 7)
        ui.w_dice = 0;
}
static void wander_clear(int mask)               /* and the engine back to the piece's own */
{
    int i;
    const int had_mute = ui.w_mute;
    wander_state_clear(mask);
    if (mask & 3)
        for (i = 0; i < NWS; i++)
            if ((i < 4 ? mask & 1 : mask & 2))
                wander_send(W_SND[i]);
    if (mask & 2)
        for (i = 0; i < NWQ; i++)
            wander_send(W_SEQ[i]);
    if (mask & 4)
        for (i = 0; i < NWK; i++)
            wander_send(W_KNOB[i]);
    if ((mask & 8) && had_mute)
        trk_send();
}
/* what a FLIP changed, for its card (play.c): a line a change, "BASS > GNARL"; the same thing changed twice keeps its last */
#define FLIP_N 5
static void caps(char *d, const char *s, int n);
static int nm_eq(const char *a, const char *b);
static char flip_what[FLIP_N][8], flip_to[FLIP_N][20];
static uint8_t flip_n, flip_rec;
static uint32_t flip_until, crate_until;         /* (crate_until: E1's crate, shown after a change of style) */
static uint8_t flip_side;                        /* the record's side up on the FLIP card: 0 A, 1 B (each FLIP turns it over) */
static uint32_t label_t0;                        /* the white label (play.c draw_label): when it came up, 0 when it is down */
static int piece_cued(void)                      /* a piece chosen by hand while playing, not come yet: the label shows it, cued */
{
    return en_playing && ui.piece_q;
}
static void label_show(void)                     /* a piece come in: its label, after the style picker if that is up */
{
    const uint32_t now = plat_ms();
    label_t0 = (crate_until > now ? crate_until : now) | 1u;
}
static void flip_note(const char *what, const char *to)
{
    int i, j;
    if (!flip_rec)
        return;
    for (i = 0; i < flip_n && !nm_eq(flip_what[i], what); i++)
        ;
    if (i == FLIP_N)
        return;
    for (j = 0; j < 7 && what[j]; j++)
        flip_what[i][j] = what[j];
    flip_what[i][j] = 0;
    caps(flip_to[i], to, 20);
    if (i == flip_n)
        flip_n++;
}
static const char *const W_WHAT[NWS] = {"KICK", "SNARE", "HATS", "PERC", "PAD", "BASS", "LEAD", "PLUCK"};

static void wander_fire(void)                    /* one change: one to three things, by how much it is told to do */
{
    const int amt = ui.w_amt % 3, cats = w_cat();
    int acts = 1 + (amt > 0 ? (int)(w_rnd() >> 9 & 1u) : 0) + (amt > 1 ? (int)(w_rnd() >> 9 & 1u) + 1 + (int)(w_rnd() >> 9 & 1u) : 0), a;   /* (wild: two to five things at once) */
    if (!cats)
        return;
    for (a = 0; a < acts; a++) {
        int k, n = 0, pick[4];
        for (k = 0; k < 4; k++)
            if (cats >> k & 1)
                pick[n++] = k;
        k = pick[(int)(w_rnd() >> 8) % n];
        if (k == 0 || k == 1) {                  /* a drum's kit, or a part's sound */
            const int s0 = k == 0 ? (int)(w_rnd() >> 8) % 4 : 4 + (int)(w_rnd() >> 8) % 4,
                      s = (s0 == 6 && proj.par[P_AC_LOCK]) || (s0 == 7 && proj.par[P_CM_LOCK]) ? 4 + (int)(w_rnd() >> 8) % 2 : s0;   /* (a frozen part's sound is the player's: the pad's or the bass's instead) */
            const en_param_t *pi = en_param_info(W_SND[s]);
            if (w_in_hand(W_SND[s]))
                continue;                        /* (a part in hand keeps its sound) */
            const int hi = pi->hi, cur = ui.w_ovr[s] >= 0 ? ui.w_ovr[s] : proj.par[W_SND[s]];
            int v;
            if (pool_size(W_SND[s])) {           /* a part with pools: from the style's, or sometimes home */
                v = (int)(w_rnd() >> 8) % 4 == 0 && ui.w_ovr[s] >= 0 ? -1 : sound_from_pool(W_SND[s], cur, w_rnd() >> 8);
            } else {
                v = (int)(w_rnd() >> 8) % (hi + 1);
                if ((int)(w_rnd() >> 8) % 4 == 0 || v == proj.par[W_SND[s]])
                    v = -1;                      /* sometimes home: the piece's own sound again */
                if (v == cur || (v < 0 && ui.w_ovr[s] < 0)) {
                    v = (cur + 1 + (int)(w_rnd() >> 8) % hi) % (hi + 1);   /* (not the sound that is playing) */
                    if (v == proj.par[W_SND[s]])
                        v = -1;
                }
            }
            ui.w_ovr[s] = (int16_t)v;
            wander_send(W_SND[s]);
            if (v >= 0) {
                const char *nm = W_SND[s] == P_PADTONE ? EN_PAD_SOUND[v] : W_SND[s] == P_DR_INST ? EN_DRONE_SOUND[v] : W_SND[s] == P_AC_WAVE ? EN_ACID_SOUND[v] :
                                 W_SND[s] == P_CM_SND ? EN_CM_SOUND[v] : EN_KIT_NAME[v];
                say(k == 0 ? "NEW KIT" : "NEW SOUND", nm);
                flip_note(W_WHAT[s], nm);
            } else {
                flip_note(W_WHAT[s], "its own");
            }
        } else if (k == 2) {                     /* some knobs set off for new places, a step from where they are (one in six: back home) */
            int j, cnt = 2 + amt + (int)(w_rnd() >> 8) % 2 + (amt == 2 ? 3 : 0);   /* (wild: seven or eight knobs) */
            for (j = 0; j < cnt; j++) {
                const int i = (int)(w_rnd() >> 8) % NWR;
                if (!w_free(i))
                    continue;
                w_move(i, w_span(i, W_PCT[amt]), 6);
                ui.w_fast |= 1ull << i;
            }
            say("FLIP", "KNOBS MOVING");
            flip_note("KNOBS", "moving");
        } else {                                 /* a few layers sit out for a while, thinning out (the drums' kick and snare always play) */
            static const uint8_t LAYER[6] = {1, 3, 5, 6, 7, 4};   /* hats, perc, acid, pad, pluck, bass: the bass only when wild */
            const int pool = amt == 2 ? 6 : 5, most = 1 + amt;
            int cnt = (int)(w_rnd() >> 8) % (most + 1), j;
            ui.w_mute = 0;
            for (j = 0; j < cnt; j++)
                ui.w_mute |= (uint8_t)(1u << LAYER[(int)(w_rnd() >> 8) % pool]);
            ui.w_mute &= (uint8_t)~en_hand;    /* (a part in hand stays: the player has it) */
            trk_send();
            say("CHANGE", ui.w_mute ? "PARTS SIT OUT" : "ALL PARTS IN");
            if (ui.w_mute) {                     /* the layers out, by the mixer's names: "HAT ACD OUT" */
                static const char *const TN[8] = {"KCK", "HAT", "SNR", "PRC", "BAS", "ACD", "PAD", "PLK"};
                char out[20];
                int n = 0, b, named = 0, more = 0;
                for (b = 0; b < 8; b++)          /* one name fits the card's line, the rest as a count: "HAT +2 OUT" */
                    if (ui.w_mute >> b & 1u) {
                        const char *q = TN[b];
                        if (named == 1) {
                            more++;
                            continue;
                        }
                        named++;
                        while (*q)
                            out[n++] = *q++;
                        out[n++] = ' ';
                    }
                if (more)
                    out[n++] = '+', out[n++] = (char)('0' + more), out[n++] = ' ';
                out[n++] = 'O', out[n++] = 'U', out[n++] = 'T', out[n] = 0;
                flip_note("LAYERS", out);
            } else {
                flip_note("LAYERS", "all in");
            }
        }
    }
}
/* FLIP's sequence moves, one a call, inside the style: another of its pieces lends its drums, or the piece plays another of its patterns; another
 * piece's bass mode, or fresh figures; a new acid line; another piece's pluck style and a new pluck line; a new chord walk. The drums lent are
 * an edit of the piece (kept while the power is on, stored with it); the rest sits on the piece as FLIP's sounds do. */
static int drums_recorded(void);
static const uint8_t MAIN_PAT[4] = {0, 1, 2, 4};   /* the piece's main patterns (not the breath, not the build) */
static int w_index(int p)                        /* the W_KNOB slot of parameter p */
{
    int i;
    for (i = 0; i < NWK && W_KNOB[i] != p; i++)
        ;
    return i;
}
static void seq_set(int s, int v, int part)      /* sequence slot s plays v (the piece's own: back home); part: CHANGE's, for this part only */
{
    if (part && !(ui.ch_seqm >> s & 1u)) {
        ui.ch_seqv[s] = ui.w_seq[s];
        ui.ch_seqm |= (uint16_t)(1u << s);
    } else if (!part) {
        ui.ch_seqm &= (uint16_t)~(1u << s);      /* (FLIP's stays) */
    }
    ui.w_seq[s] = (int16_t)(v == proj.par[W_SEQ[s]] ? -1 : v);
    wander_send(W_SEQ[s]);
}
static void change_seq_restore(void)             /* the lanes CHANGE moved for the part just over, back as they were */
{
    int s;
    for (s = 0; s < NWQ; s++)
        if (ui.ch_seqm >> s & 1u) {
            ui.w_seq[s] = ui.ch_seqv[s];
            wander_send(W_SEQ[s]);
        }
    ui.ch_seqm = 0;
}
/* a drum lane the style lets move (DK_LANE_ROAM): thinned or filled (its density bouncing inside 25 .. 75, kept), held on another of the
 * piece's own patterns, or the open hat or the perc on some bars only; CHANGE's hold and bars last the part, FLIP's stay */
static int lane_move(void)
{
    static const uint8_t COND_PICK[6] = {0, 1, 2, 3, 4, 7};   /* always, odd bars, even bars, 1 of 4, 4 of 4, not in fills */
    static const char *const COND_NAME[8] = {"EVERY BAR", "ODD BARS", "EVEN BARS", "1 OF 4", "4 OF 4", "1 OF 8", "FILLS", "NO FILLS"};
    const int mask = en_roam_set(proj.genre, P_DENS), part = ui.ch_now;
    int lanes[EN_NLANE], n = 0, l, r, j;
    const char *what;
    char t[20], hold[10] = "PATTERN ";
    for (l = 0; l < EN_NLANE; l++)
        if (mask >> l & 1)
            lanes[n++] = l;
    if (!n)
        return 0;
    l = lanes[(int)(w_rnd() >> 8) % n];
    r = (int)(w_rnd() >> 8) % 3;
    if (r == 0) {
        const int i = w_index(P_DENS + l);
        w_move(i, w_span(i, part ? 30 : 60), 6);
        if (!part)
            ui.w_fast |= 1ull << i;
        what = ui.w_tgt[i] > ui.w_off[i] ? "BUSIER" : "THINNER";
    } else if (r == 1 || l < 4) {
        const int v = (int)(w_rnd() >> 8) % 4 == 0 ? 0 : 1 + MAIN_PAT[(int)(w_rnd() >> 8) % 4];   /* (one in four: the pattern's own lane) */
        seq_set(WQ_LSRC + l, v, part);
        hold[8] = (char)('0' + v), hold[9] = 0;
        what = v ? hold : "FREE";
    } else {
        const int v = COND_PICK[(int)(w_rnd() >> 8) % 6];
        seq_set(WQ_COND + l - 4, v, part);
        what = COND_NAME[v];
    }
    caps(t, EN_LANE_NAME[l], 9);                 /* "PERC ODD BARS", "HAT PATTERN 3" */
    for (n = 0; t[n]; n++)
        ;
    t[n++] = ' ';
    for (j = 0; what[j] && n < 19; j++)
        t[n++] = what[j];
    t[n] = 0;
    flip_note("DRUMS", t);
    if (part)
        say("CHANGE", t);
    return 1;
}
/* the lead's answer (P_AC_RESP: a type by the style's weights, or the style's own phrases) or its length (a style's set); the pluck's
 * character (deja vu, motif, leaps: each bouncing inside 0 .. 80) */
static void line_move(int pluck)
{
    if (pluck) {
        static const uint16_t CM_CHAR[3] = {P_CM_VU, P_CM_MOTIF, P_CM_LEAP};
        int j;
        for (j = 0; j < 1 + (int)(w_rnd() >> 9 & 1u); j++) {
            const int i = w_index(CM_CHAR[(int)(w_rnd() >> 8) % 3]);
            w_move(i, w_span(i, ui.ch_now ? 30 : 60), 6);
            if (!ui.ch_now)
                ui.w_fast |= 1ull << i;
        }
        flip_note("PLUCK", "NEW CHARACTER");
    } else if (w_rnd() >> 9 & 1u) {
        seq_set(WQ_ANSWER, (int)(w_rnd() >> 8) % 4 == 0 ? 0 : en_ac_answer(proj.genre, w_rnd()), 0);
        flip_note("LEAD", "NEW ANSWER");
    } else {
        const int set = en_roam_set(proj.genre, P_AC_LEN), cur = wander_val(P_AC_LEN, proj.par[P_AC_LEN]);
        int len, tries;
        for (tries = 0, len = cur; tries < 8 && (len == cur || !(set >> len & 1)); tries++)
            len = 4 << (int)((w_rnd() >> 8) % 3u);
        if (len != cur && (set >> len & 1)) {
            seq_set(WQ_AC_LEN, len, 0);
            flip_note("LEAD", len == 4 ? "4 STEPS" : len == 8 ? "8 STEPS" : "16 STEPS");
        } else {
            seq_set(WQ_ANSWER, en_ac_answer(proj.genre, w_rnd()), 0);
            flip_note("LEAD", "NEW ANSWER");
        }
    }
}
static void space_move(void)                     /* FLIP's space: the echo's time or the reverb's type, from the style's own (DK_ETIME_TABLE, DK_RV_TYPE_TABLE) */
{
    const int rv = w_rnd() >> 9 & 1u, s = rv ? WQ_RV_TYPE : WQ_ETIME, p = W_SEQ[s], set = en_roam_set(proj.genre, p),
              cur = wander_val(p, proj.par[p]), n = en_param_info(p)->hi + 1;
    int v = (int)(w_rnd() >> 8) % n, tries;
    for (tries = 0; tries < n && (v == cur || !(set >> v & 1)); tries++)
        v = (v + 1) % n;
    if (v == cur || !(set >> v & 1))
        return;
    seq_set(s, v, 0);
    flip_note("SPACE", rv ? (v == 0 ? "PLATE" : v == 1 ? "SHIMMER" : "GATED") : "NEW ECHO");
}
static int accent_move(void)                     /* FLIP with the composer off: a few hits of the pattern playing take another level (where the dynamics fall) */
{
    const int want = 1 + (int)(w_rnd() >> 8) % 3, pat = en_pat_now % EN_NPAT;
    int tries, n = 0;
    for (tries = 0; tries < 24 && n < want; tries++) {
        const uint32_t r32 = w_rnd();
        const int lane = (int)((r32 >> 4) % (uint32_t)EN_NLANE), step = (int)((r32 >> 12) & 15u);
        const uint8_t m = en_mod[lane][step];
        int lv = 1 + (int)((r32 >> 18) % 3u);    /* a ghost, softer, an accent (en_mod's level) */
        if (!(en_pats[pat][lane] >> step & 1u))
            continue;
        if (lv == (m >> 6 & 3))
            lv = 0;                              /* (one already there: as written again) */
        en_mod[lane][step] = (uint8_t)((m & 0x3Fu) | (uint32_t)lv << 6);
        n++;
    }
    if (n)
        flip_note("DRUMS", "NEW ACCENTS");
    return n;
}
static void change_rolls(void);
/* k: 0..2 the drums, 3..4 the bass, 5..6 the acid, 7 the pluck, 8..9 the chords, 10 a drum lane, 11 the lead's answer or length, 12 the
 * pluck's character, 13 the space (FLIP's only); a frozen or recorded part is left alone (the chords move instead, or the space if the
 * chords are the player's). With the composer off no line moves: a drum move moves the recorded drums' accents (FLIP's stay, CHANGE's
 * are rolls that come back at the next turn), and the rest is the space. */
static void flip_seq_move(int k)
{
    const int sib = (proj.piece + 1 + (int)(w_rnd() >> 8) % (NPIECES - 1)) % NPIECES;
    if (composer_off()) {
        const int drums = (k < 3 || k == 10) && drums_recorded(), had = ui.dv_n;
        if (drums && ui.ch_now)
            change_rolls();
        if (!drums || (ui.ch_now ? ui.dv_n == had : !accent_move()))
            space_move();
        return;
    }
    if (((k == 5 || k == 6 || k == 11) && proj.par[P_AC_LOCK]) || ((k == 7 || k == 12) && proj.par[P_CM_LOCK]) || ((k < 3 || k == 10) && drums_recorded()) ||
        ((k == 3 || k == 4) && (proj.recd & RECD_BASS)))
        k = 8;
    if (k == 10 && lane_move())
        return;
    if (k == 11 || k == 12) {
        line_move(k == 12);
        return;
    }
    if (k == 13) {
        space_move();
        return;
    }
    if (k == 10)
        k = 8;
    if (k < 2) {                                 /* a kin piece lends its drums; once lent, one time in three the piece's own come back */
        uint16_t pats[EN_NPAT][EN_NLANE];
        int p, l;
        const int own = ui.own_ok && (int)(w_rnd() >> 8) % 3 == 0;
        if (!ui.own_ok) {
            for (p = 0; p < EN_NPAT; p++)
                for (l = 0; l < EN_NLANE; l++)
                    ui.own_pats[p][l] = en_pats[p][l];
            ui.own_ok = 1;
        }
        if (own)
            memcpy(pats, ui.own_pats, sizeof pats);
        else
            en_piece_pats_g(proj.genre, sib, pats);
        for (p = 0; p < EN_NPAT; p++)
            for (l = 0; l < EN_NLANE; l++)
                en_pats[p][l] = pats[p][l];
        ui.rolled = 0;                           /* (the drums lent are the piece's own now) */
        flip_note("DRUMS", own ? "ITS OWN" : piece_name(sib));
    } else if (k == 2) {
        const int cur = wander_val(P_PATTERN, proj.par[P_PATTERN]);
        int v = MAIN_PAT[(int)(w_rnd() >> 8) % 4];
        char t[10] = "PATTERN ";
        if (v == cur)
            v = MAIN_PAT[(v == 4 ? 0 : v + 1)];
        ui.w_seq[WQ_PATTERN] = (int16_t)(v == proj.par[P_PATTERN] ? -1 : v);
        wander_send(P_PATTERN);
        t[8] = (char)('1' + v);
        t[9] = 0;
        flip_note("DRUMS", t);
    } else if (k < 5) {
        const int v = en_piece_seq_g(proj.genre, sib, P_BL_MODE);
        if (v != wander_val(P_BL_MODE, proj.par[P_BL_MODE]) && (w_rnd() >> 8 & 1u)) {
            ui.w_seq[WQ_BASS] = (int16_t)(v == proj.par[P_BL_MODE] ? -1 : v);
            wander_send(P_BL_MODE);
            flip_note("BASS", piece_name(sib));
        } else if (wander_val(P_BL_MODE, proj.par[P_BL_MODE]) == 6) {
            en_flip_seq(EN_FS_BASS);             /* (the style's riff: another of its bank's figures) */
            ui.lines_moved = 1;
            flip_note("BASS", "NEW FIGURES");
        } else {                                 /* any other mode: how the line moves, holds and glides, inside the style */
            static const uint16_t BL_FEEL[3] = {P_BL_MOVE, P_BL_LEN, P_BL_GLIDE};
            int j;
            for (j = 0; j < 2; j++) {
                const int i = w_index(BL_FEEL[(int)(w_rnd() >> 8) % 3]);
                w_move(i, w_span(i, ui.ch_now ? 30 : 60), 6);
                if (!ui.ch_now)
                    ui.w_fast |= 1ull << i;
            }
            flip_note("BASS", "NEW MOTION");
        }
    } else if (k < 7) {
        en_flip_seq(EN_FS_ACID);
        ui.lines_moved = 1;
        flip_note("LEAD", "NEW LINE");
    } else if (k == 7) {
        const int v = en_piece_seq_g(proj.genre, sib, P_CM_STYLE);
        ui.w_seq[WQ_PLUCK] = (int16_t)(v == proj.par[P_CM_STYLE] ? -1 : v);
        wander_send(P_CM_STYLE);
        en_flip_seq(EN_FS_PLUCK);
        ui.lines_moved = 1;
        flip_note("PLUCK", "NEW LINE");
    } else if (proj.recd & RECD_CHORDS) {        /* the player's chords stay: the space moves instead */
        space_move();
    } else {
        en_flip_seq(EN_FS_CHORDS);
        ui.lines_moved = 1;
        flip_note("CHORDS", "NEW WALK");
    }
}
/* FLIP (F#5): each tap pools a flip for the next bar, up to FLIP_POOL; on the bar they all land, each a mix by chance of the change routine's wild changes
 * (sounds, kits, knobs, layers) and sequence moves, one on top of the last, so the music always goes somewhere new. During a mix a tap brings the
 * next wave of the incoming piece instead, until every wave is over or on its way */
#define FLIP_POOL 3
static void dice_roll(void)
{
    static const char *const Q[FLIP_POOL + 1] = {"", "NEXT BAR", "X2 NEXT BAR", "X3 NEXT BAR"};
    if (!en_playing) {                           /* (any section: a breakdown or a build flips too) */
        say("FLIP", "PLAY FIRST");
        return;
    }
    if (mx_flip())
        return;
    if (!sess_root) {                            /* (with a root the tap's tick is in the stir, and the flips climb as they land) */
        if (!ui.w_rng)
            ui.w_rng = plat_ms() * 2654435761u + 1u;
        ui.w_rng ^= plat_ms();
    }
    ui.w_dice = 1;
    if (ui.flip_taps < FLIP_POOL)
        ui.flip_taps++;
    say("FLIP", Q[ui.flip_taps]);
}
#define FLIP_GROOVE_PCT 50                       /* the chance a landing tap rolls pattern 1's top (the auto-DJ rolls it every round) */
static int roll_free(int p);
static void groove_roll(void);
static void flip_apply(void)                     /* the bar after FLIP: the pooled flips land */
{
    const uint8_t sa = ui.w_amt, sk = ui.w_kits, sv = ui.w_voices, sn = ui.w_knobs, sl = ui.w_layers;
    int t, i;
    flip_n = 0;
    if (sess_root)
        ui.w_rng = climb(EN_SD_FLIP);
    ui.w_amt = 2, ui.w_kits = ui.w_voices = ui.w_knobs = ui.w_layers = 1;
    flip_rec = 1;
    for (t = 0; t < ui.flip_taps; t++) {
        const int nseq = (int)(w_rnd() >> 8) % 3, nsnd = 1 + (int)(w_rnd() >> 8) % (nseq ? 2 : 3);
        if (roll_free(0) && en_mix64(w_rnd(), 0x47524F4Fu) % 100u < FLIP_GROOVE_PCT) {   /* a move of its own, so the sequence moves keep
                                                                               * their odds; first, so the card has its row before the sounds fill it.
                                                                               * (Hashed: the stream's third draw after a climb runs high.) */
            groove_roll();
            flip_note("GROOVE", "NEW TOP");
        }
        for (i = 0; i < nsnd; i++)
            wander_fire();
        for (i = 0; i < nseq; i++)
            flip_seq_move((int)(w_rnd() >> 8) % 14);
    }
    flip_rec = 0;
    ui.flip_taps = 0;
    ui.w_amt = sa, ui.w_kits = sk, ui.w_voices = sv, ui.w_knobs = sn, ui.w_layers = sl;
    if (en_sec != EN_SEC_GROOVE)
        en_moves_reroll();                       /* in a breakdown or a build: another build and drop too */
    say("FLIP", "FLIPPED");
    flip_until = plat_ms() + 2000u;
    flip_side ^= 1u;
}
static int dice_key(uint32_t btn)                /* F#5 rolls the dice, except where the keys are notes or SEL or GLO holds them */
{
    return !(btn >> B_SEL & 1u) && !(btn >> B_GLO & 1u) && ui.view != V_SEQ && ui.view != V_JAM;
}
static void wander_tick(void)                    /* each frame: a NEW BASS drop, and the knobs FLIP and CHANGE sent gliding to where they are going */
{
    const uint32_t now = plat_ms();
    int i;
    if (en_newbass) {                            /* NEW BASS: the drop took another bass; it stays on the piece as a FLIP's sound does, off the stored one */
        const int v = en_newbass - 1;
        en_newbass = 0;
        if (!W_LIVE) {
            wander_state_clear(15);
            ui.w_dice = 1;
        }
        ui.w_ovr[5] = (int16_t)(v == proj.par[P_DR_INST] ? -1 : v);
        say("NEW BASS", EN_DRONE_SOUND[v]);
        if (sess_root)                           /* a climb: the next NEW BASS draws from it */
            en_seed_lane(EN_SEED_NEWBASS, climb(EN_SD_NEWBASS));
    }
    if (!ui.w_rng)
        ui.w_rng = root_seed(EN_SD_WANDER, now * 2654435761u + 1u);
    if (!W_LIVE || !en_playing || now - ui.w_t < 220u)
        return;
    ui.w_t = now;
    for (i = 0; i < NWK; i++)
        if (ui.w_off[i] != ui.w_tgt[i] && w_free(i) && (i != WK_TEMPO || (now >> 8 & 3u) == 0)) {   /* (the tempo creeps at a quarter of the pace; a part in hand holds still) */
            const int d = ui.w_tgt[i] - ui.w_off[i], stp = (ui.w_fast >> i & 1u) && (d > 1 || d < -1) ? 2 : 1;   /* (FLIP's: two steps a tick; CHANGE's drift one) */
            ui.w_off[i] = (int8_t)(ui.w_off[i] + (d > 0 ? stp : -stp));
            wander_send(W_KNOB[i]);
        }
}
static int mood_move(int p, int v)               /* v moved by the mood: its share of the distance from 50, kept in range */
{
    int i;
    if (ui.mood == 50 || (p == P_CM_LVL && v == 0))   /* (a pluck set to nothing stays nothing) */
        return v;
    for (i = 0; i < NMOOD; i++)
        if (MOOD[i].p == p) {
            const en_param_t *pi = en_param_info(p);
            v += MOOD[i].d * (ui.mood - 50) / 50;
            return v < pi->lo ? pi->lo : v > pi->hi ? pi->hi : v;
        }
    return v;
}
static int mood_val(int p, int v)
{
    v = wander_val(p, v);
    if (p == P_TEMPO && ui.dj_toff) {            /* the auto-DJ's ramp, on top (SAVE stores the tempo without it) */
        const en_param_t *pi = en_param_info(p);
        v += ui.dj_toff;
        return v < pi->lo ? pi->lo : v > pi->hi ? pi->hi : v;
    }
    return mood_move(p, v);
}
/* CHANGE's effects, by the amount they first come at (below 40, 40 to 74, 75 up): the washes and sweeps; then gates, filters and
 * repeats; then the stops, scratches and scatters. Each fits some sections. Held with the same bit the keys use. */
static const struct {
    uint8_t fx, lvl, sec, len;                   /* the effect; the amount it first appears at; the sections it fits (1 groove, 2 breakdown, 4 build); the longest it stays (0 a beat .. 3 two bars) */
} AFX[] = {
    {FX_PHASER, 0, 3, 3}, {FX_FLANGER, 0, 3, 3}, {FX_TAPE, 0, 7, 3}, {FX_WAH, 0, 1, 3}, {FX_TALK, 0, 1, 3}, {FX_SWEEP, 0, 5, 3}, {FX_THROW, 0, 3, 0},
    {FX_RVSWELL, 0, 2, 3}, {FX_RISER, 0, 4, 3}, {FX_FILL, 0, 5, 0},
    {FX_GATE8, 1, 1, 2}, {FX_GATE16, 1, 1, 2}, {FX_PUMP, 1, 1, 3}, {FX_LP, 1, 3, 2}, {FX_HP, 1, 5, 2}, {FX_RING, 1, 1, 1}, {FX_RPT8, 1, 1, 0},
    {FX_RPT16, 1, 1, 0}, {FX_ROLL, 1, 4, 2}, {FX_FREEZE, 1, 3, 1}, {FX_HATROLL, 1, 1, 1},
    {FX_SCATTER, 2, 1, 1}, {FX_REV, 2, 1, 0}, {FX_STOP, 2, 1, 0}, {FX_BRAKE, 2, 3, 0}, {FX_SPIN, 2, 1, 0}, {FX_HALF, 2, 1, 2}, {FX_SCRATCH, 2, 1, 1},
    {FX_DBLKICK, 2, 1, 1}, {FX_SNROLL, 2, 4, 1}};
static void autofx_tick(void)                   /* CHANGE's effect on a turn: off at its end, with the FX menu open, or stopped (and while the player holds an effect: input) */
{
    if (ui.af_mask && (!en_playing || ui.fx_menu || (int32_t)(en_bars - ui.af_end) >= 0))
        ui.af_mask = 0;
}
/* THE ROLLING WINDOW: when the drums leave a slot, the slot is filled anew (en_pat_roll), by the piece's generated share. Pattern 1 (slot 0,
 * the core groove) is never refilled: with the auto-DJ on, each round's groove rolls its top (groove_roll), and FLIP now and then does. Not a
 * slot edited in the sequencer (proj.kept), not a slot a lane still plays from, not recorded drums, not with the composer off. SAVE stores the
 * slots as they play, refills and rolls too, and the climb mark lights for them; a new piece puts the own ones back (ui.roll_own). */
static void roll_restore(void)                   /* the own patterns back, the window empty */
{
    int p, l;
    for (p = 0; p < EN_NPAT; p++)
        if (ui.rolled >> p & 1u)
            for (l = 0; l < EN_NLANE; l++)
                en_pats[p][l] = ui.roll_own[p][l];
    ui.rolled = 0;
    ui.roll_fresh = 1;
    ui.roll_n = 0;
}
static void roll_keep(int p)                     /* slot p edited in the sequencer: its own now, never refilled */
{
    ui.rolled &= (uint8_t)~(1u << p);
    proj.kept |= (uint8_t)(1u << p);
}
static int roll_free(int p)                      /* slot p may be filled anew: playing, the composer on, the drums not recorded, the slot not kept, no mix (the new piece lands with its own) */
{
    int l;
    if (!en_playing || mixing() || drums_recorded() || composer_off() || (proj.kept >> p & 1u))
        return 0;
    for (l = 0; l < EN_NLANE; l++)
        if (wander_val(P_LSRC + l, proj.par[P_LSRC + l]) == p + 1)
            return 0;                            /* (a lane plays from it) */
    return 1;
}
static uint32_t roll_open(int p)                 /* slot p about to be filled anew: its own pattern kept once; the next seed of the piece's stream */
{
    int l;
    if (!(ui.rolled >> p & 1u)) {
        for (l = 0; l < EN_NLANE; l++)
            ui.roll_own[p][l] = en_pats[p][l];
        ui.rolled |= (uint8_t)(1u << p);
    }
    return (uint32_t)en_mix64(en_mix64(sess_root, (uint64_t)(proj.genre * NPIECES + proj.piece)), ui.roll_n++);
}
static void roll_tick(void)                      /* each frame: a slot the drums just left, filled anew */
{
    static uint8_t seen = 0xFF;
    const int now = en_pat_now % EN_NPAT, was = seen;
    uint16_t out[EN_NLANE];
    int l;
    if (now == was)
        return;
    seen = (uint8_t)now;
    if (was <= 0 || was >= EN_NPAT || was == en_pat_next || !roll_free(was))
        return;
    en_pat_roll(proj.genre, was, wander_val(P_DR_GEN, proj.par[P_DR_GEN]), roll_open(was), out);
    for (l = 0; l < EN_NLANE; l++)
        en_pats[was][l] = out[l];
}
static void groove_roll(void)                    /* pattern 1's top (hats, open hat, perc) drawn anew; its spine (kick, snare, clap) stays */
{
    uint16_t out[EN_NLANE];
    const uint32_t seed = roll_open(0);
    int l;
    ui.roll_fresh = 0;
    for (l = 0; l < EN_NLANE; l++)
        out[l] = en_pats[0][l];
    en_pat_top(proj.genre, wander_val(P_DR_GEN, proj.par[P_DR_GEN]), seed, out);
    for (l = 3; l < EN_NLANE; l++)
        en_pats[0][l] = out[l];
}
static void blank_drums(void)                    /* a first drum take with the composer off: every slot empty, so the take's hits are the only ones */
{
    int p, l;
    for (p = 0; p < EN_NPAT; p++)
        for (l = 0; l < EN_NLANE; l++)
            en_pats[p][l] = 0;
    ui.rolled = 0;
}
/* CHANGE's rolls put back */
static void dv_restore(void)
{
    int k;
    for (k = 0; k < ui.dv_n; k++)
        en_mod[ui.dv_lane[k] % EN_NLANE][ui.dv_step[k] & 15] = ui.dv_orig[k];
    ui.dv_n = 0;
}
/* CHANGE (PERFORM's third knob, the piece's Evolve): on every turn, a new section or a new part of the groove, made by the
 * auto-DJ or by SAVE, FLIP's kind of changes, as many as the amount says: none at 0, one now and then at 25, one at 50, one
 * or two at 75, two at 100, and one more on a big turn (into the groove from a breakdown or a build). The CHANGE page says
 * what it may touch. A frozen part is the player's alone (change_free). What sat out or rolled comes back at the next turn. */
static int change_free(int vc)                    /* a part CHANGE and FLIP may change: 0 pad, 1 bass, 2 acid, 3 pluck (the acid and the pluck freeze) */
{
    return vc == 2 ? !proj.par[P_AC_LOCK] : vc == 3 ? !proj.par[P_CM_LOCK] : 1;
}
static void dv_swap(void)                        /* the rolled steps and what they were, swapped: twice is as before */
{
    int k;
    for (k = 0; k < ui.dv_n; k++) {
        volatile uint8_t *m = &en_mod[ui.dv_lane[k] % EN_NLANE][ui.dv_step[k] & 15];
        const uint8_t t = *m;
        *m = ui.dv_orig[k];
        ui.dv_orig[k] = t;
    }
}
static int store_val(int p)                      /* parameter p as SAVE stores it: as heard, FLIP's and CHANGE's moves and the mood's the piece's own */
{
    int s;
    if (p == P_PATTERN && ui.pat_rev)            /* a pattern key held: the pattern it goes back to */
        return ui.pat_rev - 1;
    if (p == P_ROOT)                             /* the auto-DJ's root walk (the drop's key change is the drop's alone) */
        return (proj.par[p] + ui.dj_walk) % 12;
    for (s = 0; s < NWQ; s++)
        if (W_SEQ[s] == p && (ui.ch_seqm >> s & 1u))   /* CHANGE holds it for this part: what it goes back to */
            return ui.ch_seqv[s] >= 0 ? ui.ch_seqv[s] : proj.par[p];
    return mood_move(p, wander_val(p, proj.par[p]));
}
static int climb_far(void)                       /* the piece as SAVE would store it (piece_store), against the piece as stored */
{
    slot_t now;
    int p, l, k;
    for (p = 0; p < P_NPARAMS; p++)
        now.par[p] = (int16_t)store_val(p);
    now.pool = proj.pool;
    for (p = 0; p < EN_NPAT; p++)
        for (l = 0; l < EN_NLANE; l++)
            now.pats[p][l] = en_pats[p][l];      /* (the refills and rolls as they play) */
    for (l = 0; l < EN_NLANE; l++)
        for (p = 0; p < 16; p++)
            now.mod[l][p] = en_mod[l][p];
    for (k = 0; k < ui.dv_n; k++)                /* (without CHANGE's rolls, as SAVE stores it) */
        now.mod[ui.dv_lane[k] % EN_NLANE][ui.dv_step[k] & 15] = ui.dv_orig[k];
    memset(now.acl, 0, sizeof now.acl);
    memset(now.cml, 0, sizeof now.cml);
    memset(now.cmt, 0, sizeof now.cmt);
    memcpy(now.chl, proj.chl, sizeof now.chl);
    memcpy(now.bll, proj.bll, sizeof now.bll);
    if (proj.par[P_AC_LOCK])
        en_acid_pack(now.acl);
    if (proj.par[P_CM_LOCK]) {
        en_pluck_pack(now.cml);
        en_pluck_pack_tail(now.cmt);
    }
    now.recd = proj.recd;
    now.bft = proj.bft;
    now.sub_flat = proj.sub_flat;
    now.blf = 0;
    return project_far(&now, ui.lines_moved);
}
static void climb_tick(void)                     /* the climb mark, a few times a second */
{
    if (ui.frame % 4u == 0u)
        ui.far = (uint8_t)climb_far();
}
static void change_rolls(void)                   /* a few hits of the groove get a ratchet, a flam or a swell for this part */
{
    const int want = 1 + (int)(w_rnd() >> 8) % 3, pat = en_pat_now % EN_NPAT;
    int tries;
    for (tries = 0; tries < 24 && ui.dv_n < want; tries++) {
        const uint32_t r32 = w_rnd();
        const int lane = 1 + (int)((r32 >> 4) % 5u), step = (int)((r32 >> 12) & 15u);
        int r = (int)((r32 >> 18) % 4u);
        if (!(en_pats[pat][lane] >> step & 1u) || en_mod[lane][step])
            continue;
        if (lane == 3 || lane == 4)
            r = r == 3 ? 4 : 1 + r % 3;          /* hats: x2, x3, x4 (now and then x6) */
        else if (lane == 1 || lane == 2)
            r = r == 0 ? 5 : r == 1 ? 6 : r == 2 ? 1 : 7;   /* snare and clap: a flam, swells, x2 */
        else
            r = r == 0 ? 5 : r == 1 ? 1 : r == 2 ? 2 : 6;   /* perc */
        ui.dv_lane[ui.dv_n] = (uint8_t)lane;
        ui.dv_step[ui.dv_n] = (uint8_t)step;
        ui.dv_orig[ui.dv_n++] = en_mod[lane][step];
        en_mod[lane][step] = (uint8_t)r;
    }
}
static int change_amt(void)                      /* CHANGE's amount as heard: the piece's Evolve, moved by the mood and the auto-DJ's arc (0 stays 0) */
{
    const int v = mood_val(P_EVOLVE, proj.par[P_EVOLVE]), e = v + (ui.dj_on ? ui.dj_eoff : 0);
    return v <= 0 ? 0 : e < 0 ? 0 : e > 100 ? 100 : e;
}
/* CHANGE moves knobs on: each turn a few knobs take a step on the way each is drifting, so the sound keeps evolving over a long run;
 * a knob bounces back at its range's ends and now and then turns round by itself. Its amount sets how often, how many and how far: at
 * 25 one knob every other turn, at 50 one or two a turn, at 75 one to three, at 100 three; a step is 11 % of the range at 25, 20 % at 100. */
static void change_knobs(int amt, int big)
{
    const int span_pct = 8 + amt / 8;
    int n, j;
    if ((int)(w_rnd() >> 8) % 100 >= amt * 2)
        return;
    n = 1 + ((int)(w_rnd() >> 8) % 100 < amt) + (amt > 50 && (int)(w_rnd() >> 8) % 100 < (amt - 50) * 2) + (big ? 1 : 0);
    for (j = 0; j < (n > 3 ? 3 : n); j++) {
        const int i = (int)(w_rnd() >> 8) % NWR, base = proj.par[W_KNOB[i]];
        int lo, hi, span, step, v;
        if (!w_free(i) || !w_range(i, base, &lo, &hi))
            continue;
        span = (hi - lo) * span_pct / 100;
        step = 1 + (span > 1 ? (int)(w_rnd() >> 8) % span : 0);
        if ((int)(w_rnd() >> 8) % 5 == 0)
            ui.w_down ^= 1ull << i;              /* (now and then it turns round) */
        v = base + ui.w_tgt[i] + ((ui.w_down >> i & 1u) ? -step : step);
        if (v < lo || v > hi)
            ui.w_down ^= 1ull << i;              /* (at an end it bounces back) */
        ui.w_tgt[i] = (int8_t)(w_bounce(v, lo, hi) - base);
        ui.w_fast &= ~(1ull << i);
    }
}
static void change_fx(int big)                   /* an effect over the part's first bars, one that fits the section */
{
    static const uint8_t LEN16[4] = {4, 8, 16, 32};
    uint8_t cand[40];
    const int amt = change_amt(), lvl = amt < 40 ? 0 : amt < 75 ? 1 : 2;
    int n = 0, i, pick, len;
    if (ui.fx_hand || ui.fx_menu)                /* the player's effects first: none over a held one, nor while the FX menu is open */
        return;
    for (i = 0; i < (int)(sizeof AFX / sizeof AFX[0]); i++)
        if (AFX[i].lvl <= lvl && (AFX[i].sec >> en_sec & 1u) && AFX[i].fx != ui.af_last)
            cand[n++] = (uint8_t)i;
    if (!n)
        return;
    pick = cand[(int)(w_rnd() >> 8) % n];
    len = big ? 2 + (int)(w_rnd() >> 9 & 1u) : (int)(w_rnd() >> 9 & 1u);   /* (a big turn: a bar or two; else a beat or half a bar) */
    if (len > AFX[pick].len)
        len = AFX[pick].len;
    ui.af_last = AFX[pick].fx;
    ui.af_mask = FXB(AFX[pick].fx);
    ui.af_end = en_bars + LEN16[len];
    say("CHANGE", EN_FX_NAME[AFX[pick].fx]);
}
static void change_one(void)                     /* one change, of a kind the CHANGE page allows */
{
    int kinds[4], n = 0, k;
    if (ui.ch_snd & 1)
        kinds[n++] = 0;
    kinds[n++] = 1;                              /* a line: always */
    if (ui.ch_drum)
        kinds[n++] = 2;
    if (ui.ch_parts && !composer_off())          /* (the composer off: no part sits out but by the arrangement) */
        kinds[n++] = 3;
    k = kinds[(int)(w_rnd() >> 8) % n];
    ui.w_amt = 0, ui.w_knobs = 0;
    ui.w_kits = ui.w_voices = (uint8_t)(k == 0);
    ui.w_layers = (uint8_t)(k == 3);
    ui.ch_now = 1;
    if (k == 0 || k == 3) {
        wander_fire();
    } else if (k == 1) {                         /* the bass, the acid, the pluck or the chords; the lead's answer or length, the pluck's character */
        const int m = 3 + (int)(w_rnd() >> 8) % 9;
        flip_seq_move(m < 10 ? m : m + 1);
    } else {                                     /* another of the piece's drum patterns, or a kin piece's; or a lane */
        const int m = (int)(w_rnd() >> 8) % 4;
        flip_seq_move(m < 3 ? m : 10);
        if (ui.ch_drum == 2 && !drums_recorded())
            change_rolls();
    }
    ui.ch_now = 0;
}
#define CHANGE_MOST 3
static int change_count(int amt, int big)        /* how many changes a turn makes: amount 0..100 is 0..2 on average, one more on a big turn */
{
    const int whole = amt * 2 / 100, chance = amt * 2 % 100;
    const int n = whole + ((int)(w_rnd() >> 8) % 100 < chance) + (big ? 1 : 0);
    return n > CHANGE_MOST ? CHANGE_MOST : n;
}
static void change_turn(int big)
{
    const int amt = change_amt();
    int n, i;
    dv_restore();                                /* what rolled, the lanes held and what sat out last part comes back */
    change_seq_restore();
    if (ui.w_mute) {
        ui.w_mute = 0;
        trk_send();
    }
    if (amt <= 0)
        return;
    if (sess_root)
        ui.w_rng = climb(EN_SD_CHANGE);
    n = change_count(amt, big);
    if ((n || (ui.ch_snd & 2)) && !W_LIVE) {
        wander_state_clear(15);
        ui.w_dice = 1;
    }
    for (i = 0; i < n; i++)
        change_one();
    if (ui.ch_snd & 2)
        change_knobs(amt, big);
    if ((ui.ch_fx == 2 || (ui.ch_fx == 1 && amt >= 75)) && (big || (int)(w_rnd() >> 8) % 100 < amt))
        change_fx(big);
}
static void wander_bar(void)                     /* a new bar (while playing): FLIP's pooled taps; a turn, CHANGE */
{
    const uint8_t sec = (uint8_t)en_sec, part = (uint8_t)en_part;
    if (ui.flip_taps)
        flip_apply();
    if (sec == ui.ch_sec && part == ui.ch_part)
        return;
    {
        const int big = sec == EN_SEC_GROOVE && ui.ch_sec != EN_SEC_GROOVE, first = ui.ch_part == EN_PART_INTRO;   /* (out of the intro: the piece starts as itself) */
        ui.ch_sec = sec;
        ui.ch_part = part;
        if (en_intro_k >= 1.0f && !en_open_left && !ui.piece_q && !first && !mixing())   /* (a mix is the change: both pieces play as they are) */
            change_turn(big);
    }
}
static void mood_apply(void)
{
    int i;
    for (i = 0; i < NMOOD; i++)
        en_set(MOOD[i].p, mood_val(MOOD[i].p, proj.par[MOOD[i].p]));
}

/* the knobs now: the page's, or with the FX menu on, the FX knobs */
static int view_knob(int i)
{
    if (ui.fx_menu) {
        if (ui.fx_page && FXP[ui.fx_page - 1].c[i].kind == KN_NONE)
            return K_NONE;
        return ui.fx_page ? K_FXP + 4 * (ui.fx_page - 1) + i : K_FXF + i;
    }
    return VIEW_KNOB[ui.view][i];
}
static const char *view_label(int i)
{
    if (ui.fx_menu)
        return ui.fx_page ? FXP[ui.fx_page - 1].c[i].label : FXK_LABEL[i];
    return KNOB_LABEL[ui.view][i];
}

/* the FX edit pages' values: a setting, or the gate's pattern / targets (a name), kept here and sent (en_fxs) */
#define FXP_CTL(k) (FXP[((k) - K_FXP) / 4].c[((k) - K_FXP) % 4])
static void gx_load(int p)                     /* a pattern, and its natural length */
{
    const uint16_t pat = GX_PRE[p].euc ? (uint16_t)en_euclid(GX_PRE[p].euc, GX_PRE[p].len, 0) : GX_PRE[p].pat;
    ui.gx_preset = (uint8_t)p;
    ui.gx_pat = pat;
    ui.fxs[EN_FXS_GX_LEN] = GX_PRE[p].len;
    en_gate_pat(pat);
    en_fxs(EN_FXS_GX_LEN, GX_PRE[p].len);
}
static void gx_step(int s)                     /* a step of the gate's pattern on or off: the pattern is then the keys' own */
{
    ui.set_dirty = 1;
    ui.gx_pat ^= (uint16_t)(1u << s);
    ui.gx_preset = NGXP - 1;
    en_gate_pat(ui.gx_pat);
}
static void arp_push(void)
{
    en_arp_cfg(0, ui.arp_snd);
    en_arp_cfg(1, ARDEC_V[ui.arp_dk % 5]);
    en_arp_cfg(2, ARLV_V[ui.arp_lv % 4]);
    en_arp_cfg(3, ui.arp_tn % 4);
}
static uint8_t *uiv(int i)                     /* the PERFORM page's settings (the UI's own) */
{
    return i == 0 ? &ui.dj_piece : i == 1 ? &ui.dj_len : i == 2 ? &ui.dj_shape : i == 4 ? &ui.key_set :
           i == 5 ? &ui.saver : i == 6 ? &ui.lights : i == 7 ? &ui.jam_voice : i == 8 ? &ui.jam_mode : i == 9 ? &ui.jam_oct :
           i == 12 ? &ui.usb_fixed : i == 13 ? &ui.fm_dy : i == 15 ? &ui.dj_rounds : i == 16 ? &ui.dj_ramp : i == 17 ? &ui.intro :
           i == 18 ? &ui.ch_snd : i == 19 ? &ui.ch_drum : i == 20 ? &ui.ch_parts : i == 21 ? &ui.ch_fx :
           i == 26 ? &ui.jam_hold : i == 28 ? &ui.arp_mode : i == 29 ? &ui.arp_rate : i == 30 ? &ui.arp_range : i == 31 ? &ui.arp_gate :
           i == 32 ? &ui.arp_swing : i == 33 ? &ui.arp_ratch : i == 34 ? &ui.arp_rest : i == 35 ? &ui.arp_jump : i == 44 ? &ui.arp_snd : i == 45 ? &ui.arp_dk : i == 46 ? &ui.arp_lv : i == 47 ? &ui.arp_tn : i == 49 ? &ui.adv :
           &proj.genre;                         /* 11: the genre (proj's own); 3 and 10 are spare slots in the stored settings (both hold the genre) */
}
#define FXP_UI(k) (FXP[((k) - K_FXP) / 4].bit == 63)   /* the PERFORM page: no effect, the UI's own settings */
static int knob_get(int k);
static void knob_range(int k, int *lo, int *hi);
static void knob_set(int k, int v);
static void knob_text(int k, char *b);
static void lt_release(void);
static void jst_clear_line(int line);
static int jst_record(int note);
static void rec_stop(void);
static void keys_to(int part);
static int rec_writes(int part);
static void rec_join(int part);
static void rec_toggle(void);
static void rec_clear_all(void);
static void composer_on(void);
static void rec_begin(void);
static void rec_drum(int lane);
static void rec_note(int part, int i, int key);
static void hold_end(int i);
static void rec_tick(uint32_t btn);
static int rec_part(void);
static int rec_recorded(int part);
static uint32_t part_tracks(int part);
static uint32_t bl_ties(void);
static int prog_deg(int k);
static void jst_sel(int s)                       /* the step chosen (both lines' step pages follow it) */
{
    ui.jst_s = (uint8_t)(s & 15);
    ui.astp = ui.pstp = ui.jst_s;
}
static void as_sync(void);
static int as_kind(int s);
static void as_put(int s, int note, int oct, int kind);
static int fxp_get(int k)
{
    switch (FXP_CTL(k).kind) {
    case KN_PAR: return knob_get(FXP_CTL(k).idx);
    case KN_PRESET: return ui.gx_preset;
    case KN_TGT: return ui.gx_tgt;
    case KN_PTGT: return ui.pm_tgt;
    default: return FXP_UI(k) ? *uiv(FXP_CTL(k).idx) : ui.fxs[FXP_CTL(k).idx];
    }
}
static void fxp_range(int k, int *lo, int *hi)
{
    const int kind = FXP_CTL(k).kind;
    if (kind == KN_PAR) {
        knob_range(FXP_CTL(k).idx, lo, hi);
        return;
    }
    *lo = kind == KN_LEN || kind == KN_RANGE ? 2 : 0;
    *hi = kind == KN_PRESET ? NGXP - 1 : kind == KN_LEN ? 16 : kind == KN_TGT || kind == KN_PTGT ? NTGT - 1 :
          kind == KN_NAME ? FXP_CTL(k).n - 1 : kind == KN_RANGE ? FXP_CTL(k).n : 100;
}
static void genre_goto(int g);
static void genre_set(int g);
static void fxp_set(int k, int v)
{
    int lo, hi;
    fxp_range(k, &lo, &hi);
    v = v < lo ? lo : v > hi ? hi : v;
    if (v != fxp_get(k) && FXP_CTL(k).kind != KN_PAR && !(FXP_UI(k) && FXP_CTL(k).idx == 18 && v != 2 && fxp_get(k) != 2))
        ui.set_dirty = 1;                        /* a setting changed: written when it has been left alone a moment (settings_save, once the music stops) */
    switch (FXP_CTL(k).kind) {
    case KN_PAR:                                 /* an engine parameter: the project's, the dial pages' way */
        knob_set(FXP_CTL(k).idx, v);
        break;
    case KN_PRESET:
        if (v != ui.gx_preset && v < NGXP - 1)
            gx_load(v);
        else
            ui.gx_preset = (uint8_t)v;           /* (the end: the keys' own, kept as they are) */
        break;
    case KN_TGT:
        if (v != ui.gx_tgt) {
            ui.gx_tgt = (uint8_t)v;
            en_fxs(EN_FXS_GX_TGT, GX_TGT[v].mask);
        }
        break;
    case KN_PTGT:
        if (v != ui.pm_tgt) {
            ui.pm_tgt = (uint8_t)v;
            en_fxs(EN_FXS_PM_TGT, GX_TGT[v].mask);
        }
        break;
    default:
        if (FXP_UI(k) && FXP_CTL(k).idx == 11) {   /* the genre: a switch of bank (the way GLO + PRESETS does it) */
            if (v != proj.genre)
                genre_goto(v);
            break;
        }
        if (FXP_UI(k)) {
            *uiv(FXP_CTL(k).idx) = (uint8_t)v;
            if (FXP_CTL(k).idx == 0 && v) {
                ui.dj_rounds = (uint8_t)(v - 1);
                dj_roll_rounds();
            }
            if (FXP_CTL(k).idx >= 44 && FXP_CTL(k).idx <= 47)
                arp_push();
            if (FXP_CTL(k).idx == 12)
                en_usb_fixed = (uint8_t)v;       /* the engine renders the USB audio at unity when a computer is recording */
            else if (FXP_CTL(k).idx == 13)
                en_fm_set_dy(v);                 /* the DX or the DY voices: the names change at once, the patch at the next chunk */
            break;
        }
        if (v != ui.fxs[FXP_CTL(k).idx]) {
            ui.fxs[FXP_CTL(k).idx] = (uint8_t)v;
            en_fxs(FXP_CTL(k).idx, v);
            if (FXP_CTL(k).kind == KN_LEN)
                ui.gx_preset = NGXP - 1;
        }
    }
}
static void pieces_bars(int lv, char *b)          /* Pieces in bars at LENGTH: MID at 16 BARS reads 32-64 (1024 reads 1K; the help line names the bars) */
{
    const int len = DJ_LEN[ui.dj_len % 5u], ends[2] = {DJ_ROUNDS_LO[lv] * len, DJ_ROUNDS_HI[lv] * len};
    int n = 0, e;
    for (e = 0; e < 2; e++) {
        if (ends[e] >= 1024) {
            itoa_u((uint32_t)(ends[e] / 1024), b + n);
            while (b[n])
                n++;
            b[n++] = 'K';
        } else {
            itoa_u((uint32_t)ends[e], b + n);
            while (b[n])
                n++;
        }
        if (!e)
            b[n++] = '-';
    }
    b[n] = 0;
}
static void fxp_text(int k, char *b)
{
    const char *s = 0;
    const int v = fxp_get(k);
    if (FXP_CTL(k).kind == KN_PAR) {
        knob_text(FXP_CTL(k).idx, b);
        return;
    }
    if (FXP_CTL(k).kind == KN_PRESET)
        s = GX_PRE[v].name;
    else if (FXP_CTL(k).kind == KN_TGT || FXP_CTL(k).kind == KN_PTGT)
        s = GX_TGT[v].name;
    else if (FXP_CTL(k).kind == KN_NAME && FXP_CTL(k).names == PIECES_NAME && v) {
        pieces_bars(v - 1, b);
        return;
    } else if (FXP_CTL(k).kind == KN_NAME)
        s = FXP_CTL(k).names[v];
    if (s) {
        int n = 0;
        while (*s && n < 12)
            b[n++] = *s++;
        b[n] = 0;
    } else if (FXP_CTL(k).kind == KN_SEC) {       /* seconds: 2 ^ (v * 0.036) */
        itoa_u((uint32_t)(fm_exp2f((float)v * 0.036f) + 0.5f), b);
        {
            int n = 0;
            while (b[n])
                n++;
            b[n] = 'S';
            b[n + 1] = 0;
        }
    } else {
        itoa_u((uint32_t)v, b);
    }
}

/* ------------------------------------------------------------ values --- */
static int knob_par(int k)                     /* a knob's parameter (the sequencer's: its lane's) */
{
    if (k == K_LVL)
        return P_LANE_LVL(ui.lane);
    if (k == K_TUNE)
        return P_LANE_TUNE(ui.lane);
    if (k == K_DEC)
        return P_LANE_DEC(ui.lane);
    if (k == K_MXL) {                            /* the mixer's layer: its level */
        static const uint8_t LV[5] = {P_PAD, P_BASS, P_ACID, P_CM_LVL, P_PULSE};
        return LV[ui.mix_trk % 5u];
    }
    if (k == K_GRD)
        return P_DENS + (int)(ui.lane % EN_NLANE);
    if (k == K_GRS)
        return P_LSRC + (int)(ui.lane % EN_NLANE);
    if (k == K_PCOND)
        return P_COND + (int)(ui.lane % EN_NLANE);
    if (k == K_MXP)
        return P_PAN + (int)(ui.mix_trk % 5u);
    if (k == K_MXS)
        return P_SEND + (int)(ui.mix_trk % 5u);
    return k < P_NPARAMS ? k : -1;
}
/* the acid steps' working copy: while the player edits, the page works on its own copy (the engine takes an edit a chunk later); otherwise it reads the engine's */
static void as_sync(void)
{
    int s;
    if (plat_ms() - ui.as_t < 400u)
        return;
    for (s = 0; s < 16; s++) {
        ui.as_off[s] = (uint8_t)(en_acid_off[s] & 15);
        ui.as_oct[s] = (uint8_t)(en_acid_oct[s] & 3);
    }
    ui.as_gate = en_acid_gate;
    ui.as_acc = en_acid_acc;
    ui.as_slide = en_acid_slide;
}
static int as_kind(int s)                       /* 0 rest, 1 note, 2 accent, 3 slide, 4 accent and slide */
{
    const int g = ui.as_gate >> s & 1, a = ui.as_acc >> s & 1, sl = ui.as_slide >> s & 1;
    return !g ? 0 : a ? (sl ? 4 : 2) : (sl ? 3 : 1);
}
static void as_put(int s, int note, int oct, int kind)
{
    const uint16_t m = (uint16_t)(1u << s);
    ui.as_off[s] = (uint8_t)note;
    ui.as_oct[s] = (uint8_t)oct;
    ui.as_gate = (uint16_t)(kind ? ui.as_gate | m : ui.as_gate & ~m);
    ui.as_acc = (uint16_t)(kind == 2 || kind == 4 ? ui.as_acc | m : ui.as_acc & ~m);
    ui.as_slide = (uint16_t)(kind == 3 || kind == 4 ? ui.as_slide | m : ui.as_slide & ~m);
    ui.as_t = plat_ms();
    en_acid_step(s, note, oct, kind != 0, kind == 2 || kind == 4, kind == 3 || kind == 4);
    knob_set(P_AC_LOCK, 1);                     /* an edited line is the player's: held, and stored with the piece */
}
static const char *const MXT_NAME[5] = {"PAD", "BASS", "LEAD", "PLUCK", "DRUMS"};
static int knob_get(int k)
{
    int p = knob_par(k);
    if (k == K_MXT)
        return ui.mix_trk;
    if (k == K_GENRE)                            /* the style's place in the knob's order (the style coming, while one waits for the bar) */
        return en_style_pos(ui.genre_q ? ui.genre_q - 1 : style_ahead());
    if (k == K_SCALE)
        return proj.par[P_MODE];
    if (k == K_MIX)
        return ui.mix;
    if (k == K_DJ)
        return ui.dj_on;
    if (k == K_BFT)
        return proj.bft;
    if (k == K_SUBM)
        return 100 - proj.sub_flat;
    if (k == K_KEYS)
        return ui.jam_voice % NJV;
    if (k == K_DJLEN)
        return ui.dj_len % 5u;
    if (k == K_SHAPE)
        return ui.dj_shape;
    if (k == K_ACT)                             /* the answer's kind: 0 the style's phrases, 1 off, then the eight (P_AC_RESP is kind * 5 + direction; 0 Style, 1 .. 4 off) */
        return !proj.par[P_AC_RESP] ? 0 : proj.par[P_AC_RESP] / 5 + 1;
    if (k == K_ACD)
        return proj.par[P_AC_RESP] >= 5 ? proj.par[P_AC_RESP] % 5 : 3;
    if (k == K_GRT)
        return ui.lane;
    if (k == K_GRA)
        return ui.gr_all;
    if (k == K_ASTY || k == K_ASNO || k == K_ASOC) {
        as_sync();
        if (k == K_ASNO)
            return ui.as_off[ui.astp & 15];
        if (k == K_ASOC)
            return ui.as_oct[ui.astp & 15];
        return as_kind(ui.astp & 15);
    }
    if (k == K_PSNO)
        return en_cm_rung[ui.pstp & 15];
    if (k == K_PSLV)
        return en_cm_lvl[ui.pstp & 15];
    if (k == K_STR)
        return en_mod[ui.lane % EN_NLANE][ui.stp & 15] & 7;
    if (k == K_STP)
        return en_mod[ui.lane % EN_NLANE][ui.stp & 15] >> 3 & 7;
    if (k == K_STV)
        return en_mod[ui.lane % EN_NLANE][ui.stp & 15] >> 6;
    if (k >= K_FXP)
        return fxp_get(k);
    if (k >= K_FXF)
        return ui.fxk[k - K_FXF];
    return p >= 0 ? proj.par[p] : 0;
}
static void knob_range(int k, int *lo, int *hi)
{
    int p = knob_par(k);
    if (k == K_MXT) {
        *lo = 0;
        *hi = 4;
        return;
    }
    if (k == K_ACT || k == K_ACD) {
        *lo = 0;
        *hi = k == K_ACT ? 9 : 4;
        return;
    }
    if (k == K_GENRE || k == K_DJ || k == K_BFT || k == K_KEYS || k == K_DJLEN || k == K_SHAPE || k == K_SUBM) {
        *lo = 0;
        *hi = k == K_DJ ? 1 : k == K_BFT ? EN_BF_N - 1 : k == K_KEYS ? NJV - 1 : k == K_DJLEN ? 4 : k == K_SHAPE || k == K_SUBM ? 100 : EN_NGENRE - 1;
        return;
    }
    if (k == K_SCALE) {
        *lo = 0;
        *hi = EN_NMODES - 1;
        return;
    }
    if (k == K_GRT || k == K_GRA || k == K_MIX) {
        *lo = 0;
        *hi = k == K_GRT ? EN_NLANE - 1 : 100;
        return;
    }
    if (k == K_STR || k == K_STP || k == K_STV) {
        *lo = 0;
        *hi = k == K_STV ? 3 : 7;
        return;
    }
    if (k == K_ASTY || k == K_ASNO || k == K_ASOC) {
        *lo = 0;
        *hi = k == K_ASTY ? 4 : k == K_ASNO ? 11 : 3;
        return;
    }
    if (k == K_PSNO || k == K_PSLV) {
        *lo = 0;
        *hi = k == K_PSNO ? 15 : 3;
        return;
    }
    if (k >= K_FXP) {
        fxp_range(k, lo, hi);
        return;
    }
    if (k >= K_FXF) {                            /* the filter is bipolar, the rest 0..100 */
        *lo = k == K_FXF ? -50 : 0;
        *hi = k == K_FXF ? 50 : 100;
        return;
    }
    *lo = p >= 0 ? en_param_info(p)->lo : 0;
    *hi = p >= 0 ? en_param_info(p)->hi : 0;
}
static void knob_text(int k, char *b)
{
    int p = knob_par(k);
    if (k == K_MXT) {
        const char *s = MXT_NAME[ui.mix_trk % 5u];
        int n = 0;
        while (s[n]) {
            b[n] = s[n];
            n++;
        }
        b[n] = 0;
        return;
    }
    if (k == K_GENRE || k == K_SCALE || k == K_DJ || k == K_BFT || k == K_KEYS || k == K_DJLEN) {
        const char *s = k == K_DJ ? ONOFF_NAME[ui.dj_on != 0] : k == K_BFT ? EN_BF_NAME[proj.bft < EN_BF_N ? proj.bft : 0] : k == K_KEYS ? JV_NAME[ui.jam_voice % NJV] : k == K_DJLEN ? DJG_NAME[ui.dj_len % 5u] :
                        k == K_GENRE ? en_genre_name(ui.genre_q ? ui.genre_q - 1 : style_ahead()) : mode_name();   /* the styles: one list of names (dark_presets.h) */
        int n = 0;
        while (s[n]) {
            b[n] = s[n];
            n++;
        }
        b[n] = 0;
        return;
    }
    if (k == K_ACT || k == K_ACD) {              /* the answer's kind, and its direction (which only the octave and the fifth have) */
        static const char *const AT[10] = {"Style", "Off", "Octave", "Fifth", "Third", "Mirror", "Reverse", "Rotate", "Sparse", "Accents"};
        static const char *const AD[5] = {"Down 2", "Down", "Same", "Up", "Up 2"};
        const char *s = k == K_ACT ? AT[knob_get(K_ACT)] : proj.par[P_AC_RESP] >= 5 ? AD[proj.par[P_AC_RESP] % 5] : "-";
        int n = 0;
        while (s[n]) {
            b[n] = s[n];
            n++;
        }
        b[n] = 0;
        return;
    }
    if (k == K_GRT) {                            /* the groove's lane */
        const char *s = LANE_SHORT[ui.lane % EN_NLANE];
        int n = 0;
        while (s[n]) {
            b[n] = s[n];
            n++;
        }
        b[n] = 0;
        return;
    }
    if (k == K_GRA || k == K_MIX || k == K_SHAPE || k == K_SUBM) {
        itoa_u((uint32_t)(k == K_GRA ? ui.gr_all : k == K_SHAPE ? ui.dj_shape : k == K_SUBM ? 100 - proj.sub_flat : ui.mix), b);
        return;
    }
    if (k == K_PSNO || k == K_PSLV) {            /* the pluck's step: its rung (1 ..) or its level */
        static const char *const PL[4] = {"Rest", "Soft", "Note", "Accent"};
        const int v = knob_get(k);
        int n = 0;
        if (k == K_PSNO) {
            itoa_u((uint32_t)v + 1u, b);
            return;
        }
        while (PL[v & 3][n]) {
            b[n] = PL[v & 3][n];
            n++;
        }
        b[n] = 0;
        return;
    }
    if (k == K_ASTY || k == K_ASNO || k == K_ASOC) {
        static const char *const AK[5] = {"Rest", "Note", "Accent", "Slide", "Acc+Slide"};
        const int v = knob_get(k);
        const char *s = k == K_ASTY ? AK[v] : 0;
        int n = 0;
        if (!s) {
            itoa_u((uint32_t)v, b);
            return;
        }
        while (s[n]) {
            b[n] = s[n];
            n++;
        }
        b[n] = 0;
        return;
    }
    if (k == K_STR || k == K_STP || k == K_STV) {
        static const char *const RN[8] = {"Off", "x2", "x3", "x4", "x6", "Flam", "Swell 3", "Swell 4"};
        static const char *const LN[4] = {"Normal", "Ghost", "Soft", "Accent"};
        const int v = knob_get(k);
        const char *s = k == K_STR ? RN[v] : k == K_STV ? LN[v] : 0;
        int n = 0;
        if (!s) {
            itoa_u((uint32_t)v, b);
            return;
        }
        while (s[n]) {
            b[n] = s[n];
            n++;
        }
        b[n] = 0;
        return;
    }
    if (k >= K_FXP) {
        fxp_text(k, b);
        return;
    }
    if (k >= K_FXF) {
        int v = ui.fxk[k - K_FXF], n = 0;
        if (k == K_FXF) {                        /* "LP 40", "HP 40", or off in the dead zone */
            if (v > -3 && v < 3) {
                b[0] = 'O';
                b[1] = 'F';
                b[2] = 'F';
                b[3] = 0;
                return;
            }
            b[n++] = v < 0 ? 'L' : 'H';
            b[n++] = 'P';
            b[n++] = ' ';
            v = v < 0 ? -v : v;
            v *= 2;
        }
        itoa_u((uint32_t)v, b + n);
        return;
    }
    if (k == K_PCOND) {                          /* the lane chosen's condition: its two letters, then the condition */
        char c[16];
        int n = 0;
        const char *s = LANE_SHORT[ui.lane % EN_NLANE];
        b[n++] = s[0];
        b[n++] = s[1] ? s[1] : ' ';
        b[n++] = ' ';
        en_param_text(p, proj.par[p], c);
        for (k = 0; c[k] && n < 9; k++)
            b[n++] = c[k];
        b[n] = 0;
        return;
    }
    if (p >= 0)
        en_param_text(p, proj.par[p], b);
    else
        b[0] = 0;
}

#define CM_LOOP_16 2                            /* P_CM_LOOP: 4 << loop slots */
static int cm_loop_len(void) { return 4 << proj.par[P_CM_LOOP]; }   /* the pluck loop's steps, 4 to 64 */
static void ps_hold(int loop)                   /* the pluck line held: deja vu's loop as sixteenths (4 << loop of them), every note the same next time, and kept with the piece */
{
    if (proj.par[P_CM_RATE] != 3)
        knob_set(P_CM_RATE, 3);
    if (proj.par[P_CM_LOOP] != loop)
        knob_set(P_CM_LOOP, loop);
    if (proj.par[P_CM_VU] != 100)
        knob_set(P_CM_VU, 100);
    if (!proj.par[P_CM_LOCK]) {                  /* (set here, not through knob_set: its freeze hook calls this) */
        proj.par[P_CM_LOCK] = 1;
        en_set(P_CM_LOCK, 1);
    }
}
static void ps_freeze(void) { ps_hold(CM_LOOP_16); }   /* (the step pages edit sixteen) */
static void knob_set(int k, int v)
{
    int lo, hi, p = knob_par(k);
    if (k == P_CM_LOCK && v && !proj.par[P_CM_LOCK]) {   /* freezing the pluck line: the loop's terms first */
        ps_freeze();
        return;
    }
    if (k == K_PSNO || k == K_PSLV) {            /* the pluck's step chosen: its rung or its level; an edit freezes the line */
        const int s = ui.pstp & 15;
        int rung = en_cm_rung[s], lvl = en_cm_lvl[s];
        if (k == K_PSNO)
            rung = v < 0 ? 0 : v > 15 ? 15 : v;
        else
            lvl = v < 0 ? 0 : v > 3 ? 3 : v;
        ps_freeze();
        en_pluck_step(s, rung, lvl);
        return;
    }
    if (k == K_MXT) {
        ui.mix_trk = (uint8_t)(v < 0 ? 0 : v > 4 ? 4 : v);
        return;
    }
    if (k == K_GENRE) {                          /* the style: the knob walks the styles' order and wraps, dawn back to dusk */
        const int g = en_style_at(v);
        if (g != (ui.genre_q ? ui.genre_q - 1 : style_ahead()))
            genre_goto(g);
        return;
    }
    if (k == K_DJ) {                             /* the auto-DJ: right on, left off (the GLO map's F5 and PERFORM show the same) */
        v = v > 0;
        if (v != ui.dj_on)
            dj_switch(v);
        return;
    }
    if (k == K_BFT) {                            /* the bass filter's type: the piece's, stored with it (the recordings object) */
        v = v < 0 ? 0 : v > EN_BF_N - 1 ? EN_BF_N - 1 : v;
        if (v != proj.bft) {
            proj.bft = (uint8_t)v;
            en_bass_filter(v);
        }
        return;
    }
    if (k == K_SUBM) {                           /* how much the sub moves: the piece's, stored with it (the recordings object) */
        v = v < 0 ? 0 : v > 100 ? 100 : v;
        if (100 - v != proj.sub_flat) {
            proj.sub_flat = (uint8_t)(100 - v);
            en_sub_depth(v);
        }
        return;
    }
    if (k == K_KEYS) {                           /* the part the keys play: the player's, kept across pieces, not stored (a part's page sets it too) */
        keys_to(v < 0 ? 0 : v > NJV - 1 ? NJV - 1 : v);
        return;
    }
    if (k == K_DJLEN || k == K_SHAPE) {          /* the auto-DJ's settings (its settings page shows the same): kept */
        uint8_t *s = k == K_DJLEN ? &ui.dj_len : &ui.dj_shape;
        const int hi = k == K_DJLEN ? 4 : 100;
        v = v < 0 ? 0 : v > hi ? hi : v;
        if (v != *s) {
            *s = (uint8_t)v;
            ui.set_dirty = 1;
        }
        return;
    }
    if (k == K_MIX) {                            /* the MIX fader: the player's, kept across pieces, never stored */
        v = v < 0 ? 0 : v > 100 ? 100 : v;
        if (v != ui.mix) {
            ui.mix = (uint8_t)v;
            en_mix(v);
        }
        return;
    }
    if (k == K_SCALE) {                          /* the scale: the notes' pool with it */
        v = v < 0 ? 0 : v > EN_NMODES - 1 ? EN_NMODES - 1 : v;
        if (v != proj.par[P_MODE] || proj.pool != EN_MODE_POOL[v])
            set_mode(v);
        return;
    }
    if (k == K_ACT || k == K_ACD) {              /* one value, kind * 5 + direction: 0 Style, 1 off, 5 .. 44 the eight kinds */
        const int cur = proj.par[P_AC_RESP], ty = k == K_ACT ? (v < 0 ? 0 : v > 9 ? 9 : v) : (cur ? cur / 5 + 1 : 0), dr = k == K_ACD ? (v < 0 ? 0 : v > 4 ? 4 : v) : (cur >= 5 ? cur % 5 : 3);
        if (k == K_ACD && cur < 5)                /* (no answer: the direction has nothing to turn) */
            return;
        knob_set(P_AC_RESP, ty >= 2 ? (ty - 1) * 5 + dr : ty);
        return;
    }
    if (k == K_GRT) {
        ui.lane = (uint8_t)(v < 0 ? 0 : v > EN_NLANE - 1 ? EN_NLANE - 1 : v);
        return;
    }
    if (k == K_GRA) {                            /* every lane's density at once */
        int l;
        v = v < 0 ? 0 : v > 100 ? 100 : v;
        ui.gr_all = (uint8_t)v;
        for (l = 0; l < EN_NLANE; l++)
            knob_set(P_DENS + l, v);
        return;
    }
    if (k == K_ASTY || k == K_ASNO || k == K_ASOC) {   /* the acid's step chosen: its kind, note or octave; an edit freezes the line */
        const int s = ui.astp & 15;
        int kind, note, oct;
        as_sync();
        kind = as_kind(s);
        note = ui.as_off[s];
        oct = ui.as_oct[s];
        if (k == K_ASTY)
            kind = v < 0 ? 0 : v > 4 ? 4 : v;
        else if (k == K_ASNO)
            note = v < 0 ? 0 : v > 11 ? 11 : v;
        else
            oct = v < 0 ? 0 : v > 3 ? 3 : v;
        as_put(s, note, oct, kind);
        return;
    }
    if (k == K_STR || k == K_STP || k == K_STV) {   /* the chosen step's trick: ratchet (bits 0-2), push (3-5), level (6-7) */
        const int sh = k == K_STR ? 0 : k == K_STP ? 3 : 6, mx = k == K_STV ? 3 : 7;
        volatile uint8_t *m = &en_mod[ui.lane % EN_NLANE][ui.stp & 15];
        v = v < 0 ? 0 : v > mx ? mx : v;
        if ((int)(*m >> sh & (uint8_t)mx) != v) {
            *m = (uint8_t)((*m & ~(mx << sh)) | v << sh);
        }
        return;
    }
    if (k >= K_FXP) {
        fxp_set(k, v);
        return;
    }
    if (k >= K_FXF) {                            /* the FX knobs: the engine's, never stored */
        knob_range(k, &lo, &hi);
        v = v < lo ? lo : v > hi ? hi : v;
        if (v != ui.fxk[k - K_FXF]) {
            ui.fxk[k - K_FXF] = (int8_t)v;
            en_fxk(k - K_FXF, v);
        }
        return;
    }
    if (p < 0)
        return;
    knob_range(k, &lo, &hi);
    v = v < lo ? lo : v > hi ? hi : v;
    if (W_LIVE)
        wander_release(p);                       /* (a knob the player turns is the player's) */
    if (v == proj.par[p]) {
        if (W_LIVE)
            wander_send(p);                      /* (a FLIP's sound or offset let go: the engine back to the piece's) */
        return;
    }
    proj.par[p] = (int16_t)v;
    en_set(p, mood_val(p, v));
    if (en_par_global(p))
        project_globals();                       /* the player's: stored at once */
    if (p == P_BLANK && v && ui.w_mute) {        /* the composer off: no part sits out but by the arrangement */
        ui.w_mute = 0;
        trk_send();
    }
    if (p == P_BLANK && !v)
        composer_on();
}

/* knob acceleration by speed (X0X's): a few clicks are one step each however quick, so small
 * corrections stay exact; a longer quick turn speeds up to 8 a detent, so half a turn sweeps 0-100.
 * Small ranges never accelerate. */
static uint8_t accel_off;              /* the host simulator's "spin": exact steps */
static int32_t accel(int role, int32_t s, int range)
{
    uint32_t now = plat_ms(), dt = now - ui.enc_t[role], a = (uint32_t)(s < 0 ? -s : s), m;
    ui.enc_t[role] = now;
    if (!a)
        return s;
    if (a > 1)
        dt /= a;                                      /* per detent */
    ui.enc_run[role] = (uint8_t)(dt < 60u ? (ui.enc_run[role] + a > 255u ? 255u : ui.enc_run[role] + a) : a);
    if (range <= 24 || accel_off || ui.enc_run[role] < 4u)
        return s;
    m = dt < 12u ? 8u : dt < 25u ? 5u : dt < 45u ? 3u : 1u;
    if (range < 100 && m > 3u)
        m = 3u;
    return s * (int32_t)m;
}

static void turn(int role, int k, int32_t e)
{
    int lo, hi;
    if (!e || k == K_NONE)
        return;
    knob_range(k, &lo, &hi);
    knob_set(k, knob_get(k) + accel(role, e, hi - lo));
}

static void pat_name(int i, char *t);

/* --------------------------------------------------------------- auto-DJ --- */
/* On (GLO held, F5): the sections run by themselves, on the bar clock. A groove (8, 16 or 32 bars, F#5), with a
 * fill or the next part now and then at its phrase ends; the bar before it ends a drum fill; then one of four ways
 * on (dj_way): the full breakdown (half as long, 4 bars at least), a build (four bars, the engine dropping by
 * itself) and the groove again; a bar or two of breakdown straight into the drop; two bars of breakdown and the
 * build; or no breakdown at all, the groove going on in its next part. With new pieces on (G5), the next piece comes
 * in on that fill's bar and always gets a breakdown, so the breakdown and the drop belong to it. It follows the
 * engine's section, so SAVE pressed by hand just moves it on from there. */
#define SAVE_NFILL 7                             /* the first seven black keys: the fills (the engine's kinds, the kick out last); then the specials, then FLIP */
#define NFILL 8                                  /* the engine's fill kinds (FILL_NAME): the black keys' seven and THIN, on the white key after the sections */
#define FILL_NOW 0x10                            /* (ui.fill_q: the fill asked for is playing) */
#define FILL_KICK (SAVE_NFILL - 1)               /* the kick out, the last of the black keys' fills */
#define FILL_THIN 7                              /* THIN: the bar's end to the kick, the snare and the clap */
static int dj_rand(int n);
static int dj_fill(int kick_out, int edge)       /* the auto-DJ's fill: the style's pick (THIN among its gestures), now and then the kick out where it may,
                                                  * and at a groove's last bar (edge) now and then THIN */
{
    int r;
    if (!kick_out && !edge)
        return 0;
    r = dj_rand(SAVE_NFILL);
    return kick_out && r == 0 ? FILL_KICK : edge && r == 1 ? FILL_THIN : 0;
}
static void fill_ask(int kind)                  /* a drum fill of FILL_NAME's kind on the next bar line, noted so the screens can show it waiting */
{
    en_fill_kind(kind);
    if (en_playing)
        ui.fill_q = (uint8_t)(kind + 1);
}
static int dj_rand(int n)                       /* 0 .. n-1 (root 0: the clock stirred into each) */
{
    uint32_t r = dj_rng;
    if (!sess_root)
        r ^= plat_ms();
    r ^= r << 13;
    r ^= r >> 17;
    r ^= r << 5;
    dj_rng = r;
    return (int)(r % (uint32_t)n);
}
static void dj_roll_rounds(void)                /* the rounds the piece coming in gets: Pieces' range, plain random */
{
    const int lv = ui.dj_rounds % 3u, lo = DJ_ROUNDS_LO[lv];
    ui.dj_nr = (uint8_t)(lo + dj_rand(DJ_ROUNDS_HI[lv] - lo + 1));
}
static int dj_part_at(int n, int g)             /* bar n of a g-bar groove opens a phrase the plan moves to the next part */
{
    return n % 8 == 0 && n / 8 < 8 && n + 1 < g && (ui.dj_parts >> (n / 8) & 1u);
}
static void dj_choose(int g, int must_break)     /* this groove's plan: a phrase now and then in the next part; it ends in the full cycle most, a short break often, no breakdown now and then (never twice running) */
{
    const int r = dj_rand(100), was_on = ui.dj_way == DJ_WAY_ON;
    int p;
    ui.dj_parts = 0;
    for (p = 1; p < 8; p++)
        if (dj_rand(100) < 30)
            ui.dj_parts |= (uint8_t)(1u << p);
    {   /* SHAPE 0: full 15, short 35, a build 12, none 38 (in a hundred); 50: about 40, 28, 12, 20; 100: 65, 20, 12, 3 */
        const int sh = dj_shape_now(), full = 15 + sh / 2, shrt = full + 35 - sh * 15 / 100, bld = shrt + 12;
        ui.dj_way = r < full ? DJ_WAY_FULL : r < shrt ? DJ_WAY_SHORT : r < bld ? DJ_WAY_BUILD : DJ_WAY_ON;
    }
    if (ui.dj_way == DJ_WAY_ON && (must_break || was_on))
        ui.dj_way = DJ_WAY_SHORT;
    ui.dj_blen = (uint8_t)(ui.dj_way == DJ_WAY_FULL ? dj_break_len(g) : ui.dj_way == DJ_WAY_SHORT ? 1 + (dj_rand(3) == 0) : 2);
    ui.dj_fk = (uint8_t)(1 + dj_fill(ui.dj_way == DJ_WAY_ON, 1));   /* the last bar's fill (no breakdown to come: the kick out too) */
}
static void sec_ask(int cmd)                    /* a section from the next bar, held as asked until the engine takes it, so the plan on the screen never
                                                 * drops it for the block between */
{
    en_section(cmd);
    ui.sec_ask = (uint8_t)(en_playing ? cmd + 1 : 0);
    ui.sec_ask_bar = en_bars;
}
static void dj_next_part(void)                  /* the groove's next part, A B C round (from the intro or the outro, A) */
{
    sec_ask(en_part == EN_PART_A ? EN_CMD_B : en_part == EN_PART_B ? EN_CMD_C : EN_CMD_A);
}
/* the DJ's arc, a step each round around the player's settings, bouncing at its ends so a long run never settles: the groove a length
 * shorter or longer now and then; SHAPE and CHANGE's amount up to 20 either way */
static void dj_arc(void)
{
    if (dj_rand(2))
        ui.dj_gstep = (int8_t)w_bounce(ui.dj_gstep + (dj_rand(2) ? 1 : -1), -1, 1);
    ui.dj_shoff = (int8_t)w_bounce(ui.dj_shoff + dj_rand(21) - 10, -20, 20);
    ui.dj_eoff = (int8_t)w_bounce(ui.dj_eoff + dj_rand(21) - 10, -20, 20);
}
static int dj_next_piece(void)                  /* the next piece: one of the style's not played since the round of pieces began, never the one playing */
{
    int left[NPIECES], n = 0, i;
    ui.dj_order |= (uint16_t)(1u << proj.piece);
    for (i = 0; i < NPIECES; i++)
        if (!(ui.dj_order >> i & 1u))
            left[n++] = i;
    if (!n) {                                    /* (all played: a new round of pieces) */
        ui.dj_order = (uint16_t)(1u << proj.piece);
        for (i = 0; i < NPIECES; i++)
            if (i != proj.piece)
                left[n++] = i;
    }
    return left[dj_rand(n)] + 1;
}
/* the root walk (Key: WALK): a piece the DJ brings in sounds a fourth or a fifth from the root heard before, one that its scale pool has; the
 * piece's own root stays as it is stored */
static void dj_walk_root(int was, uint16_t pool)
{
    const int a = dj_rand(2) ? 5 : 7, b = 12 - a, step = pool >> a & 1u ? a : pool >> b & 1u ? b : 0, to = (was + step) % 12;
    ui.dj_walk = (uint8_t)((to - proj.par[P_ROOT] + 12) % 12);
    if (ui.dj_walk)
        en_set(P_ROOT, to);
}
#include "mix.c"
static void dj_mix(int g)                       /* the piece's last round: its groove ends into a mix with the next piece, through the OUTRO three times in
                                                  * four, else through the breakdown and build (when they make 8 bars) */
{
    const int to = dj_next_piece() - 1, brk = dj_break_bars() + en_build_bars();
    if (dj_rand(4) == 0 && brk >= 8)
        mx_start(to, MX_BREAK, brk, 1);
    else
        mx_start(to, MX_OUTRO, g, 1);
}
static void dj_groove_start(int rounds)         /* a round done, a groove begun: how it ends is chosen now, so the forecast shows it from its first bar */
{
    if (sess_root)                               /* the auto-DJ's change: a climb */
        dj_rng = climb(EN_SD_DJ);
    ui.dj_round++;
    ui.roll_due = 1;
    ui.dj_n = 0;
    dj_arc();
    dj_choose(DJ_G(), ui.dj_piece && ui.dj_round + 1 >= rounds);
}
static void dj_bar(void)                       /* a new bar (while playing) */
{
    const int g = DJ_G(), b = dj_break_len(g), rounds = ui.dj_nr ? ui.dj_nr : 1;
    const int ph = en_sec == EN_SEC_GROOVE ? 0 : en_sec == EN_SEC_BREAK ? 1 : 2;
    if (ph != ui.dj_phase) {                   /* the engine moved on (the DJ's request, or SAVE): so does the count */
        if (ph == 0)
            dj_groove_start(rounds);           /* back in the groove */
        if (ph == 1 && (ui.dj_way == DJ_WAY_ON || !ui.dj_blen))   /* a breakdown from SAVE, or in a groove planned to go on: the DJ's usual length, then the build */
            ui.dj_way = DJ_WAY_FULL, ui.dj_blen = (uint8_t)b;
        if (ph == 1 && ui.dj_way == DJ_WAY_FULL)
            ui.dj_blen = (uint8_t)dj_full_bars(ui.dj_blen, en_phrase_bar());
        ui.dj_phase = (uint8_t)ph;
        ui.dj_n = 0;
    }
    if (en_intro_k < 1.0f || en_open_left || (ph == 0 && !ui.dj_n && en_phrase_bar() != 0)) {   /* the intro (or the style's opening), then to a phrase's first bar: the groove counts from there */
        ui.dj_n = 0;
        return;
    }
    ui.dj_n++;
    if (ph == 0 && ui.dj_n == 1) {             /* a groove's first bar: a round's start rolls pattern 1's top, except in a piece's first groove */
        if (ui.roll_due && !ui.roll_fresh && roll_free(0))
            groove_roll();
        ui.roll_due = ui.roll_fresh = 0;
    }
    if (ph == 0) {                             /* the ramp: the tempo up over the first half of the piece's rounds of groove and back down over the second, on the player's tempo */
        int off = 0;
        if (ui.dj_ramp) {
            const int bpm = RAMP_BPM[ui.dj_ramp % 5u], total = rounds * g, prog = ((int)ui.dj_round * g + (int)ui.dj_n) % total;
            off = bpm * (prog * 2 <= total ? prog * 2 : (total - prog) * 2) / total;
        }
        if (off != ui.dj_toff) {
            ui.dj_toff = (int8_t)off;
            wander_send(P_TEMPO);
        }
    }
    if (ph == 0) {
        const int new_piece = ui.dj_piece && !composer_off() && ui.dj_round + 1 >= rounds;   /* the piece's last round: the next piece follows its drop (the composer off: the player's piece stays) */
        const int gend = dj_groove_end(g);
        if (!ui.dj_fk)                         /* (the auto-DJ turned on in a groove: its last bar's fill chosen now) */
            ui.dj_fk = (uint8_t)(1 + dj_fill(0, 1));
        if (ui.dj_n == (uint16_t)(gend - 1)) { /* the fill is the LAST bar of the groove (asked a bar ahead: the engine starts it on the bar line); the way on follows at once */
            fill_ask(ui.dj_fk - 1);        /* (the one the plan has shown since the groove began) */
            if (new_piece && !ui.piece_q)
                dj_mix(g);
        } else if (ui.dj_n % 4u == 3u && dj_rand(100) < (ui.dj_n % 8u == 7u ? 35 : 12)) {
            fill_ask(dj_fill(1, 0));           /* a phrase's last bar: now and then a fill or the kick out */
        } else if (dj_part_at(ui.dj_n, g) && !en_sec_req) {
            dj_next_part();                    /* a new phrase in the next part, as planned */
        }
        if (ui.dj_n >= (uint16_t)gend && !en_sec_req) {
            if (ui.dj_way == DJ_WAY_ON) {      /* no breakdown: the groove goes on in its next part, a round done */
                dj_next_part();
                dj_groove_start(rounds);
            } else {
                sec_ask(EN_CMD_BREAK);
            }
        }
    } else if (ph == 1) {
        if (ui.dj_n >= (uint16_t)ui.dj_blen && !en_sec_req) {
            sec_ask(ui.dj_way == DJ_WAY_SHORT ? EN_CMD_DROP : EN_CMD_BUILD);
            ui.dj_blen = 0;
        }
    }
}
static void dj_tick(void)                    /* each new bar while playing: a scene waiting, the auto-DJ's count */
{
    static uint8_t last = 255;
    uint8_t p = en_drum_pos;
    if (ui.pat_rev && ui.pat_up && (!en_playing || en_pat_now == ui.pat_held)) {   /* a held pattern, let go: the one before, from the next bar */
        char t[16];
        knob_set(P_PATTERN, ui.pat_rev - 1);
        pat_name(ui.pat_rev - 1, t);
        say(t, en_playing ? "BACK, NEXT BAR" : 0);
        ui.pat_rev = ui.pat_up = 0;
    }
    {   /* the intro's length to the engine when the setting changes (and once at boot) */
        static uint8_t isent = 255;
        if (ui.intro != isent) {
            isent = ui.intro;
            en_intro(INTRO_S[ui.intro % 5u]);
        }
    }
    if (!en_playing) {
        last = 255;
        ui.fill_q = 0;
        ui.flip_taps = 0;
        ui.dj_hold = 0;
        return;
    }
    if (p != last) {
        if (p == 0 && last != 255) {
            ui.fill_q = (uint8_t)(ui.fill_q && !(ui.fill_q & FILL_NOW) ? ui.fill_q | FILL_NOW : 0);   /* the fill asked for plays this bar; the one played is over */
            if (ui.dj_on && !ui.dj_hold && !mixing())
                dj_bar();
            wander_bar();
        }
        last = p;
    }
}

/* the key change on the drop (the DROP page: SAME, +2, +3, +5, +7 semitones): when a breakdown or a build gives way to the groove, the
 * root rises for the round; the next breakdown (or a stop, or another piece) puts it back. The engine alone moves; the piece's
 * own root (the Global page) stays. */
static void key_tick(void)
{
    const int sec = en_playing ? en_sec : EN_SEC_GROOVE, sh = KEY_SH[ui.key_set % 6];
    if (sec != ui.sec_last) {
        if (sec == EN_SEC_GROOVE && ui.sec_last != EN_SEC_GROOVE && sh && en_playing && !ui.key_on) {
            char t[8] = "+0";
            ui.key_on = 1;
            en_set(P_ROOT, (proj.par[P_ROOT] + ui.dj_walk + sh) % 12);
            t[1] = (char)('0' + sh);
            say("KEY CHANGE", t);
        } else if (sec == EN_SEC_BREAK && ui.key_on) {
            ui.key_on = 0;
            en_set(P_ROOT, (proj.par[P_ROOT] + ui.dj_walk) % 12);
        }
        ui.sec_last = (uint8_t)sec;
    }
    if (!en_playing && ui.key_on) {
        ui.key_on = 0;
        en_set(P_ROOT, (proj.par[P_ROOT] + ui.dj_walk) % 12);
    }
}

/* ------------------------------------------------------------- the pool --- */
static void toggle_note(int pc)                 /* a key: its note in or out of the scale */
{
    int rel = (pc - sound_root() + 12) % 12;
    uint32_t p = proj.pool ^ (1u << rel);
    if (rel == 0) {
        say("THE ROOT STAYS", "(GLOBAL)");
        return;
    }
    if (pool_count(p) < 3) {
        say("3 NOTES", "AT LEAST");
        return;
    }
    proj.pool = (uint16_t)p;
    en_pool(p);
    say(p >> rel & 1u ? "ADDED" : "REMOVED", EN_NOTE_NAME[pc]);
}

static void set_mode(int m)
{
    m = (m % EN_NMODES + EN_NMODES) % EN_NMODES;
    proj.par[P_MODE] = (int16_t)m;
    proj.pool = EN_MODE_POOL[m];
    en_set(P_MODE, m);
    en_pool(proj.pool);
    say("SCALE", EN_MODE_NAME[m]);
}

static void caps(char *d, const char *s, int n);

/* the piece's title (dk_styles.h): "the lake took a breath" */
static const char *piece_title(void) { return en_piece_title_g(proj.genre, proj.piece); }

static void set_piece(int i)                    /* the piece playing kept as it is; piece i as it was left */
{
    if (ui.rec_keys)
        rec_stop();
    ui.dj_round = 0;                             /* (the auto-DJ's rounds and its ramp start over with the piece) */
    dj_roll_rounds();
    ui.dj_toff = 0;
    ui.own_ok = 0;                               /* (its own drums are what it loads) */
    ui.dj_walk = 0;                              /* (the root walk sets the key after, for a piece the DJ brings in) */
    dv_restore();                                /* (CHANGE's rolls off the piece left, before it is kept) */
    roll_restore();                              /* (and the rolling window's refills) */
    wander_state_clear(7);                       /* (a new piece starts clean: what FLIP and CHANGE put on the old one goes, its layers too) */
    ui.ch_part = EN_PART_INTRO;                  /* (its first turn is its start: CHANGE waits for the next) */
    if (ui.w_mute) {
        ui.w_mute = 0;
        trk_send();
    }
    ui.w_n = 0;
    project_piece(i);
    ui.key_on = 0;                               /* (project_apply puts the key back) */
    project_apply();
    mood_apply();
    piece_press(EN_SD_PIECE, 1);                 /* its pressing, or a new piece: a climb */
    en_regrow();
    en_open();                                   /* (while playing, a piece of a style with an opening plays it out before its groove; the auto-DJ's too) */
    {
        char t[12] = "PIECE ";
        caps(t + 6, now_name(), 4);
        say(t, 0);                               /* (its title on the white label; STORED or FACTORY is on the Global page) */
        label_show();
    }
}

/* DARK-1: pick a genre and a piece directly (the browser's preset list; the same two steps the UI's genre and piece controls take).
 * ui_sel_log counts what happened, for the page's tests: [0] genre steps taken, [1] refused while a store was being written, [2] taken but the genre did not change. */
uint32_t ui_sel_log[4];
uint32_t ui_sel_ring[32][3];                     /* the last 32 genre events: ms, from, to (to | 0x100: a step of ui_select_preset; 0x200: a change seen in ui_frame) */
static uint32_t ui_sel_n;
static void sel_note(uint32_t a, uint32_t b)
{
    uint32_t *r = ui_sel_ring[ui_sel_n++ & 31u];
    r[0] = plat_ms(), r[1] = a, r[2] = b;
}
void ui_select_preset(int g, int i)
{
    g = ((g % EN_NGENRE) + EN_NGENRE) % EN_NGENRE;
    i = ((i % NPIECES) + NPIECES) % NPIECES;
    if (g != proj.genre) {
        if (ui.store_wait) {
            ui_sel_log[1]++;
            return;                              /* the caller asks again in a moment */
        }
        sel_note(proj.genre, 0x100u | (uint32_t)g);
        genre_set(g);                            /* (the browser's list: at once, as it asks) */
        sel_note(proj.genre, 0x100u | (uint32_t)g);
        ui_sel_log[0]++;
        if (proj.genre != g)
            ui_sel_log[2]++;
    }
    set_piece(i);
}

/* the genres (GLO held + PRESETS): another bank of ten pieces, the same number playing; the bank's effects come with it
 * (the lofi one: the vinyl and the tape latched on, a gentler wobble and dust). The first bank is the one that is stored. */
static void fxs_put(int i, int v)
{
    ui.fxs[i] = (uint8_t)v;
    en_fxs(i, v);
}
static const uint8_t GENRE_FXS[12] = {EN_FXS_TP_WOW, EN_FXS_TP_FLUT, EN_FXS_TP_DRIVE, EN_FXS_TP_DULL,   /* the settings a genre sets (and a stored set leaves to it) */
                                      EN_FXS_VN_LEVEL, EN_FXS_VN_CRACK, EN_FXS_VN_HISS, EN_FXS_VN_TONE,
                                      EN_FXS_PM_DEPTH, EN_FXS_PM_REL, EN_FXS_PM_RATE, EN_FXS_PM_TGT};
static void genre_fx(int g)
{
#define SET GENRE_FXS
    /* each genre's tape, vinyl and pump settings (255: the default) and what is latched on come from dk_styles.h through the engine */
    uint8_t fx[12];
    int i;
    const int lock = en_genre_fx(g, fx);          /* 1 vinyl, 2 tape, 4 pump, 8 phaser */
    ui.fx_lock &= ~(FXB(FX_VINYL) | FXB(FX_TAPE) | FXB(FX_PUMP) | FXB(FX_PHASER));
    for (i = 0; i < 12; i++)
        fxs_put(SET[i], fx[i] == 255 ? EN_FXS_DEF[SET[i]] : fx[i]);
    ui.fx_lock |= ((lock & 1) ? FXB(FX_VINYL) : 0u) | ((lock & 2) ? FXB(FX_TAPE) : 0u) | ((lock & 4) ? FXB(FX_PUMP) : 0u) | ((lock & 8) ? FXB(FX_PHASER) : 0u);
#undef SET
}
static void genre_set(int g)                     /* the style now: its first piece, its picture in the crate */
{
    if (ui.store_wait) {                         /* a store is being written (the fade): the genre's object is the one it goes to */
        say("STORING", "ONE MOMENT");
        return;
    }
    dv_restore();                                /* (CHANGE's rolls off the piece left, before it is kept) */
    roll_restore();                              /* (and the rolling window's refills) */
    wander_state_clear(7);
    ui.ch_part = EN_PART_INTRO;                  /* (the style's first turn is its start: CHANGE waits for the next, as for a piece) */
    if (ui.w_mute) {
        ui.w_mute = 0;
        trk_send();
    }
    ui.w_n = 0;
    ui.dj_toff = 0;
    ui.own_ok = 0;
    ui.dj_walk = 0;
    ui.dj_order = 0;                             /* (a new style: a new round of pieces) */
    const int written = project_set_genre(g) == 0;
    en_genre(g);
    ui.key_on = 0;
    project_apply();
    mood_apply();
    piece_press(EN_SD_PIECE, 1);                 /* its pressing, or a new style: a climb */
    en_regrow();
    sec_ask(EN_CMD_INTRO);                    /* a new style comes in on its intro: the pad, the sub and the hats */
    en_open();                                   /* (while playing, a style with an opening plays it out before its groove) */
    ui.piece_q = 0, ui.piece_at = 0;
    genre_fx(g);
    say(en_genre_name(g), written ? 0 : "NOT WRITTEN");
    crate_until = plat_ms() + 1500u;
    label_show();                                /* (its first piece's title, after the picker) */
}
/* A CHOICE WHILE PLAYING (a style, a piece by hand): turning only browses. The choice locks once the knob has rested on
 * it for SEL_REST_MS, and then comes in on the next 2-bar line at least SEL_LEAD_STEPS away: 1 to 3 bars after it
 * locks, never on an odd bar. Turning again unlocks it; turning back to what plays cancels it. Stopped, it comes at once. */
#define SEL_REST_MS 2000u
#define SEL_LEAD_STEPS 16u                       /* (a bar of sixteenths) */
static uint32_t sel_land_bar(void)              /* the bar a choice locked now comes in on: even, counted from the play's start */
{
    return (en_bars + SEL_LEAD_STEPS + 31u) / 32u * 2u;
}
static int sel_due(uint32_t at)                 /* the bar before `at` is on its last step: the choice comes in now */
{
    return at && en_bars >= at * 16u;
}
static int sel_bars_left(uint32_t at)           /* bars until a locked choice comes in, counting the one playing */
{
    return at * 16u > en_bars ? (int)((at * 16u - en_bars + 15u) / 16u) : 0;
}
static int sel_take(void)                       /* SAVE tapped while a style or piece is browsed: it locks now and comes on the next 2-bar line */
{
    const uint32_t at = en_bars / 32u * 2u + 2u;
    char u[12] = "PIECE ";
    if (!en_playing)
        return 0;
    if (ui.genre_q) {
        if (!ui.genre_at || at < ui.genre_at)
            ui.genre_at = at;
        say(en_genre_name(ui.genre_q - 1), "LOCKED");
        return 1;
    }
    if (!ui.piece_q)
        return 0;
    if (!ui.piece_at || at < ui.piece_at)
        ui.piece_at = at;
    caps(u + 6, piece_name(ui.piece_q - 1), 4);
    say(u, "LOCKED");
    ui.msg_until = plat_ms() + 60000u;
    return 1;
}
static int style_ahead(void) { return mixing() ? mx.g : proj.genre; }   /* the style the music is going to: a mix's, else the one playing */
static void genre_goto(int g)                    /* playing, the style is browsed, then locks and waits for its bar; stopped, it comes now */
{
    if (!en_playing) {
        ui.genre_q = 0;
        genre_set(g);
        return;
    }
    ui.genre_q = (uint8_t)(g == style_ahead() ? 0 : g + 1);
    ui.genre_t = plat_ms(), ui.genre_at = 0;
    say(en_genre_name(g), g == style_ahead() ? "STAYS" : "CUEING");
    ui.msg_until = plat_ms() + 60000u;           /* until it comes */
    crate_until = plat_ms() + (ui.genre_q ? 60000u : 1500u);   /* the picker follows the turns, and stays up until the style comes */
}
static void genre_step(int d)                    /* GLO + PRESETS: the next style from the one waiting, if one is */
{
    genre_goto(en_style_at(en_style_pos(ui.genre_q ? ui.genre_q - 1 : style_ahead()) + d));
}

/* into flash now. Writing it stops the chip a moment (it runs from the same flash), so while the music
 * plays it fades out (en_hush), holds still while the store is written, and fades back in where it was:
 * a short pause, not a cut. Stopped: at once. */
static void store_now(const char *done)
{
    int i;
    if (ui.store_wait && ui.store_kind == 4) {   /* a restore is waiting for its fade: a store here would take its place and wedge it */
        say("RESTORING", "ONE MOMENT");
        return;
    }
    for (i = 0; done[i] && i < (int)sizeof ui.store_msg - 1; i++)
        ui.store_msg[i] = done[i];
    ui.store_msg[i] = 0;
    ui.store_kind = 0;
    if (en_playing && !plat_store_seamless()) {
        en_hush(1);
        ui.store_wait = 1;
        ui.store_t = plat_ms();
        say("STORING", 0);
    } else {
        say(ui.store_msg, project_flush() == 0 ? 0 : "NOT WRITTEN");
    }
}
static void settings_save(void);
static const uint8_t *rs_buf;                    /* a restore waiting to be written (backup_proto.h): the object, its bytes and how long */
static uint32_t rs_obj, rs_len;
static uint8_t rs_state;                         /* 0 none, 1 waiting for the music to fade, 2 written, 3 not written */
/* an autosave while the music plays: the same fade out, write, fade in (the write stops the chip, so unfaded it is a crack and an xrun);
 * kind 1: the effects' and performing settings; 2: the theme, Tune, MIDI out */
static void voices_save(void);
static void quiet_write(int kind)
{
    if (!en_playing || plat_store_seamless()) {  /* (seamless: the audio goes on through the write, nothing to fade) */
        if (kind == 1)
            settings_save();
        else if (kind == 3)
            voices_save();
        else
            project_flush_globals();
        return;
    }
    ui.store_msg[0] = 0;
    ui.store_kind = (uint8_t)kind;
    en_hush(1);
    ui.store_wait = 1;
    ui.store_t = plat_ms();
}
static void store_tick(int force)               /* the music faded out (or long enough): write, then back in */
{
    static uint32_t hushed_at;
    if (!ui.store_wait) {
        hushed_at = 0;
        return;
    }
    if (!force) {
        if (!en_hushed && plat_ms() - ui.store_t < 150u)
            return;
        if (en_hushed) {                         /* faded right out in the render: the audio already queued still plays out (about two halves), and a write
                                                  * stops the chip for ~20 ms: wait it out, or the last of the fade loops through the write as a click */
            if (!hushed_at)
                hushed_at = plat_ms();
            if (plat_ms() - hushed_at < 35u)
                return;
        }
    }
    hushed_at = 0;
    ui.store_wait = 0;
    if (ui.store_kind == 1) {
        settings_save();
    } else if (ui.store_kind == 3) {
        voices_save();
    } else if (ui.store_kind == 2) {
        project_flush_globals();
    } else if (ui.store_kind == 4) {
        rs_state = plat_store_restore(rs_obj, rs_buf, rs_len) == 0 ? 2 : 3;
    } else {
        const int r = project_flush();
        if (ui.store_msg[0])
            say(ui.store_msg, r == 0 ? 0 : "NOT WRITTEN");
    }
    ui.store_kind = 0;
    en_hush(0);
}

/* RESTORE (backup_proto.h, main_fm1.c): an object from a backup, checked as the loaders check it, then written (the music fades out for it as for any store).
 * Afterwards nothing else is written until the unit restarts: what is in RAM is the old state. */
void ui_restore_start(uint32_t obj, const uint8_t *b, uint32_t len)
{
    if (ui.store_wait)
        store_tick(1);
    rs_obj = obj, rs_buf = b, rs_len = len;
    rs_state = 1;
    ui.store_kind = 4;
    if (en_playing && !plat_store_seamless()) {
        en_hush(1);
        ui.store_wait = 1;
        ui.store_t = plat_ms();
        say("RESTORING", 0);
    } else {
        rs_state = plat_store_restore(rs_obj, rs_buf, rs_len) == 0 ? 2 : 3;
        ui.store_kind = 0;
        say("RESTORING", rs_state == 2 ? "DONE" : "NOT WRITTEN");
    }
}
int ui_restore_state(void) { return rs_state; }

/* an update session is coming (the music already stopped): what waits for flash is written now and a store's fade is undone, since
 * ui_init afterwards starts from nothing (left alone, a store caught mid-fade keeps the output hushed and unsaved voices are lost) */
void ui_flush(void)
{
    if (ui.store_wait) {
        store_tick(1);
    }
    if (ui.vox_dirty) {
        ui.vox_dirty = 0;
        voices_save();
    }
    if (ui.set_dirty) {
        ui.set_dirty = 0;
        settings_save();
    }
    if (project_pending())
        project_flush();
    en_hush(0);
}

static int saves_locked(void)                    /* the style's saves are a later firmware's: say so, store nothing over them */
{
    if (!project_locked())
        return 0;
    say("SAVES LOCKED", "BACK UP FIRST");   /* (a later firmware's: the installer page backs them up) */
    return 1;
}

static void piece_store(void)                   /* Global, SAVE: the piece as it is heard, stored (store_val): FLIP's and CHANGE's moves become its own */
{
    char t[12] = "STORED ";
    const int pat_heard = proj.par[P_PATTERN];
    const uint16_t holds = ui.ch_seqm;
    int16_t held[NWQ];
    int p, s;
    if (saves_locked())
        return;
    for (s = 0; s < NWQ; s++)
        held[s] = (int16_t)wander_val(W_SEQ[s], proj.par[W_SEQ[s]]);
    for (p = 0; p < P_NPARAMS; p++)
        proj.par[p] = (int16_t)store_val(p);     /* (a knob inside its range: SAVE after SAVE never walks it out of the style) */
    ui.mood = 50;                                /* (the mood is in the piece now: the same sound, and the same after a reboot) */
    ui.dj_walk = 0;                              /* (and the key heard) */
    if (W_LIVE)
        wander_state_clear(1 | 2 | 4);
    if (holds) {                                 /* CHANGE's holds play on, and the next turn brings back the values stored */
        for (s = 0; s < NWQ; s++)
            if (holds >> s & 1u) {
                ui.w_seq[s] = (int16_t)(held[s] == proj.par[W_SEQ[s]] ? -1 : held[s]);
                ui.ch_seqv[s] = -1;
            }
        ui.ch_seqm = holds;
        ui.w_dice = 1;
    }
    ui.own_ok = 0;                               /* (the drums as they are become its own) */
    ui.lines_moved = 0;                          /* (and FLIP's and CHANGE's lines) */
    ui.rolled = 0;                               /* (the refills and rolls too: stored as they play) */
    if (!(proj.recd & RECD_CHORDS))
        en_chords_pack(proj.chl);                /* the chords heard: the piece starts from them (looping or walking on, as it was) */
    dv_swap();                                   /* (stored without CHANGE's rolls: they are this part's, and play on) */
    project_piece_save();
    dv_swap();
    if (ui.pat_rev)
        proj.par[P_PATTERN] = (int16_t)pat_heard;   /* (a held pattern plays on until its key is let go) */
    wander_send(P_BASS);                         /* (the store moved the level to the bass sound heard: it is home now) */
    en_bass_home();
    caps(t + 7, now_name(), 4);
    store_now(t);
}

static void piece_factory(void)                 /* Global, SAVE held: back to the factory settings */
{
    char t[12] = "FACTORY ";
    if (saves_locked())
        return;
    roll_restore();
    project_piece_factory();
    ui.lines_moved = 0;                          /* (it regrows from its recipe: the lines are its own) */
    project_apply();
    mood_apply();
    piece_press(EN_SD_REGROW, 0);                /* the regrow: a climb, a new pressing */
    en_regrow();
    caps(t + 8, now_name(), 4);
    store_now(t);
}

/* ------------------------------------------------------------ the kit --- */
static int seq_pat(void) { return proj.par[P_PATTERN]; }   /* the pattern the sequencer edits: the one chosen */
static void seq_trick(int k, int32_t e)         /* SEL + K1: the lane as a Euclidean pattern of n hits in 16; K2: turned round; K3: how likely a hit is to sound */
{
    char t[20];
    const int l = ui.lane;
    int n = ui.eu_n[l], r = ui.eu_r[l];
    if (k == 3) {                               /* K4: the lane's length, 1 .. 16 steps: shorter than the bar, it runs against it */
        const int p = P_LLEN + l;
        knob_set(p, proj.par[p] + (int)e);
        itoa_u((uint32_t)proj.par[p], t);
        {
            int j = 0;
            while (t[j])
                j++;
            t[j++] = ' ', t[j++] = 'S', t[j++] = 'T', t[j++] = 'E', t[j++] = 'P', t[j++] = 'S', t[j] = 0;
        }
        say("LANE LENGTH", t);
        return;
    }
    if (k == 2) {
        const int p = P_PROB + l;
        knob_set(p, proj.par[p] + 5 * (int)e);
        itoa_u((uint32_t)proj.par[p], t);
        t[3] = 0;
        {
            int j = 0;
            while (t[j])
                j++;
            t[j++] = '%';
            t[j] = 0;
        }
        say("PROBABILITY", t);
        return;
    }
    if (k == 0)
        n = n + (int)e < 0 ? 0 : n + (int)e > 16 ? 16 : n + (int)e;
    else
        r = (r + (int)e + 16) & 15;
    ui.eu_n[l] = (uint8_t)n;
    ui.eu_r[l] = (uint8_t)r;
    en_pats[seq_pat()][l] = (uint16_t)en_euclid(n, 16, r);
    roll_keep(seq_pat());
    {
        int j = 0;
        const char *s = "EUCLID ";
        while (*s)
            t[j++] = *s++;
        itoa_u((uint32_t)n, t + j);
        while (t[j])
            j++;
        t[j++] = '/';
        t[j++] = '1';
        t[j++] = '6';
        t[j] = 0;
    }
    {
        char u[12] = "ROT ";
        itoa_u((uint32_t)r, u + 4);
        say(t, u);
    }
}

static void step_toggle(int s)                  /* a hit on or off: the lane's step s (its white key) */
{
    volatile uint16_t *p = &en_pats[seq_pat()][ui.lane];
    roll_keep(seq_pat());
    *p = (uint16_t)(*p ^ (1u << s));
}

/* ------------------------------------------------------------- shift --- */
static void pat_name(int i, char *t)            /* "PATTERN 3" */
{
    const char *p = "PATTERN ";
    while (*p)
        *t++ = *p++;
    *t++ = (char)('1' + i);
    *t = 0;
}

/* the order the dial and SEL + FX walk the settings pages in (their numbers stay: the scopes and the keys use them): Talk and Wah beside the phaser and flanger */
static const uint8_t FX_ORDER[] = {1, 2, 3, 20, 21, 4, 5, 6, 7, 8, 9, 10, 11, 22, 12, 13, 14, 15, 16, 17, 18, 23, 24, 25, 19};   /* (22: the Repeat page, with the beat effects; 23: USB & MIDI, 24: CHANGE and 25: KEYS, with the settings) */
_Static_assert(sizeof FXP / sizeof FXP[0] == NFXP && sizeof FX_ORDER == NFXP, "NFXP counts the settings pages, and the walk takes each once");
static int fx_pos(int pg)                       /* where a page is in the walk (0 ..), -1: none */
{
    int i;
    for (i = 0; i < NFXP; i++)
        if (FX_ORDER[i] == pg)
            return i;
    return -1;
}
static int fx_page_of(int fx)                   /* the edit page (1 ..) of an effect, 0: it has none */
{
    int p;
    if (fx == FX_GATE16 || fx == FX_GATE8)
        fx = FX_GATEX;
    if ((fx >= FX_RPT2 && fx <= FX_RPT32) || fx == FX_RPT8T || fx == FX_RPT16T)   /* the eight repeats share one page */
        fx = FX_RPT2;
    for (p = 0; p < NFXP; p++)
        if (FXP[p].bit == fx)
            return p + 1;
    return 0;
}
static int fx_key_page(int key)                 /* the edit page of the effect a key plays (in this bank), 0: none */
{
    const int fx = KEY_FX[fx_bank][key];
    return fx == FX_FLEX ? 19 : fx == FX_NONE ? 0 : fx_page_of(fx);
}
static void shift_key(int key)                  /* a key pressed with SEL held */
{
    char t[16];
    int i;
    if (ui.fx_menu && !ui.fx_page) {             /* in the FX menu: SEL + a key opens that effect's settings page */
        const int fx = KEY_FX[fx_bank][key];
        int pg = fx_key_page(key);
        if (fx == FX_FLEX)
            ui.flex_last = FLEX_PAT[key];
        if (pg) {
            ui.fx_page = (uint8_t)pg;
            say(FXP[pg - 1].name, "SETTINGS");
        } else {
            say(fx == FX_NONE ? "NO EFFECT" : fx == FX_FLEX ? FLEX_LABEL[FLEX_PAT[key]] : FX_LABEL[fx], "HAS NO SETTINGS");
        }
        return;
    }
    if (ui.view != V_SEQ)
        return;
    for (i = 0; i < EN_NPAT; i++)
        if (WHITE_KEY[i] == key) {               /* the sequencer, white 1-6: the pattern it edits (and plays, on the bar) */
            if (!ui.pat_rev)
                ui.pat_rev = (uint8_t)(proj.par[P_PATTERN] + 1);   /* (a tap keeps it; held, it plays only while down: the key's release says which) */
            ui.pat_key = (int8_t)key;
            ui.pat_held = (uint8_t)i;
            ui.pat_up = 0;
            ui.pat_t = plat_ms();
            knob_set(P_PATTERN, i);
            pat_name(i, t);
            say(t, en_playing && en_pat_now != i ? "NEXT BAR" : 0);
            return;
        }
    for (i = 0; i < EN_NPAT; i++)
        if (BLACK_KEY[i] == key) {               /* the sequencer, black 1-6: the pattern copied there */
            int from = seq_pat(), l;
            if (i == from) {
                say("THAT'S THIS", "PATTERN");
                return;
            }
            for (l = 0; l < EN_NLANE; l++)
                en_pats[i][l] = en_pats[from][l];
            roll_keep(i);
            pat_name(i, t);
            say("COPIED TO", t);
            return;
        }
}

/* ------------------------------------------------------------ buttons --- */
/* the tab chain along the bottom (tab_chain), and the breadcrumb's names: a tab a voice or group, with its pages */
#define NTB 9
static const struct { const char *name; char ltr; uint8_t first, n; } TB[NTB] = {
    {"TEMPO", 'T', V_TEMPO, 1}, {"PAD", 'P', V_PAD, 4}, {"BASS", 'B', V_DRONE, 5}, {"LEAD", 'L', V_ACID, 5}, {"PLUCK", 'K', V_CMEL, 4},
    {"DRUMS", 'R', V_DRUMS, 8}, {"SPACE", 'S', V_SPACE, 2}, {"MIX", 'M', V_MASTER, 2}, {"GLOBAL", 'G', V_GLOBAL, 1}};
static int nm_eq(const char *a, const char *b)   /* two names the same */
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}
static int view_adv(int v)                      /* a page only Advanced shows: the envelopes and LFOs, the links, the feel, the phrase, the master and the second pluck pages */
{
    return v == V_PADENV || v == V_PADLFO || v == V_DRENV || v == V_DRLFO || v == V_ACENV || v == V_CMEL2 || v == V_CMVU || v == V_LINKS ||
           v == V_STEPS || v == V_FEEL || v == V_PHRASE || v == V_MASTER;
}
static int page_part(int v)                     /* the part page v belongs to (JV_*), or -1 */
{
    static const int8_t TAB_PART[NTB] = {-1, JV_PAD, JV_BASS, JV_ACID, JV_PLUCK, JV_DRUMS, -1, -1, -1};
    int t;
    if (v == V_SEQ)
        return JV_DRUMS;
    for (t = 0; t < NTB; t++)
        if (v >= TB[t].first && v < TB[t].first + TB[t].n)
            return TAB_PART[t];
    return -1;
}
static void set_view(int v)
{
    int g;
    if (v == V_TEMPO || v == V_PERF)
        ui.home_v = (uint8_t)v;
    if (page_part(v) >= 0)                       /* a part's page: the keys play that part (and KEYS shows it) */
        keys_to(page_part(v));
    for (g = 0; g < NGROUP; g++)                 /* remembered: the page last on in its group */
        if (v >= GROUP[g].first && v < GROUP[g].first + GROUP[g].n)
            ui.grp_last[g] = (uint8_t)v;
    ui.view = (uint8_t)v;
    if (v < NDIAL)
        ui.last_dial = (uint8_t)v;
    ui.touched = -1;
}

static int voice_of(int v)                      /* the voice page v belongs to (EN_V_*), or -1 */
{
    if (v >= V_PAD && v <= V_CHORDS)
        return EN_V_PAD;
    if (v >= V_DRONE && v <= V_DRBASS)
        return EN_V_DRONE;
    if (v >= V_ACID && v <= V_ACLINE)
        return EN_V_ACID;
    return -1;
}
static const int SOUND_PAR[3] = {P_PADTONE, P_DR_INST, P_AC_WAVE};
static int kit_view(int v) { return v == V_DRUMS || v == V_LINKS || v == V_KIT || v == V_SEQ; }

enum { SND_PAD, SND_BASS, SND_ACID, SND_PLUCK, SND_KIT };   /* whose sound sound_step steps: a voice (as voice_of), the pluck, the kit */
static void sound_step(int who, int d)         /* a voice's next sound (d: 1) or the last (-1), through all of them, or the whole kit's; said */
{
    char a[16], b[16];
    const int vc = who;
    if (who <= SND_ACID) {
        static const char *const WHO[3] = {"PAD", "BASS", "LEAD"};
        int p = SOUND_PAR[vc];
        const int ns = vc == 2 ? EN_NACID : EN_NSOUND;
        knob_set(p, (proj.par[p] + d + ns) % ns);
        en_param_text(p, proj.par[p], b);
        caps(a, b, sizeof a);
        say(WHO[vc], a);
    } else if (who == SND_PLUCK) {              /* the counter-melody's sound */
        const int ns = en_ncm_snd(), cur = proj.par[P_CM_SND] < ns ? proj.par[P_CM_SND] : 0;   /* (a loaded voice that is gone: from the first) */
        knob_set(P_CM_SND, (cur + d + ns) % ns);
        caps(a, EN_CM_SOUND[proj.par[P_CM_SND]], sizeof a);
        say("PLUCK", a);
    } else {                                    /* the drums: all four to the next kit */
        int k = (proj.par[P_KIT_KICK] + d + EN_NKIT) % EN_NKIT;
        knob_set(P_KIT_KICK, k);
        knob_set(P_KIT_SNARE, k);
        knob_set(P_KIT_HAT, k);
        knob_set(P_KIT_PERC, k);
        caps(a, EN_KIT_NAME[k], sizeof a);
        say("KIT", a);
    }
}
static void shift_sound(int d)                  /* SEL + ALGORITHM: the sound of the voice on screen, or the whole kit's */
{
    const int vc = voice_of(ui.view);
    if (vc >= 0)
        sound_step(vc, d);
    else if (ui.view == V_CMEL || ui.view == V_CMEL2 || ui.view == V_CMVU || ui.view == V_CMSTEP)
        sound_step(SND_PLUCK, d);
    else if (kit_view(ui.view))
        sound_step(SND_KIT, d);
    else
        say("SOUND", "ON A VOICE'S PAGE");
}

static int oct_par(int v)                       /* what OCT moves on page v */
{
    if (v >= V_PAD && v <= V_CHORDS)
        return P_PAD_OCT;
    if (v >= V_DRONE && v <= V_DRBASS)
        return P_BASSOCT;
    if ((v >= V_ACID && v <= V_ACLINE) || v == V_ACSTEP)
        return P_AC_OCT;
    if (v == V_CMEL || v == V_CMEL2 || v == V_CMVU || v == V_CMSTEP)
        return P_CM_OCT;
    return P_OCT;
}

static int group_of(int v)
{
    int g;
    for (g = 0; g < NGROUP; g++)
        if (v >= GROUP[g].first && v < GROUP[g].first + GROUP[g].n)
            return g;
    return -1;
}

static void jam_down(int i);
static void home_down(int k);
static void jam_up(int i);
static int keys_play(void)                       /* the keys play: white keys the scale (home_down), black keys hold the sound-system effects (HOME_FX) */
{
    return !ui.fx_menu && ui.view != V_SEQ && ui.view != V_JAM && ui.view != V_ACSTEP && ui.view != V_CMSTEP && ui.view != V_STEPS;
}
/* the black keys while the keys play, F#3 to D#5 (F#5 is the dice): each effect lasts while its key is held. A family to a group of
 * black keys: echo and space (F#3 G#3 A#3), taking away (C#4 D#4), the repeats (F#4 G#4 A#4), the endings (C#5 D#5) */
static const uint8_t HOME_FX[11] = {FX_THROW, FX_SPIRAL, FX_SPLASH, FX_SUBOUT, FX_HP, FX_RPT4, FX_RPT8, FX_RPT16, FX_STOP, FX_SPIN, FX_NONE};
static void bk_track(uint32_t held)             /* the black keys held now: the header names the latest pressed (that one let go: another still held) */
{
    const uint32_t fresh = held & ~(uint32_t)ui.bk_held;
    int i;
    if (fresh || !(held >> ui.bk_named & 1u))   /* a key pressed, or the named one let go */
        for (i = 0; i < 10; i++)
            if ((fresh ? fresh : held) >> i & 1u)
                ui.bk_named = (uint8_t)i;
    ui.bk_held = (uint16_t)held;
}

static int key_on(int k)                        /* the effect on the FX menu's key k is sounding (a Flex key: its own pattern) */
{
    const int fp = key_flex(k);
    return (int)(ui.fx_mask >> KEY_FX[fx_bank][k] & 1u) && (fp < 0 || fp == ui.flex_cur);
}
static int key_locked(int k)                    /* ... and latched */
{
    const int fp = key_flex(k);
    return (int)(ui.fx_lock >> KEY_FX[fx_bank][k] & 1u) && (fp < 0 || fp == ui.flex_lock);
}

/* SAVE: the sections on a ring (a tap queues the next one for the next bar), and held, a map on the keys: the white keys the sections, the black
 * keys the fills and the specials, and THIN on the white key after the sections */
enum { SR_INTRO, SR_A, SR_B, SR_C, SR_BREAK, SR_BUILD, SR_DROP, SR_OUTRO, SR_N };
static const char *const SAVE_NAME[SR_N] = {"INTRO", "A", "B", "C", "BREAK", "BUILD", "DROP", "OUTRO"};
static const uint8_t SAVE_CMD[SR_N] = {EN_CMD_INTRO, EN_CMD_A, EN_CMD_B, EN_CMD_C, EN_CMD_BREAK, EN_CMD_BUILD, EN_CMD_DROP, EN_CMD_OUTRO};
static const char *const FILL_NAME[NFILL] = {"FILL", "RUSH", "DRAG", "STUMBLE", "DROPOUT", "SPLIT", "NO KICK", "THIN"};   /* the engine's kinds: FILL the style's pick */
typedef struct { const char *name; uint8_t fx, beats; } special_t;
#define THIN_KEY WHITE_KEY[SR_N]                 /* G4: THIN on the map */
static const special_t SPECIAL[3] = {{"RISER", FX_RISER, 8}, {"SPIN BK", FX_SPIN, 2}, {"BRAKE", FX_BRAKE, 2}};   /* the black keys after the fills; F#5 stays FLIP */

static int ring_of_cmd(int c)
{
    int r;
    for (r = 0; r < SR_N; r++)
        if (SAVE_CMD[r] == c)
            return r;
    return SR_A;
}
static int ring_now(void)                        /* the section playing, as a place on the ring */
{
    return en_sec == EN_SEC_BREAK ? SR_BREAK : en_sec == EN_SEC_BUILD ? SR_BUILD : en_part == EN_PART_INTRO ? SR_INTRO :
           en_part == EN_PART_B ? SR_B : en_part == EN_PART_C ? SR_C : en_part == EN_PART_OUTRO ? SR_OUTRO : SR_A;
}
static int ring_queued(void)                     /* the section coming on the next bar, or -1 */
{
    return ui.save_q ? ui.save_q - 1 : en_sec_req ? ring_of_cmd(en_sec_req - 1) : ui.sec_ask ? ring_of_cmd(ui.sec_ask - 1) : -1;
}
static void save_queue(int r)                   /* a section on the next bar; it lets go of HOLD */
{
    ui.dj_hold = 0;
    en_section(SAVE_CMD[r]);
    ui.save_q = (uint8_t)(en_playing ? r + 1 : 0);
    ui.save_bar = en_bars;
    say(SAVE_NAME[r], en_playing ? "NEXT BAR" : 0);
}
static void save_key(int k)                      /* SAVE held, a key: a section, a fill or a special */
{
    int i;
    for (i = 0; i < SR_N; i++)
        if (WHITE_KEY[i] == k) {
            if (i == ring_now() && ui.dj_hold != i + 1 && ring_queued() < 0) {   /* the section playing: HOLD (again: let go) */
                ui.dj_hold = (uint8_t)(i + 1);
                say("HOLD", ui.dj_on ? SAVE_NAME[i] : "AUTO-DJ IS OFF");
            } else if (ui.dj_hold == i + 1) {
                ui.dj_hold = 0;
                say("HOLD", "LET GO");
            } else {
                save_queue(i);
            }
            return;
        }
    if (k == THIN_KEY) {                         /* the white key after the sections: THIN (the black keys are full) */
        fill_ask(FILL_THIN);
        say(FILL_NAME[FILL_THIN], en_playing ? "NEXT BAR" : 0);
        return;
    }
    if (k == DICE_KEY) {                         /* F#5 is FLIP here too */
        dice_roll();
        return;
    }
    for (i = 0; i < 11; i++)
        if (BLACK_KEY[i] == k) {
            if (i < SAVE_NFILL) {
                fill_ask(i);
                say(FILL_NAME[i], en_playing ? "NEXT BAR" : 0);
            } else {
                const special_t *s = &SPECIAL[i - SAVE_NFILL];
                ui.sp_mask = FXB(s->fx);
                ui.sp_until = plat_ms() + (uint32_t)s->beats * 60000u / (uint32_t)(en_par_now(P_TEMPO) > 0 ? en_par_now(P_TEMPO) : 120);
                say(s->name, 0);
            }
            return;
        }
}

static void button(int b)
{
    int g;
    if (b == B_HOME) {                           /* HOME: the Play screen; again, the perform screen; and back */
        if (ui.fx_menu) {                        /* out of the FX menu and the settings (latched effects play on): the home screen last on */
            ui.fx_menu = 0;
            ui.fx_page = 0;
            ui.fx_open_t = 0;
            set_view(ui.home_v);
            return;
        }
        set_view(ui.view == V_TEMPO ? V_PERF : V_TEMPO);
        return;
    }
    for (g = 0; g < NGROUP; g++)                 /* a page's button: its page, or the next in its group */
        if (GROUP[g].btn == b) {
            int v = ui.view;
            if (ui.fx_menu) {                    /* a page's button leaves the FX menu (latched effects play on) */
                ui.fx_menu = 0;
                ui.fx_page = 0;
                ui.fx_open_t = 0;
            }
            if (group_of(v) == g && GROUP[g].n > 1)
            {
                int nx = GROUP[g].first + (v - GROUP[g].first + 1) % GROUP[g].n, guard = 0;       /* inside: the next page (1.0.6: Advanced walks all of them; otherwise not the Acid answer's, nor the Acid steps and Pluck steps) */
                while (((!ui.adv && (nx == V_ACANS || nx == V_ACSTEP || nx == V_CMSTEP || view_adv(nx))) || nx == V_DDRIFT) && guard++ < 16)   /* (Drum drift: CHANGE drives it, no page) */
                    nx = GROUP[g].first + (nx - GROUP[g].first + 1) % GROUP[g].n;
                set_view(nx);
            }
            else if (ui.grp_last[g] >= GROUP[g].first && ui.grp_last[g] < GROUP[g].first + GROUP[g].n)
                set_view(ui.grp_last[g]);                                               /* from elsewhere: back where you were */
            else
                set_view(GROUP[g].first);
            return;
        }
    switch (b) {
    case B_FX:
        ui.fx_menu = (uint8_t)!ui.fx_menu;
        ui.fx_page = 0;                          /* (from an edit page too: closed) */
        say("FX", ui.fx_menu ? "TAP: LATCH  HOLD: PLAY" : ui.fx_lock ? "LATCHED ONES STAY ON" : "OFF");
        break;
    case B_PLAY:
        if (en_playing) {
            en_play(0);
            say("STOPPED", 0);
        } else {
            play_seed();
            en_play(1);
            say("PLAYING", 0);
        }
        break;
    case B_REC:
        rec_toggle();
        break;
    case B_OCTDN: case B_OCTUP:
        if (ui.view == V_SEQ) {                  /* the sequencer: the lane */
            ui.lane = (uint8_t)((ui.lane + (b == B_OCTUP ? 1 : EN_NLANE - 1)) % EN_NLANE);
            ui.touched = -1;
        } else {                                 /* the page's voice's octave, or the song's */
            int p = oct_par(ui.view);
            char t[16];                          /* (en_param_text writes up to 12) */
            knob_set(p, proj.par[p] + (b == B_OCTUP ? 1 : -1));
            en_param_text(p, proj.par[p], t);
            say(p == P_PAD_OCT ? "PAD OCTAVE" : p == P_BASSOCT ? "BASS OCTAVE" : p == P_AC_OCT ? "LEAD OCTAVE" : p == P_CM_OCT ? "PLUCK OCTAVE" : "SONG OCTAVE", t);
        }
        break;
    case B_SAVE: {                               /* nothing is saved by it: a tap takes a style or piece browsed, else queues the next section on the ring */
        const int from = ring_queued() >= 0 ? ring_queued() : ring_now();
        int r = (from + 1) % SR_N;
        if (mixing()) {                          /* a mix: the cut into the new piece */
            mx_cut();
            break;
        }
        if (sel_take())
            break;
        if (r == SR_DROP && en_sec == EN_SEC_GROOVE)
            r = SR_OUTRO;                        /* the drop only out of a breakdown or a build */
        save_queue(r);
        break;
    }
    default: break;
    }
}

/* MIDI in (USB and the TRS jack): channel 1 notes add or remove their note from the scale; clock and
 * start / stop drive the grid */
static void midi_in(void)
{
    uint32_t pkt;
    while (plat_midi_in(&pkt)) {
        uint32_t st = (pkt >> 8) & 0xFFu, n = (pkt >> 16) & 0x7Fu, v = pkt >> 24;
        if (st == 0xF8u || st == 0xFAu || st == 0xFBu || st == 0xFCu)
            en_clock(st == 0xF8u ? EN_CLK_TICK : st == 0xFAu ? EN_CLK_START : st == 0xFBu ? EN_CLK_CONTINUE : EN_CLK_STOP);
        else if (st == 0x90u && v)
            toggle_note((int)(n % 12u));
    }
}

/* HELP CARDS (X0X's): hold one button alone for HELP_HOLD and a card says what it does. A key, a
 * turn or another button puts it away; letting go after its card does nothing else. The buttons whose
 * hold means something else (HOME, PLAY, SEL, SEQ, SAVE, FX, REC) have no card: the shortcut menu (SEL) lists those. */
static void help_tick(uint32_t btn, uint32_t keys)
{
    uint32_t now = plat_ms();
    int i;
    if (ui.help) {
        uint32_t m = 1u << (ui.help - 1);
        if (btn != m || keys || (int32_t)(ui.turn_t - ui.down_t[ui.help - 1]) > 0)
            ui.help = 0;
        return;
    }
    if (!btn || (btn & (btn - 1u)) || keys)
        return;
    if (btn == 1u << B_HOME && !(ui.btn_used & btn) && now - ui.down_t[B_HOME] >= 700u && (int32_t)(ui.turn_t - ui.down_t[B_HOME]) <= 0) {   /* HOME held: the settings */
        int p;
        for (p = 0; p < NFXP; p++)
            if (FXP[p].name[0] == 'S' && FXP[p].name[1] == 'E' && FXP[p].name[2] == 'T')
                break;
        ui.btn_used |= btn;                      /* its release now does nothing */
        ui.fx_menu = 1;
        ui.fx_page = (uint8_t)(p < NFXP ? p + 1 : 1);
        say("SETTINGS", "ADVANCED PAGES");
        return;
    }
    for (i = 0; i < NB; i++)
        if (btn == 1u << i && i != B_HOME && i != B_PLAY && i != B_SEL && i != B_FX && i != B_SAVE && i != B_SEQ && i != B_REC &&
            !(ui.btn_used & btn) && now - ui.down_t[i] >= HELP_HOLD && (int32_t)(ui.turn_t - ui.down_t[i]) <= 0) {
            ui.help = (uint8_t)(i + 1);
            ui.btn_used |= btn;                  /* its release now does nothing */
        }
}

/* REMOTE (SEL + GLO): the panel plays HYP-1 in the browser over USB MIDI, and the FM-1 goes quiet. On
 * channel 16: the keys are notes 48 + k, the buttons CC 102 + b (127 down, 0 up), the knobs CC 85 + role
 * (64 + detents), MASTER CC 7, and CC 116 says hello every second. The browser answers with its lights
 * the same way (notes and CC 102 + b) and CC 117, so the panel lights as the emulator's does. SEL + GLO
 * again: back, stopped. Not in the browser's own build (it has no USB). */
#define RM_ST_NOTE 0x9Fu
#define RM_ST_OFF 0x8Fu
#define RM_ST_CC 0xBFu
#define RM_KEY0 48u
#define RM_BTN0 102u
#define RM_ENC0 85u
#define RM_MASTER 7u
#define RM_HELLO 116u
#define RM_ACK 117u
static struct {
    uint8_t on, link, drawn;
    uint32_t btn, keys, ign_b, ign_k;            /* sent as down; held at the start, not sent till let go */
    uint32_t lit_b, lit_k;                       /* the browser's lights */
    uint32_t hello_t, rx_t;
    int master;
} rm;
int ui_remote(void) { return rm.on; }

static void rm_out(uint32_t st, uint32_t d1, uint32_t d2) { plat_midi_out(st >> 4 | st << 8 | d1 << 16 | d2 << 24); }

static void text_c(int32_t cx, int32_t y, const felucca_font_t *f, const char *s, uint16_t c);

static void rm_draw(void)
{
    lcd_fill(0, 0, 240, 240, K_BG);
    cv_begin(240, 120, K_BG);
    text_c(120, 4, &FONT_L, "REMOTE", K_ACC);
    text_c(120, 44, &FONT_S, rm.link ? "PLAYING THE BROWSER" : "WAITING FOR THE BROWSER", rm.link ? K_PAD : K_DIM);
    text_c(120, 66, &FONT_XS, "USB MIDI  //  CHANNEL 16", K_DIM);
    text_c(120, 96, &FONT_S, "SEL + GLO: BACK", K_TEXT);
    cv_blit(0, 56);
    rm.drawn = (uint8_t)(1u + rm.link);
}

#ifndef EN_WEB
static void rm_enter(void)
{
    int e;
    memset(&rm, 0, sizeof rm);
    rm.on = 1;
    rm.ign_b = plat_buttons();
    rm.ign_k = plat_keys();
    rm.hello_t = plat_ms() - 1000u;
    rm.master = -1;
    for (e = 0; e < NE; e++)
        (void)plat_enc(e);
    en_play(0);
    en_mute(1);                                  /* after the stop's note-offs */
    plat_leds(0, 0);
    rm_draw();
}
#endif

static void rm_leave(void)
{
    uint32_t i;
    for (i = 0; i < NB; i++)                     /* the browser lets go of what was down */
        if (rm.btn >> i & 1u)
            rm_out(RM_ST_CC, RM_BTN0 + i, 0);
    for (i = 0; i < NKEYS; i++)
        if (rm.keys >> i & 1u)
            rm_out(RM_ST_OFF, RM_KEY0 + i, 0);
    rm_out(RM_ST_CC, RM_HELLO, 0);               /* goodbye */
    rm.on = 0;
    en_mute(0);
    ui.btn = plat_buttons();                     /* what's held now does nothing when let go */
    ui.keys = plat_keys();
    ui.btn_used = ui.btn;
    ui.shift_keys = ui.keys;
    ui.sig[0] = ui.sig[1] = ui.sig[2] = 0;       /* everything drawn again */
    lcd_fill(0, 0, 240, 240, K_BG);
    say("REMOTE", "OFF");
}

static void rm_tick(void)
{
    uint32_t b = plat_buttons(), k = plat_keys(), now = plat_ms(), ch, i, pkt;
    int e;
    while (plat_midi_in(&pkt)) {                 /* the browser's lights (channel 16); the rest, ignored */
        uint32_t st = (pkt >> 8) & 0xFFu, n = (pkt >> 16) & 0x7Fu, v = pkt >> 24;
        if (st == RM_ST_NOTE || st == RM_ST_OFF) {
            if (n >= RM_KEY0 && n < RM_KEY0 + NKEYS) {
                uint32_t m = 1u << (n - RM_KEY0);
                rm.lit_k = st == RM_ST_NOTE && v ? rm.lit_k | m : rm.lit_k & ~m;
            }
        } else if (st == RM_ST_CC) {
            if (n >= RM_BTN0 && n < RM_BTN0 + NB) {
                uint32_t m = 1u << (n - RM_BTN0);
                rm.lit_b = v ? rm.lit_b | m : rm.lit_b & ~m;
            } else if (n == RM_ACK) {
                rm.rx_t = now;
                if (!rm.link) {
                    rm.link = 1;
                    rm_draw();
                }
                if (!v)
                    rm.lit_b = rm.lit_k = 0;
            }
        }
    }
    if (rm.link && now - rm.rx_t > 3000u) {      /* the browser's gone quiet */
        rm.link = 0;
        rm.lit_b = rm.lit_k = 0;
        rm_draw();
    }
    if ((b >> B_SEL & 1u) && (b >> B_GLO & 1u) && !((rm.ign_b | rm.btn) >> B_GLO & 1u)) {
        rm_leave();                              /* SEL + GLO: back (GLO never sent) */
        return;
    }
    rm.ign_b &= b;
    rm.ign_k &= k;
    b &= ~rm.ign_b;
    k &= ~rm.ign_k;
    if (b >> B_GLO & 1u && b >> B_SEL & 1u)
        b &= ~(1u << B_GLO);
    ch = b ^ rm.btn;
    for (i = 0; i < NB; i++)
        if (ch >> i & 1u)
            rm_out(RM_ST_CC, RM_BTN0 + i, b >> i & 1u ? 127u : 0u);
    rm.btn = b;
    ch = k ^ rm.keys;
    for (i = 0; i < NKEYS; i++)
        if (ch >> i & 1u) {
            if (k >> i & 1u)
                rm_out(RM_ST_NOTE, RM_KEY0 + i, 100u);
            else
                rm_out(RM_ST_OFF, RM_KEY0 + i, 0u);
        }
    rm.keys = k;
    for (e = 0; e < NE; e++) {
        int32_t d = plat_enc(e);
        if (d)
            rm_out(RM_ST_CC, RM_ENC0 + (uint32_t)e, (uint32_t)(64 + (d > 63 ? 63 : d < -63 ? -63 : d)));
    }
    {
        int m = (int)(plat_master() >> 5);       /* 0 .. 127, sent when it moves by two (the pot's noise) */
        if (m > 127)
            m = 127;
        if (rm.master < 0 || m - rm.master > 1 || rm.master - m > 1 || ((m == 0 || m == 127) && m != rm.master)) {
            rm.master = m;
            rm_out(RM_ST_CC, RM_MASTER, (uint32_t)m);
        }
    }
    if (now - rm.hello_t >= 1000u) {
        rm.hello_t = now;
        rm_out(RM_ST_CC, RM_HELLO, 127u);
    }
    if (b || k)
        ui.act_t = now;
}

#define SCM_N 6
static void input(void)
{
    uint32_t btn = plat_buttons(), keys = plat_keys(), ch, i;
    int32_t e;
    if (btn != ui.btn || keys != ui.keys)        /* a press or a release: its tick into the stir */
        stir_in();
    if (ui.saver_on) {                           /* the screensaver: the touch that wakes it only wakes */
        const uint32_t nb = btn & ~ui.btn, nk = keys & ~ui.keys;
        int r;
        ui.btn_used |= nb;                       /* its button does nothing when let go, nor held */
        ui.shift_keys |= nk;                     /* its key is no note, effect or mute until let go */
        ui.btn = btn;
        ui.keys = keys;
        for (r = 0; r < NE; r++)
            if (enc_read(r))
                ui.turn_t = plat_ms();
        if (nb || nk)
            ui.act_t = plat_ms();
        return;
    }
    if (ui.scm) {                                /* the shortcut menu: SELECT turns the pages, any button closes it (and does nothing else) */
        const uint32_t nb = btn & ~ui.btn, nk = keys & ~ui.keys;
        int r;
        ui.btn_used |= nb;
        ui.shift_keys |= nk;
        ui.btn = btn;
        ui.keys = keys;
        for (r = 0; r < NE; r++) {
            const int32_t d = enc_read(r);
            if (d && r == EN_SELECT) {
                const int n = (int)ui.scm_pg + (d > 0 ? 1 : -1);
                ui.scm_pg = (uint8_t)(n < 0 ? SCM_N - 1 : n >= SCM_N ? 0 : n);
            }
            if (d)
                ui.turn_t = plat_ms();
        }
        if (nb) {
            ui.scm = 0;
            ui.btn_used |= btn;
            ui.sig[1] = 0;
            ui.sig[0] = 0;
        }
        if (nb || nk)
            ui.act_t = plat_ms();
        return;
    }
    ch = btn ^ ui.btn;
    ui.btn = btn;
    for (i = 0; i < NB; i++) {
        uint32_t m = 1u << i;
        if (!(ch & m))
            continue;
        if (btn & m) {
            ui.btn_used &= ~m;
            ui.down_t[i] = plat_ms();
            if (ui.fact_ask_until) {             /* the factory reset asked: SAVE confirms it, any other button drops it */
                const int yes = i == B_SAVE && ui.view == V_GLOBAL && (int32_t)(ui.fact_ask_until - plat_ms()) > 0;
                ui.fact_ask_until = 0;
                if (yes) {
                    ui.btn_used |= m;            /* (not a store, a section or the map) */
                    ui.save_held = 1;
                    ui.save_global = 0;
                    piece_factory();
                    continue;
                }
                say("FACTORY", "CANCELLED");
            }
            if (i == B_SAVE) {
                ui.save_held = 0;
                ui.save_global = 0;
            }
            if (i == B_SAVE && (btn >> B_SEL & 1u) && ui.view != V_GLOBAL && !ui.fx_menu) {   /* SEL + SAVE, anywhere: store the piece */
                ui.btn_used |= m | 1u << B_SEL;  /* (not a section, not the map, and letting go of SEL does nothing) */
                ui.save_held = 1;
                if (mixing())
                    say("NO SAVE", "MIXING");    /* (two pieces play: neither is what SAVE would store) */
                else
                    piece_store();
            }
            if (i == B_SAVE && ui.view == V_GLOBAL && !ui.fx_menu) {   /* Global: store the piece */
                ui.save_global = 1;
                ui.factory_done = 0;
                ui.save_fact = (uint8_t)(btn >> B_SEL & 1u);
                if (ui.save_fact)
                    ui.btn_used |= 1u << B_SEL;       /* SEL as the modifier: letting go of it does nothing */
                ui.btn_used |= m;              /* not a breakdown */
                ui.save_held = 1;              /* nor a drop */
            }
            if (i == B_SEQ)
                ui.seq_held = 0;
#ifndef EN_WEB
            if (i == B_GLO && (btn >> B_SEL & 1u)) {   /* shift: remote, the panel plays the browser (stopped only: it stops the music) */
                if (en_playing) {
                    ui.btn_used |= m | 1u << B_SEL;
                    say("REMOTE", "STOP FIRST");
                } else {
                    rm_enter();
                    return;
                }
            }
#endif
            if (i == B_SEL)
                ui.shift_hint = 0;
            if (i == B_PLAY)                     /* transport on the press */
                button((int)i);
        } else if (i == B_SAVE && ui.save_global) {
            ui.save_global = 0;                /* Global: SAVE let go, the piece stored (unless held to ask for the factory reset) */
            if (!ui.factory_done && mixing())
                say("NO SAVE", "MIXING");
            else if (!ui.factory_done)
                piece_store();
        } else if (!(ui.btn_used & m) && i != B_PLAY) {
            if (i == B_SEL) {
                ui.scm = 1;                    /* SEL tapped (or held alone and let go): the shortcut menu, page 1 */
                ui.scm_pg = 0;
                ui.shift_hint = 0;
                ui.sig[1] = 0;
            } else if (i == B_SEQ && ui.view == V_SEQ)
                set_view(V_DRUMS);             /* SEQ tapped in the sequencer: back to Drums */
            else
                button((int)i);
        }
    }
    ch = keys ^ ui.keys;
    ui.keys = keys;
    ui.shift_keys &= keys;                     /* let go: no longer the shift's */
    if (ui.pat_key >= 0 && !(keys >> ui.pat_key & 1u)) {   /* the pattern key let go: a tap kept its pattern; a hold sends it back, once it has played */
        ui.pat_key = -1;
        if (plat_ms() - ui.pat_t < TAP_MS)
            ui.pat_rev = 0;
        else
            ui.pat_up = 1;
    }
    if ((btn >> B_SAVE & 1u) && !ui.fx_menu && !ui.save_global && (ch & keys & ~ui.shift_keys)) {   /* SAVE held: the keys pressed are the map's */
        const uint32_t p = ch & keys & ~ui.shift_keys;
        ui.shift_keys |= p;
        ui.btn_used |= 1u << B_SAVE;
        ui.save_held = ui.save_map = 1;
        for (i = 0; i < NKEYS; i++)
            if (p >> i & 1u)
                save_key((int)i);
        ch &= ~p;
    }
    if (dice_key(btn) && ((ch & keys) >> DICE_KEY & 1u)) {
        ui.shift_keys |= 1u << DICE_KEY;
        dice_roll();
    }
    if ((btn >> B_SEL & 1u) && (ch & keys)) {  /* SEL held: the keys pressed are the shift's */
        ui.shift_keys |= ch & keys;
        ui.btn_used |= 1u << B_SEL;
        for (i = 0; i < NKEYS; i++)
            if ((ch & keys) >> i & 1u)
                shift_key((int)i);
    }
    if (!(btn >> B_SEL & 1u) && (btn >> B_GLO & 1u) && (ch & keys & ~ui.shift_keys)) {   /* GLO held: the track mix on the keys */
        uint32_t p = ch & keys & ~ui.shift_keys;
        ui.shift_keys |= p;
        ui.btn_used |= 1u << B_GLO;            /* not a trip to the Global page */
        for (i = 0; i < NKEYS; i++)
            if (p >> i & 1u)
                mix_key((int)i);
    }
    if ((btn >> B_GLO & 1u) && !(btn >> B_SEL & 1u) && !(ui.btn_used >> B_GLO & 1u) &&
        plat_ms() - ui.down_t[B_GLO] >= 400u)
        ui.btn_used |= 1u << B_GLO;            /* held for the mix: letting go does nothing either */
    ui.lock_keys &= keys;
    if (!ui.fx_menu || ui.fx_page)
        ui.fx_tap = 0;
    if (ui.fx_menu && !ui.fx_page) {           /* the FX keys: tapped, latched; held, played; a latched one tapped, off */
        const uint32_t down = ch & keys & ~ui.shift_keys, up = ch & ~keys;
        for (i = 0; i < NKEYS; i++) {
            const uint64_t bit = fxbit((int)i);
            if (!bit)
                continue;
            if (down >> i & 1u) {
                ui.fx_open_t = 0;              /* (a key since the menu opened: FX again closes it) */
                if ((ui.fx_lock & bit) && (key_flex((int)i) < 0 || ui.flex_lock == key_flex((int)i))) {   /* (Flex: only the latched pattern's own key) */
                    ui.fx_lock &= ~bit;        /* off at once, and not played while it's held */
                    ui.lock_keys |= 1u << i;
                } else {
                    ui.fx_down_t[i] = plat_ms();
                    ui.fx_tap |= 1u << i;
                    if (fx_key_page((int)i))
                        ui.fx_lastpg = (uint8_t)fx_key_page((int)i);
                }
            }
            if ((up >> i & 1u) && (ui.fx_tap >> i & 1u)) {
                ui.fx_tap &= ~(1u << i);
                if (plat_ms() - ui.fx_down_t[i] < TAP_MS) {
                    ui.fx_lock |= bit;         /* let go quickly: latched */
                    if (key_flex((int)i) >= 0)
                        ui.flex_lock = (uint8_t)key_flex((int)i);
                }
            }
        }
    }    {   /* the effects: each key held while the FX menu is on, and those locked */
        uint64_t m = 0, hand;
        {   /* a Flex Beat one shot is over: a latched pad lets go */
            static uint32_t flx_seen;
            if (en_flx_done != flx_seen) {
                flx_seen = en_flx_done;
                ui.fx_lock &= ~FXB(FX_FLEX);
            }
        }
        m = ui.fx_lock;
        if (ui.fx_menu && ui.fx_page && FXP[ui.fx_page - 1].bit != 63 &&
            (!FXP[ui.fx_page - 1].hold || (keys & ~ui.shift_keys)))   /* an edit page: its effect on, */
            m |= FXB(FXP[ui.fx_page - 1].bit);                                                 /* to be heard as it is edited (a roll or riser: with a key held) */
        {
            uint8_t flxh = 0;                  /* a Flex Beat pad held down by hand (the engine goes on with a one shot while it is) */
            static uint8_t flxh_sent;
            int fsel = (m >> FX_FLEX & 1u) ? ui.flex_lock : -1;   /* the Flex pattern to play: a pad held (the lowest), else the latched one */
            uint32_t bk = 0;
            hand = ui.sp_mask;                 /* a special from SAVE's map, held for its beats; then the keys held */
            if (keys_play())
                for (i = 0; i < 10; i++)
                    if ((keys & ~ui.shift_keys) >> BLACK_KEY[i] & 1u) {
                        hand |= FXB(HOME_FX[i]);
                        bk |= 1u << i;
                    }
            bk_track(bk);
            if (ui.fx_menu && !ui.fx_page) {
                for (i = 0; i < NKEYS; i++)
                    if ((keys & ~ui.shift_keys & ~ui.lock_keys) >> i & 1u) {
                        hand |= fxbit(i);
                        if (key_flex((int)i) >= 0 && !flxh) {
                            ui.flex_last = FLEX_PAT[i];
                            fsel = FLEX_PAT[i];
                            flxh = 1;
                        }
                    }
            }
            if (fsel >= 0 && ((m | hand) >> FX_FLEX & 1u) && fsel != ui.flex_cur) {
                ui.flex_cur = (uint8_t)fsel;
                en_flex_select(fsel);          /* (before the bit goes out) */
            }
            if (flxh != flxh_sent) {
                flxh_sent = flxh;
                en_flx_hold(flxh);
            }
        }
        ui.fx_hand = hand;
        if (hand)
            ui.af_mask = 0;                        /* the player's effect first: CHANGE's own stops while one is held */
        m |= hand;
        m |= ui.af_mask;                           /* Auto FX's, held for a few beats */
        if (m != ui.fx_mask) {
            ui.fx_mask = m;
            en_fx(m);
        }
    }
    if (ui.fx_menu && ui.fx_page == 1)           /* the gate's page: the white keys are the pattern's steps */
        for (i = 0; i < NKEYS; i++)
            if ((ch & keys & ~ui.shift_keys) >> i & 1u) {
                int s;
                for (s = 0; s < 16; s++)
                    if (WHITE_KEY[s] == i)
                        gx_step(s);
            }
    if (!ui.fx_menu)
        for (i = 0; i < NKEYS; i++)
            if ((ch & keys & ~ui.shift_keys) >> i & 1u) {
                if (ui.view == V_SEQ) {          /* the sequencer: a white key is a step */
                    int s;
                    for (s = 0; s < 16; s++)
                        if (WHITE_KEY[s] == i)
                            step_toggle(s);
                    for (s = 0; s < 7; s++)      /* black 1-6: the lane plays that pattern's, from the next bar; black 7: it follows the piece's again */
                        if (BLACK_KEY[s] == i) {
                            char t[16] = "";
                            int j = 0;
                            const char *q = LANE_SHORT[ui.lane];
                            while (*q)
                                t[j++] = *q++;
                            t[j] = 0;
                            knob_set(P_LSRC + ui.lane, s < 6 ? s + 1 : 0);
                            if (s < 6) {
                                char u[12] = "PATTERN 1";
                                u[8] = (char)('1' + s);
                                say(t, u);
                            } else {
                                say(t, "FOLLOWS THE PIECE");
                            }
                        }
                } else if (ui.view == V_ACSTEP) { /* the Acid steps page: a white key chooses the step */
                    int s;
                    for (s = 0; s < 16; s++)
                        if (WHITE_KEY[s] == i)
                            ui.astp = (uint8_t)s;
                } else if (ui.view == V_CMSTEP) { /* the Pluck steps page: likewise */
                    int s;
                    for (s = 0; s < 16; s++)
                        if (WHITE_KEY[s] == i)
                            ui.pstp = (uint8_t)s;
                } else if (ui.view == V_STEPS) { /* the Steps page: a white key chooses the step */
                    int s;
                    for (s = 0; s < 16; s++)
                        if (WHITE_KEY[s] == i)
                            ui.stp = (uint8_t)s;
                } else {
                    home_down((int)i);
                }
            }
    for (i = 0; i < NKEYS; i++)                  /* the keys let go */
        if (ui.jam_n[i] && !(keys >> i & 1u))
            jam_up((int)i);
    if (btn || keys || ch)
        ui.act_t = plat_ms();
    midi_in();
    if ((btn >> B_SEQ & 1u) && !ui.seq_held && ui.view != V_SEQ && plat_ms() - ui.down_t[B_SEQ] >= SEQ_HOLD) {
        ui.seq_held = 1;                       /* SEQ held: the sequencer */
        ui.btn_used |= 1u << B_SEQ;
        set_view(V_SEQ);
    }
    if ((e = enc_read(EN_SELECT)) != 0) {        /* SELECT: the pages (the steps); with HOME held, the tempo */
        if (!(btn >> B_HOME & 1u) && ui.fx_menu && !ui.fx_page) {   /* the FX keys: the dial is the bank (the effects, the beat effects) (HOME held: the tempo) */
            fx_bank = (uint8_t)(e > 0 ? (fx_bank < 2 ? fx_bank + 1 : 2) : (fx_bank > 0 ? fx_bank - 1 : 0));
            say(fx_bank == 2 ? "FLEX BEAT" : fx_bank ? "BEAT FX" : "FX", "HOLD A KEY");
        } else if (!(btn >> B_HOME & 1u) && ui.fx_menu && ui.fx_page) {   /* the FX edit pages: the dial walks them */
            const int pos = fx_pos(ui.fx_page) + (e > 0 ? 1 : -1);
            if (pos >= 0 && pos < NFXP) {
                ui.fx_page = FX_ORDER[pos];
                say(FXP[ui.fx_page - 1].name, "EDIT");
            }
        } else {
            int v = (ui.view == V_SEQ ? V_DRUMS : ui.view == V_PERF ? V_TEMPO : (int)ui.view) + (e > 0 ? 1 : -1);   /* (out of the sequencer and PERFORM too) */
            while (v >= 0 && v < NDIAL && ((!ui.adv && (v == V_ACANS || v == V_ACSTEP || v == V_CMSTEP || view_adv(v))) || v == V_DDRIFT || v == V_JAM))   /* (1.0.6: Advanced walks every page, including the Acid answer, Acid steps and Pluck steps; the plain walk skips what Jam Steps replaced) */
                v += e > 0 ? 1 : -1;
            if (v >= 0 && v < NDIAL)
                set_view(v);
        }
        ui.turn_t = plat_ms();
    }
    if ((e = enc_read(EN_ALGO)) != 0) {
        if (btn >> B_SEL & 1u) {                      /* shift: the sound of the voice on screen (drums: the kit) */
            ui.btn_used |= 1u << B_SEL;
            shift_sound(e > 0 ? 1 : -1);
        } else {                                      /* the mood, on every page (the scale is on Global) */
            int m = ui.mood + 2 * e;
            char t[8];
            ui.mood = (uint8_t)(m < 0 ? 0 : m > 100 ? 100 : m);
            mood_apply();
            itoa_u(ui.mood, t);
            say("MOOD", t);
        }
        ui.turn_t = plat_ms();
    }
    if ((e = enc_read(EN_PRESET)) != 0) {
        if (en_playing) {                        /* playing: the piece is browsed, then locks and waits for its bar; stopped: at once */
            int t = ((ui.piece_q ? ui.piece_q - 1 : proj.piece) + (e > 0 ? 1 : -1) + NPIECES) % NPIECES;
            char u[12] = "PIECE ";
            caps(u + 6, piece_name(t), 4);
            ui.piece_t = plat_ms(), ui.piece_at = 0;
            if (t == proj.piece && !mx_style()) {   /* (through a style mix the numbers are the new style's pieces) */
                ui.piece_q = 0;
                say(u, "STAYS");
                label_show();                    /* (the piece playing on its label, which then goes) */
            } else {
                if (!piece_cued())
                    label_show();                /* the label comes up with the piece browsed, and stays while it is cued */
                ui.piece_q = (uint8_t)(t + 1);
                say(u, "CUEING");
                ui.msg_until = plat_ms() + 60000u;   /* until it comes */
            }
        } else {
            ui.piece_q = 0;
            set_piece(proj.piece + (e > 0 ? 1 : -1));
        }
        ui.turn_t = plat_ms();
    }
    if (en_playing && ui.genre_q && !ui.genre_at && plat_ms() - ui.genre_t >= SEL_REST_MS) {   /* the style rested on: locked */
        ui.genre_at = sel_land_bar();
        say(en_genre_name(ui.genre_q - 1), "LOCKED");
    }
    if (en_playing && ui.piece_q && !ui.piece_at && plat_ms() - ui.piece_t >= SEL_REST_MS) {   /* the piece rested on: locked */
        char u[12] = "PIECE ";
        caps(u + 6, piece_name(ui.piece_q - 1), 4);
        ui.piece_at = sel_land_bar();
        say(u, "LOCKED");
        ui.msg_until = plat_ms() + 60000u;
    }
    if (en_playing && ui.piece_q && ui.piece_at && !composer_off()) {   /* the composer on: a locked piece mixes in from the next phrase line, over
                                                                         * LENGTH's bars (8 .. MX_HAND_MAX); during a mix, it retargets the mix */
        const int t = ui.piece_q - 1, len = DJ_LEN[ui.dj_len % 5u];
        ui.piece_q = 0, ui.piece_at = 0;
        mx_cue(t, len > MX_HAND_MAX ? MX_HAND_MAX : len);
        if (mixing())
            ui.msg_until = plat_ms() + 1300u;    /* LOCKED a moment, then the header's MIX IN 3 */
    }
    if (en_playing && ui.genre_q && ui.genre_at && !composer_off() && !ui.store_wait) {   /* the composer on: a locked style mixes in (its piece of
                                                                                      * the same number) from the next phrase line, over LENGTH's
                                                                                      * bars; during a mix it retargets the mix */
        const int g = ui.genre_q - 1, len = DJ_LEN[ui.dj_len % 5u];
        ui.genre_q = 0, ui.genre_at = 0;
        crate_until = 0;                        /* (the picker down: the header counts the mix in) */
        mx_style_cue(g, len > MX_HAND_MAX ? MX_HAND_MAX : len);
        if (mixing())
            ui.msg_until = plat_ms() + 1300u;    /* LOCKED a moment, then the header's MIX IN 3 */
    }
    if (ui.genre_q && !mixing() && (!en_playing || sel_due(ui.genre_at))) {   /* the style (and its first piece) on its bar (the composer off, or stopped) */
        const int g = ui.genre_q - 1;
        ui.genre_q = 0;
        ui.genre_at = 0;
        ui.msg_until = crate_until = 0;         /* (genre_set puts the picker up again for the style come) */
        genre_set(g);
    }
    if (ui.piece_q && !mixing() && (!en_playing || sel_due(ui.piece_at))) {   /* the piece on its bar (the composer off, or stopped) */
        const int t = ui.piece_q - 1;
        ui.piece_q = 0;
        ui.piece_at = 0;
        set_piece(t);
    }
    if (ui.fact_ask_until && (int32_t)(ui.fact_ask_until - plat_ms()) <= 0) {
        ui.fact_ask_until = 0;                 /* the question unanswered: nothing changes */
        say("FACTORY", "CANCELLED");
    }
    if ((btn >> B_SEL & 1u) && !(ui.btn_used >> B_SEL & 1u) && !ui.shift_hint &&
        plat_ms() - ui.down_t[B_SEL] >= 400u) {
        ui.shift_hint = 1;                     /* SEL held alone: what the shift does (draw_shift) */
    }
    if (ui.save_global && ui.save_fact && !ui.factory_done && (btn >> B_SAVE & 1u)) {
        uint32_t held = plat_ms() - ui.down_t[B_SAVE];
        if (held >= FACTORY_HOLD) {
            ui.factory_done = 1;
            ui.fact_ask_until = plat_ms() + FACTORY_ASK;
            say("FACTORY?", "SAVE AGAIN: YES");
            ui.msg_until = ui.fact_ask_until;
        } else if (held >= 400u && plat_ms() >= ui.msg_until) {
            say("KEEP HOLDING:", "FACTORY");   /* what holding on does */
            ui.msg_until = ui.down_t[B_SAVE] + FACTORY_HOLD;
        }
    }
    if ((btn >> B_SAVE & 1u) && !ui.save_held && plat_ms() - ui.down_t[B_SAVE] >= MAP_HOLD) {
        ui.save_held = 1;                      /* held: the map (in FX, lock mode: no map, and no step of the ring on letting go) */
        ui.save_map = (uint8_t)!ui.fx_menu;
        ui.btn_used |= 1u << B_SAVE;
    }
    if (!(btn >> B_SAVE & 1u))
        ui.save_map = 0;
    rec_tick(btn);
    if (ui.save_q && en_bars != ui.save_bar)    /* the queued section's bar has come: the engine has it */
        ui.save_q = 0;
    if (ui.sec_ask && (en_bars != ui.sec_ask_bar || !en_playing))
        ui.sec_ask = 0;
    if (ui.sp_mask && (int32_t)(plat_ms() - ui.sp_until) >= 0)
        ui.sp_mask = 0;
    for (i = 0; i < 4; i++)
        if ((e = enc_read(EN_K1 + (int)i)) != 0) {
            if (ui.view == V_SEQ && (btn >> B_SEL & 1u)) {   /* the sequencer's tricks, SEL + a knob: a Euclidean pattern (hits, rotation), the lane's probability and length */
                ui.btn_used |= 1u << B_SEL;
                seq_trick((int)i, e);
                ui.act_t = ui.turn_t = plat_ms();
                continue;
            }
            if (ui.view == V_ACLINE && i == 3 && (btn >> B_SEL & 1u)) {   /* SEL + Mutate: what a mutation changes (all, the notes, the rhythm, the accents) */
                char t[16];
                ui.btn_used |= 1u << B_SEL;
                turn(EN_K1 + (int)i, P_AC_CHG, e);
                knob_text(P_AC_CHG, t);
                say("MUTATES", t);
                ui.act_t = ui.turn_t = plat_ms();
                continue;
            }
            turn(EN_K1 + (int)i, view_knob((int)i), e);
            ui.touched = (int8_t)i;
            ui.touch_until = plat_ms() + 1200u;
            ui.act_t = ui.turn_t = plat_ms();
        }
    help_tick(btn, keys);
}

/* ------------------------------------------------------------- screen --- */
/* three bands: the header (28 px), the main area (144), the knobs (68) */
#define HDR_H 28
#define MAIN_Y 28
#define MAIN_H 144
#define KNB_Y 172

/* each style's colour: its tag on the top row, the boot card's title and label (the UX board's accents) */
static const uint16_t STYLE_ACC[] = {RGB(255, 59, 47), RGB(207, 232, 255), RGB(255, 154, 60), RGB(167, 123, 255),
                                              RGB(255, 212, 0), RGB(61, 123, 255), RGB(127, 224, 208), RGB(57, 255, 106),
                                              RGB(255, 180, 150), RGB(176, 200, 64), RGB(90, 200, 255)};
STYLE_ROWS(STYLE_ACC);
#define STYLE_COL STYLE_ACC[proj.genre < EN_NGENRE ? proj.genre : 0]
#define HDR_KEY_Y 1                              /* the top row's two lines of small text: the key and mode, the piece */
#define HDR_PIECE_Y 14                           /* (their capitals: rows 4 .. 10 and 17 .. 23, the style tag's top and bottom) */
#define KNB_H 68

/* AUTO-DJ on: a thin frame around the whole screen in the style's colour, seen from across the room. Each band draws its share
 * as it is sent, so the frame costs nothing while AUTO-DJ is off and never needs a redraw of its own. Its top edge is the header's
 * beat bar (header_extras). A take running folds to a band at the main area's top on a page without room for its view. */
#define DJ_FRAME_W 2
static uint8_t take_fold;                        /* a take runs and the page drawn has no room for its view */
static void draw_take_band(void);                /* (rec.c) */
static void band_blit(uint32_t y)
{
    const uint8_t fade = cv_fade;
    const int32_t h = (int32_t)cv_h;
    cv_band(0, h);
    cv_fade = 16;
    if (take_fold && y == MAIN_Y)
        draw_take_band();
    if (ui.dj_on) {
        cv_rect(0, 0, DJ_FRAME_W, h, STYLE_COL);
        cv_rect(240 - DJ_FRAME_W, 0, DJ_FRAME_W, h, STYLE_COL);
        if (y + cv_h >= 240u)
            cv_rect(0, h - DJ_FRAME_W, 240, DJ_FRAME_W, STYLE_COL);
    }
    cv_fade = fade;
    cv_blit(0, y);
}

/* the screens' signatures: a screen is redrawn when its hash changes. The shift folds the high bits down, so a high bit folded in twice (an
 * effect in both fx_mask and fx_lock: the sweep is bit 30, the scratch bit 31) still changes the hash; the multiply alone carries it only up */
static uint32_t hash(uint32_t h, uint32_t v)
{
    h = (h ^ v) * 16777619u;
    return h ^ h >> 16;
}
static uint32_t noise(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }   /* the drawings' noise (vinyl, random shapes) */

/* a rectangle with rounded corners (radius r, up to 6) */
static void cv_round(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t c)
{
    static const uint8_t IN[7][6] = {{0}, {1}, {1, 0}, {2, 1, 0}, {2, 1, 0, 0}, {3, 2, 1, 0, 0}, {4, 2, 1, 1, 0, 0}};
    int32_t j;
    if (r > 6)
        r = 6;
    if (r > h / 2)
        r = h / 2;
    cv_rect(x, y + r, w, h - 2 * r, c);
    for (j = 0; j < r; j++) {
        int32_t d = IN[r][j];
        cv_rect(x + d, y + j, w - 2 * d, 1, c);
        cv_rect(x + d, y + h - 1 - j, w - 2 * d, 1, c);
    }
}

/* a filled circle of radius r (0..6) centred on (cx, cy): HW[r][d] is the half width d rows from the middle */
static void cv_disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    static const uint8_t HW[7][7] = {{0}, {1, 0}, {2, 1, 0}, {3, 2, 2, 0}, {4, 4, 3, 2, 0}, {5, 5, 4, 4, 3, 0},
                                     {6, 6, 5, 5, 4, 3, 0}};
    int32_t j;
    if (r <= 0) {
        cv_rect(cx, cy, 1, 1, c);
        return;
    }
    if (r > 6)
        r = 6;
    for (j = -r + 1; j < r; j++) {
        int32_t w = HW[r][j < 0 ? -j : j];
        cv_rect(cx - w, cy + j, 2 * w + 1, 1, c);
    }
}

/* an outline: a cyberpunk frame with its corners cut */
static void cv_frame(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    cv_rect(x + 2, y, w - 4, 1, c);
    cv_rect(x + 2, y + h - 1, w - 4, 1, c);
    cv_rect(x, y + 2, 1, h - 4, c);
    cv_rect(x + w - 1, y + 2, 1, h - 4, c);
    cv_rect(x + 1, y + 1, 1, 1, c);
    cv_rect(x + w - 2, y + 1, 1, 1, c);
    cv_rect(x + 1, y + h - 2, 1, 1, c);
    cv_rect(x + w - 2, y + h - 2, 1, 1, c);
}

/* a frame round something waiting for the bar line: its top edge open in the middle, closing a step at a time, shut
 * on the downbeat (stopped: open) */
static void cv_frame_closing(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    const int32_t steps = en_playing ? 15 - (int32_t)(en_drum_pos & 15u) : 16, gap = (w - 6) * steps / 16;
    int32_t i;
    cv_rect(x, y + 2, 1, h - 4, c);              /* the sides, the bottom, the corners */
    cv_rect(x + w - 1, y + 2, 1, h - 4, c);
    cv_rect(x + 2, y + h - 1, w - 4, 1, c);
    cv_rect(x + 1, y + 1, 1, 1, c);
    cv_rect(x + w - 2, y + 1, 1, 1, c);
    cv_rect(x + 1, y + h - 2, 1, 1, c);
    cv_rect(x + w - 2, y + h - 2, 1, 1, c);
    for (i = x + 2; i < x + w - 2; i++)          /* the top, but for the gap in its middle */
        if (i < x + (w - gap) / 2 || i >= x + (w - gap) / 2 + gap)
            cv_rect(i, y, 1, 1, c);
}

/* a row of n square segments, 3 px and a 1 px seam each: the ones from lit to end lit in on, the rest recessed in off */
static void cv_segs(int32_t x, int32_t y, int n, int32_t h, int lit, int end, uint16_t on, uint16_t off)
{
    int k;
    for (k = 0; k < n; k++)
        cv_rect(x + k * 4, y, 3, h, k >= lit && k < end ? on : off);
}

static void text_c(int32_t cx, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(cx - text_w(f, s) / 2, y, f, s, c);
}

/* a pixel blended over the canvas (16 steps from the canvas to the colour) */
static void px_blend(int32_t x, int32_t y, uint16_t c, uint32_t a)
{
    uint16_t *q;
    uint32_t bg;
    y += cv_oy;
    if ((uint32_t)x >= cv_w || y < cv_y0 || y >= cv_y1 || !a)
        return;
    q = &cv_px[(uint32_t)y * cv_w + (uint32_t)x];
    if (a >= 16u) {
        *q = swap16(c);
        return;
    }
    bg = swap16(*q);
    *q = swap16((uint32_t)(((((c >> 11) * a + (bg >> 11) * (16u - a)) >> 4) << 11) |
                           (((((c >> 5) & 63u) * a + ((bg >> 5) & 63u) * (16u - a)) >> 4) << 5) |
                           (((c & 31u) * a + (bg & 31u) * (16u - a)) >> 4)));
}

static void caps(char *d, const char *s, int n)  /* s in capitals, at most n - 1 characters */
{
    int i;
    for (i = 0; i < n - 1 && s[i]; i++)
        d[i] = (char)(s[i] >= 'a' && s[i] <= 'z' ? s[i] - 32 : s[i]);
    d[i] = 0;
}

static uint16_t mix(uint16_t a, uint16_t b, int t)   /* t 0..16: a -> b */
{
    int r, g, bl;
    if (t <= 0)
        return a;
    if (t >= 16)
        return b;
    r = ((a >> 11) * (16 - t) + (b >> 11) * t) / 16;
    g = (((a >> 5) & 63) * (16 - t) + ((b >> 5) & 63) * t) / 16;
    bl = ((a & 31) * (16 - t) + (b & 31) * t) / 16;
    return (uint16_t)(r << 11 | g << 5 | bl);
}
static int q16(float x) { return x <= 0.0f ? 0 : x >= 1.0f ? 16 : (int)(x * 16.0f + 0.5f); }

/* the header: the piece in a tag, its root and mode; on the right, the tempo with a beat light (a play
 * triangle while stopped), the section and a dot while the kit is unsaved. Messages take its place
 * for a moment. */
/* THE HEADER'S EXTRAS: the header has a beat bar along its top (sixteen ticks, the beats taller, the step
 * playing lit) and a thin line along its bottom that brightens on the kick. */
#define PLUCK_COL (th->pluck)                    /* the pluck's colour in the theme */
static int page_header(void);
static int draw_rail(int32_t y);                /* (play.c) the sections sure to come, a bar a segment; 0 if none are */
static void draw_backdrop(void);              /* (play.c) the scene, still and dimmed, behind a page's own drawing */
static void draw_take(int32_t y);               /* (rec.c) the take over the Play screen's scene */
static void draw_parts_row(int32_t y);          /* (rec.c) the five parts, the recorded ones and those in hand */
static uint32_t take_sig(void);

static void header_extras(void)
{
    const float kg = fm_clampf(en_drum_glow[0], 0.0f, 1.0f);
    const uint16_t cc = mix(K_LINE, K_BASS, 7 + q16(kg) * 9 / 16);
    int i;
    for (i = 0; i < 16; i++) {                   /* the bar's sixteen steps; with AUTO-DJ on they are the frame's top edge (band_blit) */
        const int lit = en_playing && i == (int)en_drum_pos;
        if (ui.dj_on)
            cv_rect(i * 15 + 1, 0, 13, i % 4 ? DJ_FRAME_W : DJ_FRAME_W + 1, lit ? K_TEXT : STYLE_COL);
        else
            cv_rect(i * 15 + 1, 0, 13, i % 4 ? 1 : 2, lit ? K_ACC : K_LINE);
    }
    if (!page_header() || ui.view == V_PERF || !draw_rail(25))   /* a page: the sections sure to come along the bottom, when any are (PERFORM's route says them) */
        cv_rect(0, 26, 240, 1, cc);
}

static uint16_t tb_col(int i)                    /* a tab's colour */
{
    const uint16_t col[10] = {K_TEXT, K_PAD, K_BASS, K_ACID, PLUCK_COL, K_PULSE, K_FROST, K_DIM, K_TEXT, KC_MOVE};
    return col[i];
}


/* the header is a readout strip: cells right to left, a short divider after each; a cell a dim label over a bright
 * value, or a status word alone */
#define HDR_DIV_Y 5                              /* the dividers: rows 5 .. 22 */
#define HDR_DIV_H 18
#define HDR_LABEL_Y 1                            /* a cell's label (capitals 4 .. 10) and its value (13 .. 22) */
#define HDR_VALUE_Y 10
static void hdr_div(int32_t *x)
{
    *x -= 5;
    cv_rect(*x, HDR_DIV_Y, 1, HDR_DIV_H, K_LINE);
    *x -= 5;
}
static void hdr_cell(int32_t *x, const char *label, const char *value, uint16_t c)   /* label over value, right-aligned */
{
    const int32_t lw = text_w(&FONT_XS, label), vw = text_w(&FONT_B, value);
    cv_text(*x - lw, HDR_LABEL_Y, &FONT_XS, label, K_DIM);
    cv_text(*x - vw, HDR_VALUE_Y, &FONT_B, value, c);
    *x -= lw > vw ? lw : vw;
}
static void hdr_tag(int32_t *x, int32_t left, const char *s, uint16_t c)   /* a status word, right to left; dropped if it would run into the left side */
{
    const int32_t w = text_w(&FONT_XS, s);
    if (*x - w < left + 6)
        return;
    *x -= w;
    cv_text(*x, 7, &FONT_XS, s, c);              /* (capitals 10 .. 16: the dividers' middle) */
    hdr_div(x);
}

#define HDR_CHIP_PAD 4
static int hdr_chip(int32_t *x, int32_t left, const char *s, int done, int of, uint16_t c)   /* a state that takes the eye (a mix): its word on a
                                                                                            * chip filled in c as far as done of of (of 0: framed
                                                                                            * only, waiting); 0 if it would run into the left side */
{
    const int32_t w = text_w(&FONT_XS, s) + 2 * HDR_CHIP_PAD, fw = of ? w * done / of : 0;
    if (*x - w < left + 6)
        return 0;
    *x -= w;
    if (of) {
        cv_rect(*x, HDR_DIV_Y, w, HDR_DIV_H, mix(K_BG, c, 5));
        cv_rect(*x, HDR_DIV_Y, fw, HDR_DIV_H, c);
    } else {
        cv_frame(*x, HDR_DIV_Y, w, HDR_DIV_H, c);
    }
    cv_text(*x + HDR_CHIP_PAD, 7, &FONT_XS, s, of ? K_TEXT : c);
    cv_recolor(*x, HDR_DIV_Y, fw, HDR_DIV_H, K_TEXT, K_BG);   /* (dark over the fill) */
    hdr_div(x);
    return 1;
}

static int page_header(void)                   /* every screen but the Play screen names its page in the header */
{
    return ui.view != V_TEMPO;
}

static int page_tab(char *name, char *place)    /* the page's name and its place in its tab ("2/4", or empty); returns the tab, or -1 */
{
    const int v = ui.view == V_SEQ ? V_DRUMS : (int)ui.view;
    int i;
    caps(name, VIEW_NAME[ui.view], 18);
    place[0] = 0;
    for (i = 0; i < NTB; i++)
        if (v >= TB[i].first && v < TB[i].first + TB[i].n) {
            if (TB[i].n > 1)
                place[0] = (char)('1' + (v - TB[i].first)), place[1] = '/', place[2] = (char)('0' + TB[i].n), place[3] = 0;
            return i;
        }
    return -1;
}

#define CLIMB_W 26                               /* the climb mark and its five segments, after the piece's name */
static void climb_mark(int32_t x, int32_t y)     /* the mark lit (x, y its top left), and how far in five segments */
{
    int k;
    cv_round(x, y, 4, 4, 1, K_ACC);
    for (k = 0; k < 5; k++)
        cv_rect(x + 7 + 4 * k, y - 1, 3, 5, k < ui.far ? K_ACC : K_LINE);
}
static void draw_header(void)
{
    char t[24];
    const int hfx = ui.bk_held ? HOME_FX[ui.bk_named] : FX_NONE;   /* a black key held: its effect named where the style or the page stands */
    int msg = plat_ms() < ui.msg_until && hfx == FX_NONE;
    uint32_t h;
    if (ui.frame % 2u)                          /* (the header is redrawn fifteen times a second) */
        return;
    h = hash(hash(hash(2166136261u, proj.piece | (uint32_t)proj.par[P_ROOT] << 8 | (uint32_t)proj.pool << 12),
                           en_playing | (uint32_t)en_sec << 2 | (uint32_t)en_sec_req << 9 | (uint32_t)msg << 5 |
                               (uint32_t)en_ext << 6 | (uint32_t)proj.par[P_MODE] << 12 | (uint32_t)project_pending() << 16 |
                               (uint32_t)ui.far << 17),
                      (uint32_t)en_par_now(P_TEMPO) | (uint32_t)ui.theme << 8 | (uint32_t)(ui.fx_lock != 0) << 12 | (uint32_t)ui.dj_on << 13 | (uint32_t)ui.key_on << 19 |
                          (uint32_t)((ui.fxk[0] | ui.fxk[1] | ui.fxk[2] | ui.fxk[3]) != 0) << 18);
    h = hash(h, (uint32_t)en_sec_bars | (uint32_t)ui.dj_n << 8 | (uint32_t)ui.dj_len << 24);
    h = hash(h, (uint32_t)(en_intro_k * 64.0f) | (uint32_t)ui.dj_round << 8 | (uint32_t)ui.dj_nr << 12 | (uint32_t)en_open_left << 16);   /* the intro's and the opening's countdowns, the round */
    h = hash(h, (plat_battery() >= 591u ? 3u : plat_battery() >= 561u ? 2u : plat_battery() >= 531u ? 1u : 0u) | (uint32_t)plat_usb_power() << 4 | (uint32_t)(plat_battery() != 0xFFFFFFFFu) << 5);
    if (msg)
        h = hash(hash(h, (uint32_t)ui.msg[0][0] << 8 | ui.msg[0][1]), ui.msg_until);
    h = hash(h, (uint32_t)(en_playing && en_sec == EN_SEC_BUILD ? 1u + (ui.frame / 2u & 1u) : 0u) << 12);
    h = hash(h, (uint32_t)(plat_ms() / 66u) | (uint32_t)q16(en_drum_glow[0]) << 20 | (uint32_t)(en_playing ? en_drum_pos + 1u : 0u) << 25);
    h = hash(h, ui.piece_q | (uint32_t)proj.genre << 8 | (uint32_t)ui.view << 16 | (uint32_t)(ui.piece_at != 0u) << 31);
    h = hash(h, (uint32_t)hfx);
    if (h == ui.sig[0])
        return;
    ui.sig[0] = h;
    cv_begin(240, HDR_H, K_BG);
    if (msg) {
        int32_t x = cv_text(10, 6, &FONT_B, ui.msg[0], K_TEXT);
        cv_text(x + 8, 6, &FONT_B, ui.msg[1], K_ACC);
    } else {
        int32_t x = 236, w, left;                 /* the right end: the battery, then the tempo, then the tags leftward until they reach the left side */
        const uint32_t bv = plat_battery();
        const int pg = page_header();
        char pname[24], place[4];
        const int tab = pg ? page_tab(pname, place) : -1;
        const char *name = hfx != FX_NONE ? FX_LABEL[hfx] : pg ? pname : en_genre_name(proj.genre);
        if (hfx != FX_NONE)
            place[0] = 0;
        if (pg)                                   /* a page: the style's letter, the page's name and its place */
            left = 26 + text_w(&FONT_S, name) + (place[0] ? 5 + text_w(&FONT_XS, place) : 0) + (ui.far ? 3 + CLIMB_W : 0);
        else {                                    /* the Play screen: the style's tag, the key and mode over the piece */
            const int32_t km = text_w(&FONT_XS, EN_NOTE_NAME[proj.par[P_ROOT]]) + 3 + text_w(&FONT_XS, mode_name()),
                          pc = text_w(&FONT_XS, now_name()) + (ui.far ? 2 + CLIMB_W : 0) + (ui.piece_q ? 4 + text_w(&FONT_XS, ">H00") : 0);
            left = text_w(&FONT_B, name) + 22 + (km > pc ? km : pc);
        }
        if (bv != 0xFFFFFFFFu && bv > 100u) {      /* the battery: a cell, its charge in three steps (the stock firmware's own: the divider's reading under 531 is the last, 561 and 591 the others), a bolt in it while USB powers the unit */
            const int lvl = bv >= 591u ? 3 : bv >= 561u ? 2 : bv >= 531u ? 1 : 0;
            const uint16_t bc = lvl == 0 ? K_ACC : lvl == 1 ? K_FROST : K_DIM;
            int j;
            cv_rect(x - 14, 12, 12, 7, bc);
            cv_rect(x - 13, 13, 10, 5, K_BG);
            cv_rect(x - 2, 14, 2, 3, bc);
            for (j = 0; j < lvl; j++)
                cv_rect(x - 12 + 3 * j, 14, 2, 3, K_TEXT);
            if (plat_usb_power()) {                /* a bolt over it */
                cv_rect(x - 8, 13, 2, 3, K_ACC);
                cv_rect(x - 9, 15, 4, 1, K_ACC);
                cv_rect(x - 8, 16, 2, 2, K_ACC);
            }
            x -= 22;
        }
        if (en_ext) {                              /* the tempo, beside the battery so it never moves; stopped, a play triangle before it */
            t[0] = 'E';
            t[1] = 'X';
            t[2] = 'T';
            t[3] = 0;
        } else {
            itoa_u((uint32_t)en_par_now(P_TEMPO), t);   /* (as heard: FLIP's and the ramp's too) */
        }
        hdr_cell(&x, "BPM", t, en_playing ? K_TEXT : K_DIM);
        if (!en_playing) {                         /* stopped: a play triangle before the value */
            int32_t j;
            x -= 8;
            for (j = 0; j < 5; j++)
                cv_rect(x + j, 12 + j, 1, 11 - 2 * j, K_DIM);
        }
        hdr_div(&x);
        if (pg) {                                  /* a page: the key and mode beside the tempo, "F# DOR" */
            char km[12];
            int j = 0, k;
            const char *mn = mode_name();
            for (k = 0; k < 3 && EN_NOTE_NAME[proj.par[P_ROOT]][k]; k++)
                km[j++] = EN_NOTE_NAME[proj.par[P_ROOT]][k];
            km[j++] = ' ';
            for (k = 0; k < 3 && mn[k]; k++)
                km[j++] = mn[k] >= 'a' && mn[k] <= 'z' ? (char)(mn[k] - 32) : mn[k];
            km[j] = 0;
            hdr_cell(&x, "KEY", km, K_TEXT);
            hdr_div(&x);
            if (ui.piece_q) {                      /* a piece waiting for the bar */
                const char *s = piece_name(ui.piece_q - 1);
                char q[8] = ">";
                k = 1;
                while (*s && k < 7)
                    q[k++] = *s++;
                q[k] = 0;
                hdr_tag(&x, left, q, ui.piece_at ? K_ACC : K_DIM);   /* (dim while it is browsed, lit once it is locked) */
            }
        }
        if (project_pending()) {                   /* not yet in flash (the theme, Tune, MIDI out: two seconds on) */
            cv_round(x - 5, 12, 5, 5, 2, K_DIM);
            x -= 11;
        }
        if (mixing()) {                          /* a mix: MIX IN 3 framed, then MIX>H07 3/6 on a chip that fills to the landing; short of room, MIX alone */
            const int run = mx.state == MX_RUN, done = run ? (int)mx.n * 16 + (int)(en_drum_pos & 15u) : 0, of = run ? (int)mx.bars * 16 : 0;
            mx_tag(t);
            if (!hdr_chip(&x, left, t, done, of, mx_col()))
                hdr_chip(&x, left, "MIX", done, of, mx_col());
        } else if (ui.view != V_PERF && en_sec == EN_SEC_GROOVE && !en_sec_req && en_playing && ui.dj_on && ui.dj_way != DJ_WAY_ON && dj_groove_end(DJ_G()) - (int)ui.dj_n < 8 && dj_groove_end(DJ_G()) >= (int)ui.dj_n) {   /* the auto-DJ: the last bars before its breakdown (PERFORM's route says it) */
            const int bars = dj_groove_end(DJ_G()) - (int)ui.dj_n + 1;   /* (it comes on the bar line after the groove's last) */
            t[0] = 'B', t[1] = 'R', t[2] = 'E', t[3] = 'A', t[4] = 'K', t[5] = ' ', t[6] = 'I', t[7] = 'N', t[8] = ' ', t[9] = (char)('0' + bars), t[10] = 0;
            hdr_tag(&x, left, t, K_DIM);
        }
        if (en_playing && en_intro_k < 1.0f) {   /* the intro: how long until everything is in */
            const int secs = (int)((1.0f - en_intro_k) * (float)INTRO_S[ui.intro % 5u] + 0.99f), m = secs / 60, s = secs % 60;
            t[0] = 'I', t[1] = 'N', t[2] = 'T', t[3] = 'R', t[4] = 'O', t[5] = ' ', t[6] = (char)('0' + m), t[7] = ':', t[8] = (char)('0' + s / 10), t[9] = (char)('0' + s % 10), t[10] = 0;
            hdr_tag(&x, left, t, K_ACC);
        }
        if (en_playing && en_open_left) {      /* the style's opening: the bars until the groove comes in */
            t[0] = 'O', t[1] = 'P', t[2] = 'E', t[3] = 'N', t[4] = ' ';
            itoa_u(en_open_left, t + 5);
            hdr_tag(&x, left, t, K_ACC);
        }
        if (en_sec != EN_SEC_GROOVE || ring_queued() >= 0) {   /* the section, or the one coming on the bar ("B>") */
            const int qr = ring_queued();
            char qn[8];
            const char *sn = en_sec == EN_SEC_BREAK ? "BREAK" : en_sec == EN_SEC_BUILD ? "BUILD" : "";
            if (qr >= 0) {
                int j = 0;
                const char *q = SAVE_NAME[qr];
                while (*q)
                    qn[j++] = *q++;
                qn[j++] = '>';
                qn[j] = 0;
                sn = qn;
            } else if (en_sec == EN_SEC_BUILD && en_sec_bars) {   /* the build: the bars to the drop */
                t[0] = 'D', t[1] = 'R', t[2] = 'O', t[3] = 'P', t[4] = ' ', t[5] = (char)('0' + (en_sec_bars > 9 ? 9 : en_sec_bars)), t[6] = 0;
                sn = t;
            } else if (en_sec == EN_SEC_BREAK && ui.dj_on) {   /* the auto-DJ's breakdown: the bars to its build */
                const int bars = dj_break_bars() - (int)ui.dj_n + 1;
                if (bars > 0 && bars <= 9) {
                    t[0] = 'B', t[1] = 'R', t[2] = 'E', t[3] = 'A', t[4] = 'K', t[5] = ' ', t[6] = (char)('0' + bars), t[7] = 0;
                    sn = t;
                }
            }
            if (*sn) {
                hdr_tag(&x, left, sn, K_FROST);
            }
        }
        if (ui.fxk[0] || ui.fxk[1] || ui.fxk[2] || ui.fxk[3]) {   /* an FX knob off its home: said, so a forgotten filter is not a mystery */
            hdr_tag(&x, left, "KNOB", K_FROST);
        }
        if (ui.key_on) {                          /* the drop's key change is on */
            hdr_tag(&x, left, "KEY", K_ACC);
        }
        if (ui.dj_on) {                           /* the auto-DJ is running, or holding */
            hdr_tag(&x, left, ui.dj_hold ? "HOLD" : "DJ", K_ACC);
        }
        if (ui.fx_lock && !ui.fx_menu) {          /* effects locked on, the menu closed: they play on */
            hdr_tag(&x, left, "FX", K_PAD);
        }
        if (pg) {   /* a page: the style's letter on its colour, the page's name in its tab's colour (a held effect's in its kind's), its place in the tab; a mark while the piece has unstored changes */
            char l[2] = {en_genre_name(proj.genre)[0], 0};
            int32_t lx;
            cv_rect(4, 5, 17, 17, STYLE_COL);
            text_c(12, 6, &FONT_S, l, K_BG);
            lx = cv_text(26, 6, &FONT_S, name, hfx != FX_NONE ? fx_color(hfx) : tab >= 0 ? tb_col(tab) : K_TEXT);
            if (place[0])
                lx = cv_text(lx + 5, 9, &FONT_XS, place, K_DIM);   /* (on the name's baseline) */
            if (ui.far)
                climb_mark(lx + 3, 12);
        } else {   /* the style (a held effect), in its colour in a tag with a cut corner; beside it the key and mode, and under them the piece */
            int32_t lx;
            w = text_w(&FONT_B, name) + 12;
            cv_rect(4, 4, w, 20, hfx != FX_NONE ? fx_color(hfx) : STYLE_COL);
            cv_rect(4 + w - 4, 4, 4, 1, K_BG);
            cv_rect(4 + w - 3, 5, 3, 1, K_BG);
            cv_rect(4 + w - 2, 6, 2, 1, K_BG);
            cv_rect(4 + w - 1, 7, 1, 1, K_BG);
            cv_text(10, 6, &FONT_B, name, K_BG);
            lx = cv_text(w + 10, HDR_KEY_Y, &FONT_XS, EN_NOTE_NAME[proj.par[P_ROOT]], K_TEXT);
            cv_text(lx + 3, HDR_KEY_Y, &FONT_XS, mode_name(), K_TEXT);
            lx = cv_text(w + 10, HDR_PIECE_Y, &FONT_XS, now_name(), K_DIM);
            if (ui.far) {                            /* the climb mark: SAVE would store something other than the stored piece */
                climb_mark(lx + 2, HDR_PIECE_Y + 7);
                lx += 2 + CLIMB_W;
            }
            if (ui.piece_q) {                         /* a piece waiting for the bar: H07>H08 */
                char q[8] = ">";
                int j = 1;
                const char *s = piece_name(ui.piece_q - 1);
                while (*s && j < 7)
                    q[j++] = *s++;
                q[j] = 0;
                cv_text(lx + 4, HDR_PIECE_Y, &FONT_XS, q, ui.piece_at ? K_ACC : K_DIM);
            }
        }
    }
    header_extras();
    band_blit(0);
}

/* the flow: the scale as a ring of twelve, the chord lit in it; the acid loop around it, its steps (the
 * notes, the accents bigger) and its playhead; the layers' levels on the left; the drum pattern on the
 * right, sixteen steps by six lanes, the playhead going across */
#define CX 112
#define CY 74
static void polar(int32_t cx, int32_t cy, float r, int i, int n, int32_t *x, int32_t *y)
{
    float a = (float)i * (FM_TWO_PI / (float)n);  /* step i of n, clockwise from the top */
    float sx = fm_sinf(a) * r, sy = fm_cosf(a) * r;
    *x = cx + (int32_t)(sx + (sx < 0.0f ? -0.5f : 0.5f));
    *y = cy - (int32_t)(sy + (sy < 0.0f ? -0.5f : 0.5f));
}


/* the sequencer: six lanes of sixteen steps, the lane the keys edit on a tinted band; the playhead a
 * tinted column; the pattern edited above, and the one playing if they differ */
static void draw_seq(void)
{
    int l, s, pat = seq_pat();
    char t[24] = "PATTERN ";
    itoa_u((uint32_t)pat + 1u, t + 8);
    cv_text(6, 1, &FONT_XS, t, K_ACC);
    if (en_pat_now != pat || en_pat_next != pat) {
        char u[24] = "PLAYING ";
        itoa_u((uint32_t)en_pat_now + 1u, u + 8);
        cv_text(120, 1, &FONT_XS, u, K_DIM);
    }
    for (l = 0; l < EN_NLANE; l++) {
        uint16_t bits = en_pats[pat][l];
        int32_t y = 18 + l * 20, sel = l == ui.lane;
        if (sel)                                /* the keys' lane */
            cv_rect(0, y + 1, 240, 17, K_PANEL);
        {
            const int32_t nx = cv_text(4, y + 3, &FONT_XS, LANE_SHORT[l], sel ? K_TEXT : K_DIM);
            if (proj.par[P_LSRC + l]) {          /* its own pattern's lane: the number after the name */
                char d[2] = {(char)('0' + proj.par[P_LSRC + l]), 0};
                cv_text(nx + 1, y + 3, &FONT_XS, d, K_ACC);
            }
        }
        if (proj.par[P_PROB + l] < 100) {        /* thinned: its chance, under the name */
            char pt[6];
            int j = 0;
            itoa_u((uint32_t)proj.par[P_PROB + l], pt);
            while (pt[j])
                j++;
            pt[j++] = '%';
            pt[j] = 0;
            cv_text(4, y + 11, &FONT_XS, pt, K_ACC);
        }
        if (sel)
            cv_rect(1, y + 4, 2, 9, K_ACC);
        {
            const int ll = proj.par[P_LLEN + l];
            if (ll < 16) {                       /* a shorter lane: its length, and where it stops */
                char lt[5] = "L";
                itoa_u((uint32_t)ll, lt + 1);
                cv_text(27, y + 11, &FONT_XS, lt, K_ACC);
                cv_rect(44 + ll * 12 - 3, y, 1, 18, K_ACC);
            }
        }
        for (s = 0; s < 16; s++) {
            int32_t x = 44 + s * 12;
            int on = (int)(bits >> s & 1u), cur = en_playing && s == (int)en_lane_pos[l] && en_pat_now == pat;
            if (s >= proj.par[P_LLEN + l])        /* past the lane's end: dimmed, not played */
                on = on ? -1 : 0;
            if (cur)
                cv_rect(x - 1, y, 12, 18, sel ? K_LINE : K_PANEL);
            if (on > 0)
                cv_round(x + 1, y + 3, 9, 12, 2, sel ? (cur ? K_TEXT : LANE_COL(l)) : mix(K_LINE, LANE_COL(l), 9));
            else if (on < 0)
                cv_round(x + 1, y + 3, 9, 12, 2, K_LINE);
            else
                cv_rect(x + 4, y + 8, 3, 3, (s & 3) == 0 ? K_DIM : K_LINE);
        }
    }
    for (s = 1; s < 4; s++)                     /* the beats */
        cv_rect(44 + s * 48 - 2, 18, 1, 118, K_LINE);
}

static void cpu_line(char *c);

/* a button's card (help_tick): its name, then what it does, in the main area's place */
#define HELP_LINES 5
static const char *const BTN_LABEL[NB] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ",
                                          "PLAY", "REC", "OCT-", "OCT+"};
static int help_lines(int b, const char *l[HELP_LINES])
{
    int n = 0;
#define L(t) (l[n++] = (t))
    switch (b) {
    case B_ENV: L("THE PAD; AGAIN: THE CHORDS"); L("SEL + ALGO: ITS SOUND"); L("ADVANCED: ITS ENV, LFO"); break;
    case B_EDIT: L("THE LEAD; AGAIN: ITS LINE"); L("SEL + ALGO: ITS SOUND"); L("ADVANCED: ITS ENV,"); L("ANSWER, STEPS"); break;
    case B_ARP: L("THE PLUCK"); L("SEL + ALGO: ITS SOUND"); L("ADVANCED: PLUCK 2,"); L("DEJA VU, ITS STEPS"); break;
    case B_LFO: L("THE BASS; AGAIN: ITS"); L("FILTER, BASS LINE"); L("SEL + ALGO: ITS SOUND"); L("ADVANCED: ITS ENV, LFO"); break;
    case B_GLO: {                                /* and the audio's load, for testing on the device */
        static char cpu[40];
        cpu_line(cpu);
        L("GLOBAL: ROOT, SCALE, TUNE, CHORD LEN");
        L("HOLD: WHITE KEYS MUTE, BLACK SOLO,");
        L("G5 TAP TEMPO");
        L("SEL + SAVE: STORE THE PIECE");
        L(cpu);
        break;
    }
    case B_OCTDN: L("AN OCTAVE DOWN: THIS"); L("PAGE'S VOICE, OR THE SONG"); L("SEQUENCER: THE DRUM ABOVE"); break;
    case B_OCTUP: L("AN OCTAVE UP: THIS"); L("PAGE'S VOICE, OR THE SONG"); L("SEQUENCER: THE DRUM BELOW"); break;
    default: break;
    }
#undef L
    return n;
}

static void draw_help(void)
{
    const char *l[HELP_LINES];
    int n = help_lines(ui.help - 1, l), k;
    cv_round(16, 14, 208, 116, 6, K_PANEL);
    cv_rect(16, 14, 208, 26, K_PAD);
    text_c(120, 18, &FONT_B, BTN_LABEL[ui.help - 1], K_BG);
    for (k = 0; k < n; k++)
        text_c(120, 46 + k * 16, &FONT_S, l[k], K_TEXT);
}

/* the FX menu (FX on): the 27 keys, F3 at the top left, down the columns; an effect held, lit */
static void draw_fx(void)
{
    int k;
    {
        const char *hd = fx_bank == 2 ? "FLEX: TAP LATCHES" : fx_bank ? "BEAT: TAP LATCHES" : "FX: TAP LATCHES",
                   *dl = fx_bank == 2 ? "DIAL: BEAT FX" : fx_bank ? "DIAL: FX / FLEX" : "DIAL: BEAT FX";
        cv_text(4, 1, &FONT_XS, hd, K_ACC);
        cv_text(236 - text_w(&FONT_XS, dl), 1, &FONT_XS, dl, K_DIM);
    }
    for (k = 0; k < NKEYS; k++) {
        int32_t x = (k / 9) * 80, y = 16 + (k % 9) * 14;   /* a column of 80: the stripe, the key at 2, the name at 25 (REV SWELL, the widest, ends at 78) */
        int pc = (5 + k) % 12, oct = 3 + (5 + k) / 12, on = key_on(k),
            locked = key_locked(k);
        int black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
        char t[24];
        int n = 0;
        const char *nm = EN_NOTE_NAME[pc];
        while (*nm)
            t[n++] = *nm++;
        t[n++] = (char)('0' + oct);
        t[n] = 0;
        if (k == DICE_KEY) {                     /* F#5: FLIP (a tap, not an effect), in the style's colour */
            const int held = (int)(ui.keys >> k & 1u);
            if (held)
                cv_round(x, y - 1, 79, 14, 2, STYLE_COL);
            else
                cv_rect(x, y + 1, 1, 10, STYLE_COL);
            cv_text(x + 2, y, &FONT_XS, t, held ? K_BG : K_DIM);
            cv_text(x + 25, y, &FONT_XS, "FLIP", held ? K_BG : STYLE_COL);
            continue;
        }
        if (KEY_FX[fx_bank][k] == FX_NONE) {
            cv_text(x + 2, y, &FONT_XS, t, K_LINE);
            continue;
        }
        {
            const uint16_t kc = fx_color(KEY_FX[fx_bank][k]);
            if (on) {                              /* held: a tile in its colour; latched: a dark notch where the stripe is at rest */
                cv_round(x, y - 1, 79, 14, 2, kc);
                if (locked)
                    cv_rect(x, y + 1, 1, 10, K_BG);
            } else {
                cv_rect(x, y + 1, 1, 10, kc);   /* at rest: its colour in a stripe and in the name */
            }
            cv_text(x + 2, y, &FONT_XS, t, on ? K_BG : black ? K_DIM : K_TEXT);
            cv_text(x + 25, y, &FONT_XS, key_flex(k) >= 0 ? FLEX_LABEL[key_flex(k)] : FX_LABEL[KEY_FX[fx_bank][k]], on ? K_BG : kc);
        }
    }
}

/* SAVE held: the map, in the FX menu's columns. The white keys' sections in their colours (the one playing marked, the one queued lit), the
 * black keys' fills (and THIN, after the sections) in the drums' colour and the specials in the builds'; the keys with nothing on them faint */
static const uint16_t SECTION_COL[SR_N] = {RGB(120, 140, 170), RGB(232, 232, 232), RGB(110, 220, 255), RGB(190, 150, 255),
                                           RGB(74, 84, 104), RGB(255, 176, 0), RGB(255, 42, 60), RGB(150, 150, 150)};
static void draw_savemap(void)
{
    const int now = ring_now(), q = ring_queued();
    int k;
    cv_text(4, 1, &FONT_XS, "SAVE: SECTIONS, FILLS, SPECIALS", STYLE_COL);
    for (k = 0; k < NKEYS; k++) {
        const int32_t x = (k / 9) * 80, y = 16 + (k % 9) * 14;
        const int pc = (5 + k) % 12, oct = 3 + (5 + k) / 12, held = (int)(ui.keys >> k & 1u);
        const int black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
        const char *lb = 0;
        uint16_t kc = K_LINE;
        int lit = held, mark = 0, i;
        char t[8];
        int n = 0;
        const char *nm = EN_NOTE_NAME[pc];
        while (*nm)
            t[n++] = *nm++;
        t[n++] = (char)('0' + oct);
        t[n] = 0;
        for (i = 0; i < SR_N; i++)
            if (WHITE_KEY[i] == k)
                lb = SAVE_NAME[i], kc = SECTION_COL[i], lit |= i == q, mark = i == now;
        if (k == THIN_KEY)
            lb = FILL_NAME[FILL_THIN], kc = K_PULSE;
        for (i = 0; i < 11; i++)
            if (BLACK_KEY[i] == k)
                lb = BLACK_KEY[i] == DICE_KEY ? "FLIP" : i < SAVE_NFILL ? FILL_NAME[i] : SPECIAL[i - SAVE_NFILL].name,
                kc = BLACK_KEY[i] == DICE_KEY ? STYLE_COL : i < SAVE_NFILL ? K_PULSE : KC_BUILD;
        if (!lb) {
            cv_text(x + 2, y, &FONT_XS, t, K_LINE);
            continue;
        }
        if (lit && !held && q >= 0 && WHITE_KEY[q] == k) {   /* queued: framed, the frame closing to the bar line */
            cv_frame_closing(x, y - 1, 79, 14, kc);
            lit = 0;
        } else if (lit)
            cv_round(x, y - 1, 79, 14, 2, kc);
        else if (mark)
            cv_frame(x, y - 1, 79, 14, kc);
        else
            cv_rect(x, y + 1, 1, 10, kc);
        cv_text(x + 2, y, &FONT_XS, t, lit ? K_BG : black ? K_DIM : K_TEXT);
        cv_text(x + 25, y, &FONT_XS, lb, lit ? K_BG : kc);
    }
}

/* an FX edit page: the gate's steps (the white keys: lit where it opens, the loop's end marked, the step playing
 * outlined), or the effect's name; the knobs are under it */
static int gx_head(void)                       /* the gate's step playing now */
{
    const uint32_t len = ui.fxs[EN_FXS_GX_LEN] < 2u ? 2u : ui.fxs[EN_FXS_GX_LEN];
    return en_playing ? (int)((en_bars - 1u) % len) : -1;
}
static int draw_fxscope(int p);
static void draw_fxedit(void)
{
    const int p = ui.fx_page - 1;
    const int32_t cw = 14;
    int s;
    cv_text(4, 1, &FONT_XS, "FX EDIT: DIAL OR SEL + FX", K_ACC);
    if (p == 0) {
        const int len = ui.fxs[EN_FXS_GX_LEN], head = gx_head();
        cv_text(4, 18, &FONT_B, "GATE", K_TEXT);
        cv_text(60, 20, &FONT_XS, "WHITE KEYS: STEPS", K_DIM);
        for (s = 0; s < 16; s++) {
            const int32_t x = 8 + s * cw, on = ui.gx_pat >> s & 1u, live = s < len;
            if (live) {
                cv_rect(x, 42, cw - 2, 40, on ? K_PAD : K_LINE);
                if (!on)
                    cv_rect(x + 1, 43, cw - 4, 38, K_BG);
            } else {
                cv_rect(x, 62, cw - 2, 2, K_LINE);       /* past the loop's end: a dash */
            }
            if (s == head)
                cv_rect(x, 86, cw - 2, 3, K_ACC);        /* the step playing */
        }
        cv_text(8, 96, &FONT_XS, "LOOP", K_DIM);
        {
            char t[12];
            int32_t x;
            itoa_u((uint32_t)len, t);
            x = cv_text(40, 96, &FONT_XS, t, K_TEXT);
            cv_text(x + 3, 96, &FONT_XS, len == 16 ? "STEPS: A BAR" : 16 % len == 0 ? "STEPS: IN A BAR" : "STEPS: AGAINST THE BAR", K_DIM);
        }
        cv_text(8, 112, &FONT_XS, "CLOSES", K_DIM);
        cv_text(52, 112, &FONT_XS, GX_TGT[ui.gx_tgt].name, K_TEXT);
    } else {
        cv_text(4, 18, &FONT_B, FXP[p].name, p == 18 ? KC_FLEX : FXP[p].bit < 63 ? fx_color(FXP[p].bit) : K_TEXT);
        if (draw_fxscope(p)) {
            if (p == 18) {
                cv_text(4, 112, &FONT_XS, "A LOOK AT THE PAD YOU PLAYED LAST (NOT EDITED):", K_DIM);
                cv_text(4, 126, &FONT_XS, "TALL = OLDER, BOX = LIVE, DASH = MUTE.", K_DIM);
            } else {
            cv_text(4, 112, &FONT_XS, FXP[p].hold ? "HOLD ANY KEY TO HEAR IT." : "THE EFFECT IS ON WHILE YOU EDIT.", K_DIM);
            cv_text(4, 126, &FONT_XS, "THE KNOBS SET IT. DIAL: NEXT PAGE.", K_DIM);
            }
        } else {
            cv_text(4, 50, &FONT_XS, p == 16 ? "THE AUTO-DJ'S SETTINGS: NO EFFECT HERE." : p == 17 ? "THE UNIT'S SETTINGS: NO EFFECT HERE." :
                                     FXP[p].hold ? "HOLD ANY KEY TO HEAR IT." : "THE EFFECT IS ON WHILE YOU EDIT.", K_DIM);
            cv_text(4, 64, &FONT_XS, p == 16 || p == 17 ? "THE KNOBS SET THEM. DIAL: NEXT PAGE." : "THE KNOBS SET IT. DIAL: NEXT PAGE.", K_DIM);
            if (FXP[p].bit == 63) {               /* 1.0.5: a settings page says what each of its knobs does, always */
                static const char *const H_SET[4] = {"SAVER: SCREEN DARK WHEN LEFT ALONE", "ADVANCED: ON = EVERY PAGE, DJ", "COMPOSER: OFF = EMPTY UNTIL YOU RECORD", ""};
                static const char *const H_DJ[4] = {"PIECES: BARS UNTIL A NEW PIECE MIXES IN", "RAMP: THE TEMPO CLIMBS EACH ROUND", "INTRO: A SLOW BUILD FROM PLAY", "KEY: THE DROP'S KEY; WALK: PIECE TO PIECE"};
                static const char *const H_USB[4] = {"LEVEL: USB VOLUME, KNOB OR FIXED", "MIDI OUT: SEND THE NOTES OVER USB", "LIGHTS: KEYS LIGHT TO THE MUSIC", "VOICES: WHICH SET OF 30 DX SOUNDS"};
                static const char *const H_KEYS[4] = {"ARP: HOLD A CHORD AND IT PLAYS", "HOLD: KEYS LET GO RING ON", "RATE: HOW FAST THE ARP STEPS", "RANGE: HOW MANY OCTAVES IT CLIMBS"};
                const char *const *hp = nm_eq(FXP[p].name, "SETTINGS") ? H_SET : nm_eq(FXP[p].name, "AUTO DJ") ? H_DJ : nm_eq(FXP[p].name, "USB & MIDI") ? H_USB :
                                        nm_eq(FXP[p].name, "KEYS") ? H_KEYS : 0;
                if (hp) {
                    int hk;
                    cv_rect(0, 46, 240, 80, K_BG);
                    for (hk = 0; hk < 4; hk++)
                        if (hp[hk][0])
                            cv_text(4, 48 + hk * 14, &FONT_XS, hp[hk], K_TEXT);
                    cv_text(4, 108, &FONT_XS, "DIAL: NEXT PAGE", K_DIM);
                }
            }
            if (nm_eq(FXP[p].name, "CHANGE")) {   /* the CHANGE page: what it does (the generic lines above are for effects) */
                cv_rect(0, 46, 240, 60, K_BG);
                cv_text(4, 50, &FONT_XS, "ON EVERY TURN CHANGE MOVES KNOBS ON", K_DIM);
                cv_text(4, 64, &FONT_XS, "AND MAKES FLIP'S CHANGES, BY PERFORM.", K_DIM);
                cv_text(4, 78, &FONT_XS, "HERE: WHAT IT MAY TOUCH. A LINE IT", K_DIM);
                cv_text(4, 92, &FONT_XS, "ALWAYS MAY, UNLESS IT IS FROZEN.", K_DIM);
            }
        }
    }
}

/* 1.0.5: the shortcut menu. SEL tapped (or held alone and let go) opens it and it stays open: SELECT turns its pages, SEL, HOME or any button closes it.
 * Held alone, SEL shows the first page while it is down. */
static int shift_show(void) { return ui.scm || ((ui.btn >> B_SEL & 1u) && ui.shift_hint && !(ui.btn_used >> B_SEL & 1u)); }
static void draw_shift(void)
{
    static const char *const T[SCM_N] = {"PLAY AND PIECES", "FIND YOUR WAY", "MUTE AND SOLO", "KEYS AND REC", "SEQUENCER", "MORE"};
    static const char *const L[SCM_N][8] = {
        {"PLAY|START / STOP", "F#5|FLIP: RANDOM CHANGES", "PRESETS|PIECE (PLAYING: CUED)", "STYLE|PLAY'S KNOB 4",
         "ALGO|MOOD", "SEL + ALGO|SOUND OR KIT OF A PART", "SEL + SAVE|STORE THE PIECE", ""},
        {"SELECT|NEXT / LAST PAGE", "HOME|PLAY", "HOME AGAIN|PERFORM: THE AUTO-DJ", "HOLD HOME|SETTINGS",
         "ENV LFO EDIT|PAD, BASS, LEAD", "ARP SEQ|PLUCK, DRUMS", "FX|EFFECT KEYS", "SEL + FX KEY|ITS SETTINGS"},
        {"HOLD GLO|SHOWS THE MIXER", "WHITE KEYS|MUTE A TRACK", "BLACK KEYS|SOLO IT", "G5|TAP TEMPO",
         "", "", "", ""},
        {"PLAY KNOB 3|THE PART THE KEYS PLAY", "REC|RECORD IT, NEXT BAR", "HOLD REC|CLEAR IT", "SAVE + ITS KEY|HOLD THE SECTION",
         "KEYS PAGE|THE ARP: HOLD A CHORD", "REC TWICE|CLEAR EVERY PART", "BLACK KEYS|HOLD AN EFFECT", "LOW TO HIGH|ECHO, CUT, REPEAT, STOP"},
        {"WHITE KEYS|PATTERN 1-6 (SEL)", "BLACK KEYS|COPY HERE TO 1-6 (SEL)", "ALGO|KIT (SEL)", "",
         "", "", "", ""},
        {"SEL + GLO|REMOTE (STOPPED, BROWSER)", "HOLD OCT- + OCT+ FOR 5 S: UPDATE MODE", "", "SETTINGS: HOLD HOME, THEN", "SELECT FOR THE NEXT PAGE", "", "", ""}};
    const int pg = ui.scm ? ui.scm_pg % SCM_N : 0;
    char t[40];
    int k, n = 0;
    const char *p = "SHORTCUTS ";
    while (*p)
        t[n++] = *p++;
    t[n++] = (char)('1' + pg);
    t[n++] = '/';
    t[n++] = (char)('0' + SCM_N);
    t[n++] = ' ';
    p = T[pg];
    while (*p && n < 38)
        t[n++] = *p++;
    t[n] = 0;
    cv_text(4, 1, &FONT_XS, t, K_ACC);
    for (k = 0; k < 8; k++)
        if (L[pg][k][0]) {                       /* "KEY|WHAT IT DOES": two columns (the font is not fixed width) */
            char l[40];
            int j = 0;
            const char *q = L[pg][k], *r = q;
            while (*r && *r != '|')
                r++;
            while (q < r && j < 38)
                l[j++] = *q++;
            l[j] = 0;
            cv_text(4, 17 + k * 13, &FONT_XS, l, *r ? K_ACC : K_TEXT);
            if (*r)
                cv_text(96, 17 + k * 13, &FONT_XS, r + 1, K_TEXT);
        }
    cv_rect(0, 124, 240, 1, K_LINE);
    cv_text(4, 129, &FONT_XS, ui.scm ? "TURN SELECT: NEXT PAGE.  SEL: CLOSE" : "LET GO OF SEL: OPEN THE LIST", K_ACC);
}

/* the load, as text: CPU (the first core), XR (the xruns), C2 and the second core's load (the experimental build), S1/S2 (the engine is
 * easing off to keep up; absent while all is well) */
static void cpu_line(char *c)
{
    int n = 0;
    c[n++] = 'C', c[n++] = 'P', c[n++] = 'U', c[n++] = ' ';
    itoa_u(plat_cpu_pct(), c + n);
    while (c[n])
        n++;
    c[n++] = ' ', c[n++] = 'X', c[n++] = 'R', c[n++] = ' ';
    itoa_u(plat_xruns() > 999u ? 999u : plat_xruns(), c + n);
    while (c[n])
        n++;
    if (plat_core2()) {                          /* C2: the reverb and more on the second core; C1: it fell back to one */
        c[n++] = ' ', c[n++] = 'C', c[n++] = plat_core2() == 1u ? '2' : '1', c[n] = 0;
        if (plat_core2() == 1u) {                /* and how full the other core is */
            c[n++] = ' ';
            itoa_u(plat_cpu1_pct() > 99u ? 99u : plat_cpu1_pct(), c + n);
            while (c[n])
                n++;
        }
    }
    if (en_shed_level)
        c[n++] = ' ', c[n++] = 'S', c[n++] = (char)('0' + en_shed_level);
    c[n] = 0;
}

/* the track mix (GLO held): the keys, as the FX menu's, each its track's mute (M:) or solo (S:), lit while on */
static void draw_mix(void)
{
    int k;
    char c[40];
    cv_text(4, 1, &FONT_XS, "MIX: GLO + KEY", K_ACC);
    cpu_line(c);
    cv_text(118, 1, &FONT_XS, c, K_DIM);
    if (ui.dj_on) {                            /* the auto-DJ: where it is, under the load */
        char d[24];
        const char *pn = ui.dj_phase == 0 ? "DJ GROOVE " : ui.dj_phase == 1 ? "DJ BREAK " : "DJ BUILD ";
        int n = 0;
        while (*pn)
            d[n++] = *pn++;
        itoa_u(ui.dj_n, d + n);
        if (ui.dj_nr > 1) {                    /* the round */
            while (d[n])
                n++;
            d[n++] = ' ';
            d[n++] = 'R';
            d[n++] = (char)('1' + (ui.dj_round < 8 ? ui.dj_round : 7));
            d[n++] = '/';
            d[n++] = (char)('0' + ui.dj_nr);
            d[n] = 0;
        }
        cv_text(118, 8, &FONT_XS, d, K_ACC);
    }
    for (k = 0; k < NKEYS; k++) {
        int code = MIXK[k], on = mix_state(k);
        int32_t x = (k / 9) * 80, y = 16 + (k % 9) * 14;   /* (the FX menu's columns) */
        int pc = (5 + k) % 12, oct = 3 + (5 + k) / 12, black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
        char t[24], lb[12];
        int n = 0, j = 0;
        const char *nm = EN_NOTE_NAME[pc];
        if (code < 0)
            continue;
        while (*nm)
            t[n++] = *nm++;
        t[n++] = (char)('0' + oct);
        t[n] = 0;
        if (code < 8 || (code >= 8 && code < 16)) {
            const char *q = MIX_NAME[code < 8 ? code : code - 8];
            lb[j++] = code < 8 ? 'M' : 'S';
            lb[j++] = ':';
            while (*q && j < 11)
                lb[j++] = *q++;
            lb[j] = 0;
        } else if (code == 16 || code == 17) {
            const char *q = code == 16 ? "M:DRUMS" : "S:DRUMS";
            while (*q)
                lb[j++] = *q++;
            lb[j] = 0;
        } else if (code == 29) {
            const char *q = "TAP TEMPO";
            while (*q)
                lb[j++] = *q++;
            lb[j] = 0;
        } else {
            const char *q = "CLEAR";
            while (*q)
                lb[j++] = *q++;
            lb[j] = 0;
        }
        {
            const uint16_t kc = code < 8 || code == 16 ? KC_MUTE : (code >= 8 && code < 16) || code == 17 ? KC_FILTER : code == 18 ? KC_MOVE : KC_BUILD;
            if (on)
                cv_round(x, y - 1, 79, 14, 2, kc);
            else
                cv_rect(x, y + 1, 1, 10, kc);
            cv_text(x + 2, y, &FONT_XS, t, on ? K_BG : black ? K_DIM : K_TEXT);
            cv_text(x + 25, y, &FONT_XS, lb, on ? K_BG : kc);
        }
    }
}


/* THE SCOPES: on the pages that shape a sound the main area draws what the knobs make: the envelopes' curves, the
 * LFOs' waves, the filters' response, the echo and the reverb. The shape follows the knobs as they turn; a dot
 * runs along it so the page is alive. (Drawn from the settings, not measured: it shows the idea, not the exact milliseconds.) */
#define SC_X 12
#define SC_W 216
#define SC_Y 24
#define SC_H 90
enum { SCOPE_NONE, SCOPE_PENV, SCOPE_DENV, SCOPE_AENV, SCOPE_PLFO, SCOPE_DLFO, SCOPE_DFILT, SCOPE_AFILT, SCOPE_SPACE, SCOPE_CMEL, SCOPE_MASTER, SCOPE_MIX, SCOPE_REVERB, SCOPE_GROOVE, SCOPE_ACANS, SCOPE_STEPS, SCOPE_ACSTEP, SCOPE_CMSTEP, SCOPE_BMOTION };
static int scope_kind(int v)
{
    switch (v) {
    case V_PADENV: return SCOPE_PENV;
    case V_DRENV: return SCOPE_DENV;
    case V_ACENV: return SCOPE_AENV;
    case V_PADLFO: return SCOPE_PLFO;
    case V_DRLFO: return SCOPE_DLFO;
    case V_DRONE: return SCOPE_BMOTION;
    case V_DRFILT: return SCOPE_DFILT;
    case V_ACID: return SCOPE_AFILT;
    case V_SPACE: return SCOPE_SPACE;
    case V_MASTER: return SCOPE_MASTER;
    case V_REVERB: return SCOPE_REVERB;
    case V_MIXER: return SCOPE_MIX;
    case V_GROOVE: return SCOPE_GROOVE;
    case V_STEPS: return SCOPE_STEPS;
    case V_ACSTEP: return SCOPE_ACSTEP;
    case V_CMSTEP: return SCOPE_CMSTEP;
    case V_ACANS: return SCOPE_ACANS;
    case V_CMEL: case V_CMEL2: return SCOPE_CMEL;
    default: return SCOPE_NONE;
    }
}
static uint32_t scope_tick(void) { return plat_ms() / 90u; }       /* ~11 steps a second for the dot */

static float lfo_wave(int shape, float ph)       /* -1..1; ph in cycles */
{
    float f = ph - fm_floorf(ph);
    switch (shape) {
    case 0: return fm_sinf(ph * FM_TWO_PI);
    case 1: return f < 0.5f ? 4.0f * f - 1.0f : 3.0f - 4.0f * f;
    case 2: return 2.0f * f - 1.0f;
    case 3: return f < 0.5f ? 1.0f : -1.0f;
    case 4: return (float)(noise(2166136261u, (uint32_t)(ph * 4.0f + 100.0f)) >> 8 & 255u) * (1.0f / 127.5f) - 1.0f;
    default: return 0.6f * fm_sinf(ph * FM_TWO_PI) + 0.4f * fm_sinf(ph * 2.7f * FM_TWO_PI + 1.3f);
    }
}

static uint8_t sc_y[SC_W];
static int32_t sc_oy = SC_Y, sc_oh = SC_H;       /* the trace's top and height (the effects' pages draw it smaller) */
static void scope_trace(uint16_t col)            /* sc_y[x] (0 .. SC_H): a filled curve with a bright line, and the baseline */
{
    int32_t x;
    cv_rect(SC_X, sc_oy + sc_oh, SC_W, 1, K_LINE);
    cv_rect(SC_X, sc_oy, 1, sc_oh, K_LINE);
    for (x = 0; x < SC_W; x++) {
        const int32_t y = sc_y[x], py = x ? sc_y[x - 1] : y, hi = y > py ? y : py, lo = y > py ? py : y;
        if (y > 1)
            cv_rect(SC_X + x, sc_oy + sc_oh - y, 1, y, mix(K_BG, col, 4));
        cv_rect(SC_X + x, sc_oy + sc_oh - hi - 1, 1, hi - lo + 2, col);
    }
}
static void scope_dot(float u, uint16_t col)     /* the dot at u (0..1 across) riding the trace */
{
    const int32_t x = (int32_t)(u * (float)(SC_W - 1));
    cv_disc(SC_X + x, sc_oy + sc_oh - (int32_t)sc_y[x], 3, K_TEXT);
    cv_disc(SC_X + x, sc_oy + sc_oh - (int32_t)sc_y[x], 2, col);
}
static float scope_expo(float t, float k) { return fm_exp2f(-t * k); }

/* the same, for the effects' edit pages: the effect drawn from its settings, moving where it moves */
static int draw_fxscope(int p)
{
    const float tk = (float)(scope_tick() % 64u) * (1.0f / 64.0f);
    const uint16_t col = fx_color(FXP[p].bit);
    const int32_t H = 58;
    int32_t x;
#define FS(i) ((float)ui.fxs[i] * 0.01f)
    sc_oy = 46, sc_oh = H;
    switch (p) {
    case 1: case 2: {                            /* the phaser's notches, the flanger's comb, moving with the LFO */
        const int fl = p == 2;
        const float rate = FS(fl ? EN_FXS_FL_RATE : EN_FXS_PH_RATE), depth = FS(fl ? EN_FXS_FL_DEPTH : EN_FXS_PH_DEPTH),
                    fb = FS(fl ? EN_FXS_FL_FB : EN_FXS_PH_FB), mixv = FS(fl ? EN_FXS_FL_MIX : EN_FXS_PH_MIX),
                    sw = 0.5f + 0.5f * fm_sinf(FM_TWO_PI * tk * (float)(1 + (int)(rate * 3.0f)));
        for (x = 0; x < SC_W; x++) {
            const float u = (float)x / (float)(SC_W - 1);
            float y = 1.0f;
            if (fl) {
                float c = 0.5f + 0.5f * fm_cosf(FM_TWO_PI * u * (5.0f + depth * 9.0f * sw));
                c = c * (1.0f - fb * 0.6f) + c * c * fb * 0.6f;
                y = 1.0f - mixv * (1.0f - c) * 0.9f;
            } else {
                int k;
                for (k = 0; k < 3; k++) {
                    const float c = 0.18f + 0.27f * (float)k + depth * 0.14f * (sw * 2.0f - 1.0f), w = 0.055f - 0.035f * fb, d = (u - c) / w;
                    y -= mixv * 0.9f * fm_expf(-d * d);
                }
            }
            sc_y[x] = (uint8_t)(fm_clampf(y, 0.0f, 1.0f) * (float)(H - 6));
        }
        scope_trace(col);
        return 1;
    }
    case 4:                                      /* the tape's wobble: slow wow, fast flutter */
        for (x = 0; x < SC_W; x++) {
            const float u = (float)x / (float)(SC_W - 1);
            const float y = 0.5f + FS(EN_FXS_TP_WOW) * 0.32f * fm_sinf(FM_TWO_PI * (u * 1.5f + tk)) +
                            FS(EN_FXS_TP_FLUT) * 0.12f * fm_sinf(FM_TWO_PI * (u * 9.0f + tk * 8.0f));
            sc_y[x] = (uint8_t)(fm_clampf(y, 0.0f, 1.0f) * (float)(H - 6));
        }
        scope_trace(col);
        return 1;
    case 3: {                                    /* the vinyl: hiss, and pops now and then, scrolling */
        const float hiss = FS(EN_FXS_VN_HISS), lv = 0.15f + 0.85f * FS(EN_FXS_VN_LEVEL), ck = FS(EN_FXS_VN_CRACK);
        const uint32_t t0 = scope_tick() * 3u;
        for (x = 0; x < SC_W; x++) {
            const uint32_t n = noise(2166136261u, (uint32_t)x + t0), pop = noise(n >> 7, ((uint32_t)x + t0) / 4u);
            float y = 0.5f + hiss * 0.18f * ((float)(n & 255u) * (1.0f / 127.5f) - 1.0f);
            if ((pop & 127u) < (uint32_t)(ck * 14.0f))
                y += (pop & 256u ? 1.0f : -1.0f) * lv * 0.42f;
            sc_y[x] = (uint8_t)(fm_clampf(y, 0.0f, 1.0f) * (float)(H - 6));
        }
        scope_trace(col);
        return 1;
    }
    case 6: {                                    /* the pump: the level ducking at each hit, coming back with the release */
        const int dips = ui.fxs[EN_FXS_PM_RATE] >= 4 ? 4 : 2 << (ui.fxs[EN_FXS_PM_RATE] & 3);   /* (Kick: shown as four to the bar) */
        const float depth = FS(EN_FXS_PM_DEPTH), k = 1.0f + (1.0f - FS(EN_FXS_PM_REL)) * 14.0f;
        for (x = 0; x < SC_W; x++) {
            const float u = (float)x / (float)(SC_W - 1) * (float)dips, f = u - fm_floorf(u);
            sc_y[x] = (uint8_t)((1.0f - depth * scope_expo(f, k)) * (float)(H - 6));
        }
        scope_trace(col);
        return 1;
    }
    case 9: {                                    /* the brake: the speed to a stop, then spinning back up */
        const float dn = 0.1f + 0.5f * FS(EN_FXS_BR_TIME), up = 0.05f + 0.3f * FS(EN_FXS_BR_RET), a = 0.12f;
        for (x = 0; x < SC_W; x++) {
            const float u = (float)x / (float)(SC_W - 1);
            float y;
            if (u < a)
                y = 1.0f;
            else if (u < a + dn)
                y = (1.0f - (u - a) / dn) * (1.0f - (u - a) / dn);
            else if (u > 1.0f - up)
                y = (u - (1.0f - up)) / up;
            else
                y = 0.0f;
            sc_y[x] = (uint8_t)(y * (float)(H - 6));
        }
        scope_trace(col);
        return 1;
    }
    case 7:                                      /* the riser: the filter and the wash climbing to the top */
        for (x = 0; x < SC_W; x++) {
            const float u = (float)x / (float)(SC_W - 1);
            sc_y[x] = (uint8_t)((0.12f + 0.88f * u * u) * (0.35f + 0.65f * FS(EN_FXS_RS_FILT)) * (float)(H - 6));
        }
        scope_trace(col);
        return 1;
    case 5: {                                    /* the roll: its hits, closer and louder as it speeds up */
        const float s0 = 0.30f * fm_exp2f(-(float)ui.fxs[EN_FXS_RL_START]), s1 = 0.30f * fm_exp2f(-(float)ui.fxs[EN_FXS_RL_END]),
                    sw = FS(EN_FXS_RL_SWELL);
        float u = 0.02f;
        cv_rect(SC_X, sc_oy + sc_oh, SC_W, 1, K_LINE);
        while (u < 1.0f) {
            const int32_t bh = (int32_t)((float)(H - 6) * (0.35f + 0.65f * sw * u + 0.0f * tk));
            cv_rect(SC_X + (int32_t)(u * (float)(SC_W - 6)), sc_oy + sc_oh - bh, 4, bh, col);
            u += fm_maxf(s0 + (s1 - s0) * u, 0.024f);
        }
        return 1;
    }
    case 11: {                                   /* the sweep: the filter's cutoff going up and down */
        const int cyc = 1 << (ui.fxs[EN_FXS_SW_RATE] > 2 ? ui.fxs[EN_FXS_SW_RATE] - 2 : 0);
        const float depth = 0.1f + 0.9f * FS(EN_FXS_SW_DEPTH);
        for (x = 0; x < SC_W; x++) {
            const float u = (float)x / (float)(SC_W - 1) * (float)cyc, f = u - fm_floorf(u), tri = f < 0.5f ? f * 2.0f : 2.0f - f * 2.0f;
            sc_y[x] = (uint8_t)((0.1f + 0.9f * tri * depth) * (float)(H - 6));
        }
        scope_trace(col);
        return 1;
    }
    case 10:                                     /* half time: the speed falling to a half, a quarter */
        for (x = 0; x < SC_W; x++) {
            const float u = (float)x / (float)(SC_W - 1), sp = 1.0f / (ui.fxs[EN_FXS_HF_SPEED] == 0 ? 1.5f : ui.fxs[EN_FXS_HF_SPEED] == 1 ? 2.0f : 4.0f),
                        sl = 0.03f + 0.4f * FS(EN_FXS_HF_SLIDE), f = fm_clampf((u - 0.2f) / sl, 0.0f, 1.0f);
            sc_y[x] = (uint8_t)((1.0f - (1.0f - sp) * f) * (float)(H - 6));
        }
        scope_trace(col);
        return 1;
    case 19: {                                   /* talk: the two formants (F1 above, F2) through the cycle */
        static const float VF1[5] = {700.0f, 530.0f, 270.0f, 570.0f, 300.0f}, VF2[5] = {1220.0f, 1840.0f, 2290.0f, 840.0f, 870.0f};
        const float depth = 0.15f + 0.85f * FS(EN_FXS_TK_DEPTH);
        uint8_t f2[SC_W];
        for (x = 0; x < SC_W; x++) {
            const float u = (float)x / (float)(SC_W - 1) * 2.0f, ph = u - fm_floorf(u), tri = ph < 0.5f ? ph * 2.0f : 2.0f - ph * 2.0f,
                        pos = fm_clampf(tri * 4.0f * depth, 0.0f, 4.0f);
            const int i = pos >= 4.0f ? 3 : (int)pos;
            const float fr = pos - (float)i, a = VF1[i] + (VF1[i + 1] - VF1[i]) * fr, b = VF2[i] + (VF2[i + 1] - VF2[i]) * fr;
            sc_y[x] = (uint8_t)(a * (float)(H - 6) / 2400.0f);
            f2[x] = (uint8_t)(b * (float)(H - 6) / 2400.0f);
        }
        scope_trace(mix(K_BG, col, 7));
        for (x = 0; x < SC_W; x++)
            cv_rect(SC_X + x, sc_oy + sc_oh - f2[x] - 1, 1, 2, col);
        return 1;
    }
    case 20:                                     /* wah: the band-pass at its lowest, and where the loudness will push it */
        for (x = 0; x < SC_W; x++) {
            const float k = 0.7f - 0.0058f * (float)ui.fxs[EN_FXS_WH_RESO], f = 20.0f * fm_exp2f((float)x / (float)(SC_W - 1) * 10.0f),
                        fc = 280.0f * fm_exp2f(4.0f * FS(EN_FXS_WH_RANGE) * (0.25f + 0.5f * tk)), r = f / fc, a = 1.0f - r * r,
                        m = (r * k) / fm_sqrtf(a * a + r * r * k * k + 1e-6f);
            sc_y[x] = (uint8_t)(fm_clampf(m, 0.0f, 1.0f) * (float)(H - 6));
        }
        scope_trace(col);
        return 1;
    case 18: {                                   /* Flex Beat: the last pad's bar, a column a sixteenth */
        int s;
        cv_rect(SC_X, sc_oy + sc_oh, SC_W, 1, K_LINE);
        for (s = 0; s < 16; s++) {
            const uint8_t b = en_flex_step(ui.flex_last, s);
            const int e = b & 15, rev = b >> 4 & 1, mute = b >> 5 & 1, div = b >> 6 & 3;
            const int32_t x = SC_X + 4 + s * 13, full = H - 4, hh = e == 15 ? full : 12 + (7 - e) * 5;
            if (mute) {
                cv_rect(x, sc_oy + sc_oh - 4, 11, 2, K_LINE);
            } else if (e == 15) {                /* live: a box */
                cv_frame(x, sc_oy + sc_oh - full, 11, full, KC_FLEX);
            } else {
                int k;
                cv_rect(x, sc_oy + sc_oh - hh, 11, hh, rev ? K_ACC : KC_FLEX);
                for (k = 1; k < (1 << div); k++)   /* a stutter: cut in two, four, eight */
                    cv_rect(x + k * 11 / (1 << div), sc_oy + sc_oh - hh, 1, hh, K_BG);
            }
            if (en_playing && en_flx_state == 2 && (int)(en_bars & 15u) == s)   /* (the step playing in the bar: marked) */
                cv_rect(x, sc_oy + sc_oh + 3, 11, 2, K_TEXT);
        }
        return 1;
    }
    case 14:                                     /* the reverse swell: a tail running backwards into the beat */
        for (x = 0; x < SC_W; x++) {
            const float u = (float)x / (float)(SC_W - 1);
            sc_y[x] = (uint8_t)(u * u * u * (0.4f + 0.6f * FS(EN_FXS_RV_MIX)) * (float)(H - 6));
        }
        scope_trace(col);
        return 1;
    default:
        return 0;
    }
#undef FS
}

static void draw_scope(int kind)
{
    const float tk = (float)(scope_tick() % 64u) * (1.0f / 64.0f);
    const char *title = "", *sub = "";
    uint16_t col = K_PAD;
    int32_t x;
    sc_oy = SC_Y, sc_oh = SC_H;
    if (kind == SCOPE_REVERB) {                  /* the reverb: the gap of the predelay, then the tail by its type */
        static const char *const TY[3] = {"PLATE", "SHIMMER", "GATED"};
        const int ty = proj.par[P_RV_TYPE] < 0 ? 0 : proj.par[P_RV_TYPE] > 2 ? 2 : proj.par[P_RV_TYPE];
        const float len = 0.25f + 0.75f * (float)proj.par[P_SIZE] * 0.01f, amt = (float)proj.par[P_RV_X] * 0.01f,
                    gap = (6.0f + 24.0f * (float)proj.par[P_RV_PRE] * 0.01f) * (1.0f / 30.0f) * 0.2f, hold = 0.12f + 0.45f * amt;
        col = PLUCK_COL;
        cv_text(6, 2, &FONT_B, "REVERB", col);
        cv_text(6 + text_w(&FONT_B, "REVERB") + 8, 6, &FONT_XS, TY[ty], K_TEXT);
        cv_text(6, SC_Y + SC_H + 6, &FONT_XS, ty == 1 ? "AN OCTAVE UP, BLOOMING IN THE TAIL" : ty == 2 ? "CUT OFF AFTER THE HOLD" : "THE PLATE'S TAIL, AFTER THE PREDELAY", K_DIM);
        for (x = 0; x < SC_W; x++) {
            const float u = (float)x / (float)(SC_W - 1);
            float y = 0.0f;
            if (u >= gap) {
                const float tt = (u - gap) / (1.0f - gap);
                y = 0.8f * scope_expo(tt / len, 4.0f);
                if (ty == 1) {                   /* the bloom: humps late in the tail, as high as the amount */
                    const float b1 = tt - 0.3f, b2 = tt - 0.55f;
                    y += amt * 0.35f * (fm_expf(-b1 * b1 * 90.0f) + 0.7f * fm_expf(-b2 * b2 * 90.0f));
                } else if (ty == 2) {
                    y = tt < hold ? 0.8f * scope_expo(tt / (len * 3.0f), 2.0f) : 0.0f;
                }
                y = fm_minf(y, 1.0f);
            }
            sc_y[x] = (uint8_t)(y * (float)(SC_H - 8));
        }
        scope_trace(col);
        cv_rect(SC_X, SC_Y + SC_H - 6, (int32_t)(gap * (float)SC_W), 2, K_ACC);   /* the predelay */
        return;
    }
    if (kind == SCOPE_ACANS) {                   /* the acid's answer: the line as it is played (the call), and as it is answered, a dot a step at its note's height */
        static const char *const RN[9] = {"AS IT IS", "OCTAVE", "FIFTH", "THIRD", "MIRROR", "REVERSE", "ROTATE", "SPARSE", "ACCENTS"};
        static const char *const RD[5] = {"DOWN 2", "DOWN", "SAME REGISTER", "UP", "UP 2"};
        const int resp = proj.par[P_AC_RESP], rk = resp / 5, len = en_acid_len ? en_acid_len : 16;
        int row, s;
        static const char *const ORD[16] = {"EVERY 2ND BAR", "EVERY 3RD BAR", "EVERY 4TH BAR", "EVERY 5TH BAR", "EVERY 6TH BAR", "EVERY 7TH BAR", "EVERY 8TH BAR", "BAR BEFORE A DRUM CHANGE",
                                            "EVERY 2ND LOOP", "EVERY 3RD LOOP", "EVERY 4TH LOOP", "EVERY 5TH LOOP", "EVERY 6TH LOOP", "EVERY 7TH LOOP", "EVERY 8TH LOOP", "LOOP AFTER A DRUM FILL"};
        const char *tx = ORD[(proj.par[P_AC_EVERY] < 0 ? 0 : proj.par[P_AC_EVERY] > 7 ? 7 : proj.par[P_AC_EVERY]) + (proj.par[P_AC_CHANCE] ? 8 : 0)];
        cv_text(6, 2, &FONT_B, "ANSWER", K_ACID);
        cv_text(6 + text_w(&FONT_B, "ANSWER") + 8, 6, &FONT_XS, resp ? "THE LINE ASKS, THEN ANSWERS" : "OFF: TURN ANSWER", K_DIM);
        for (row = 0; row < 2; row++) {
            const int32_t top = row ? 78 : 30, h = 36;
            const int r = row ? resp : 0;
            if (row && resp) {
                char lb[28];
                const char *q = RN[rk], *d = RD[resp % 5];
                int j = 0;
                while (*q)
                    lb[j++] = *q++;
                lb[j++] = ' ';
                while (*d && j < 26)
                    lb[j++] = *d++;
                lb[j] = 0;
                cv_text(4, top - 8, &FONT_XS, lb, en_acid_ans ? K_TEXT : K_ACC);
            } else {
                cv_text(4, top - 8, &FONT_XS, row ? RN[0] : "CALL", en_acid_ans && !row ? K_DIM : row ? K_ACC : K_ACID);
            }
            if (row)
                cv_text(236 - text_w(&FONT_XS, tx), top - 8, &FONT_XS, tx, K_DIM);
            cv_rect(10, top + h, 220, 1, K_LINE);
            for (s = 0; s < 16; s++) {
                const int n = en_acid_preview(s, r);
                const int32_t x = 12 + s * 13;
                if (s >= len) {
                    cv_rect(x + 4, top + h - 1, 3, 1, K_LINE);
                    continue;
                }
                if (n < 0) {
                    cv_rect(x + 4, top + h - 1, 3, 1, K_LINE);
                } else {
                    const int32_t y = top + h - 3 - (int32_t)(n - 28) * (h - 5) / 68;
                    cv_rect(x, y, 10, 3, row ? K_ACC : K_ACID);
                }
                if (en_playing && s == (int)en_acid_pos)
                    cv_rect(x, top + h + 2, 10, 1, K_TEXT);
            }
        }
        return;
    }
    if (kind == SCOPE_GROOVE) {                  /* the groove: each lane as it plays (a hit added: bright; one taken out: a dash), the lane chosen framed, its source and density */
        int l, s;
        cv_text(6, 2, &FONT_B, "GROOVE", K_ACC);
        cv_text(6 + text_w(&FONT_B, "GROOVE") + 8, 6, &FONT_XS, "DENSITY, SOURCE: PER LANE", K_DIM);
        for (l = 0; l < EN_NLANE; l++) {
            const int src = proj.par[P_LSRC + l] ? proj.par[P_LSRC + l] - 1 : en_pat_now, dens = proj.par[P_DENS + l];
            const uint16_t wr = en_pats[src][l], pl = en_lane_mask(l, src, dens);
            const int32_t y = 22 + l * 17, sel = l == (int)ui.lane;
            char tx[6];
            if (sel)
                cv_rect(0, y - 1, 240, 16, K_PANEL);
            cv_text(4, y + 2, &FONT_XS, LANE_SHORT[l], sel ? K_TEXT : K_DIM);
            for (s = 0; s < 16; s++) {
                const int32_t x = 44 + s * 9;
                const int on = pl >> s & 1, was = wr >> s & 1;
                if (on)
                    cv_rect(x, y + 1, 7, 11, was ? LANE_COL(l) : K_TEXT);
                else if (was)
                    cv_rect(x, y + 5, 7, 3, K_LINE);
                else
                    cv_rect(x + 3, y + 6, 1, 1, K_LINE);
                if (en_playing && s == (int)en_lane_pos[l])
                    cv_rect(x, y + 13, 7, 1, K_TEXT);
            }
            tx[0] = proj.par[P_LSRC + l] ? 'P' : '=';
            tx[1] = proj.par[P_LSRC + l] ? (char)('0' + proj.par[P_LSRC + l]) : 0;
            tx[2] = 0;
            cv_text(192, y + 2, &FONT_XS, tx, proj.par[P_LSRC + l] ? K_ACC : K_DIM);
            itoa_u((uint32_t)dens, tx);
            cv_text(212, y + 2, &FONT_XS, tx, dens == 50 ? K_DIM : K_ACC);
        }
        return;
    }
    if (kind == SCOPE_STEPS) {                   /* the steps: the lane's sixteen steps as they play, each with its level (height), push (shift) and ratchet (the bars under it); the step chosen framed */
        static const uint8_t NH[8] = {1, 2, 3, 4, 6, 2, 3, 4};                            /* a ratchet's hits */
        static const uint8_t RV[8][6] = {{9, 0, 0, 0, 0, 0}, {9, 7, 0, 0, 0, 0}, {9, 7, 5, 0, 0, 0}, {9, 7, 5, 4, 0, 0},
                                         {9, 8, 7, 6, 5, 4}, {3, 9, 0, 0, 0, 0}, {4, 6, 9, 0, 0, 0}, {3, 5, 7, 9, 0, 0}};   /* and their heights */
        static const uint8_t LH[4] = {36, 12, 22, 46};                                    /* a level's height */
        const int l = ui.lane % EN_NLANE, src = proj.par[P_LSRC + l] ? proj.par[P_LSRC + l] - 1 : en_pat_now;
        const uint16_t pl = en_lane_mask(l, src, proj.par[P_DENS + l]);
        int s;
        char tx[24];
        cv_text(6, 2, &FONT_B, "STEPS", LANE_COL(l));
        cv_text(6 + text_w(&FONT_B, "STEPS") + 8, 6, &FONT_XS, "RATCHET, PUSH, LEVEL: PER STEP", K_DIM);
        cv_text(4, 22, &FONT_XS, LANE_SHORT[l], K_TEXT);
        cv_text(34, 22, &FONT_XS, "KEYS CHOOSE THE STEP", K_DIM);
        for (s = 0; s < 16; s++) {
            const int32_t x0 = 16 + s * 13;
            const uint32_t md = en_mod[l][s];
            const int on = pl >> s & 1, rt = (int)(md & 7u), pu = (int)(md >> 3 & 7u), lv = (int)(md >> 6), cur = s == (int)(ui.stp & 15u);
            if (cur)
                cv_rect(x0 - 1, 34, 13, 70, K_PANEL);
            if (s % 4 == 0)
                cv_rect(x0 - 1, 33, 1, 72, K_LINE);
            if (on)
                cv_rect(x0 + pu, 80 - LH[lv], 6, LH[lv], lv == 1 ? mix(K_BG, LANE_COL(l), 10) : LANE_COL(l));
            else
                cv_rect(x0 + 4, 79, 2, 1, K_LINE);
            if (md && !on)
                cv_rect(x0 + 2, 84, 7, 1, K_DIM);      /* (a trick on a step with no hit: it waits for one) */
            if (pu)
                cv_rect(x0, 81, 1 + pu, 1, K_TEXT);     /* the push, from the grid line to where it lands */
            if (rt) {
                int h;
                for (h = 0; h < NH[rt]; h++) {
                    const int32_t hh = (int32_t)RV[rt][h], hx = x0 + (NH[rt] > 1 ? h * 10 / (NH[rt] - 1) : 0);
                    cv_rect(hx, 96 - hh, 2, hh, on ? K_ACC : K_DIM);
                }
            }
            if (en_playing && s == (int)en_lane_pos[l])
                cv_rect(x0, 100, 11, 2, K_TEXT);
            if (cur)
                cv_rect(x0 - 1, 103, 13, 1, K_ACC);
        }
        {
            static const char *const RN[8] = {"NO RATCHET", "X2", "X3", "X4", "X6", "FLAM", "SWELL 3", "SWELL 4"};
            static const char *const LN[4] = {"NORMAL", "GHOST", "SOFT", "ACCENT"};
            const uint32_t md = en_mod[l][ui.stp & 15];
            int n = 0;
            const char *p = "STEP ";
            while (*p)
                tx[n++] = *p++;
            itoa_u((uint32_t)(ui.stp & 15u) + 1u, tx + n);
            cv_text(4, 112, &FONT_XS, tx, K_TEXT);
            cv_text(48, 112, &FONT_XS, RN[md & 7u], md & 7u ? K_ACC : K_DIM);
            n = 0;
            tx[n++] = 'P';
            tx[n++] = 'U';
            tx[n++] = 'S';
            tx[n++] = 'H';
            tx[n++] = ' ';
            itoa_u(md >> 3 & 7u, tx + n);
            cv_text(112, 112, &FONT_XS, tx, md >> 3 & 7u ? K_ACC : K_DIM);
            cv_text(160, 112, &FONT_XS, LN[md >> 6], md >> 6 ? K_ACC : K_DIM);
        }
        return;
    }
    if (kind == SCOPE_ACSTEP) {                  /* the acid steps: the line as it plays, a bar a step (its height the note), the accent bright, a slide joined to the next; the step chosen framed */
        const int len = proj.par[P_AC_LEN] < 1 ? 1 : proj.par[P_AC_LEN] > 16 ? 16 : proj.par[P_AC_LEN];
        int s;
        char tx[24];
        as_sync();
        cv_text(6, 2, &FONT_B, "LEAD STEPS", K_ACID);
        cv_text(6 + text_w(&FONT_B, "LEAD STEPS") + 8, 6, &FONT_XS, proj.par[P_AC_LOCK] ? "FROZEN" : "FREE: IT EVOLVES", proj.par[P_AC_LOCK] ? K_ACC : K_DIM);
        for (s = 0; s < 16; s++) {
            const int32_t x0 = 16 + s * 13;
            const int kind_s = as_kind(s), cur = s == (int)(ui.astp & 15u), beyond = s >= len;
            const int p = ui.as_off[s] + 7 * ui.as_oct[s];
            const int32_t h = 6 + p * 2;
            if (cur)
                cv_rect(x0 - 1, 24, 13, 84, K_PANEL);
            if (s % 4 == 0)
                cv_rect(x0 - 1, 23, 1, 86, K_LINE);
            if (kind_s) {
                const uint16_t c = beyond ? K_DIM : kind_s == 2 || kind_s == 4 ? K_ACC : K_ACID;
                cv_rect(x0, 100 - h, 9, h, c);
                if (kind_s >= 3)
                    cv_rect(x0 + 9, 100 - h, 4, 3, beyond ? K_DIM : K_ACID);     /* the slide: into the next */
            } else {
                cv_rect(x0 + 3, 99, 4, 1, K_LINE);
            }
            if (en_playing && s == (int)en_acid_pos)
                cv_rect(x0, 104, 9, 2, K_TEXT);
            if (cur)
                cv_rect(x0 - 1, 107, 13, 1, K_ACC);
        }
        {
            static const char *const KN[5] = {"REST", "NOTE", "ACCENT", "SLIDE", "ACCENT + SLIDE"};
            int n = 0;
            const char *q = "STEP ";
            while (*q)
                tx[n++] = *q++;
            itoa_u((uint32_t)(ui.astp & 15u) + 1u, tx + n);
            cv_text(4, 112, &FONT_XS, tx, K_TEXT);
            cv_text(48, 112, &FONT_XS, KN[as_kind(ui.astp & 15)], as_kind(ui.astp & 15) ? K_ACC : K_DIM);
            n = 0;
            tx[n++] = '+';
            itoa_u((uint32_t)ui.as_off[ui.astp & 15], tx + n);
            cv_text(136, 112, &FONT_XS, tx, K_DIM);
        }
        return;
    }
    if (kind == SCOPE_CMSTEP) {                  /* the pluck steps: the line, a bar a step (its height the rung), the accent bright, a soft one dim; the step chosen framed */
        int s;
        char tx[24];
        cv_text(6, 2, &FONT_B, "PLUCK STEPS", KC_COLOR);
        cv_text(6 + text_w(&FONT_B, "PLUCK STEPS") + 8, 6, &FONT_XS, proj.par[P_CM_LOCK] ? "FROZEN" : "FREE: DEJA VU'S LOOP", proj.par[P_CM_LOCK] ? K_ACC : K_DIM);
        for (s = 0; s < 16; s++) {
            const int32_t x0 = 16 + s * 13;
            const int lv = en_cm_lvl[s], cur = s == (int)(ui.pstp & 15u);
            const int32_t h = 8 + (int32_t)en_cm_rung[s] * 6;
            if (cur)
                cv_rect(x0 - 1, 24, 13, 84, K_PANEL);
            if (s % 4 == 0)
                cv_rect(x0 - 1, 23, 1, 86, K_LINE);
            if (lv)
                cv_rect(x0, 100 - h, 9, h, lv == 3 ? K_ACC : lv == 1 ? mix(K_BG, KC_COLOR, 8) : KC_COLOR);
            else
                cv_rect(x0 + 3, 99, 4, 1, K_LINE);
            if (en_playing && s == (int)en_cm_pos)
                cv_rect(x0, 104, 9, 2, K_TEXT);
            if (cur)
                cv_rect(x0 - 1, 107, 13, 1, K_ACC);
        }
        {
            static const char *const LN[4] = {"REST", "SOFT", "NOTE", "ACCENT"};
            int n = 0;
            const char *q = "STEP ";
            while (*q)
                tx[n++] = *q++;
            itoa_u((uint32_t)(ui.pstp & 15u) + 1u, tx + n);
            cv_text(4, 112, &FONT_XS, tx, K_TEXT);
            cv_text(48, 112, &FONT_XS, LN[en_cm_lvl[ui.pstp & 15] & 3], en_cm_lvl[ui.pstp & 15] ? K_ACC : K_DIM);
            n = 0;
            q = "NOTE ";
            while (*q)
                tx[n++] = *q++;
            itoa_u((uint32_t)en_cm_rung[ui.pstp & 15] + 1u, tx + n);
            cv_text(120, 112, &FONT_XS, tx, K_DIM);
        }
        return;
    }
    if (kind == SCOPE_MIX) {                     /* the mixer: a strip a layer, its level set and its level now, the output last */
        static const char *const NAME[6] = {"PAD", "BAS", "LEAD", "PLK", "DRUM", "OUT"};
        static const uint8_t TRK[6] = {0x40, 0x10, 0x20, 0x80, 0x0F, 0};
        const uint8_t lv[5] = {(uint8_t)proj.par[P_PAD], (uint8_t)proj.par[P_BASS], (uint8_t)proj.par[P_ACID], (uint8_t)proj.par[P_CM_LVL], (uint8_t)proj.par[P_PULSE]};
        float live[6], dg = 0.0f;
        const uint16_t C[6] = {K_PAD, K_BASS, K_ACID, KC_COLOR, RGB(255, 160, 60), K_ACC};
        int k, d;
        for (d = 0; d < EN_NLANE; d++)
            dg = fm_maxf(dg, en_drum_glow[d]);
        live[0] = en_pad_level, live[1] = en_bass_level, live[2] = en_acid_level, live[3] = en_cm_level, live[4] = dg, live[5] = en_out_peak;
        cv_text(6, 2, &FONT_B, "MIXER", K_PAD);
        cv_text(6 + text_w(&FONT_B, "MIXER") + 8, 6, &FONT_XS, "SET LEVEL, AND WHAT SOUNDS", K_DIM);
        for (k = 0; k < 6; k++) {
            const int32_t sx = 10 + k * 36, sh = SC_H - 18, top = SC_Y + 12;
            const int muted = k < 5 && (ui.trk_m & TRK[k]) == TRK[k], solo = k < 5 && ui.trk_s & TRK[k];
            const int32_t set = k < 5 ? (int32_t)lv[k] * sh / 100 : 0, now = (int32_t)(fm_minf(live[k], 1.0f) * (float)sh);
            char tx[8];
            cv_rect(sx, top, 30, sh, k == ui.mix_trk ? K_TEXT : K_LINE);   /* (the chosen layer framed) */
            cv_rect(sx + 1, top + 1, 28, sh - 2, K_BG);
            if (k < 5) {
                cv_rect(sx + 1, top + sh - 1 - set, 18, set, muted ? K_DIM : mix(K_BG, C[k], 5));   /* the fader: what it is set to */
                cv_rect(sx, top + sh - 1 - set, 20, 2, muted ? K_DIM : C[k]);
                itoa_u((uint32_t)lv[k], tx);
                cv_text(sx + 2, SC_Y - 2, &FONT_XS, tx, muted ? K_DIM : K_TEXT);
            }
            if (now > 0)
                cv_rect(sx + 21, top + sh - 1 - now, 8, now, muted ? K_DIM : C[k]);                  /* the meter: what sounds */
            cv_text(sx + (30 - text_w(&FONT_XS, NAME[k])) / 2, top + sh + 3, &FONT_XS, NAME[k], muted ? K_DIM : solo ? K_ACC : K_TEXT);
            if (muted)
                cv_text(sx + 11, top + sh / 2 - 4, &FONT_XS, "M", K_TEXT);
            if (k < 5) {                         /* its place: a tick under the strip, across its width */
                const int32_t pxm = sx + 2 + (int32_t)proj.par[P_PAN + k] * 26 / 100;
                cv_rect(pxm, top + sh + 13, 2, 3, proj.par[P_PAN + k] == 50 ? K_DIM : K_ACC);
            }
        }
        return;
    }
    if (kind == SCOPE_MASTER) {                  /* the master bus: the compressor's curve (in, out, in dB), where the limiter stops it, and the meters */
        const int PW = 108, PH = SC_H;
        const float thr = -30.0f + 0.3f * (float)proj.par[P_MC_THR], make = 0.12f * (float)proj.par[P_MC_MAKE],
                    ceil = -12.0f + 0.12f * (float)proj.par[P_ML_CEIL];
        static const float RATIO[7] = {1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 6.0f, 10.0f};
        const float slope = 1.0f - 1.0f / RATIO[proj.par[P_MC_RATIO] < 0 ? 0 : proj.par[P_MC_RATIO] > 6 ? 6 : proj.par[P_MC_RATIO]];
        const int32_t px = SC_X, py = SC_Y;
        int32_t bx = px + PW + 14, bw = SC_W - PW - 14, y;
        char t[24];
        col = KC_FILTER;
        cv_text(6, 2, &FONT_B, "MASTER", col);
        cv_text(6 + text_w(&FONT_B, "MASTER") + 8, 6, &FONT_XS, "COMPRESSOR, LIMITER", K_DIM);
        cv_rect(px, py, 1, PH, K_LINE);
        cv_rect(px, py + PH, PW, 1, K_LINE);
        cv_rect(px + (int32_t)((thr + 36.0f) * (float)PW / 36.0f), py, 1, PH, mix(K_BG, col, 5));         /* the threshold */
        for (x = 0; x < PW; x++) {
            const float in = -36.0f + 36.0f * (float)x / (float)(PW - 1), lv = in - thr;
            float gr = 0.0f, out;
            int32_t yy;
            if (lv > 3.0f)
                gr = slope * lv;
            else if (lv > -3.0f)
                gr = slope * (lv + 3.0f) * (lv + 3.0f) * (1.0f / 12.0f);
            out = in - gr + make;
            if (out > ceil)
                out = ceil;
            yy = (int32_t)((out + 36.0f) * (float)PH / 48.0f);
            yy = yy < 0 ? 0 : yy > PH - 2 ? PH - 2 : yy;
            if (x % 3 == 0)                      /* unity, dotted */
                cv_rect(px + x, py + PH - (int32_t)((in + 36.0f) * (float)PH / 48.0f), 1, 1, K_DIM);
            cv_rect(px + x, py + PH - yy - 1, 1, 3, col);
        }
        y = py + PH - (int32_t)((ceil + 36.0f) * (float)PH / 48.0f);                                           /* the ceiling */
        cv_rect(px, y, PW, 1, mix(K_BG, K_ACC, 6));
        /* the meters, as they are now: the compressor's reduction, the limiter's, the output's peak */
        {
            const float gr = en_comp_gr, lg = en_lim_gr, pk = en_out_peak;
            int32_t w;
            cv_text(bx, py, &FONT_XS, "COMP", K_DIM);
            w = (int32_t)(fm_minf(gr / 18.0f, 1.0f) * (float)bw);
            cv_rect(bx, py + 14, bw, 8, K_LINE);
            if (w > 0)
                cv_rect(bx + bw - w, py + 14, w, 8, KC_FILTER);
            {   /* the reduction as "-3.2 dB" ("0 dB" when none) */
                const uint32_t g10 = (uint32_t)(gr * 10.0f + 0.5f);
                int j = 0;
                if (g10) {
                    t[j++] = '-';
                    itoa_u(g10 / 10u, t + j);
                    while (t[j])
                        j++;
                    t[j++] = '.';
                    t[j++] = (char)('0' + g10 % 10u);
                } else {
                    t[j++] = '0';
                }
                t[j++] = ' ', t[j++] = 'd', t[j++] = 'B', t[j] = 0;
                cv_text(bx, py + 26, &FONT_XS, t, K_TEXT);
            }
            cv_text(bx, py + 42, &FONT_XS, "LIMIT", K_DIM);
            w = (int32_t)(fm_minf(lg / 12.0f, 1.0f) * (float)bw);
            cv_rect(bx, py + 56, bw, 8, K_LINE);
            if (w > 0)
                cv_rect(bx + bw - w, py + 56, w, 8, K_ACC);
            cv_text(bx, py + 68, &FONT_XS, "OUT", K_DIM);
            w = (int32_t)(fm_minf(pk, 1.0f) * (float)bw);
            cv_rect(bx, py + 80, bw, 6, K_LINE);
            if (w > 0)
                cv_rect(bx, py + 80, w, 6, pk > 0.9f ? K_ACC : K_PAD);
        }
        cv_text(6, SC_Y + SC_H + 6, &FONT_XS, "IN ACROSS, OUT UP: KNEE, CEILING", K_DIM);
        return;
    }
    if (kind == SCOPE_CMEL) {                    /* the counter-melody: its decay, and the line it plays over a bar (the chord's tones, low to high) */
        static const uint8_t RATE[5] = {4, 3, 2, 1, 8};
        const int st = proj.par[P_CM_STYLE], ri = proj.par[P_CM_RATE] < 0 ? 0 : proj.par[P_CM_RATE] > 4 ? 4 : proj.par[P_CM_RATE], n = 6;
        const float T = 0.1f * fm_exp2f((float)proj.par[P_CM_DEC] * 0.045f);
        int s, k;
        col = PLUCK_COL;
        for (x = 0; x < SC_W; x++) {
            const float u = (float)x / (float)(SC_W - 1);
            sc_y[x] = (uint8_t)(scope_expo(u * 1.2f / T, 10.0f) * (float)(SC_H - 8) * 0.45f);
        }
        cv_text(6, 2, &FONT_B, "PLUCK", col);
        cv_text(6 + text_w(&FONT_B, "PLUCK") + 8, 6, &FONT_XS, EN_CM_STYLE[(unsigned)st < EN_NCMSTYLE ? st : 0], K_DIM);
        cv_text(6, SC_Y + SC_H + 6, &FONT_XS, "A BAR: THE CHORD'S TONES, AND THE RING", K_DIM);
        scope_trace(mix(K_BG, col, 8));
        for (s = 0, k = 0; s < 16; s += RATE[ri], k++) {
            int idx;
            const int per = 2 * n - 2, q = k % per;
            switch (st) {
            case 1: idx = n - 1 - k % n; break;
            case 2: idx = q < n ? q : per - q; break;
            case 3: idx = (int)(noise(31u, (uint32_t)k) >> 9) % n; break;
            case 4: idx = (2 * k) % n; break;
            case 5: idx = (3 * k) % n; break;
            default: idx = k % n; break;
            }
            cv_disc(SC_X + 6 + s * 13, SC_Y + SC_H - 8 - idx * (SC_H - 22) / (n - 1), 4, col);
        }
        return;
    }
    if (kind == SCOPE_PENV || kind == SCOPE_DENV || kind == SCOPE_AENV) {
        float seg[5];                            /* the curve's pieces as widths; their ends */
        if (kind == SCOPE_PENV) {                /* attack, hold, release, rest */
            const float a = (float)proj.par[P_PE_ATK] * 0.01f, h = (float)proj.par[P_PE_HOLD] * 0.01f,
                        r = (float)proj.par[P_PE_REL] * 0.01f, s = (float)proj.par[P_PE_REST] * 0.01f;
            float tot;
            seg[0] = 0.06f + 0.35f * a, seg[1] = 0.04f + 0.30f * h, seg[2] = 0.08f + 0.50f * r, seg[3] = 0.04f + 0.30f * s;
            tot = seg[0] + seg[1] + seg[2] + seg[3];
            seg[0] /= tot, seg[1] /= tot, seg[2] /= tot, seg[3] /= tot;
            title = "PAD ENVELOPE", sub = "ATTACK  HOLD  RELEASE  REST";
            for (x = 0; x < SC_W; x++) {
                float u = (float)x / (float)(SC_W - 1), y;
                if (u < seg[0]) {
                    const float t = u / seg[0];
                    y = 1.0f - (1.0f - t) * (1.0f - t);
                } else if (u < seg[0] + seg[1]) {
                    y = 1.0f;
                } else if (u < seg[0] + seg[1] + seg[2]) {
                    const float t = (u - seg[0] - seg[1]) / seg[2];
                    y = (1.0f - t) * (1.0f - t);
                } else {
                    y = 0.0f;
                }
                sc_y[x] = (uint8_t)(y * (float)(SC_H - 8));
            }
        } else if (kind == SCOPE_DENV) {         /* the drone's: attack then decay, as high as the amount */
            const float a = (float)proj.par[P_DE_ATK] * 0.01f, d = (float)proj.par[P_DE_DEC] * 0.01f,
                        m = 0.15f + 0.85f * (float)proj.par[P_DE_AMT] * 0.01f, wa = 0.05f + 0.30f * a, wd = 0.65f;
            col = K_BASS;
            title = "BASS ENVELOPE", sub = "ATTACK  DECAY  AMOUNT";
            for (x = 0; x < SC_W; x++) {
                const float u = (float)x / (float)(SC_W - 1);
                float y;
                if (u < wa)
                    y = u / wa;
                else
                    y = scope_expo((u - wa) / wd, 1.0f + (1.0f - d) * 9.0f);
                sc_y[x] = (uint8_t)(y * m * (float)(SC_H - 8));
            }
        } else {                                 /* the acid's: a note, then an accented one (taller), each decaying */
            const float d = (float)proj.par[P_AC_DEC] * 0.01f, ac = (float)proj.par[P_AC_ACC] * 0.01f;
            col = K_ACID;
            title = "LEAD ENVELOPE", sub = "DECAY  ACCENT  SLIDE";
            for (x = 0; x < SC_W; x++) {
                const float u = (float)x / (float)(SC_W - 1), lu = u < 0.5f ? u * 2.0f : u * 2.0f - 1.0f;
                const float amp = u < 0.5f ? 0.55f : 0.55f + 0.45f * ac;
                sc_y[x] = (uint8_t)(scope_expo(lu, 1.5f + (1.0f - d) * 9.0f) * amp * (float)(SC_H - 8));
            }
        }
        cv_text(6, 2, &FONT_B, title, col);
        cv_text(6, SC_Y + SC_H + 6, &FONT_XS, sub, K_DIM);
        scope_trace(col);
        scope_dot(tk, col);
        return;
    }
    if (kind == SCOPE_PLFO || kind == SCOPE_DLFO) {
        const int pl = kind == SCOPE_PLFO, shape = proj.par[pl ? P_PL_SHAPE : P_DL_SHAPE],
                  rate = proj.par[pl ? P_PL_RATE : P_DL_RATE] & 7, dep = proj.par[pl ? P_PL_DEPTH : P_DL_DEPTH];
        const float cyc = 8.0f * fm_exp2f(-(float)rate * 0.5f), amp = 0.06f + 0.94f * (float)dep * 0.01f;
        col = pl ? K_PAD : K_BASS;
        title = pl ? "PAD LFO" : "BASS LFO";
        sub = LFO_SHAPE_NAME_UI[(unsigned)shape < 6u ? shape : 0];
        for (x = 0; x < SC_W; x++) {
            const float u = (float)x / (float)(SC_W - 1), w = lfo_wave(shape, u * cyc + tk);
            sc_y[x] = (uint8_t)((0.5f + 0.5f * w * amp) * (float)(SC_H - 8));
        }
        cv_text(6, 2, &FONT_B, title, col);
        cv_text(6 + text_w(&FONT_B, title) + 8, 6, &FONT_XS, sub, K_DIM);
        scope_trace(col);
        cv_rect(SC_X, SC_Y + SC_H / 2, SC_W, 1, K_LINE);
        return;
    }
    if (kind == SCOPE_BMOTION) {                 /* the Bass page: this bar's motion as planned, the top's wobble over the sub, the bar played so far lit */
        enum { X0 = 8, W = 224, WT = 16, WB = 58, ST = 82, SB = 122, NOTE = 76 };
        static const char *const SUB_MOVE[9] = {"HOLD", "DIVE", "BEND", "DROP", "SWELL", "FADE", "DIP", "GATE", "PULSE"};
        static const char *const SUB_LEN[5] = {"1/16", "1/8", "1/4", "1/2", "BAR"};
        static const char *const WOB_SHAPE[7] = {"", "SINE", "TRI", "RISE", "FALL", "GATE", "DIP"};
        static const char *const WOB_CYCLE[8] = {"", "1/4", "1/8", "1/8T", "1/16", "1/2", "", ""};
        const char *style = en_genre_name(proj.genre);
        const float wd = (float)proj.par[P_DL_DEPTH] * 0.01f;
        const uint16_t wcol = mix(K_BASS, K_TEXT, 8);
        uint8_t sc[4], wc[4];
        const int has = en_bass_motion_cells(sc, wc), pos = en_playing ? (int)en_drum_pos : -1;
        int b;
        cv_text(6, 2, &FONT_B, "BASS MOTION", K_BASS);
        cv_text(234 - text_w(&FONT_XS, style), 6, &FONT_XS, style, K_DIM);
        for (x = 0; x < W; x++) {
            const float s = 16.0f * (float)x / (float)W;
            const int lit = s < (float)(pos + 1);
            float db, st, wob;
            int32_t h;
            en_bass_motion_at(sc, wc, s, &db, &st, &wob);
            h = (int32_t)((float)(WB - WT) * wob * wd);
            cv_rect(X0 + x, WB - h, 1, h, lit ? wcol : mix(K_BG, wcol, 4));
            h = has ? (int32_t)((float)(SB - ST) * fm_maxf(0.0f, 1.0f + db * (1.0f / 18.0f))) : SB - ST;
            cv_rect(X0 + x, SB - h, 1, h, lit ? K_BASS : mix(K_BG, K_BASS, 5));
            if (has)
                cv_rect(X0 + x, NOTE - (int32_t)(st * 1.2f), 1, 2, lit ? K_TEXT : K_LINE);
        }
        cv_rect(X0, WB, W, 1, K_LINE);
        if (pos >= 0)
            cv_rect(X0 + pos * W / 16, WT - 2, 1, SB - WT + 2, K_ACC);
        for (b = 0; b < 4; b++) {               /* each beat's moves named under its lane; the length dropped where the name would run into the next */
            const uint16_t c = pos >= 0 && pos >> 2 == b ? K_TEXT : K_DIM;
            const int sh = wc[b] >> 4 < 7 ? wc[b] >> 4 : 0, mv = sc[b] >> 4 < 9 ? sc[b] >> 4 : 0;
            const char *wn = !wc[b] ? "STEADY" : sh ? WOB_SHAPE[sh] : WOB_CYCLE[wc[b] & 7], *wl = wc[b] && sh ? WOB_CYCLE[wc[b] & 7] : "";
            const char *sn = !has ? (b ? "" : "SOLID") : SUB_MOVE[mv], *sl = has && mv ? SUB_LEN[(sc[b] & 15) % 5] : "";
            const int32_t bx = X0 + b * 56;
            int32_t tx;
            cv_rect(bx, WB + 1, 1, 4, K_LINE);
            cv_rect(bx, SB + 1, 1, 4, K_LINE);
            tx = cv_text(bx + 3, WB + 3, &FONT_XS, wn, c);
            if (*wl && tx + 4 + text_w(&FONT_XS, wl) < bx + 55)
                cv_text(tx + 4, WB + 3, &FONT_XS, wl, c);
            tx = cv_text(bx + 3, SB + 3, &FONT_XS, sn, c);
            if (*sl && tx + 4 + text_w(&FONT_XS, sl) < bx + 55)
                cv_text(tx + 4, SB + 3, &FONT_XS, sl, c);
        }
        return;
    }
    if (kind == SCOPE_DFILT || kind == SCOPE_AFILT) {
        const int ac = kind == SCOPE_AFILT, cut = proj.par[ac ? P_AC_CUT : P_DR_CUT], res = proj.par[ac ? P_AC_RES : P_DR_RES],
                  env = ac ? proj.par[P_AC_ENV] : 0;
        int pass;
        col = ac ? K_ACID : K_BASS;
        title = ac ? "LEAD FILTER" : "BASS FILTER";
        sub = ac ? "CUTOFF  RESO  ENV MOD (DIM: PEAK)" : "CUTOFF  RESO";
        cv_text(6, 2, &FONT_B, title, col);
        cv_text(6, SC_Y + SC_H + 6, &FONT_XS, sub, K_DIM);
        for (pass = 0; pass < (ac && env > 4 ? 2 : 1); pass++) {
            const float oct = 8.4f * (float)cut * 0.01f + (pass ? 4.0f * (float)env * 0.01f : 0.0f), fc = 60.0f * fm_exp2f(oct),
                        q = 0.6f + (float)res * 0.09f, top = (q > 1.0f ? q : 1.0f) * 1.12f;
            for (x = 0; x < SC_W; x++) {
                const float f = 20.0f * fm_exp2f((float)x / (float)(SC_W - 1) * 10.0f), r = f / fc, a = 1.0f - r * r,
                            m = 1.0f / fm_sqrtf(a * a + r * r / (q * q) + 1e-6f);
                sc_y[x] = (uint8_t)(fm_clampf(m / top, 0.0f, 1.0f) * (float)(SC_H - 6));
            }
            scope_trace(pass == 0 && ac && env > 4 ? mix(K_BG, col, 7) : col);
        }
        return;
    }
    {   /* Space: the echo's taps and the reverb's tail */
        const float eb = ETIME_BEATS_UI[(unsigned)proj.par[P_ETIME] < 6u ? proj.par[P_ETIME] : 0], fb = 0.15f + 0.7f * (float)proj.par[P_ECHO] * 0.01f,
                    rv = (float)proj.par[P_REVERB] * 0.01f, len = 0.25f + 0.75f * (float)proj.par[P_SIZE] * 0.01f;
        const int32_t px = (int32_t)(eb * 34.0f);
        int k;
        col = KC_REPEAT;
        cv_text(6, 2, &FONT_B, "SPACE", col);
        cv_text(6, SC_Y + SC_H + 6, &FONT_XS, "THE HIT, ITS ECHOES, THE REVERB'S TAIL", K_DIM);
        for (x = 0; x < SC_W; x++) {
            const float u = (float)x / (float)(SC_W - 1);
            sc_y[x] = (uint8_t)(rv * 0.55f * scope_expo(u / len, 4.0f) * (float)(SC_H - 8));
        }
        scope_trace(KC_COLOR);
        for (k = 0; k < 7; k++) {
            const int32_t bx = SC_X + 4 + k * px, bh = (int32_t)((float)(SC_H - 8) * (k ? fm_powf(fb, (float)k) * 0.85f : 1.0f));
            if (bx > SC_X + SC_W - 3 || bh < 2)
                break;
            cv_rect(bx, SC_Y + SC_H - bh, 3, bh, k ? col : K_TEXT);
        }
    }
}

#include "play.c"
#include "rec.c"


static void draw_main(void)
{
    uint32_t h = hash(2166136261u, pool_abs() | (uint32_t)sound_root() << 12 | proj.piece << 24 |
                                        (uint32_t)en_playing << 17 | (uint32_t)proj.par[P_MODE] << 20), i;
    if (ui.frame % 2u)                           /* 30 frames a second is plenty */
        return;
    take_fold = ui.jst_rec;                      /* (the Play screen has room for the take's view; a held button's screen shows none) */
    {
        static uint32_t take_seen;
        const uint32_t s = ui.jst_rec ? take_sig() : 0u;
        if (s != take_seen)
            take_seen = s, ui.sig[1] = 0;
    }
    if (ui.save_map) {                           /* SAVE held: the map */
        take_fold = 0;
        h = hash(hash(0x53415645u, ui.keys | (uint32_t)ui.theme << 27), (uint32_t)ring_now() | (uint32_t)(ring_queued() + 1) << 4 | (uint32_t)proj.genre << 8 |
                                                           (uint32_t)(ring_queued() >= 0 ? en_drum_pos : 0u) << 16);   /* (a queued section's frame closes step by step) */
        if (h != ui.sig[1]) {
            ui.sig[1] = h;
            cv_begin(240, MAIN_H, K_BG);
            draw_savemap();
            band_blit(MAIN_Y);
        }
        return;
    }
    if (piece_cued() && plat_ms() >= crate_until) {   /* a piece cued: its label over the scene, on every page, until it comes */
        ui.sig[1] = 0;
        if (ui.frame % 4u == 0u)
            draw_play();
        return;
    }
    if (plat_ms() < crate_until || plat_ms() < flip_until) {   /* the crate after a change of style, the card after a FLIP: the city in them moves at the Play screen's rate */
        ui.sig[1] = 0;
        if (ui.frame % 4u == 0u) {
            if (plat_ms() < crate_until)
                draw_crate();
            else
                draw_flip_card();
        }
        return;
    }
    h = hash(h, ui.theme);
    if (!mix_show() && shift_show()) {           /* SEL held: what the shift does */
        take_fold = 0;
        h = hash(0x53484654u, (uint32_t)ui.theme | (uint32_t)ui.scm << 8 | (uint32_t)ui.scm_pg << 9);
        if (h != ui.sig[1]) {
            ui.sig[1] = h;
            cv_begin(240, MAIN_H, K_BG);
            draw_shift();
            band_blit(MAIN_Y);
        }
        return;
    }
    if (mix_show()) {                            /* GLO held: the track mix */
        take_fold = 0;
        h = hash(hash(hash(0x4D495821u, (uint32_t)ui.trk_m | (uint32_t)ui.trk_s << 7 | (uint32_t)ui.theme << 14), plat_cpu_pct() | plat_xruns() << 8 | plat_core2() << 24 | plat_cpu1_pct() << 26 | (uint32_t)en_shed_level << 30),
                 (uint32_t)ui.dj_on << 4 | (uint32_t)ui.dj_len << 27 | (uint32_t)ui.dj_piece << 7 |
                     (uint32_t)ui.dj_phase << 8 | (uint32_t)ui.dj_n << 12);
        if (h != ui.sig[1]) {
            ui.sig[1] = h;
            cv_begin(240, MAIN_H, K_BG);
            draw_mix();
            band_blit(MAIN_Y);
        }
        return;
    }
    if (ui.fx_menu) {
        h = hash(hash(0x46584D4Eu, h32(ui.fx_mask) ^ (uint32_t)ui.theme << 28), h32(ui.fx_lock));
        h = hash(h, (uint32_t)fx_bank << 29);
        h = hash(h, ui.fx_page | (uint32_t)ui.gx_pat << 4 | (uint32_t)ui.fxs[EN_FXS_GX_LEN] << 20 | (uint32_t)ui.gx_tgt << 25);
        if (ui.fx_page == 1)
            h = hash(h, (uint32_t)(gx_head() + 1));
        h = hash(h, ui.flex_last | (uint32_t)ui.flex_cur << 8 | (uint32_t)ui.flex_lock << 16);
        if (ui.fx_page > 1) {                     /* a page's drawing follows its settings, and moves */
            int j;
            h = hash(h, scope_tick());
            for (j = 0; j < EN_NFXS; j++)
                h = hash(h, ui.fxs[j]);
        }
        if (h != ui.sig[1]) {
            ui.sig[1] = h;
            cv_begin(240, MAIN_H, K_BG);
            if (ui.fx_page)
                draw_fxedit();
            else
                draw_fx();
            band_blit(MAIN_Y);
        }
        return;
    }
    if (ui.help) {
        take_fold = 0;
        h = hash(0x48454C50u, ui.help | (uint32_t)ui.theme << 8);
        if (ui.help - 1 == B_GLO)                /* the load, as it changes */
            h = hash(h, plat_cpu_pct() | plat_xruns() << 8 | plat_core2() << 24 | plat_cpu1_pct() << 26);
        if (h != ui.sig[1]) {
            ui.sig[1] = h;
            cv_begin(240, MAIN_H, K_BG);
            draw_help();
            band_blit(MAIN_Y);
        }
        return;
    }
    if (ui.view == V_PERF) {                     /* PERFORM: its scene moves, so fifteen frames a second as the Play screen */
        ui.sig[1] = 0;
        if (ui.frame % 4u == 0u)
            draw_perf();
        return;
    }
    if (scope_kind(ui.view)) {                   /* a page that shapes a sound: its curve */
        h = hash(hash(0x53434F50u, ui.view | (uint32_t)ui.theme << 8), scope_tick());
        for (i = 0; i < 4; i++)
            h = hash(h, (uint32_t)knob_get(view_knob((int)i)) + 100u);
        h = hash(h, (uint32_t)proj.par[P_CM_DEC] | (uint32_t)proj.par[P_CM_STYLE] << 8 | (uint32_t)proj.par[P_CM_RATE] << 12 | (uint32_t)proj.par[P_CM_RANGE] << 16);
        h = hash(h, (uint32_t)proj.par[P_AC_ENV] | (uint32_t)proj.par[P_ECHO] << 8 | (uint32_t)proj.par[P_SIZE] << 16 |
                        (uint32_t)proj.par[P_PL_RATE] << 24);
        if (ui.view == V_GROOVE) {
            int l;
            for (l = 0; l < EN_NLANE; l++)
                h = hash(h, (uint32_t)proj.par[P_DENS + l] | (uint32_t)proj.par[P_LSRC + l] << 8 | (uint32_t)en_pats[en_pat_now][l] << 16 | (uint32_t)en_lane_pos[l] << 11);
            h = hash(h, (uint32_t)ui.lane | (uint32_t)en_pat_now << 4 | (uint32_t)en_playing << 8);
        }
        if (ui.view == V_ACSTEP) {
            int s;
            as_sync();
            for (s = 0; s < 16; s++)
                h = hash(h, (uint32_t)ui.as_off[s] | (uint32_t)ui.as_oct[s] << 4);
            h = hash(h, (uint32_t)ui.as_gate | (uint32_t)ui.as_acc << 16);
            h = hash(h, (uint32_t)ui.as_slide | (uint32_t)ui.astp << 16 | (uint32_t)proj.par[P_AC_LOCK] << 24 | (uint32_t)en_acid_pos << 25);
        }
        if (ui.view == V_CMSTEP) {
            int s;
            for (s = 0; s < 16; s++)
                h = hash(h, (uint32_t)en_cm_rung[s] | (uint32_t)en_cm_lvl[s] << 4);
            h = hash(h, (uint32_t)ui.pstp | (uint32_t)proj.par[P_CM_LOCK] << 8 | (uint32_t)en_cm_pos << 12 | (uint32_t)en_playing << 16);
        }
        if (ui.view == V_STEPS) {
            int s;
            for (s = 0; s < 16; s++)
                h = hash(h, (uint32_t)en_mod[ui.lane % EN_NLANE][s]);
            h = hash(h, (uint32_t)ui.lane | (uint32_t)ui.stp << 4 | (uint32_t)en_pat_now << 8 | (uint32_t)en_lane_pos[ui.lane % EN_NLANE] << 12 | (uint32_t)proj.par[P_DENS + ui.lane % EN_NLANE] << 20);
        }
        if (ui.view == V_DRONE) {                /* the bass motion: the bar's cells, the step playing, the Sub move */
            uint8_t sc[4], wc[4];
            en_bass_motion_cells(sc, wc);
            h = hash(h, (uint32_t)sc[0] | (uint32_t)sc[1] << 8 | (uint32_t)sc[2] << 16 | (uint32_t)sc[3] << 24);
            h = hash(h, (uint32_t)wc[0] | (uint32_t)wc[1] << 8 | (uint32_t)wc[2] << 16 | (uint32_t)wc[3] << 24);
            h = hash(h, (uint32_t)en_drum_pos | (uint32_t)en_playing << 4 | (uint32_t)proj.sub_flat << 8);
        }
        if (ui.view == V_MASTER)
            h = hash(h, (uint32_t)(en_comp_gr * 2.0f) | (uint32_t)(en_lim_gr * 2.0f) << 8 | (uint32_t)(en_out_peak * 40.0f) << 16);
        if (ui.view == V_MIXER) {
            int d;
            float dg = 0.0f;
            for (d = 0; d < EN_NLANE; d++)
                dg = fm_maxf(dg, en_drum_glow[d]);
            h = hash(h, (uint32_t)(en_pad_level * 20.0f) | (uint32_t)(en_bass_level * 20.0f) << 5 | (uint32_t)(en_acid_level * 20.0f) << 10 |
                            (uint32_t)(en_cm_level * 20.0f) << 15 | (uint32_t)(dg * 20.0f) << 20 | (uint32_t)(en_out_peak * 20.0f) << 25);
            h = hash(h, (uint32_t)ui.trk_m | (uint32_t)ui.trk_s << 8 | (uint32_t)proj.par[P_CM_LVL] << 16);
            h = hash(h, (uint32_t)ui.mix_trk | (uint32_t)proj.par[P_PAN] << 4 | (uint32_t)proj.par[P_PAN1] << 11 | (uint32_t)proj.par[P_PAN2] << 18 | (uint32_t)proj.par[P_PAN3] << 25);
            h = hash(h, (uint32_t)proj.par[P_PAN4]);
        }
        h = hash(h, (uint32_t)(proj.par[P_PL_DEPTH] | proj.par[P_DL_SHAPE] << 8 | proj.par[P_DL_RATE] << 12 | proj.par[P_DL_DEPTH] << 16));
        h = hash(h, (uint32_t)proj.genre);       /* (the scene behind is still: it changes with the style) */
        if (h != ui.sig[1]) {
            ui.sig[1] = h;
            cv_begin(240, MAIN_H, K_BG);
            draw_backdrop();
            draw_scope(scope_kind(ui.view));
            band_blit(MAIN_Y);
        }
        return;
    }
    for (i = 0; i < EN_NLANE; i++)
        h = hash(h, en_pats[ui.view == V_SEQ ? seq_pat() : en_pat_now][i] | (uint32_t)q16(en_drum_glow[i]) << 16);
    h = hash(h, en_drum_pos | (uint32_t)en_pat_now << 8 | (uint32_t)en_pat_next << 12 | (uint32_t)en_pulse_rest << 16 |
                    (uint32_t)ui.view << 20);
    if (ui.view == V_SEQ) {
        h = hash(h, ui.lane | (uint32_t)proj.par[P_PATTERN] << 16);
        for (i = 0; i < EN_NLANE; i++)
            h = hash(h, (uint32_t)proj.par[P_PROB + i] | (uint32_t)proj.par[P_LLEN + i] << 8 | (uint32_t)proj.par[P_LSRC + i] << 16);
        if (h == ui.sig[1])
            return;
        ui.sig[1] = h;
        cv_begin(240, MAIN_H, K_BG);
        draw_seq();
        band_blit(MAIN_Y);
        return;
    }
    if (ui.view == V_TEMPO) {                    /* the home page (the tempo page): the Play screen, fifteen frames a second */
        ui.sig[1] = 0;
        if (ui.frame % 4u == 0u)
            draw_play();
        return;
    }
    ui.sig[1] = 0;                               /* the other pages without a picture of their own: the Play screen's city */
    if (ui.frame % 4u == 0u)
        draw_play();
}

/* the knob strip (X0X's): a rule with the page's name and a dot a page at its right end; under it a
 * cell a knob: its name, a ring (or pips, for a switch of a few positions), the value. The knob being
 * turned is drawn on a tint. Only redrawn when what it shows changes. */
static uint16_t view_color(void)                /* the page's voice in its colour: the pad, the drone, the acid, the drums */
{
    const int g = group_of(ui.view == V_SEQ ? V_DRUMS : ui.view);
    switch (g >= 0 ? GROUP[g].btn : -1) {
    case B_LFO: return K_BASS;
    case B_EDIT: return K_ACID;
    case B_ARP: return PLUCK_COL;
    case B_SEQ: return K_PULSE;
    case B_HOME: return KC_REPEAT;
    default: return K_PAD;
    }
}

/* the tabs as stations on a metro line, a station a group of pages: the one you are in is a filled disc
 * with the group's letter, and a pip a page after it; the others are rings in their group's colour */
static void tab_chain(void)
{
    const int v = ui.view == V_SEQ ? V_DRUMS : ui.view >= V_PERF ? V_TEMPO : (int)ui.view;
    int cur = 0, i;
    int32_t x, gap, here_w;
    for (i = 0; i < NTB; i++)
        if (v >= TB[i].first && v < TB[i].first + TB[i].n)
            cur = i;
    here_w = 15 + (TB[cur].n > 1 ? 2 + TB[cur].n * 4 : 0);
    gap = (232 - here_w) / (NTB - 1);               /* the other stations share what the current one leaves */
    cv_rect(4, 17, 232, 1, K_LINE);
    x = 4;
    for (i = 0; i < NTB; i++) {
        if (i == cur) {
            char l[2] = {TB[i].ltr, 0};
            int p;
            cv_round(x, 10, 15, 15, 7, tb_col(i));   /* (odd, so the letter has a middle column and row) */
            text_c(x + 7, 11, &FONT_XS, l, K_BG);
            for (p = 0; TB[i].n > 1 && p < TB[i].n; p++)
                cv_rect(x + 17 + p * 4, 15, 2, 5, p == v - TB[i].first ? tb_col(i) : mix(tb_col(i), K_BG, 11));
            x += gap + here_w - 14;
        } else {
            cv_round(x + 2, 13, 9, 9, 4, mix(tb_col(i), K_BG, 4));
            cv_round(x + 4, 15, 5, 5, 2, K_BG);
            x += gap;
        }
    }
}

static void draw_knobs(void)
{
    uint32_t h = hash(2166136261u, ui.view | (uint32_t)ui.touched << 8 | (uint32_t)ui.lane << 16 | (uint32_t)ui.theme << 24), i;
    h = hash(h, (uint32_t)proj.par[P_PADTONE] | (uint32_t)proj.par[P_DR_INST] << 3 | (uint32_t)proj.par[P_AC_WAVE] << 6 |
                (uint32_t)(proj.par[P_KIT_KICK] | proj.par[P_KIT_SNARE] << 3 | proj.par[P_KIT_HAT] << 6) << 9 |
                (uint32_t)proj.par[P_KIT_PERC] << 18);
    h = hash(h, (uint32_t)proj.par[P_LINKS] << 8 |
                    (uint32_t)(proj.par[oct_par(ui.view)] + 8) << 12);
    if (ui.view == V_GLOBAL)
        h = hash(h, (uint32_t)proj.piece | (uint32_t)ui.far << 8 |
                        (uint32_t)project_saved(proj.piece) << 12);
    int now_touch = plat_ms() < ui.touch_until;
    for (i = 0; i < 4; i++)
        h = hash(h, (uint32_t)knob_get(view_knob((int)i)) + 100u);
    h = hash(h, (uint32_t)now_touch | (uint32_t)ui.fx_menu << 1 | (uint32_t)ui.fx_page << 2 | (uint32_t)fx_bank << 10 | (uint32_t)(ui.btn >> B_SEL & 1u) << 20);
    if (h == ui.sig[2])
        return;
    ui.sig[2] = h;
    cv_begin(240, KNB_H, K_BG);
    {   /* the rule; at its right end, where you are: the page, then the dots */
        char t[24];
        int k;
        const int ndots = ui.fx_menu ? (ui.fx_page ? NFXP : 3) : NDIAL;   /* the dots: the pages; in the FX menu the banks, in an effect's settings the edit pages */
        int32_t xd = 237 - ndots * 5, xt;
        if (ui.view == V_SEQ) {
            char u[24] = "SEQ: ";
            caps(u + 5, EN_LANE_NAME[ui.lane], (int)sizeof u - 5);
            caps(t, u, sizeof t);
        } else if (ui.fx_menu) {
            caps(t, ui.fx_page ? FXP[ui.fx_page - 1].name : "FX", sizeof t);
        } else {
            t[0] = 0;                            /* (the header names the page) */
        }
        int32_t xl = 0;                          /* where the left text ends: the page's name only if it clears it */
        xt = xd - 5 - text_w(&FONT_XS, t);
        if (ui.view == V_GLOBAL) {               /* Global: the piece's state, and what SAVE does */
            char u[24];
            int32_t xs;
            caps(u, now_name(), 4);
            if (ui.far) {
                const char *q = " SAVE: STORE";
                int j = 0;
                while (u[j])                     /* (after the tag, "01" or "L03") */
                    j++;
                while (*q && j < 23)
                    u[j++] = *q++;
                u[j] = 0;
            } else {
                const char *q = project_saved(proj.piece) ? " STORED" : " FACTORY";
                int j = 0;
                while (u[j])
                    j++;
                while (*q && j < 23)
                    u[j++] = *q++;
                u[j] = 0;
            }
            xs = cv_text(4, -1, &FONT_XS, u, ui.far ? K_TEXT : K_DIM);
            if (xt - 9 > xs + 4)
                cv_rect(xs + 4, 5, xt - 9 - xs - 4, 1, K_LINE);
            xl = xs;
        } else {                                 /* the voice's sound (the drums: the kit), then the rule */
            char u[16], t[16];
            int32_t xs;
            int vc = voice_of(ui.view);
            if (vc >= 0) {
                en_param_text(SOUND_PAR[vc], proj.par[SOUND_PAR[vc]], t);
                caps(u, t, sizeof u);
            } else if (ui.view == V_CMEL || ui.view == V_CMEL2 || ui.view == V_CMVU || ui.view == V_CMSTEP) {
                caps(u, EN_CM_SOUND[(unsigned)proj.par[P_CM_SND] < EN_NCMSND ? proj.par[P_CM_SND] : 0], sizeof u);
            } else if (kit_view(ui.view)) {
                int k = proj.par[P_KIT_KICK];
                int same = proj.par[P_KIT_SNARE] == k && proj.par[P_KIT_HAT] == k && proj.par[P_KIT_PERC] == k;
                caps(u, same ? EN_KIT_NAME[(unsigned)k < EN_NKIT ? k : 0] : "Mixed kit", sizeof u);
            } else {
                caps(u, "DUBPLATE", sizeof u);
            }
            if (now_touch && ui.touched >= 0 && view_knob(ui.touched) == K_MIX)   /* the MIX fader in your hand: which way fades what */
                xs = cv_text(4, -1, &FONT_XS, "TONAL < MIX > DRUMS", K_ACC);
            else
                xs = cv_text(4, -1, &FONT_XS, u, K_DIM);
            if (proj.par[P_LK_KICK] || proj.par[P_LK_SNARE] || proj.par[P_LK_HAT] || proj.par[P_LK_PERC])   /* a link up: said beside it */
                xs = cv_text(xs + 5, -1, &FONT_XS, "+LINK", K_ACC);
            else if (ui.view == V_LINKS)
                xs = cv_text(xs + 5, -1, &FONT_XS, "LINKS OFF", K_DIM);
            {   /* the octave OCT moves here, if it isn't home: "OCT+1" (the song's, off a voice: "SONG-2") */
                int op = oct_par(ui.view), ov = proj.par[op];
                if (ov) {
                    char o[10];
                    const char *pre = op == P_OCT ? "SONG" : "OCT";
                    int j = 0;
                    while (*pre)
                        o[j++] = *pre++;
                    o[j++] = ov > 0 ? '+' : '-';
                    o[j++] = (char)('0' + (ov > 0 ? ov : -ov));
                    o[j] = 0;
                    if (xs + 5 + text_w(&FONT_XS, o) < xt - 8)
                        xs = cv_text(xs + 5, -1, &FONT_XS, o, K_TEXT);
                }
            }
            if (xt - 9 > xs + 4)
                cv_rect(xs + 4, 5, xt - 9 - xs - 4, 1, K_LINE);
            xl = xs;
        }
        if (xt >= xl + 6)                        /* (a long sound name, a link tag or the store's state would run into it) */
            cv_text(xt, -1, &FONT_XS, t, K_ACC);
        if (!ui.fx_menu && (ui.btn >> B_SEL & 1u))
            cv_text(4, 14, &FONT_XS, ui.view == V_SEQ ? "SEL: KEYS=PATTERNS KNOBS=TRICKS" : "SEL: SAVE=STORE ALGO=SOUND", K_ACC);   /* the footer hint: what shift does here */
        else if (!ui.fx_menu)
            tab_chain();                          /* tabs, a chip a group */
        else for (k = 0; k < ndots; k++) {
            int cur, same;
            if (ui.fx_menu) {
                cur = k == (ui.fx_page ? fx_pos(ui.fx_page) : (int)fx_bank);
                same = 0;
            } else {
                cur = k == ui.view || (ui.view == V_SEQ && k == V_DRUMS);
                same = group_of(k) >= 0 && group_of(k) == group_of(ui.view == V_SEQ ? V_DRUMS : ui.view);
            }
            cv_rect(xd + k * 5, 17, 3, 4, cur ? K_ACC : same ? K_DIM : K_LINE);
        }
    }
    for (i = 0; i < 4; i++) {
        int k = view_knob((int)i), lo, hi, v, hot = now_touch && ui.touched == (int)i;
        int32_t x = (int32_t)i * 60, cx = x + 30;
        char t[16];
        const uint16_t fill = hot ? K_ACC : ui.view == V_TEMPO || ui.view == V_PERF ? STYLE_COL : view_color();   /* the home screens in the style's colour */
        if (k == K_NONE)
            continue;
        {                                        /* the label, the value large, a bar under it */
            char vt[16];
            knob_range(k, &lo, &hi);
            v = knob_get(k);
            if (i)
                cv_rect(x, 27, 1, 40, K_LINE);
            if (hot) {                           /* the knob in your hand: a square card, a tab on its left edge */
                cv_rect(x + 3, 25, 54, 43, K_PANEL);
                cv_rect(x + 3, 25, 2, 43, K_ACC);
            }
            caps(t, view_label((int)i), sizeof t);
            text_c(cx, 26, &FONT_XS, t, hot ? K_TEXT : K_DIM);
            knob_text(k, t);
            caps(vt, t, sizeof vt);
            {                                    /* the value in the largest type that fits the card right of its tab (a long name steps down: M, B, S, then XS), its capitals centred between the label and the bar (rows 36 .. 62) */
                const felucca_font_t *vf = &FONT_M;
                int32_t vy = 38;
                if (text_w(vf, vt) > 52)
                    vf = &FONT_B, vy = 41;
                if (text_w(vf, vt) > 52)
                    vf = &FONT_S, vy = 41;
                if (text_w(vf, vt) > 52)
                    vf = &FONT_XS, vy = 43;
                text_c(cx + hot, vy, vf, vt, hot ? K_ACC : K_TEXT);   /* (held: centred right of the tab) */
            }
            {                                    /* the value as twelve segments; bipolar ones and the MIX fader lit from the middle, the fader's middle marked */
                const uint16_t off = mix(K_BG, K_LINE, hot ? 6 : 10);
                int lit = 0, end = 0;
                if (hi > lo) {
                    const int m = (int)((int32_t)(v - lo) * 12 / (hi - lo));
                    if (lo < 0 || k == K_MIX)
                        lit = m < 6 ? m : 6, end = m < 6 ? 6 : m;
                    else
                        end = m;
                }
                cv_segs(cx - 24, 63, 12, 3, lit, end, fill, off);
                if (k == K_MIX)
                    cv_rect(cx - 1, 61, 1, 7, K_TEXT);
            }
        }
    }
    band_blit(KNB_Y);
}

static void leds(void)
{
    uint32_t b = 0, k = 0, i, ap = pool_abs();
    int g = group_of(ui.view == V_SEQ ? V_DRUMS : ui.view);
    if (g >= 0)
        b |= 1u << GROUP[g].btn;
    if (en_playing)
        b |= 1u << B_PLAY;
    if (ui.jst_rec && (!ui.jst_arm || (ui.frame / 8u) & 1u))
        b |= 1u << B_REC;                     /* recording; blinking: the count-in */
    if (ui.fx_lock && !ui.fx_menu && (ui.frame / 16u) & 1u)
        b |= 1u << B_FX;                         /* effects locked on, the menu closed: FX blinks */
    if (en_sec != EN_SEC_GROOVE || (en_sec_req && (ui.frame / 8u) & 1u))   /* a section; blinking: on its way */
        b |= 1u << B_SAVE;
    if (ui.btn >> B_SEL & 1u) {                  /* shift: the pattern chosen; the one playing blinks if not */
        b |= 1u << B_SEL;
        if (ui.fx_menu)
            b |= 1u << B_FX;
        k |= 1u << WHITE_KEY[proj.par[P_PATTERN] % EN_NPAT];
        if (en_pat_now != proj.par[P_PATTERN] && (ui.frame / 8u) & 1u)
            k |= 1u << WHITE_KEY[en_pat_now % EN_NPAT];
        if (ui.view == V_SEQ)                    /* and the copy's targets */
            for (i = 0; i < EN_NPAT; i++)
                if ((int)i != seq_pat())
                    k |= 1u << BLACK_KEY[i];
    } else if (ui.saver_on && ui.lights) {      /* the light show over the dark screensaver (STAGE: Lights) */
        const int st = en_playing ? (int)en_drum_pos : (int)((ui.frame / 6u) & 15u);
        if (en_sec == EN_SEC_BREAK) {            /* a breakdown breathes: the white keys and the black ones in turn */
            const uint32_t ph = (ui.frame / 24u) & 1u;
            for (i = 0; i < 16; i++)
                if ((i & 1u) == ph)
                    k |= 1u << WHITE_KEY[i];
            for (i = 0; i < 11; i++)
                if ((i & 1u) != ph)
                    k |= 1u << BLACK_KEY[i];
        } else if (en_sec == EN_SEC_BUILD) {     /* a build fills the white keys from the left, over its bars */
            const uint32_t n = 1u + (en_bars % 64u) / 4u;
            for (i = 0; i < 16 && i < n; i++)
                k |= 1u << WHITE_KEY[i];
        } else {                                 /* a groove: two chasers; the black keys flash with the kick and the snare */
            k |= 1u << WHITE_KEY[st] | 1u << WHITE_KEY[(st + 8) & 15];
            if (en_drum_glow[0] > 0.5f)
                for (i = 0; i < 11; i += 2)
                    k |= 1u << BLACK_KEY[i];
            if (en_drum_glow[1] > 0.5f)
                for (i = 1; i < 11; i += 2)
                    k |= 1u << BLACK_KEY[i];
        }
    } else if (mix_show()) {                     /* GLO held: the keys muted and soloed */
        for (i = 0; i < NKEYS; i++)
            if (mix_state((int)i))
                k |= 1u << i;
    } else if (ui.fx_menu && ui.fx_page == 1) {  /* the gate's page: the steps open, the one playing blinking */
        const int len = ui.fxs[EN_FXS_GX_LEN], head = gx_head();
        b |= 1u << B_FX;
        for (i = 0; i < 16; i++)
            if (((int)i < len && (ui.gx_pat >> i & 1u)) ^ (int)((int)i == head))
                k |= 1u << WHITE_KEY[i];
    } else if (ui.fx_menu && ui.fx_page) {       /* another effect's page: FX lit */
        b |= 1u << B_FX;
    } else if (ui.fx_menu) {                     /* FX: lit; the keys held */
        b |= 1u << B_FX;
        for (i = 0; i < NKEYS; i++)
            if (key_on((int)i))
                k |= 1u << i;
    } else if (ui.view == V_ACSTEP) {            /* the acid steps: the notes of the line lit among them, the step chosen too */
        as_sync();
        for (i = 0; i < 16; i++)
            if ((uint32_t)i == (uint32_t)(ui.astp & 15u) || (uint32_t)(ui.as_gate >> i & 1u) ^ (uint32_t)(en_playing && i == en_acid_pos))
                k |= 1u << WHITE_KEY[i];
    } else if (ui.view == V_CMSTEP) {            /* the pluck steps: likewise */
        for (i = 0; i < 16; i++)
            if ((uint32_t)i == (uint32_t)(ui.pstp & 15u) || (uint32_t)(en_cm_lvl[i] != 0) ^ (uint32_t)(en_playing && i == en_cm_pos))
                k |= 1u << WHITE_KEY[i];
    } else if (ui.view == V_STEPS) {             /* the steps: the step chosen lit, the lane's hits dim among them (the playhead too) */
        const int l = ui.lane % EN_NLANE;
        const uint16_t pl = en_lane_mask(l, proj.par[P_LSRC + l] ? proj.par[P_LSRC + l] - 1 : en_pat_now, proj.par[P_DENS + l]);
        for (i = 0; i < 16; i++)
            if ((i == (uint32_t)(ui.stp & 15u)) || ((pl >> i & 1u) ^ (uint32_t)(en_playing && i == en_lane_pos[l])))
                k |= 1u << WHITE_KEY[i];
    } else if (ui.view == V_SEQ) {               /* the sequencer: the lane's hits on the white keys, the playhead */
        uint16_t bits = en_pats[seq_pat()][ui.lane];
        for (i = 0; i < 16; i++)
            if ((bits >> i & 1u) ^ (uint32_t)(en_playing && i == en_drum_pos))
                k |= 1u << WHITE_KEY[i];
    } else {
        for (i = 0; i < NKEYS; i++)
            if (ap >> ((5u + i) % 12u) & 1u)
                k |= 1u << i;
    }
    plat_glow(1);
    plat_leds(b, k);
}



/* THE KEYS play the KEYS part (Play's knob 3; a part's pages set it to that part) in the scale, each part in its own register. */
static const char *const JV_NAME[NJV] = {"PLUCK", "PAD", "LEAD", "BASS", "DRUMS"};
static const char *const JM_NAME[8] = {"SCALE", "CHORDS", "HARP", "7THS", "SUS2", "SUS4", "POWER", "ADD9"};
static const char *const JO_NAME[5] = {"-2", "-1", "0", "+1", "+2"};
static int jam_snap(int m, uint32_t pool)       /* the note, or the scale tone below it */
{
    int d;
    for (d = 0; d < 12; d++)
        if (pool >> (((m - d) % 12 + 12) % 12) & 1u)
            return m - d;
    return m;
}
static int8_t jam_tone = -1;                    /* a white key off the Jam page: the scale's tone it plays (home_down) */
static int jam_notes(int i, uint8_t *out)       /* the notes of key i: 1 (scale, harp) or 3 (chords) */
{
    const uint32_t pool = pool_abs();
    const int oct = 12 * ((int)ui.jam_oct - 2), base = 53 + i + oct;
    int m, r, n = 0, cnt = 0, t[8];
    if (ui.jam_mode == 2 || jam_tone >= 0) {     /* harp: the i-th tone of the scale up from the root, from C3 */
        const int tone = jam_tone >= 0 ? jam_tone : i;
        for (m = 48 + sound_root(); m < 128; m++)
            if (pool >> (m % 12) & 1u) {
                if (cnt == tone) {
                    r = m + oct;
                    out[0] = (uint8_t)(r < 0 ? 0 : r > 127 ? 127 : r);
                    return 1;
                }
                cnt++;
            }
        out[0] = 60;
        return 1;
    }
    r = jam_snap(base, pool);
    if (r < 0)
        r = 0;
    out[n++] = (uint8_t)(r > 127 ? 127 : r);
    if (ui.jam_mode == 6) {                      /* power: the fifth (the 4th tone above) and the octave */
        for (m = r + 1, cnt = 0; m < r + 25 && cnt < 4; m++)
            if (pool >> (m % 12) & 1u)
                t[cnt++] = m;
        if (cnt >= 4)
            out[n++] = (uint8_t)(t[3] > 127 ? 127 : t[3]);
        out[n++] = (uint8_t)(r + 12 > 127 ? 127 : r + 12);
        return n;
    }
    if (ui.jam_mode == 1 || ui.jam_mode >= 3) {  /* a triad of the scale: its third and fifth (the 2nd and 4th tones above); 7ths, sus2, sus4, add9 from the same tones */
        static const int8_t PICK[8][3] = {{0, 0, 0}, {1, 3, -1}, {0, 0, 0}, {1, 3, 5}, {0, 3, -1}, {2, 3, -1}, {0, 0, 0}, {1, 3, 7}};
        int k;
        for (m = r + 1, cnt = 0; m < r + 36 && cnt < 8; m++)
            if (pool >> (m % 12) & 1u)
                t[cnt++] = m;
        for (k = 0; k < 3; k++) {
            const int pi = PICK[ui.jam_mode & 7][k];
            if (pi >= 0 && pi < cnt && cnt >= 4 && (pi < 6 || cnt >= 8))
                out[n++] = (uint8_t)(t[pi] > 127 ? 127 : t[pi]);
        }
    }
    return n;
}
/* THE ARP (1.0.3): the keys held (or kept by Hold) are played one after another, on the sixteenths of the music, or of the tempo when it is stopped */
static const uint8_t JVC[NJV] = {EN_V_PLUCK, EN_V_PAD, EN_V_ACID, EN_V_DRONE, EN_V_DRUM};
static const uint8_t AP_PER[8] = {12, 16, 24, 32, 48, 72, 64, 96};   /* a step, in 96ths of a beat: 1/32, 1/16 triplet, 1/16, 1/8 triplet, 1/8, dotted 1/8, 1/4 triplet, 1/4 */
static const uint8_t AP_GATE[6] = {10, 25, 50, 75, 90, 100};
static const uint8_t AP_SW[5] = {50, 55, 60, 67, 72};
static const uint8_t AP_REST[4] = {0, 12, 25, 45};
static const uint8_t AP_JUMP[3] = {0, 15, 35};
static void jam_trail(int note)
{
    ui.jv_tr[ui.jv_w & 31] = (uint8_t)(note < 0 ? 0 : note > 127 ? 127 : note);
    ui.jv_w++;
}
static uint32_t ap_rand(void)
{
    ui.ap_rng ^= ui.ap_rng << 13;
    ui.ap_rng ^= ui.ap_rng >> 17;
    ui.ap_rng ^= ui.ap_rng << 5;
    return ui.ap_rng;
}
static void arp_release(void)
{
    int k;
    for (k = 0; k < ui.ap_on_n; k++)
        en_note(ui.ap_vc, ui.ap_on[k], 0);
    ui.ap_on_n = 0;
}
static void arp_clear(void)
{
    arp_release();
    ui.ap_n = 0;
    ui.ap_pend = 0;
}
static void arp_add(int note)
{
    int k;
    if (!ui.ap_n) {
        ui.ap_pend = 1;                          /* the first note of a pattern: it starts on the next step */
        ui.ap_t0 = plat_ms();
        ui.ap_pos = 0;
        if (!ui.ap_rng)
            ui.ap_rng = root_seed(EN_SD_ARP, plat_ms() | 1u);
    }
    for (k = 0; k < ui.ap_n; k++)
        if (ui.ap_note[k] == note)
            return;
    if (ui.ap_n == 8) {
        for (k = 0; k < 7; k++)
            ui.ap_note[k] = ui.ap_note[k + 1];
        ui.ap_n = 7;
    }
    ui.ap_note[ui.ap_n++] = (uint8_t)note;
}
static void arp_del(int note)
{
    int k;
    for (k = 0; k < ui.ap_n; k++)
        if (ui.ap_note[k] == note) {
            for (; k + 1 < ui.ap_n; k++)
                ui.ap_note[k] = ui.ap_note[k + 1];
            ui.ap_n--;
            return;
        }
}
static int arp_pick(int s, uint8_t *out)         /* the notes of step s (1, or the whole chord) */
{
    uint8_t E[32], b[8];
    const int n = ui.ap_n, rg = (ui.arp_range & 3) + 1, mode = ui.arp_mode;
    int M = 0, i, j, o, idx = 0, p;
    if (!n)
        return 0;
    for (i = 0; i < n; i++)
        b[i] = ui.ap_note[i];
    if (mode != 6)
        for (i = 1; i < n; i++) {                /* low to high */
            const uint8_t v = b[i];
            for (j = i - 1; j >= 0 && b[j] > v; j--)
                b[j + 1] = b[j];
            b[j + 1] = v;
        }
    if (mode == 6) {                             /* the order they were played in */
        o = (s / n) % rg;
        p = b[s % n] + 12 * o;
        out[0] = (uint8_t)(p > 127 ? 127 : p);
        return 1;
    }
    if (mode == 16) {                            /* the notes together, every step */
        for (i = 0; i < n && i < 4; i++)
            out[i] = b[i];
        return n < 4 ? n : 4;
    }
    for (o = 0; o < rg; o++)
        for (i = 0; i < n && M < 32; i++) {
            p = b[i] + 12 * o;
            E[M++] = (uint8_t)(p > 127 ? 127 : p);
        }
    switch (mode) {
    case 2: idx = M - 1 - s % M; break;
    case 3: p = M < 2 ? 0 : s % (2 * M - 2); idx = p < M ? p : 2 * M - 2 - p; break;
    case 4: p = M < 2 ? 0 : s % (2 * M - 2); idx = M - 1 - (p < M ? p : 2 * M - 2 - p); break;
    case 5: p = s % (2 * M); idx = p < M ? p : 2 * M - 1 - p; break;
    case 7: idx = (int)(ap_rand() % (uint32_t)M); break;
    case 8:                                      /* a walk: a step up or down */
        p = ui.ap_pos + ((ap_rand() & 1u) ? 1 : -1);
        ui.ap_pos = (uint8_t)(p < 0 ? 1 : p >= M ? M - 2 : p);
        if (M < 2)
            ui.ap_pos = 0;
        idx = ui.ap_pos;
        break;
    case 9: j = s % M; idx = (j & 1) ? M - 1 - j / 2 : j / 2; break;   /* lowest, highest, next lowest, .. */
    case 10: j = s % M; idx = (M / 2 + ((j & 1) ? (j + 1) / 2 : -(j / 2)) + 4 * M) % M; break;   /* from the middle outward */
    case 11: idx = (s & 1) ? (M > 1 ? 1 + (s / 2) % (M - 1) : 0) : 0; break;   /* the lowest between each */
    case 12: idx = (s & 1) ? (M > 1 ? (s / 2) % (M - 1) : 0) : M - 1; break;   /* the highest between each */
    case 13: idx = (2 * s + 2 * s / M) % M; break;
    case 14: idx = (s / 2 + ((s & 1) ? 2 : 0)) % M; break;   /* two up, one back */
    case 15: idx = (s / 2) % M; break;                       /* each twice */
    case 17:                                     /* the lowest note up and down the octaves */
        p = s % (2 * rg);
        o = p < rg ? p : 2 * rg - 1 - p;
        idx = 0;
        p = b[0] + 12 * o;
        out[0] = (uint8_t)(p > 127 ? 127 : p);
        return 1;
    default: idx = s % M; break;
    }
    out[0] = E[idx < 0 ? 0 : idx >= M ? M - 1 : idx];
    return 1;
}
static void arp_tick(void)                       /* each frame */
{
    const uint32_t now = plat_ms();
    float pulse, x, f, b, xs, sub, fr, ppm;
    int per, R, tick, step, k, n;
    if (ui.jst_arm) {                            /* the count-in ends on a bar line */
        static uint32_t arm_seen;
        if (!ui.jst_rec || !en_playing) {
            ui.jst_arm = 0;
        } else if (en_bars != arm_seen) {
            arm_seen = en_bars;
            if ((en_bars & 15u) == 0u) {
                ui.jst_arm = 0;
                if (ui.rec_keys)
                    rec_begin();
            }
        }
    }
    if (!ui.arp_mode) {                          /* (1.0.5: the arp plays on while you change page, as long as the keys are held or Hold is on) */
        if (ui.ap_n || ui.ap_on_n)
            arp_clear();
        return;
    }
    if (!ui.ap_n) {
        arp_release();
        return;
    }
    ppm = (float)en_par_now(P_TEMPO) * 96.0f / 60000.0f;
    per = AP_PER[ui.arp_rate & 7];
    R = 1 + (ui.arp_ratch & 3);
    if (en_playing) {                            /* locked to the music's sixteenths (24 pulses each), the tempo between them */
        if (en_bars != ui.ap_bar_seen) {
            ui.ap_bar_seen = en_bars;
            ui.ap_bar_ms = now;
        }
        fr = (float)(now - ui.ap_bar_ms) * ppm;
        pulse = (float)en_bars * 24.0f + (fr > 23.0f ? 23.0f : fr);
    } else {
        pulse = (float)(now - ui.ap_t0) * ppm;
    }
    x = pulse / (float)per;
    f = x / 2.0f - (float)(int)(x / 2.0f);       /* swing: the second step of each pair comes later */
    b = (float)AP_SW[ui.arp_swing % 5] / 100.0f;
    xs = 2.0f * (float)(int)(x / 2.0f) + (f < b ? f / b : 1.0f + (f - b) / (1.0f - b));
    sub = xs * (float)R;
    tick = (int)sub;
    fr = sub - (float)tick;
    if (ui.ap_pend) {
        ui.ap_pend = 0;
        if (en_playing) {
            ui.ap_tick = tick;                   /* waits for the next step */
            ui.ap_base = tick + 1;
        } else {
            ui.ap_tick = -1000000;               /* stopped: the first note now */
            ui.ap_base = tick;
        }
    }
    if (ui.ap_on_n && AP_GATE[ui.arp_gate % 6] < 100 && fr >= (float)AP_GATE[ui.arp_gate % 6] / 100.0f)
        arp_release();                           /* the gate closes */
    if (tick == ui.ap_tick)
        return;
    ui.ap_tick = tick;
    step = tick - ui.ap_base;
    if (step < 0) {
        ui.ap_base = tick;
        step = 0;
    }
    arp_release();
    if (step % R == 0) {                         /* a new note (the ratchet repeats it) */
        ui.ap_cur_n = 0;
        if ((int)(ap_rand() % 100u) >= AP_REST[ui.arp_rest & 3]) {
            uint8_t o[4];
            n = arp_pick(step / R, o);
            for (k = 0; k < n; k++) {
                int v = o[k];
                if ((int)(ap_rand() % 100u) < AP_JUMP[ui.arp_jump % 3])
                    v += (ap_rand() & 1u) ? 12 : -12;
                ui.ap_cur[k] = (uint8_t)(v < 0 ? 0 : v > 127 ? 127 : v);
            }
            ui.ap_cur_n = (uint8_t)n;
        }
    }
    if (ui.ap_cur_n) {
        ui.ap_vc = ui.arp_snd ? EN_V_ARP : JVC[JV_TONE()];   /* (1.0.4: the arp's own voice, if it has been given one) */
        for (k = 0; k < ui.ap_cur_n; k++) {
            ui.ap_on[k] = ui.ap_cur[k];
            en_note(ui.ap_vc, ui.ap_cur[k], 1);
            jam_trail(ui.ap_cur[k]);
        }
        ui.ap_on_n = ui.ap_cur_n;
    }
}
static void lt_release(void)                     /* Hold: the notes ringing on, let go */
{
    int k;
    for (k = 0; k < ui.lt_n; k++)
        en_note(ui.lt_vc[k], ui.lt_note[k], 0);
    ui.lt_n = 0;
}
/* the DRUMS voice: the keys' tones t up from the bottom are the kick, snare, clap, closed hat, open hat, perc and the
 * perc a fourth up; the next seven again, the perc a fifth and an octave up. A note for EN_V_DRUM: the lane | the
 * semitones << 3. */
static int jam_drum(int t)
{
    const int d = t % 7, up = d < 5 ? 0 : (d == 6 ? 5 : 0) + t / 7 * 7;
    return (d == 6 ? 5 : d) | (up > 15 ? 15 : up) << 3;
}
static void jam_down(int i)
{
    static const int8_t REG[JV_DRUMS] = {12, 0, 0, -12};   /* each part in its own register over the keys' scale from C3: the pluck from C4, the bass from C2 */
    static const int8_t DROP[JV_DRUMS] = {0, 0, 12, 24};   /* the engine plays the acid an octave and the drone two below the key */
    uint8_t nn[4];
    const int n = jam_notes(i, nn), vc = ui.jam_voice % NJV;
    int k, others = 0;
    rec_join(vc);
    if (vc == JV_DRUMS) {                        /* the kit: a hit, no note held */
        const int hit = jam_drum(jam_tone >= 0 ? jam_tone : i);
        en_note(EN_V_DRUM, hit, 1);
        if (rec_writes(JV_DRUMS))
            rec_drum(hit & 7);
        return;
    }
    for (k = 0; k < NKEYS; k++)
        if (k != i)
            others |= ui.jam_n[k];
    if (!others) {                               /* a new hand: what Hold kept goes */
        lt_release();
        if (ui.arp_mode && ui.jam_hold)
            arp_clear();
    }
    if (vc == 0 && proj.par[P_CM_LVL] < 15)
        knob_set(P_CM_LVL, 40);                  /* the pluck has to be audible to be played */
    ui.jam_n[i] = (uint8_t)n;
    ui.jam_vc[i] = JVC[vc];
    if (ui.arp_mode) {                           /* the arp takes the notes */
        for (k = 0; k < n; k++) {
            const int key = nn[k] + REG[vc] + DROP[vc];
            ui.jam_note[i][k] = (uint8_t)(key > 127 ? 127 : key);
            arp_add(ui.jam_note[i][k]);
        }
        if (rec_writes(vc))                  /* (recording works with the arp on too) */
            rec_note(vc, i, nn[0] + REG[vc] + (vc == JV_BASS ? DROP[vc] : 0));
        return;
    }
    for (k = 0; k < n; k++) {
        const int key = nn[k] + REG[vc] + DROP[vc];
        ui.jam_note[i][k] = (uint8_t)(key > 127 ? 127 : key);
        en_note(JVC[vc], ui.jam_note[i][k], 1);
        jam_trail(ui.jam_note[i][k]);
    }
    if (rec_writes(vc))
        rec_note(vc, i, nn[0] + REG[vc] + (vc == JV_BASS ? DROP[vc] : 0));
}
static void home_down(int k)                    /* a white key on a playing page: the scale from the root up, in the keys' part's register */
{
    int s;
    for (s = 0; s < 16; s++)
        if (WHITE_KEY[s] == k) {
            jam_tone = (int8_t)s;
            jam_down(k);
            jam_tone = -1;
        }
}
static void jam_up(int i)
{
    int k;
    hold_end(i);                                 /* (a held note a take is writing: it ends here) */
    if (ui.arp_mode) {                           /* the arp: the note leaves it, unless Hold keeps it */
        if (!ui.jam_hold)
            for (k = 0; k < ui.jam_n[i]; k++)
                arp_del(ui.jam_note[i][k]);
        ui.jam_n[i] = 0;
        return;
    }
    for (k = 0; k < ui.jam_n[i]; k++) {
        if (ui.jam_hold && ui.lt_n < 8) {        /* Hold: it rings on until the next keys */
            ui.lt_note[ui.lt_n] = ui.jam_note[i][k];
            ui.lt_vc[ui.lt_n++] = ui.jam_vc[i];
        } else {
            en_note(ui.jam_vc[i], ui.jam_note[i][k], 0);
        }
    }
    ui.jam_n[i] = 0;
}
static void jst_clear_line(int line)             /* a line emptied (kept, so it stays empty) */
{
    int s;
    if (line) {
        as_sync();
        for (s = 0; s < 16; s++)
            as_put(s, 0, 0, 0);
    } else {
        ps_freeze();
        for (s = 0; s < 16; s++)
            en_pluck_step(s, 0, 0);
    }
}
static int rec_step(int pos, int len)            /* the nearest sixteenth to a key played now: the one coming, in the playing one's second half */
{
    const uint32_t e = plat_ms() - ui.jst_pt;
    if ((uint8_t)pos != ui.jst_pos)
        return pos % len;                        /* (a step the frame has not timed yet has only just begun) */
    return (ui.jst_dt && e * 2u > ui.jst_dt ? pos + 1 : pos) % len;
}
static int line_len(int part)                    /* the steps of the line a take writes part into */
{
    if (part == JV_ACID)
        return proj.par[P_AC_LEN] > 0 ? proj.par[P_AC_LEN] : 16;
    return part == JV_PLUCK ? cm_loop_len() : EN_BL_STEPS;
}
static int line_pos(int part) { return part == JV_ACID ? en_acid_pos : part == JV_PLUCK ? en_cm_pos : en_drum_pos; }
static int jst_record(int note)                  /* a key played while recording, onto its line -> the step */
{
    const int part = ui.jst_line ? JV_ACID : JV_PLUCK, s = rec_step(line_pos(part), line_len(part));
    if (ui.jst_line) {
        ui.hd_acc = (uint8_t)en_acid_key_accent(s);
        en_acid_capture(s, note, ui.hd_acc, 0);
        ui.take_ac |= (uint16_t)(1u << s);
    } else {
        en_pluck_capture(s, note);
        ui.take_cm[s >> 5 & 1] |= 1u << (s & 31);
    }
    jst_sel(s);
    ui.as_t = 0;
    return s;
}

/* REC: a take. A tap arms it; playing, a count-in to the next bar, then the keys write into the part they play on the nearest sixteenth:
 * the lead over its Length, the pluck over its loop, the drums into the pattern playing, the bass over a bar (each note from the chord's
 * root, as long as its key was held, so the line follows the chords), the pad a chord a bar into the piece's progression (the lowest key
 * held is the chord's degree; a chord in a bar's last eighth is the next bar's). The take follows the keys: on another part's page, or
 * with KEYS turned, it writes into that part from there on. Each part keeps its own first-take rule: a lead, pluck or bass not yet
 * recorded starts empty, a recorded one takes the new notes on top, and the drums always do; a first progression starts from the chords
 * just heard (as many bars as the chords' Loop, else four). A recorded part is the player's: FLIP and CHANGE leave it alone. Every part a
 * take writes into is in hand while it does and a phrase after REC stops (take_tick). A key held writes the note on over the steps it
 * passes (hold_tick). REC again stops; REC held a second clears the keys' part, the composer's again, and recording stays on at once (none going:
 * one starts, with no count-in; a count-in under way ends); the first key played into the part makes it a first take (rec_clear). REC tapped twice clears every part of the piece playing and records on at once, each part a first take
 * again; the stored piece keeps its recordings until SAVE. The screen shows the take from the count-in on, what it wrote lit (rec.c). */
#define REC_CLEAR_HOLD 1000u
#define REC_TWICE 350u                           /* a second REC tap within this (ms): every part cleared */
#define REC_HINT_HOLD 300u
static int rec_part(void) { return ui.jam_voice % NJV; }
static int drums_recorded(void) { return proj.recd & RECD_DRUMS; }
static int rec_recorded(int part)
{
    switch (part) {
    case JV_ACID: return proj.par[P_AC_LOCK] != 0;
    case JV_PLUCK: return proj.par[P_CM_LOCK] != 0;
    case JV_BASS: return (proj.recd & RECD_BASS) != 0;
    case JV_PAD: return (proj.recd & RECD_CHORDS) != 0;
    default: return drums_recorded();
    }
}
static uint32_t bl_ties(void) { return (uint32_t)proj.bll[EN_BL_STEPS] | (uint32_t)proj.bll[EN_BL_STEPS + 1] << 8; }
static void bl_put(int s, int v, int tie)        /* a step of the player's bass line, kept and sent */
{
    const uint32_t t = (bl_ties() & ~(1u << s)) | (uint32_t)(tie != 0) << s;
    proj.bll[s] = (uint8_t)v;
    proj.bll[EN_BL_STEPS] = (uint8_t)t;
    proj.bll[EN_BL_STEPS + 1] = (uint8_t)(t >> 8);
    en_bass_line(s, v, tie);
}
static void bl_untie(int s)                      /* the steps after s that went on with an older note now rest */
{
    for (s++; s < EN_BL_STEPS && (bl_ties() >> s & 1u); s++)
        bl_put(s, 0, 0);
}
static int prog_deg(int k) { return proj.chl[k >> 1] >> (4 * (k & 1)) & 15; }   /* the progression's bar k (15: none) */
static void prog_put(int k, int d)
{
    proj.chl[k >> 1] = (uint8_t)((proj.chl[k >> 1] & ~(15u << (4 * (k & 1)))) | (uint32_t)d << (4 * (k & 1)));
}
static int scale_n(void)                         /* the notes in the scale */
{
    uint32_t p = pool_abs();
    int n = 0;
    for (; p; p &= p - 1u)
        n++;
    return n ? n : 1;
}
static void prog_start(void)                     /* a first progression: the chords just heard, as many bars as the chords' Loop, else four */
{
    const int lp = proj.par[P_CH_LOOP], n = lp ? 2 << ((lp - 1) % 3) : 4;
    uint8_t heard[4];
    const int got = en_chords_pack(heard);
    int k;
    memset(proj.chl, 0xFF, sizeof proj.chl);
    for (k = 0; k < n; k++) {
        const int h = got - n + k, at = h < 0 ? got - 1 : h;
        const int d = at >= 0 && !composer_off() ? heard[at >> 1] >> (4 * (at & 1)) & 15 : 0;   /* (the composer off: the home chord) */
        prog_put(k, d < 15 ? d : 0);
    }
    proj.recd |= RECD_CHORDS;
    en_prog(proj.chl);
}
static int rec_writes(int part)                  /* a note on part goes into the take */
{
    return ui.rec_keys && ui.jst_rec && !ui.jst_arm && en_playing && (ui.rec_parts >> part & 1u);
}
static void rec_stop(void)
{
    ui.jst_rec = ui.jst_arm = ui.rec_keys = ui.rec_fresh = ui.rec_parts = 0;
    lt_release();
}
static void rec_begin(void)                      /* the count-in over, or none: a lead, pluck or bass the take found unrecorded empties */
{
    int s;
    if (ui.rec_fresh >> JV_ACID & 1u)
        jst_clear_line(1);
    if (ui.rec_fresh >> JV_PLUCK & 1u)
        for (s = 0; s < cm_loop_len(); s++)
            en_pluck_step(s, 0, 0);
    if (ui.rec_fresh >> JV_BASS & 1u)
        for (s = 0; s < EN_BL_STEPS; s++)
            bl_put(s, 0, 0);
    ui.rec_fresh = 0;
}
static void rec_enter(int part)                  /* the take into part, from here: the part made ready once a take */
{
    if (part == JV_ACID || part == JV_PLUCK)
        ui.jst_line = (uint8_t)(part == JV_ACID);
    if (ui.rec_parts >> part & 1u)
        return;
    ui.rec_parts |= (uint8_t)(1u << part);
    mx_rec(part);                                /* (during a mix: the part comes over first, so the take is the incoming piece's) */
    if (!rec_recorded(part) && part != JV_PAD)
        ui.rec_fresh |= (uint8_t)(1u << part);
    if (part == JV_ACID) {
        knob_set(P_AC_LOCK, 1);
    } else if (part == JV_PLUCK) {
        ps_hold(proj.par[P_CM_LOOP]);            /* (over its own length, 4 to 64) */
        if (proj.par[P_CM_LVL] < 15)
            knob_set(P_CM_LVL, 40);              /* (the pluck has to be audible to be played) */
    } else if (part == JV_BASS) {
        proj.recd |= RECD_BASS;
        en_bass_line_on(1);
    } else if (part == JV_PAD) {
        if (!rec_recorded(JV_PAD))
            prog_start();
    } else {
        if (composer_off() && !drums_recorded())
            blank_drums();
        proj.recd |= RECD_DRUMS;
    }
    if (!ui.jst_arm)
        rec_begin();
}
static int rec_bass_down(int key)                /* a bass key while recording: its note from the chord's root, on the nearest sixteenth -> the step */
{
    const int s = rec_step(en_drum_pos, EN_BL_STEPS), v = key - 60 - en_chord_root % 12 + EN_BL_ZERO;
    bl_put(s, v < 1 ? 1 : v > 63 ? 63 : v, 0);
    bl_untie(s);
    ui.take_bl |= (uint16_t)(1u << s);
    return s;
}

/* A held key: while it is down, each sixteenth the playhead reaches (on the nearest sixteenth, as a key's start) is written as the
 * note going on, over what the line had there: the lead's step before slides into the same note (no new attack), the bass ties,
 * the pluck rests so the note rings. The hold goes round the line's end to its start, and stops back at the note; the arp's notes are its own. */
static void hold_start(int part, int i, int note, int s)
{
    ui.hd_key = ui.arp_mode ? 0 : (uint8_t)(i + 1);
    ui.hd_part = (uint8_t)part;
    ui.hd_note = (uint8_t)note;
    ui.hd_s = ui.hd_at = (uint8_t)s;
}
static void hold_step(int s)                     /* step s under the held note */
{
    if (ui.hd_part == JV_ACID) {
        en_acid_capture(ui.hd_at, ui.hd_note, ui.hd_at == ui.hd_s ? ui.hd_acc : 0, 1);
        en_acid_capture(s, ui.hd_note, 0, 0);
        ui.take_ac |= (uint16_t)(1u << s);
    } else if (ui.hd_part == JV_PLUCK) {
        en_pluck_capture(s, -1);
        ui.take_cm[s >> 5 & 1] |= 1u << (s & 31);
    } else {
        bl_put(s, 0, 1);
        ui.take_bl |= (uint16_t)(1u << s);
    }
    ui.hd_at = (uint8_t)s;
}
static void hold_tick(void)
{
    if (!ui.hd_key)
        return;
    if (!rec_writes(ui.hd_part) || ui.hd_part != rec_part()) {
        ui.hd_key = 0;                           /* (the take stopped, or the keys play another part) */
        return;
    }
    {
        const int len = line_len(ui.hd_part), next = (ui.hd_at + 1) % len;
        if (rec_step(line_pos(ui.hd_part), len) != next)
            return;
        if (next == ui.hd_s)                     /* held all the way round: the whole line is the note */
            ui.hd_key = 0;
        else
            hold_step(next);                     /* (round the line's end to its start) */
    }
}
static void hold_end(int i)                      /* its key up: an older bass note's tie after it rests */
{
    if (ui.hd_key != i + 1)
        return;
    ui.hd_key = 0;
    if (ui.hd_part == JV_BASS && ui.hd_at + 1 < EN_BL_STEPS && (bl_ties() >> (ui.hd_at + 1) & 1u))
        bl_untie(ui.hd_at);
}
static void rec_chord(void)                      /* a pad key while recording: the lowest key held is the bar's chord (in the bar's last eighth, the next bar's) */
{
    const int n = en_prog_n;
    int s, low = -1, k, d;
    if (!n)
        return;
    for (s = 0; s < 16 && low < 0; s++)
        if (ui.jam_n[WHITE_KEY[s]])
            low = s;
    if (low < 0)
        return;
    k = (en_prog_pos + (en_drum_pos >= 14 ? 1 : 0)) % n;
    d = low % scale_n();
    prog_put(k, d);
    ui.take_pr |= (uint8_t)(1u << k);
    en_prog_set(k, d);
}
static void prog_tick(void)                      /* a chord held into the bar's last eighth is the next bar's too, written before its bar line */
{
    static int8_t ahead = -1;
    const int n = en_prog_n;
    int next;
    if (!rec_writes(JV_PAD) || !n || en_drum_pos < 14) {
        ahead = -1;
        return;
    }
    next = (en_prog_pos + 1) % n;
    if (ahead != next) {
        ahead = (int8_t)next;
        rec_chord();
    }
}
static void rec_note(int part, int i, int key)   /* a key on part while recording: into its line, its bar or its pattern */
{
    if (part == JV_ACID || part == JV_PLUCK)
        hold_start(part, i, key, jst_record(key));
    else if (part == JV_BASS)
        hold_start(part, i, key, rec_bass_down(key));
    else if (part == JV_PAD)
        rec_chord();
}
static void keys_to(int part)                    /* the keys play another part: what Hold kept lets go, and a take follows */
{
    if (part == ui.jam_voice)
        return;
    ui.jam_voice = (uint8_t)part;
    lt_release();
    if (ui.rec_keys)
        rec_enter(part);
}
static void rec_open(int count_in)              /* a take with no part entered yet, counting in to the next bar if asked and playing */
{
    ui.rec_keys = ui.jst_rec = 1;
    ui.take_ac = ui.take_bl = ui.take_pr = 0;
    memset(ui.take_dr, 0, sizeof ui.take_dr);
    ui.take_cm[0] = ui.take_cm[1] = 0;
    ui.jst_arm = (uint8_t)(count_in && en_playing);
}
static void rec_start(int count_in)              /* a take on the keys' part */
{
    rec_open(count_in);
    rec_enter(rec_part());
}
static void rec_join(int part)                   /* a key on a part the take has not entered (cleared during it): the part enters now */
{
    if (ui.rec_keys && ui.jst_rec && !ui.jst_arm && en_playing && !(ui.rec_parts >> part & 1u))
        rec_enter(part);
}
static void rec_toggle(void)                     /* REC tapped: a take starts or stops; tapped twice, every part cleared */
{
    const uint32_t now = plat_ms(), last = ui.rec_tap_t;
    ui.rec_tap_t = now;
    if (last && now - last < REC_TWICE) {
        ui.rec_tap_t = 0;                        /* (a third tap starts or stops as one) */
        rec_clear_all();
        return;
    }
    if (ui.jst_rec) {
        rec_stop();
        say("STOPPED", "THE PART KEEPS IT");
        return;
    }
    rec_start(1);
}
static uint32_t part_tracks(int part)            /* a part's tracks (EN_TR_* bits) */
{
    static const uint8_t TR[NJV] = {1u << EN_TR_PLUCK, 1u << EN_TR_PAD, 1u << EN_TR_ACID, 1u << EN_TR_DRONE,
                                    1u << EN_TR_KICK | 1u << EN_TR_SNARE | 1u << EN_TR_HATS | 1u << EN_TR_PERC};
    return TR[part % NJV];
}
static void take_tick(void)                      /* the engine told which parts the take writes into and which lines are recorded (en_take) */
{
    static uint32_t sent = 0xFFFFFFFFu;
    uint32_t take = 0, owned, now;
    int p;
    prog_tick();
    hold_tick();
    for (p = 0; p < NJV; p++)
        if (ui.rec_keys && (ui.rec_parts >> p & 1u))
            take |= part_tracks(p);
    owned = (rec_recorded(JV_ACID) ? part_tracks(JV_ACID) : 0u) | (rec_recorded(JV_PLUCK) ? part_tracks(JV_PLUCK) : 0u) |
            (rec_recorded(JV_DRUMS) ? part_tracks(JV_DRUMS) : 0u) | (rec_recorded(JV_BASS) ? part_tracks(JV_BASS) : 0u);   /* (the pad's chords are the player's, its voicing the composer's) */
    now = take | owned << 8;
    if (now != sent) {
        sent = now;
        en_take(take, owned);
    }
}
static void rec_drum(int lane)                   /* a drum key played while recording: a hit in the pattern playing */
{
    const int s = rec_step(en_drum_pos, 16);
    en_pats[en_pat_now % EN_NPAT][lane] |= (uint16_t)(1u << s);
    ui.take_dr[lane] |= (uint16_t)(1u << s);
}
static void composer_back(int part)              /* part the composer's: its line regrown, the piece's drums, the composer's bass */
{
    static uint16_t pats[EN_NPAT][EN_NLANE];
    int p, l;
    if (part == JV_ACID) {
        en_flip_seq(EN_FS_ACID);
    } else if (part == JV_PLUCK) {
        en_flip_seq(EN_FS_PLUCK);
    } else if (part == JV_BASS) {
        en_bass_line_on(0);
    } else if (part == JV_DRUMS) {
        en_piece_pats_g(proj.genre, proj.piece, pats);
        for (p = 0; p < EN_NPAT; p++)
            for (l = 0; l < EN_NLANE; l++)
                en_pats[p][l] = pats[p][l];
        ui.rolled = 0;
    }
}
/* A recorded part cleared: the composer's again. With the composer off it clears to empty at once (an empty line, empty drum slots, the bass
 * line on and resting), so nothing of the composer's plays or shows; the composer gets the part back when it is turned on (composer_on). */
static void rec_wipe(int part)
{
    int s;
    if (part == JV_ACID)
        knob_set(P_AC_LOCK, 0);
    else if (part == JV_PLUCK)
        knob_set(P_CM_LOCK, 0);
    else if (part == JV_BASS)
        proj.recd &= (uint8_t)~RECD_BASS, memset(proj.bll, 0, sizeof proj.bll);
    else if (part == JV_PAD)
        proj.recd &= (uint8_t)~RECD_CHORDS;
    else
        proj.recd &= (uint8_t)~RECD_DRUMS;
    if (part == JV_PAD) {
        en_prog(0);                              /* (the walk goes on from the chord playing; the composer off, the pad goes with the chords) */
    } else if (!composer_off()) {
        composer_back(part);
    } else {
        ui.blank_wiped |= (uint8_t)(1u << part);
        if (part == JV_ACID) {
            for (s = 0; s < 16; s++)
                as_put(s, 0, 0, 0);
            knob_set(P_AC_LOCK, 0);              /* (as_put holds an edited line: this one is nobody's) */
        } else if (part == JV_PLUCK) {
            for (s = 0; s < cm_loop_len(); s++)
                en_pluck_step(s, 0, 0);
        } else if (part == JV_BASS) {
            for (s = 0; s < EN_BL_STEPS; s++)
                bl_put(s, 0, 0);
            en_bass_line_on(1);
        } else {
            blank_drums();
        }
    }
}
static void composer_on(void)                    /* the composer on again: the parts cleared while it was off are its own again */
{
    int p;
    for (p = 0; p < NJV; p++)
        if (ui.blank_wiped >> p & 1u && !rec_recorded(p))
            composer_back(p);
    ui.blank_wiped = 0;
}
static void take_marks_clear(int part)          /* nothing of part lit in the take's view */
{
    switch (part) {
    case JV_ACID: ui.take_ac = 0; break;
    case JV_PLUCK: ui.take_cm[0] = ui.take_cm[1] = 0; break;
    case JV_BASS: ui.take_bl = 0; break;
    case JV_PAD: ui.take_pr = 0; break;
    default: memset(ui.take_dr, 0, sizeof ui.take_dr); break;
    }
}
/* REC held a second: the keys' part cleared, the composer's again (empty with the composer off), and recording on. The part is out of
 * the take until a key plays into it, which makes it a first take: stopped before that, the composer keeps it. */
static void rec_clear(void)
{
    const int part = rec_part();
    const int cleared = rec_recorded(part);
    if (cleared)
        rec_wipe(part);
    if (!ui.jst_rec) {                           /* a clear records on at once: no count-in, and one under way ends */
        rec_open(0);
    } else if (ui.jst_arm) {
        ui.jst_arm = 0;
        rec_begin();
    }
    ui.hd_key = 0;
    take_marks_clear(part);
    ui.rec_parts &= (uint8_t)~(1u << part);
    say(cleared ? "CLEARED" : "NOTHING TO CLEAR", "RECORDING");
}
static void rec_clear_all(void)                  /* REC double-tapped: every recorded part cleared, the take going on */
{
    int p;
    rec_stop();
    for (p = 0; p < NJV; p++)
        if (rec_recorded(p))
            rec_wipe(p);
    rec_open(0);                                 /* (each part enters the take at its first key: stopped before that, the composer keeps it) */
    say("ALL CLEARED", "SAVE TO KEEP IT");
}
static void rec_tick(uint32_t btn)               /* REC held: a clear once the hold reaches a second */
{
    uint32_t held;
    if (!(btn >> B_REC & 1u) || (ui.btn_used >> B_REC & 1u) || ui.fx_menu) {
        ui.rec_hint = 0;
        return;
    }
    held = plat_ms() - ui.down_t[B_REC];
    if (held >= REC_CLEAR_HOLD) {
        ui.btn_used |= 1u << B_REC;
        ui.rec_hint = 0;
        rec_clear();
    } else if (held >= REC_HINT_HOLD && !ui.rec_hint) {
        ui.rec_hint = 1;
        say("KEEP HOLDING:", "CLEAR THE PART");
    }
}

/* THE LOGO: the wrong count symbol, drawn from its pieces' shapes (logo_data.h, from assets/branding/wrong-count.svg) at any size, so it
 * costs no bitmap. The screensaver shows it with DUBPLATE under it; the boot card's title shows it beside DUBPLATE. */
#include "logo_data.h"

#define LOGO_SPAN 92.0f                          /* the symbol's drawn box in its units: the outer red piece reaches 45 from the centre */
#define LOGO_RED RGB(215, 25, 38)                /* the logo's red */
#define SAVER_LOGO_PX 100                        /* the screensaver's symbol, pixels */

static int logo_piece_at(float x, float y)       /* the piece under a point (the symbol's units, from its centre): its index, or -1 */
{
    const float r2 = x * x + y * y;
    int i;
    for (i = 0; i < LOGO_NPIECE; i++) {
        const logo_piece_t *p = &LOGO_PIECES[i];
        if (r2 >= p->r_in * p->r_in && r2 < p->r_out * p->r_out && p->e0x * y - p->e0y * x >= 0.0f && x * p->e1y - y * p->e1x >= 0.0f)
            return i;
    }
    return -1;
}

static void draw_logo(int32_t x0, int32_t y0, int32_t px, uint16_t ink, uint16_t red)   /* the symbol in a px box at x0, y0, over the canvas */
{
    const float k = LOGO_SPAN / (float)px, c = LOGO_SPAN * 0.5f;
    int32_t x, y;
    for (y = 0; y < px; y++)
        for (x = 0; x < px; x++) {
            int s, n_ink = 0, n_red = 0;
            for (s = 0; s < 4; s++) {            /* four samples a pixel: the arcs' edges shade into what lies under them */
                const int i = logo_piece_at(((float)x + 0.25f + 0.5f * (float)(s & 1)) * k - c, ((float)y + 0.25f + 0.5f * (float)(s >> 1)) * k - c);
                if (i >= 0 && LOGO_PIECES[i].red)
                    n_red++;
                else if (i >= 0)
                    n_ink++;
            }
            if (n_ink + n_red)
                px_blend(x0 + x, y0 + y, n_red > n_ink ? red : ink, (uint32_t)(n_ink + n_red) * 4u);
        }
}

static void draw_saver(void)
{
    const uint16_t ink = mix(K_BG, K_TEXT, 8), red = mix(K_BG, LOGO_RED, 12);   /* the logo's ink and red, dimmed */
    cv_begin(240, 144, K_BG);
    draw_logo((240 - SAVER_LOGO_PX) / 2, 0, SAVER_LOGO_PX, ink, red);
    text_c(120, SAVER_LOGO_PX + 6, &FONT_L, "DUBPLATE", ink);
    cv_blit(0, 48);
}

/* the screensaver (STAGE page): left alone while playing, the screen goes dark with the logo on it (the keys' light show too, if Lights is on);
 * any key, button or dial turn brings the page back (that touch only wakes it) */
static void saver_tick(void)
{
    static const uint32_t MS[4] = {0u, 60000u, 180000u, 600000u};
    const uint32_t now = plat_ms(), last = ui.act_t > ui.turn_t ? ui.act_t : ui.turn_t;
    if (ui.saver_on) {
        if (last > ui.saver_t || !en_playing) {
            ui.saver_on = 0;
            ui.sig[0] = ui.sig[1] = ui.sig[2] = 0;   /* the page, its header and knobs, redrawn */
            lcd_fill(0, 0, 240, 240, K_BG);
        }
        return;
    }
    if (ui.saver && ui.saver < 4 && en_playing && !ui.fx_menu && !ui.help && !ui.btn && !ui.keys && now - last >= MS[ui.saver]) {
        ui.saver_on = 1;
        ui.saver_t = now;
        lcd_fill(0, 0, 240, 240, K_BG);
        draw_saver();
    }
}

/* THE SETTINGS' MEMORY: the effects' settings (the FX edit pages), the performing settings (scenes, the DJ, the key change, the saver, the lights,
 * JAM) and the visualizer chosen are kept in flash (OBJ_SET) a moment after you stop changing them, and come back at power-on. A genre sets its own
 * tape, vinyl and pump settings when you switch to it (genre_fx): those are kept as they were saved while you are in another genre, so what you
 * set in DARKTECH is what comes back. AUTO-DJ on or off, the KEYS page and the arp are kept too. Not stored: what is latched on, the FX knobs,
 * the mood, the MIX fader. */
#define SET_MAGIC 0x31544553u                    /* "SET1" */
#define SET_NKEYS 13
static const uint8_t SET_KEYS[SET_NKEYS][2] = {  /* the KEYS page and the arp, as set_t.keys keeps them: the uiv slot, and how many values it takes (0: any) */
    {26, 2}, {28, 18}, {29, 8}, {30, 4}, {31, 6}, {32, 5}, {33, 4}, {34, 4}, {35, 3}, {44, 0}, {45, 5}, {46, 4}, {47, 4}};
typedef struct {
    uint32_t magic;
    uint16_t nfxs, nui;
    uint8_t fxs[EN_NFXS];
    uint8_t uiv[12];                             /* uiv(0 .. 10), and the CHANGE page; 3 and 10 are unused */
    uint8_t gx_preset, gx_tgt, pm_tgt, flags;    /* flags: bit 4 the CHANGE page in uiv[11], bit 5 Advanced (bit 6 unused) */
    uint16_t gx_pat, usb;                        /* usb: bit 0 the USB audio's level (0 the knob's, 1 fixed), bit 1 the DX set, bits 3 .. 11 the SET page (bit 2 unused) */
    uint8_t dj_on;                               /* AUTO-DJ on: restored quietly, it starts with PLAY */
    uint8_t keys[SET_NKEYS];                     /* the KEYS page and the arp (SET_KEYS) */
} set_t;
static void set_keys_read(uint8_t *keys)        /* the KEYS page and the arp as they are now */
{
    int i;
    for (i = 0; i < SET_NKEYS; i++)
        keys[i] = *uiv(SET_KEYS[i][0]);
}
#define SET_TAIL (1 + SET_NKEYS)                 /* the bytes after usb: a record without them is older, and keeps the defaults for them */
static uint32_t set_tail_at(uint32_t nfxs)       /* where dj_on is in a record with nfxs effect settings */
{
    const uint32_t q = 8u + nfxs + 12u + 4u;
    return (q + (q & 1u)) + 4u;
}
static int set_head_ok(const uint8_t *b, uint32_t len)   /* a SET1 record, this one or an older one settings_load reads */
{
    uint32_t nfxs;
    if (len < 8u || len > sizeof(set_t) || rd32(b) != SET_MAGIC || (b[6] | b[7] << 8) != 12)
        return 0;
    nfxs = (uint32_t)(b[4] | b[5] << 8);
    return nfxs <= EN_NFXS && len >= set_tail_at(nfxs);
}
_Static_assert(__builtin_offsetof(set_t, dj_on) == 8 + EN_NFXS + 12 + 4 + ((8 + EN_NFXS + 12 + 4) & 1) + 4, "set_tail_at finds dj_on where set_t keeps it");
typedef char set_fits[sizeof(set_t) <= PLAT_STORE_MAX ? 1 : -1];
static set_t set_disk;                           /* as it was last read or written */
static int set_have;
/* the player's DX7 voices: the engine's slots, 128 bytes each (en_user_get), in flash (OBJ_VOICES) */
#define VOX_MAGIC 0x31584F56u                    /* "VOX1" */
typedef struct { uint32_t magic, n; uint8_t v[EN_NUSER][128]; } vox_t;
typedef char vox_fits[sizeof(vox_t) <= PLAT_STORE_MAX ? 1 : -1];
static void voices_save(void)
{
    vox_t x;
    int i, n = en_user_count();
    memset(&x, 0, sizeof x);
    x.magic = VOX_MAGIC;
    x.n = (uint32_t)n;
    for (i = 0; i < n; i++)
        memcpy(x.v[i], en_user_get(i), 128);
    plat_store_save(OBJ_VOICES, &x, sizeof x);
}
static void voices_load(void)
{
    static vox_t x;
    uint32_t i;
    if (plat_store_load(OBJ_VOICES, &x, sizeof x) != (int)sizeof x || x.magic != VOX_MAGIC || x.n > EN_NUSER)
        return;
    for (i = 0; i < x.n; i++)
        en_user_voice((int)i, x.v[i]);
}
int ui_restore_valid(uint32_t obj, const uint8_t *b, uint32_t len)
{
    if (obj >= OBJ_RECS && obj < OBJ_RECS + EN_NGENRE)   /* a style's recordings */
        return recs_ours(b, (int)len, (int)(obj - OBJ_RECS)) && recs_form(b, (int)len);
    if (obj >= OBJ_BANK && obj < OBJ_BANK + EN_NGENRE)   /* a style's bank */
        return bank_ours(b, (int)len, (int)(obj - OBJ_BANK)) && bank_form(b, (int)len);
    if (obj == OBJ_GLOB)                         /* (either version: glob_load reads both) */
        return (len == GLOB_V1_LEN || (len == sizeof(glob_t) && rd16(b + GLOB_V1_LEN) == GLOB_VER)) && rd32(b) == GLOB_MAGIC;
    if (obj == OBJ_VOICES)
        return len == sizeof(vox_t) && rd32(b) == VOX_MAGIC && rd32(b + 4) <= EN_NUSER;
    if (obj == OBJ_SET)
        return set_head_ok(b, len);
    return 0;                                    /* (not the panel's calibration: it is this unit's own) */
}
void ui_trk_set(int mute, int solo)              /* the tracks' mutes and solos (EN_TR_* bits) as the player's own, so they hold when CHANGE sends the tracks */
{
    ui.trk_m = (uint8_t)mute;
    ui.trk_s = (uint8_t)solo;
    trk_send();
}
void ui_param_set(int p, int v)               /* the editor (main_fm1.c px_service): a parameter as its knob sets it */
{
    if ((unsigned)p < (unsigned)P_NPARAMS) {
        knob_set(p, v);
        ui.act_t = plat_ms();
    }
}
int ui_param_get(int p) { return (unsigned)p < (unsigned)P_NPARAMS ? proj.par[p] : 0; }
void ui_voices_changed(int n, int kind)
{
    char t[16] = "";
    if (n < 0) {
        say("DX7 VOICES", n == -1 ? "BAD CHECKSUM" : "NOT TAKEN");
        return;
    }
    ui.vox_dirty = 1;
    if (kind == 4 || (kind == 3 && n == 0)) {
        say("DX7 VOICES", "CLEARED");
        return;
    }
    itoa_u((uint32_t)n, t);
    {
        int j = 0;
        const char *s = kind == 1 ? " LOADED" : kind == 2 ? " ADDED" : " SET";
        while (t[j])
            j++;
        while (*s && j < 15)
            t[j++] = *s++;
        t[j] = 0;
    }
    say("DX7 VOICES", t);
}
static void settings_save(void)
{
    set_t s;
    int i;
    memset(&s, 0, sizeof s);
    s.magic = SET_MAGIC;
    s.nfxs = EN_NFXS;
    s.nui = 12;
    for (i = 0; i < EN_NFXS; i++)
        s.fxs[i] = ui.fxs[i];
    if (proj.genre && set_have)                  /* in another genre: its own tape / vinyl / pump settings are not the player's */
        for (i = 0; i < 12; i++)
            s.fxs[GENRE_FXS[i]] = set_disk.fxs[GENRE_FXS[i]];
    for (i = 0; i < 11; i++)
        s.uiv[i] = *uiv(i);
    s.gx_preset = ui.gx_preset;
    s.gx_tgt = ui.gx_tgt;
    s.pm_tgt = ui.pm_tgt;
    s.gx_pat = ui.gx_pat;
    s.usb = (uint16_t)(ui.usb_fixed | (!ui.fm_dy) << 1 |   /* (bit 1: the DX set chosen; DY is the default, so older settings read as DY) */ (ui.dj_rounds % 3u ? ui.dj_rounds % 3u + 1u : 0u) << 3 |   /* (Pieces: 0 SHORT, 2 MID, 3 LONG, as settings_load reads it) */ (ui.dj_ramp & 7) << 6 | (ui.intro & 7) << 9);
    s.flags = (uint8_t)(0x10u | (ui.adv & 1u) << 5);   /* (bit 4: the CHANGE page in uiv[11]; older records keep its defaults) */
    s.uiv[11] = (uint8_t)((ui.ch_snd & 1) | (ui.ch_drum & 3) << 1 | (ui.ch_parts & 1) << 3 | (ui.ch_fx & 1) << 4 | (~ui.ch_snd >> 1 & 1) << 5 | (ui.ch_fx >> 1 & 1) << 6);   /* (bit 5: CHANGE's knobs off, so an older record has them on) */
    s.dj_on = ui.dj_on;
    set_keys_read(s.keys);
    if (plat_store_save(OBJ_SET, &s, sizeof s) == 0) {
        set_disk = s;
        set_have = 1;
    }
}
static void settings_load(void)
{
    set_t s;
    uint8_t raw[sizeof(set_t)];
    int p, c, n = plat_store_load(OBJ_SET, raw, sizeof raw);
    if (n < 0 || !set_head_ok(raw, (uint32_t)n))
        return;
    {   /* the fields by their places: an older record has fewer effect settings, or ends at usb; what it lacks is at its default */
        const int old = raw[4] | raw[5] << 8;
        int q = 8, i;
        memset(&s, 0, sizeof s);
        s.magic = SET_MAGIC;
        s.nfxs = EN_NFXS;
        s.nui = 12;
        for (i = 0; i < EN_NFXS; i++)
            s.fxs[i] = (uint8_t)EN_FXS_DEF[i];
        for (i = 0; i < old; i++)
            s.fxs[i] = raw[q++];
        memcpy(s.uiv, raw + q, 12);
        q += 12;
        s.gx_preset = raw[q++];
        s.gx_tgt = raw[q++];
        s.pm_tgt = raw[q++];
        s.flags = raw[q++];
        if (q & 1)
            q++;
        s.gx_pat = (uint16_t)(raw[q] | raw[q + 1] << 8);
        s.usb = (uint16_t)(raw[q + 2] | raw[q + 3] << 8);
        q += 4;
        if (q + SET_TAIL <= n) {
            s.dj_on = raw[q] & 1u;
            memcpy(s.keys, raw + q + 1, SET_NKEYS);
        } else {
            s.dj_on = ui.dj_on;
            set_keys_read(s.keys);
        }
    }
    set_disk = s;
    set_have = 1;
    for (p = 0; p < NFXP; p++)
        for (c = 0; c < 4; c++) {
            const int k = K_FXP + 4 * p + c, kind = FXP[p].c[c].kind;
            if (kind == KN_NONE || kind == KN_PRESET || kind == KN_PAR)   /* (KN_PAR: the project's, not a setting) */
                continue;
            if (FXP[p].bit == 63) {              /* the UI's own (not the genre: 11) */
                if (FXP[p].c[c].idx < 11)
                    fxp_set(k, s.uiv[FXP[p].c[c].idx]);
                else if (FXP[p].c[c].idx == 12)
                    fxp_set(k, s.usb & 1);
                else if (FXP[p].c[c].idx == 13)
                    fxp_set(k, !(s.usb >> 1 & 1));
                else if (FXP[p].c[c].idx >= 15 && FXP[p].c[c].idx <= 17)
                    fxp_set(k, s.usb >> (3 + 3 * (FXP[p].c[c].idx - 15)) & 7);
            } else if (kind == KN_TGT) {
                fxp_set(k, s.gx_tgt);
            } else if (kind == KN_PTGT) {
                fxp_set(k, s.pm_tgt);
            } else {
                fxp_set(k, s.fxs[FXP[p].c[c].idx]);
            }
        }
    if (s.gx_preset < NGXP) {                    /* the gate's pattern, after its length (which says "the keys' own") */
        ui.gx_preset = s.gx_preset;
        ui.gx_pat = s.gx_pat;
        en_gate_pat(ui.gx_pat);
    }
    ui.jam_mode = 0, ui.jam_oct = 2;             /* (no page sets these: the keys play the scale at home) */
    ui.dj_len = (uint8_t)(s.uiv[1] % 5u);        /* (PERFORM's LENGTH and SHAPE, the rounds Pieces carries: on no settings page) */
    ui.dj_shape = (uint8_t)(s.uiv[2] > 100 ? 50 : s.uiv[2]);
    {   /* Pieces' length, kept as 0 SHORT, 2 MID, 3 LONG (an older record's 1 2 4 8 rounds read as SHORT SHORT MID LONG) */
        const unsigned r = s.usb >> 3 & 3u;
        ui.dj_rounds = (uint8_t)(r < 2u ? 0u : r - 1u);
    }
    if (ui.dj_piece)
        ui.dj_piece = (uint8_t)(ui.dj_rounds + 1);
    dj_roll_rounds();
    ui.adv = (s.flags >> 5) & 1u;
    ui.dj_on = s.dj_on;                          /* (only the flag: dj_switch's message and fresh count are for a press, and the DJ waits for PLAY) */
    for (c = 0; c < SET_NKEYS; c++)
        if (!SET_KEYS[c][1] || s.keys[c] < SET_KEYS[c][1])
            *uiv(SET_KEYS[c][0]) = s.keys[c];
    arp_push();
    if (s.flags & 0x10u) {                         /* the CHANGE page */
        ui.ch_snd = (uint8_t)((s.uiv[11] & 1u) | (~s.uiv[11] >> 4 & 2u)), ui.ch_drum = (uint8_t)((s.uiv[11] >> 1 & 3u) % 3u);
        ui.ch_parts = s.uiv[11] >> 3 & 1u, ui.ch_fx = (uint8_t)((s.uiv[11] >> 4 & 1u) | (s.uiv[11] >> 6 & 1u) << 1);
    }
    ui.set_dirty = 0;
}

/* what's left waiting for flash (a store is written at once, store_now): stopped, all of it after a
 * quiet moment; playing, the player's three (theme, Tune, MIDI out), with a moment's gap */
static void autosave(void)
{
    uint32_t now = plat_ms();
    if (ui.vox_dirty && !en_playing && !ui.btn && !ui.keys && !ui.store_wait && now - ui.act_t >= GLOB_QUIET) {   /* (written once stopped: a write while playing is a dip) */
        ui.vox_dirty = 0;
        quiet_write(3);                          /* the player's DX7 voices: kept */
        return;
    }
    if (ui.set_dirty && !en_playing && !ui.btn && !ui.keys && !ui.store_wait && now - ui.act_t >= GLOB_QUIET) {   /* (written once stopped: a write while playing is a dip) */
        ui.set_dirty = 0;
        quiet_write(1);                          /* the effects' and performing settings: a moment after the last change */
        return;
    }
    if (!project_pending() || ui.btn || ui.keys || ui.store_wait)
        return;
    if (!en_playing && now - ui.act_t >= KIT_QUIET)
        project_flush();                         /* stopped: all of it */
    else if (project_pending_globals() && now - ui.act_t >= (en_playing ? 2 * GLOB_QUIET : GLOB_QUIET))
        quiet_write(2);                          /* playing: the theme, Tune, MIDI out (faded) */
}

/* THE BOOT CARD: the needle drop. DUBPLATE in big letters over a turntable at night (boot.c), the lamp's light in the
 * style's colour; at the bottom the style stamped, the piece, its key and tempo, and the piece's title in marker. While
 * the piece loads (CUEING) the record comes up to speed and the arm swings in and hovers; at the load's end it lowers
 * onto the record. The white keys light one by one as it loads. Then it waits on PLAY TO DROP until the card's time is
 * up. PLAY drops the needle (the music starts); any other button or key goes straight to the UI, stopped. */
#include "boot.c"

#define DROP_LOAD 3u                             /* the record is at speed and the needle down at 3/4 of the card */
#define DROP_OF 4u
#define DROP_TEXT_X 228                          /* the bottom lines' right edge */

static void drop_text(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)   /* text over the picture: a dark shadow under it */
{
    cv_text(x + 1, y + 1, f, s, boot_pal[0]);
    cv_text(x, y, f, s, c);
}

#define TITLE_LOGO_PX 30                         /* the symbol beside the title: about 1.5 times the letters' cap height, as the logo draws it */
#define TITLE_GAP 6                              /* between the symbol and DUBPLATE */
#define TITLE_TEXT_Y 9                           /* DUBPLATE's top; the symbol is centred on its capitals */

static void draw_drop_title(int32_t y)          /* the logo: the symbol and DUBPLATE in the stencil, in the logo's ink and red over a dark shadow; the version */
{
    static const char VER[] = "V" EN_VERSION;
    const int32_t w = TITLE_LOGO_PX + TITLE_GAP + text_w(&FONT_M, "DUBPLATE"), x = (240 - w) / 2, tx = x + TITLE_LOGO_PX + TITLE_GAP;
    const int32_t ly = y + TITLE_TEXT_Y + 11 - TITLE_LOGO_PX / 2;
    draw_logo(x + 2, ly + 2, TITLE_LOGO_PX, boot_pal[0], boot_pal[0]);
    draw_logo(x, ly, TITLE_LOGO_PX, K_TEXT, LOGO_RED);
    cv_text(tx + 2, y + TITLE_TEXT_Y + 2, &FONT_M, "DUBPLATE", boot_pal[0]);
    cv_text(tx, y + TITLE_TEXT_Y, &FONT_M, "DUBPLATE", K_TEXT);
    drop_text(236 - text_w(&FONT_XS, VER), y + 40, &FONT_XS, VER, boot_pal[BOOT_NCOL - 2]);
}

static void draw_load_line(int32_t y, int ready, uint32_t t)   /* what loads: the style stamped, the piece, its key, its tempo; CUEING; the title */
{
    const char *sty = en_genre_name(proj.genre), *cue = ready ? "PLAY TO DROP" : "CUEING";
    char info[32];
    int32_t sw, w, x;
    int n = 0, j;
    for (j = 0; now_name()[j]; j++)
        info[n++] = now_name()[j];
    info[n++] = ' ', info[n++] = ' ';
    for (j = 0; EN_NOTE_NAME[proj.par[P_ROOT]][j]; j++)
        info[n++] = EN_NOTE_NAME[proj.par[P_ROOT]][j];
    info[n++] = ' ';
    for (j = 0; mode_name()[j] && n < 20; j++)
        info[n++] = mode_name()[j];
    info[n++] = ' ', info[n++] = ' ';
    itoa_u((uint32_t)proj.par[P_TEMPO], info + n);
    while (info[n])
        n++;
    info[n++] = ' ', info[n++] = 'B', info[n++] = 'P', info[n++] = 'M', info[n] = 0;
    sw = text_w(&FONT_XS, sty) + 6;
    w = sw + 8 + text_w(&FONT_XS, info);
    x = DROP_TEXT_X - w;                         /* the style rubber-stamped in its colour, then the rest */
    cv_frame(x, y, sw, 13, STYLE_COL);
    cv_text(x + 3, y, &FONT_XS, sty, STYLE_COL);
    drop_text(x + sw + 8, y, &FONT_XS, info, K_TEXT);
    if (!ready || (t / 300u) % 2u == 0u)         /* PLAY blinks with it */
        drop_text(DROP_TEXT_X - text_w(&FONT_XS, cue), y + 15, &FONT_XS, cue, ready ? RGB(61, 255, 110) : K_DIM);
    drop_text(DROP_TEXT_X - text_w(&FONT_MK, piece_title()), y + 31, &FONT_MK, piece_title(), K_TEXT);
}

static void draw_card(uint32_t t)                /* the whole card at t ms into it, in two bands */
{
    const uint32_t load_ms = ui_splash_ms * DROP_LOAD / DROP_OF;
    const int arm = boot_arm_frame(t, load_ms);
    boot_mote_t dust[BOOT_NDUST], dots[BOOT_STROBE_N + 1];
    int nd, ns, band;
    boot_light();
    nd = boot_dust(dust, (float)t * 0.001f);
    ns = boot_strobe(dots, (float)t * 0.001f, (float)load_ms * (0.7f * 0.001f));   /* at speed before the arm lowers */
    for (band = 0; band < 2; band++) {
        cv_begin(240, BOOT_BAND * 2, K_BG);
        boot_picture(band * BOOT_BAND, arm, dots, ns, dust, nd);
        if (band == 0)
            draw_drop_title(0);
        else
            draw_load_line(176 - BOOT_BAND * 2, t >= load_ms, t);
        cv_blit(0, (uint32_t)(band * BOOT_BAND * 2));
    }
}

static void draw_splash(void)
{
    draw_card(0);
    ui.splash = 2;
}

static void splash_tick(void)                    /* the needle drop: the whole card every frame */
{
    const uint32_t t = plat_ms() - ui.boot_t, load_ms = ui_splash_ms * DROP_LOAD / DROP_OF;
    const int ready = t >= load_ms;
    uint32_t n = ready ? 16u : t * 16u / (load_ms + 1u), k = 0, i;
    ui.splash = 2;
    draw_card(t);
    for (i = 0; i < n; i++)
        k |= 1u << WHITE_KEY[i];
    plat_glow(1);
    plat_leds(ready && (t / 300u) % 2u == 0u ? 1u << B_PLAY : 0u, k);   /* PLAY blinks once it is ready */
}

void ui_init(void)
{
    if (rm.on)
        en_mute(0);
    memset(&rm, 0, sizeof rm);
    memset(&ui, 0, sizeof ui);
    rs_state = 0;
    ui.pat_key = -1;                             /* (no pattern key held) */
    ui.mix = 50;                                 /* (the full mix: the engine starts there) */
    ui.gr_all = 50;
    {   /* the effects' settings start at the engine's defaults; the gate at its first pattern, on the synths */
        int i;
        for (i = 0; i < EN_NFXS; i++)
            ui.fxs[i] = (uint8_t)EN_FXS_DEF[i];
        ui.gx_pat = GX_PRE[0].pat;
        ui.gx_preset = 0;
        ui.gx_tgt = 0;
        ui.ch_snd = 3, ui.ch_drum = 2, ui.ch_parts = 1, ui.ch_fx = 1;   /* CHANGE may swap sounds and move knobs on, drum patterns with rolls, sit parts out, and from 75 add effects */
        wander_state_clear(15);
        ui.dj_on = 1;                          /* the auto-DJ: on from the first boot, 16 bars of groove, a half-length breakdown, a fill before it */
        ui.dj_len = 1;
        ui.dj_shape = 50;
        ui.mood = 50;                          /* the mood macro: the middle leaves the piece as it is */
        ui.jam_oct = 2;                        /* the keys: octave 0 */
        ui.arp_dk = 1, ui.arp_lv = 1, ui.arp_tn = 1;          /* the arp's own voice (Sound: with the line until chosen): a medium decay, medium level */
        arp_push();
        ui.arp_rate = 2, ui.arp_range = 1, ui.arp_gate = 2;   /* the arp: 1/16, two octaves, half gate */
        ui.fm_dy = 1;                          /* the DY voices (0.14.21): the human-made set by default */
        en_fm_set_dy(1);
    }
    settings_load();                             /* the effects' and performing settings as you left them */
    voices_load();                               /* and the player's DX7 voices */
    genre_fx(proj.genre);                        /* the style's own effects latched on, as a style change does */
    ui.touched = -1;
    ui.boot_t = plat_ms();
    ui.theme = (uint8_t)proj.par[P_THEME];
    th = &THEMES[ui.theme < EN_NTHEME ? ui.theme : 0];
    ui.splash = ui_splash_ms > 0u;
    if (ui.splash) {
        draw_splash();
    } else {
        lcd_fill(0, 0, 240, 240, K_BG);
        if (!en_playing)
            en_play(1);                          /* it plays from the start */
    }
}

static uint8_t sel_seen = 255;
void ui_frame(void)
{
    if (sel_seen != proj.genre) {
        if (sel_seen != 255)
            sel_note(sel_seen, 0x200u | proj.genre);
        sel_seen = proj.genre;
    }
    if (ui.splash) {
        uint32_t held = plat_buttons() | plat_keys();
        if (plat_ms() - ui.boot_t < ui_splash_ms && !held) {
            splash_tick();
            return;
        }
        ui.splash = 0;                           /* the card's time is up (or skipped): the UI, stopped until PLAY */
        if (plat_buttons() >> B_PLAY & 1u) {    /* PLAY on the card drops the needle (a key only skips it) */
            stir_in();
            play_seed();
            en_play(1);
        }
        ui.btn = plat_buttons();                 /* a press that skipped them does nothing more */
        ui.keys = plat_keys();
        ui.btn_used = ui.btn;
        ui.shift_keys = ui.keys;
        lcd_fill(0, 0, 240, 240, K_BG);
    }
    if (ui.theme != (uint8_t)proj.par[P_THEME]) {    /* a new theme: everything again */
        ui.theme = (uint8_t)proj.par[P_THEME];
        th = &THEMES[ui.theme < EN_NTHEME ? ui.theme : 0];
        ui.sig[0] = ui.sig[1] = ui.sig[2] = 0;
        lcd_fill(0, 0, 240, 240, K_BG);
    }
    store_tick(0);
    climb_tick();
    take_tick();
    roll_tick();
    {   /* drum drift changed the pattern: the knob follows, and says so */
        static uint32_t seen;
        if (en_dd_changes != seen) {
            char t[12] = "PATTERN ";
            seen = en_dd_changes;
            proj.par[P_PATTERN] = (int16_t)en_pat_next;
            t[8] = (char)('1' + en_pat_next % 10u);
            t[9] = 0;
            if (plat_ms() >= ui.msg_until)
                say("DRUM DRIFT", t);
        }
    }
    if (rm.on) {                                 /* remote: the browser's screen, the browser's lights */
        rm_tick();
        if (rm.on) {
            plat_glow(1);
            plat_leds(rm.lit_b, rm.lit_k);
            return;
        }
    }
    input();
    dj_tick();
    mx_tick();
    wander_tick();
    autofx_tick();
    key_tick();
    saver_tick();
    arp_tick();
    {   /* the load: a half that was never rendered (a real dropout) or renders that keep running past their half (the margin is gone) make the engine drop the chorus and hold
         * the DX voices to four, then two, then give up the Echoplex and the vinyl; and it eases back a step after twenty seconds of neither. One step at a time (four seconds
         * after the last on a dropout, ten on the other: a step needs time to show, and the peak of the last second still reads 100 % after one overrun).
         * (A single late render is not a dropout: the next one starts at once. The average CPU and the peaks are not the gauge: they sit high in the heavy pieces.) */
        static uint32_t calm_t, step_t, last_xr, last_late, win_t, win_n;
        const uint32_t now = plat_ms(), xr = plat_xruns(), lt = plat_late();
        const int lost = xr != last_xr;
        win_n += lt - last_late;
        last_xr = xr;
        last_late = lt;
        if (!en_playing) {
            calm_t = step_t = win_t = now;
            win_n = 0;
        } else {
            if (now - win_t > 10000u) {             /* the late renders of the last ten seconds */
                win_t = now;
                win_n = 0;
            }
            if (lost || win_n >= 6u) {
                calm_t = now;
                if (en_shed_level < 3 && now - step_t > (lost ? 4000u : 10000u)) {
                    en_shed(en_shed_level + 1);
                    step_t = now;
                    win_n = 0;
                }
            } else if (now - calm_t > 20000u && en_shed_level > 0) {
                en_shed(en_shed_level - 1);
                calm_t = now;
            }
        }
    }
    if (!ui.rec_keys) {                           /* REC: the playhead's timing, for the nearest sixteenth */
        ui.jst_rec = 0;
    } else {
        const int part = rec_part();
        const uint8_t pos = part == JV_DRUMS || part == JV_BASS || part == JV_PAD ? en_drum_pos : ui.jst_line ? en_acid_pos : en_cm_pos;   /* (the bass and the pad write on the drums' grid) */
        if (pos != ui.jst_pos) {
            const uint32_t t = plat_ms();
            if (t - ui.jst_pt < 2000u)
                ui.jst_dt = t - ui.jst_pt;
            ui.jst_pt = t;
            ui.jst_pos = pos;
        }
    }
    autosave();
    if (!ui.saver_on) {                          /* (the screensaver: the screen dark) */
        draw_header();
        draw_main();
        draw_knobs();
    }
    leds();
    ui.frame++;
}

void ui_input_only(void)
{
    if (rm.on)
        rm_tick();
    else
        input();
}
