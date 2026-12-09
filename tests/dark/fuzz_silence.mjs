// SPDX-License-Identifier: GPL-3.0-only
// DUBPLATE: hunt for a silent engine. Random play (style and piece changes, sections, fills, keys, buttons, knob turns)
// on the real engine (the wasm), until the output goes NaN or silent, or the time runs out.
//   node tests/dark/fuzz_silence.mjs build/emu/amb.wasm [minutes=30] [seed=1] [--updraft] [--all]
//   --updraft: half the selections land on UPDRAFT
//   --all: also held keys, knob turns and page changes, which can silence on purpose (a level at 0, a mute, a held tape stop)
//   --trace S [STEP]: from S seconds on, print the peak, the PLAY lamp, the compressor and the mix probes every STEP s (0.5)
//   --pars-at S: keep every parameter at S seconds; a hit then prints the ones that changed since
//   --solo-at S MASK: from S seconds on, the tracks in MASK alone (EN_TR_*, as render_wav.mjs --solo), to find the part a fault is in
//   --hybrid: each style group (amb.h PS_*) played by a style the seed draws, set again after every action (a selection sets them all back):
//     the parts behave as other styles under the piece's sounds (render_wav.mjs --hybrid also takes their sounds)
// A silence is 6 s with every sample under 1e-5. On a hit the last actions print, newest last, and the run exits 1.
import fs from "fs";
const [, , wasmPath, minArg, seedArg, ...flags] = process.argv;
const MINUTES = +(minArg || 30), SEED = +(seedArg || 1), UPDRAFT_BIAS = flags.includes("--updraft"), ALL = flags.includes("--all");
let rng = SEED >>> 0 || 1;
const rand = () => { rng ^= rng << 13; rng >>>= 0; rng ^= rng >>> 17; rng ^= rng << 5; rng >>>= 0; return rng / 4294967296; };
const pick = (n) => Math.floor(rand() * n);

const wasm = fs.readFileSync(wasmPath); let mem;
const wasi = new Proxy({ clock_time_get: (id, p, out) => { new DataView(mem.buffer).setBigUint64(out, 0n, true); return 0; },
  fd_write: (fd, iov, n, out) => { new DataView(mem.buffer).setUint32(out, 0, true); return 0; } }, { get: (t, k) => k in t ? t[k] : () => 0 });
const { instance } = await WebAssembly.instantiate(wasm, { wasi_snapshot_preview1: wasi, env: new Proxy({}, { get: () => () => 0 }) });
const ex = instance.exports; mem = ex.memory; ex._initialize && ex._initialize();
const str = (p) => { const m = new Uint8Array(mem.buffer); let s = ""; while (m[p]) s += String.fromCharCode(m[p++]); return s; };
ex.web_master(1024); ex.web_seed(SEED); ex.web_boot();

const BLOCK = 128, SR = 44100, SILENT_BLOCKS = Math.round(6 * SR / BLOCK);
const B_PLAY = 10, PAGE_BUTTONS = [0, 2, 3, 4, 6, 8, 9];   // FX, ENV, LFO, EDIT, HOME, ARP, SEQ (plat.h)
const B_SAVE = 7, B_GLO = 5, NKEYS = 27, BLACK = [1, 3, 6, 8, 10, 13, 15, 18, 20, 22, 25];
const NG = ex.web_ngenre(), UPDRAFT = [...Array(NG).keys()].find((g) => str(ex.web_genre_name(g)) === "UPDRAFT");

let t = 0, quiet = 0, buttons = 0, keys = 0, tracePk = 0;
const playing = () => ex.web_lit_buttons() >> B_PLAY & 1;
const pars = () => Array.from({ length: ex.web_nparams() }, (_, p) => ex.web_par(p));
const traceAt = flags.indexOf("--trace"), TRACE = traceAt >= 0 ? +flags[traceAt + 1] : -1;   // --trace S [STEP]: from S seconds on, every STEP s (0.5)
const TRACE_STEP = traceAt >= 0 && +flags[traceAt + 2] > 0 ? +flags[traceAt + 2] : 0.5;
const log = [];
const note = (what) => { log.push(`${(t / SR).toFixed(1).padStart(8)} s  ${what}`); if (log.length > 40) log.shift(); };
const where = () => `${str(ex.web_genre_name(ex.web_cur_genre()))} ${str(ex.web_piece_name(ex.web_cur_genre(), ex.web_cur_piece()))}`;
const fail = (why) => {
  console.log(`seed ${SEED}: ${why} at ${(t / SR).toFixed(1)} s in ${where()}`);
  console.log(`  PLAY lit ${ex.web_lit_buttons() >> B_PLAY & 1}, drum bus ${ex.web_dbus_pk()}, bass bus ${ex.web_bbus_pk()}, ` +
    `comp ${ex.web_comp_gr()}, lim ${ex.web_lim_gr()}, cpu ${ex.web_cpu()}`);
  console.log(log.join("\n"));
  if (ex.web_probe)
    console.log(`  probes since the last read: ${["mix", "echo", "verb", "fx", "cut"].map((name, k) => `${name} ${ex.web_probe(k).toExponential(2)}`).join("  ")}`);
  if (ex.web_epar) {
    const differ = pars().map((v, p) => [p, v, ex.web_epar(p)]).filter(([, v, e]) => v !== e);
    console.log(`  engine parameters that differ from the UI's (index: UI, engine): ${differ.map(([p, v, e]) => `${p}: ${v}, ${e}`).join("; ") || "none"}`);
  }
  if (parsBefore) {
    const now = pars();
    console.log(`  parameters changed since ${PARS_AT} s (index: before -> now):`);
    now.forEach((v, p) => { if (v !== parsBefore[p]) console.log(`    ${p}: ${parsBefore[p]} -> ${v}`); });
  }
  process.exit(1);
};
const render = (secs) => {
  for (let n = Math.round(secs * SR / BLOCK); n > 0; n--) {
    ex.web_render(BLOCK);
    const L = new Float32Array(mem.buffer, ex.web_out_l(), BLOCK), R = new Float32Array(mem.buffer, ex.web_out_r(), BLOCK);
    let pk = 0;
    for (let i = 0; i < BLOCK; i++) {
      if (!Number.isFinite(L[i]) || !Number.isFinite(R[i]))
        fail(`non-finite output (L ${L[i]}, R ${R[i]})`);
      pk = Math.max(pk, Math.abs(L[i]), Math.abs(R[i]));
    }
    if (!Number.isFinite(ex.web_comp_gr()) || !Number.isFinite(ex.web_lim_gr()))
      fail(`non-finite master bus (comp ${ex.web_comp_gr()}, lim ${ex.web_lim_gr()})`);
    if (ex.web_comp_gr() > 100)                 /* the compressor pinned: the mix into the master is out of range */
      fail(`compressor at ${ex.web_comp_gr().toFixed(1)} dB`);
    quiet = pk < 1e-5 && playing() ? quiet + 1 : 0;   /* stopped is silent on purpose */
    tracePk = Math.max(tracePk, pk);
    if (TRACE >= 0 && t >= TRACE * SR && t % Math.round(SR * TRACE_STEP) < BLOCK) {
      const probes = ex.web_probe ? ["mix", "echo", "verb", "fx", "cut"].map((name, k) => `${name} ${ex.web_probe(k).toExponential(1)}`).join("  ") : "";
      console.log(`  trace ${(t / SR).toFixed(2)} s  peak ${tracePk.toExponential(2)}  PLAY lit ${ex.web_lit_buttons() >> B_PLAY & 1}  comp ${ex.web_comp_gr().toFixed(1)}  ` +
        `${probes}  ${where()}`);
      tracePk = 0;
    }
    if (quiet >= SILENT_BLOCKS)
      fail("6 s of silence");
    t += BLOCK;
  }
};
const tap = (b, label) => { ex.web_buttons(buttons | 1 << b); render(0.05); ex.web_buttons(buttons); note(label); };
let selfStops = 0;
const keepPlaying = () => {                     /* after each action the transport should run: a stop nobody asked for is noted, then PLAY again */
  render(0.1);
  if (!playing()) {
    selfStops++;
    console.log(`seed ${SEED}: stopped without a PLAY press at ${(t / SR).toFixed(1)} s in ${where()}, after: ${log[log.length - 1]}`);
    tap(B_PLAY, "PLAY (it had stopped)");
  }
};

const PS_N = 8, PS_NAME = ["top", "beat", "bass", "harm", "lead", "pluck", "pad", "mix"];   // (amb.h PS_*)
const HYBRID = flags.includes("--hybrid") ? Array.from({ length: PS_N }, () => pick(NG)) : null;
const hybridSet = () => HYBRID && HYBRID.forEach((g, k) => ex.web_part_style(k, g));
if (HYBRID)
  console.log(`seed ${SEED}: hybrid, ${HYBRID.map((g, k) => `${PS_NAME[k]} ${str(ex.web_genre_name(g))}`).join(", ")}`);

render(4);
tap(B_PLAY, "PLAY");
hybridSet();
const actions = [
  [6, () => { const g = UPDRAFT_BIAS && rand() < 0.5 ? UPDRAFT : pick(NG), i = pick(ex.web_npiece(g)); ex.web_select(g, i); note(`select ${str(ex.web_genre_name(g))} ${i + 1}`); }],
  [3, () => { const k = BLACK[pick(BLACK.length)]; ex.web_keys(1 << k); render(0.1 + rand() * 0.6); ex.web_keys(0); note(`key ${k} tap`); }],
  [2, () => { const c = pick(8); ex.web_section(c); note(`section ${c}`); }],
  [2, () => { const f = pick(9); ex.web_fill(f); note(`fill ${f}`); }],
  [2, () => tap(B_SAVE, "SAVE")],
  [1, () => { tap(B_PLAY, "PLAY (stop)"); render(0.3 + rand() * 2); if (!playing()) tap(B_PLAY, "PLAY (start)"); }],
  ...(ALL ? [
    [3, () => { const k = BLACK[pick(BLACK.length)]; keys |= 1 << k; ex.web_keys(keys); note(`key ${k} down`); }],
    [3, () => { if (keys) { const k = BLACK.filter((b) => keys >> b & 1)[0]; keys &= ~(1 << k); ex.web_keys(keys); note(`key ${k} up`); } }],
    [2, () => tap(PAGE_BUTTONS[pick(PAGE_BUTTONS.length)], "page button")],
    [4, () => { const k = pick(7), d = pick(9) - 4 || 1; ex.web_enc(k, d); note(`enc ${k} ${d > 0 ? "+" : ""}${d}`); }],
    [1, () => { buttons ^= 1 << B_GLO; ex.web_buttons(buttons); note(`GLO ${buttons >> B_GLO & 1 ? "held" : "let go"}`); }],
  ] : []),
];
const total = actions.reduce((a, [w]) => a + w, 0);
const end = MINUTES * 60 * SR;
const soloAt = flags.indexOf("--solo-at"), SOLO_AT = soloAt >= 0 ? +flags[soloAt + 1] : -1, SOLO_MASK = soloAt >= 0 ? +flags[soloAt + 2] : 0;
let soloed = false;
const parsAt = flags.indexOf("--pars-at"), PARS_AT = parsAt >= 0 ? +flags[parsAt + 1] : -1;
let parsBefore = null;
let nextReport = 10 * 60 * SR;
while (t < end) {
  render(0.25 + rand() * 4);
  if (PARS_AT >= 0 && t >= PARS_AT * SR && !parsBefore)
    parsBefore = pars();
  if (SOLO_AT >= 0 && t >= SOLO_AT * SR && !soloed) {
    ex.web_trk(0, SOLO_MASK);
    soloed = true;
    note(`solo ${SOLO_MASK}`);
  }
  let r = rand() * total;
  for (const [w, act] of actions) { r -= w; if (r < 0) { act(); break; } }
  hybridSet();
  if (!ALL)
    keepPlaying();
  if (t >= nextReport) { console.log(`seed ${SEED}: ${(t / SR / 60).toFixed(0)} min clean, now ${where()}`); nextReport += 10 * 60 * SR; }
}
console.log(`seed ${SEED}: ${MINUTES} min, no silence while playing; ${selfStops} stops without a PLAY press`);
