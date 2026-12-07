// SPDX-License-Identifier: GPL-3.0-only
// DUBPLATE: audio demos from the real engine (the wasm): one WAV per genre (piece 1), or the pieces you name.
//   node tests/dark/render_wav.mjs build/emu/amb.wasm outdir [seconds=30] [--solo=TRACKS] [--sections] [--intro] [--play] [--root N] [g:i ...]
//   --solo: a bit mask of the tracks heard alone (EN_TR_*: 1 kick, 2 hats, 4 snare, 8 perc, 16 drone, 32 acid, 64 pad, 128 pluck)
//   --sections: a breakdown a quarter of the way in, a build at 60 % (its drop four bars on), as a player would
//   --intro: the piece starts on its intro part and goes to A a fifth of the way in (with --sections, the breakdown comes at 40 %)
//   --play: each piece chosen stopped and started by PLAY, from the top (a style's opening plays)
//   --root N: every random stream from root N (64 bits); without it each stream starts at its constant
import fs from "fs";
const [, , wasmPath, outDir, secArg, ...rest] = process.argv;
const soloArg = rest.find((a) => a.startsWith("--solo="));
const SECTIONS = rest.includes("--sections"), INTRO = rest.includes("--intro"), PLAY = rest.includes("--play");
const rootAt = rest.indexOf("--root"), ROOT = rootAt >= 0 ? BigInt.asUintN(64, BigInt(rest[rootAt + 1])) : 0n;
const sel = rest.filter((a, k) => a !== soloArg && a !== "--sections" && a !== "--intro" && a !== "--play" && (rootAt < 0 || (k !== rootAt && k !== rootAt + 1)));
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
const list = sel.length ? sel.map((s) => s.split(":").map(Number)) : Array.from({ length: ex.web_ngenre() }, (_, g) => [g, 0]);
for (const [g, i] of list) {
  const press = () => { ex.web_buttons(1 << B_PLAY); run(0.1); ex.web_buttons(0); run(0.1); };
  if (PLAY)
    press();
  ex.web_select(g, i);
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
  const f = `${outDir}/${String(g).padStart(2, "0")}_${str(ex.web_genre_name(g))}_${str(ex.web_piece_name(g, i))}${SOLO ? `_solo${SOLO}` : ""}${INTRO ? "_intro" : ""}${PLAY ? "_play" : ""}${SECTIONS ? "_sec" : ""}.wav`;
  fs.writeFileSync(f, buf); console.log(f);
}
