// SPDX-License-Identifier: GPL-3.0-only
// DUBPLATE: audition the fills: each style's home piece, the whole mix, a fill asked for every other bar. One WAV a style.
//   node tests/dark/render_fills.mjs build/emu/amb.wasm outdir [bars=24] [kind=0] [g ...]
//   kind: 0 the style's pick, 1 RUSH, 2 DRAG, 3 STUMBLE, 4 DROPOUT, 5 SPLIT
import fs from "fs";
const [, , wasmPath, outDir, barsArg, kindArg, ...gArgs] = process.argv;
const BARS = +(barsArg || 24), KIND = +(kindArg || 0);
const styles = gArgs.length ? gArgs.map(Number) : [0, 1, 2, 3, 4, 5, 7];
const wasm = fs.readFileSync(wasmPath); let mem;
const wasi = new Proxy({ clock_time_get: (id, p, out) => { new DataView(mem.buffer).setBigUint64(out, 0n, true); return 0; },
  fd_write: (fd, iov, n, out) => { new DataView(mem.buffer).setUint32(out, 0, true); return 0; } }, { get: (t, k) => k in t ? t[k] : () => 0 });
const { instance } = await WebAssembly.instantiate(wasm, { wasi_snapshot_preview1: wasi, env: new Proxy({}, { get: () => () => 0 }) });
const ex = instance.exports; mem = ex.memory; ex._initialize && ex._initialize();
const str = (p) => { const m = new Uint8Array(mem.buffer); let s = ""; while (m[p]) s += String.fromCharCode(m[p++]); return s; };
const run = (s) => { const n = Math.round(s * 44100 / 128), L = new Float32Array(n * 128), R = new Float32Array(n * 128);
  for (let k = 0; k < n; k++) { ex.web_render(128); L.set(new Float32Array(mem.buffer, ex.web_out_l(), 128), k * 128); R.set(new Float32Array(mem.buffer, ex.web_out_r(), 128), k * 128); } return [L, R]; };
const wav = (f, L, R) => { const n = L.length, buf = Buffer.alloc(44 + n * 4);
  buf.write("RIFF", 0); buf.writeUInt32LE(36 + n * 4, 4); buf.write("WAVEfmt ", 8); buf.writeUInt32LE(16, 16); buf.writeUInt16LE(1, 20); buf.writeUInt16LE(2, 22);
  buf.writeUInt32LE(44100, 24); buf.writeUInt32LE(44100 * 4, 28); buf.writeUInt16LE(4, 32); buf.writeUInt16LE(16, 34); buf.write("data", 36); buf.writeUInt32LE(n * 4, 40);
  for (let k = 0; k < n; k++) { buf.writeInt16LE(Math.max(-32768, Math.min(32767, Math.round(L[k] * 32767))), 44 + k * 4); buf.writeInt16LE(Math.max(-32768, Math.min(32767, Math.round(R[k] * 32767))), 46 + k * 4); }
  fs.writeFileSync(f, buf); };
const cat = (parts) => { const n = parts.reduce((a, p) => a + p.length, 0), o = new Float32Array(n); let at = 0; for (const p of parts) { o.set(p, at); at += p.length; } return o; };
const B_PLAY = 10;                                       // (plat.h) power-up waits stopped: press PLAY
const P_TEMPO = 5;                                       // (amb.h) the piece's tempo
ex.web_master(1024); ex.web_seed(1); ex.web_boot(); run(4);
ex.web_buttons(1 << B_PLAY); run(0.1); ex.web_buttons(0); run(0.5);
fs.mkdirSync(outDir, { recursive: true });
for (const g of styles) {
  ex.web_select(g, 0);
  if (process.env.SOLO) ex.web_trk(0, +process.env.SOLO);   // SOLO=4: the snare and clap alone (EN_TR_*), for measuring
  run(1);
  const bar = 4 * 60 / ex.web_par(P_TEMPO), Ls = [], Rs = [];
  for (let b = 0; b < BARS; b++) {
    if (b % 2 === 0) ex.web_fill(KIND);                // the fill lands on the next bar line: every other bar is a fill
    const [L, R] = run(bar); Ls.push(L); Rs.push(R);
  }
  const f = `${outDir}/fills_${String(g).padStart(2, "0")}_${str(ex.web_genre_name(g))}.wav`;
  wav(f, cat(Ls), cat(Rs)); console.log(f, ex.web_par(P_TEMPO));
}
