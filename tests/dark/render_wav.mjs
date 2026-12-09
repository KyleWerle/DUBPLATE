// SPDX-License-Identifier: GPL-3.0-only
// DUBPLATE: audio demos from the real engine (the wasm): one WAV per genre (piece 1), or the pieces you name.
//   node tests/dark/render_wav.mjs build/emu/amb.wasm outdir [seconds=30] [--solo=TRACKS] [--sections] [--intro] [--play] [--root N] [--hybrid GROUP=STYLE:PIECE ...] [g:i ...]
//   --solo: a bit mask of the tracks heard alone (EN_TR_*: 1 kick, 2 hats, 4 snare, 8 perc, 16 drone, 32 acid, 64 pad, 128 pluck)
//   --sections: a breakdown a quarter of the way in, a build at 60 % (its drop four bars on), as a player would
//   --intro: the piece starts on its intro part and goes to A a fifth of the way in (with --sections, the breakdown comes at 40 %)
//   --play: each piece chosen stopped and started by PLAY, from the top (a style's opening plays)
//   --root N: every random stream from root N (64 bits); without it each stream starts at its constant
//   --hybrid GROUP=STYLE:PIECE (repeatable): after each piece loads, the style group GROUP (top, beat, bass, harm, lead, pluck, pad, mix)
//     is played by STYLE (a name or an index) with its part's settings from that style's piece PIECE (0-based, as g:i): GHOST's pad
//     under HEAVY is `--hybrid pad=GHOST:0 0:0`. The file's name says the base piece and what plays with it
import fs from "fs";
const [, , wasmPath, outDir, secArg, ...rest] = process.argv;
const soloArg = rest.find((a) => a.startsWith("--solo="));
const SECTIONS = rest.includes("--sections"), INTRO = rest.includes("--intro"), PLAY = rest.includes("--play");
const rootAt = rest.indexOf("--root"), ROOT = rootAt >= 0 ? BigInt.asUintN(64, BigInt(rest[rootAt + 1])) : 0n;
const hybridAt = rest.flatMap((a, k) => a === "--hybrid" ? [k + 1] : []);
const sel = rest.filter((a, k) => a !== soloArg && a !== "--sections" && a !== "--intro" && a !== "--play" && (rootAt < 0 || (k !== rootAt && k !== rootAt + 1)) &&
  a !== "--hybrid" && !hybridAt.includes(k));
const SOLO = soloArg ? +soloArg.slice("--solo=".length) : 0;
const SECS = +(secArg || 30);
const wasm = fs.readFileSync(wasmPath); let mem;
const wasi = new Proxy({ clock_time_get: (id, p, out) => { new DataView(mem.buffer).setBigUint64(out, 0n, true); return 0; },
  fd_write: (fd, iov, n, out) => { new DataView(mem.buffer).setUint32(out, 0, true); return 0; } }, { get: (t, k) => k in t ? t[k] : () => 0 });
const { instance } = await WebAssembly.instantiate(wasm, { wasi_snapshot_preview1: wasi, env: new Proxy({}, { get: () => () => 0 }) });
const ex = instance.exports; mem = ex.memory; ex._initialize && ex._initialize();
const str = (p) => { const m = new Uint8Array(mem.buffer); let s = ""; while (m[p]) s += String.fromCharCode(m[p++]); return s; };
ex.web_master(1024); ex.web_seed(1);
if (ROOT) ex.web_root(Number(ROOT & 0xFFFFFFFFn), Number(ROOT >> 32n));
ex.web_boot();
const run = (s) => { const n = Math.round(s * 44100 / 128), L = new Float32Array(n * 128), R = new Float32Array(n * 128);
  for (let i = 0; i < n; i++) { ex.web_render(128); L.set(new Float32Array(mem.buffer, ex.web_out_l(), 128), i * 128); R.set(new Float32Array(mem.buffer, ex.web_out_r(), 128), i * 128); } return [L, R]; };
run(4);
const B_PLAY = 10;                                       // (plat.h) power-up waits stopped: press PLAY
ex.web_buttons(1 << B_PLAY); run(0.1); ex.web_buttons(0); run(0.5);
fs.mkdirSync(outDir, { recursive: true });

// THE HYBRIDS' PARTS: the parameters each style group's part takes from the other style's piece. A test map; mixing stage 1 builds the real one.
// The names are amb.h's (P_ left off), their indices read from amb.h's enum. A drum lane's settings are its level, tune and decay (LANE) and
// its chance, length, busyness, pattern and condition. Not taken by any group: the player's (TUNE, MIDI, THEME, OCT, BLANK), the free slots,
// and the drum sequence the top and the beat share (PATTERN, DD_*, CHAIN, SLICE, TIME): the drum patterns stay the base piece's.
const lanes = (...ls) => ls.flatMap((l) => [["LANE", 3 * l], ["LANE", 3 * l + 1], ["LANE", 3 * l + 2], ...["PROB", "LLEN", "DENS", "LSRC", "COND"].map((n) => [n, l])]);
const HYBRID_PARTS = {
  top: [...lanes(3, 4, 5), "KIT_HAT", "KIT_PERC", "LK_HAT", "LK_PERC", "DR_GEN"],
  beat: [...lanes(0, 1, 2), "KIT_KICK", "KIT_SNARE", "LK_KICK", "LK_SNARE", "PULSE", "DRIVE", "GHOST", "ACCENT", "HUMAN", "PAN4", "SEND4"],
  bass: ["BASS", "BASSOCT", "DR_CUT", "DR_RES", "DE_TRIG", "DE_ATK", "DE_DEC", "DE_AMT", "DL_RATE", "DL_DEPTH", "DL_SHAPE", "DL_DEST", "DR_INST",
    "BL_MODE", "BL_LEN", "BL_MOVE", "BL_GLIDE", "PAN1", "SEND1"],
  harm: ["ROOT", "MODE", "CHORD", "VOICING", "CH_LOOP", "DRIFT"],
  lead: ["ACID", "AC_CUT", "AC_RES", "AC_ENV", "AC_DEC", "AC_ACC", "AC_SLIDE", "AC_WAVE", "AC_DENS", "AC_LEN", "AC_RANGE", "AC_MUT", "AC_OCT",
    "AC_EVERY", "AC_RESP", "AC_CHG", "AC_LOCK", "STYLE", "PAN2", "SEND2"],
  pluck: ["CM_LVL", "CM_SND", "CM_DENS", "CM_OCT", "CM_DEC", "CM_STYLE", "CM_RATE", "CM_RANGE", "CM_VU", "CM_LOOP", "CM_LEAP", "CM_MOTIF", "CM_LOCK",
    "PAN3", "SEND3"],
  pad: ["PAD", "BRIGHT", "PADTONE", "DETUNE", "PE_ATK", "PE_HOLD", "PE_REL", "PE_REST", "PL_RATE", "PL_DEPTH", "PL_SHAPE", "PL_DEST", "PL_CHO",
    "PAD_OCT", "PAD_COMP", "PAN", "SEND"],
  mix: ["TEMPO", "EVOLVE", "MOTION", "SWING", "NOISE", "NZ_COLOR", "NZ_PUMP", "ECHO", "ETIME", "REVERB", "SIZE", "RV_TYPE", "RV_DAMP", "RV_PRE",
    "RV_X", "MC_RATIO", "MC_THR", "MC_MAKE", "ML_CEIL", "LINKS"],
};
const styleNames = Array.from({ length: ex.web_ngenre() }, (_, g) => str(ex.web_genre_name(g)));
const hybrids = hybridAt.map((k) => {
  const [, group, style, piece] = (rest[k] || "").match(/^(\w+)=(\w+):(\d+)$/) || [];
  const h = /^\d+$/.test(style) ? +style : styleNames.indexOf((style || "").toUpperCase());
  if (!(group in HYBRID_PARTS) || !(h >= 0 && h < styleNames.length))
    throw new Error(`--hybrid ${rest[k]}: GROUP=STYLE:PIECE, GROUP one of ${Object.keys(HYBRID_PARTS).join(", ")}`);
  return { group, h, piece: +piece };
});
const P = {};                                            // amb.h's P_ and PS_ enums, so the map follows the header
let PS = [];
if (hybrids.length) {
  const amb = fs.readFileSync(new URL("../../firmware/src/dsp/amb.h", import.meta.url), "utf8").replace(/\/\*[\s\S]*?\*\//g, "");
  const body = amb.match(/enum \{\s*(P_PAD,[\s\S]*?)P_NPARAMS/)[1], nlane = +amb.match(/#define EN_NDRUM (\d+)/)[1];
  let at = 0;
  for (const item of body.split(",").map((t) => t.trim()).filter(Boolean)) {
    const [name, expr] = item.split("=").map((t) => t.trim());
    if (expr)
      at = Function("P_LANE", "EN_NLANE", `return ${expr}`)(P.LANE, nlane);
    P[name.slice(2)] = at++;
  }
  if (at !== ex.web_nparams())
    throw new Error(`amb.h's parameters read as ${at}, the engine has ${ex.web_nparams()}`);
  PS = amb.match(/enum \{ (PS_TOP,[^}]*)\}/)[1].split(",").map((t) => t.trim().slice(3).toLowerCase());
}
const hybridApply = () => {
  for (const { group, h, piece } of hybrids) {
    ex.web_part_style(PS.indexOf(group), h);
    for (const e of HYBRID_PARTS[group]) {
      const p = Array.isArray(e) ? P[e[0]] + e[1] : P[e];
      ex.web_set(p, ex.web_recipe_par(h, piece, p));
    }
    if (group === "bass")
      ex.web_bass_home();                                // (the new bass at its own loudness, as a piece load sets it)
  }
};
const hybridName = hybrids.map(({ group, h, piece }) => `_with_${styleNames[h]}${piece + 1}_${group}`).join("");
const list = sel.length ? sel.map((s) => s.split(":").map(Number)) : Array.from({ length: ex.web_ngenre() }, (_, g) => [g, 0]);
for (const [g, i] of list) {
  const press = () => { ex.web_buttons(1 << B_PLAY); run(0.1); ex.web_buttons(0); run(0.1); };
  if (PLAY)
    press();
  ex.web_select(g, i);
  hybridApply();
  if (SOLO)
    ex.web_trk(0, SOLO);
  const EN_CMD_BREAK = 0, EN_CMD_BUILD = 1, EN_CMD_INTRO = 3, EN_CMD_A = 4;
  if (INTRO)
    ex.web_section(EN_CMD_INTRO);
  run(1);
  if (PLAY)
    press();
  const sections = SECTIONS ? [[0.25, EN_CMD_BREAK], [0.35, EN_CMD_BUILD], [0.4, -1]] : [[1, -1]];
  const parts = INTRO ? [[0.2, EN_CMD_A], ...sections.map(([share, cmd]) => [share * 0.8, cmd])] : sections;
  const chunks = parts.map(([share, cmd]) => { const c = run(SECS * share); if (cmd >= 0) ex.web_section(cmd); return c; });
  const cat = (k) => { const out = new Float32Array(chunks.reduce((a, c) => a + c[k].length, 0)); let o = 0; for (const c of chunks) { out.set(c[k], o); o += c[k].length; } return out; };
  const L = cat(0), R = cat(1), n = L.length, buf = Buffer.alloc(44 + n * 4);
  buf.write("RIFF", 0); buf.writeUInt32LE(36 + n * 4, 4); buf.write("WAVEfmt ", 8); buf.writeUInt32LE(16, 16); buf.writeUInt16LE(1, 20); buf.writeUInt16LE(2, 22);
  buf.writeUInt32LE(44100, 24); buf.writeUInt32LE(44100 * 4, 28); buf.writeUInt16LE(4, 32); buf.writeUInt16LE(16, 34); buf.write("data", 36); buf.writeUInt32LE(n * 4, 40);
  for (let k = 0; k < n; k++) { buf.writeInt16LE(Math.max(-32768, Math.min(32767, Math.round(L[k] * 32767))), 44 + k * 4); buf.writeInt16LE(Math.max(-32768, Math.min(32767, Math.round(R[k] * 32767))), 46 + k * 4); }
  const f = `${outDir}/${String(g).padStart(2, "0")}_${str(ex.web_genre_name(g))}_${str(ex.web_piece_name(g, i))}${hybridName}${SOLO ? `_solo${SOLO}` : ""}${INTRO ? "_intro" : ""}${PLAY ? "_play" : ""}${SECTIONS ? "_sec" : ""}.wav`;
  fs.writeFileSync(f, buf); console.log(f);
}
