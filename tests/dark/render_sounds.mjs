// SPDX-License-Identifier: GPL-3.0-only
// DUBPLATE: audition every sound of one part, alone, in one piece: one WAV a sound, for measuring and for listening.
//   node tests/dark/render_sounds.mjs build/emu/amb.wasm outdir PART g:i [seconds=10] [first-last]
//   PART: pad, bass, acid, pluck, kick, snare, hat, perc.  The pluck's sounds past the 60 built in are the player's own slots.
import fs from "fs";
const [, , wasmPath, outDir, partArg, selArg, secArg, rangeArg] = process.argv;
const PARTS = ["pad", "bass", "acid", "pluck", "kick", "snare", "hat", "perc"];
const SOLO = [64, 16, 32, 128, 1, 4, 2, 8];               // EN_TR_* of each part
const COUNT = [30, 30, 37, 60, 22, 22, 22, 22];
const part = PARTS.indexOf(partArg);
if (part < 0 || !selArg) {
  console.error("usage: render_sounds.mjs wasm outdir pad|bass|acid|pluck|kick|snare|hat|perc g:i [seconds] [first-last]");
  process.exit(1);
}
const [g, i] = selArg.split(":").map(Number), SECS = +(secArg || 10);
const [first, last] = rangeArg ? rangeArg.split("-").map(Number) : [0, COUNT[part] - 1];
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
const B_PLAY = 10;                                       // (plat.h) power-up waits stopped: press PLAY
ex.web_master(1024); ex.web_seed(1); ex.web_boot(); run(4);
ex.web_buttons(1 << B_PLAY); run(0.1); ex.web_buttons(0); run(0.5);
fs.mkdirSync(outDir, { recursive: true });
const par = ex.web_snd_par(part);
for (let v = first; v <= last; v++) {
  ex.web_select(g, i);
  ex.web_trk(0, SOLO[part]);
  ex.web_set(par, v);
  if (part === 1)
    ex.web_bass_home();                                  // (the bass at its own loudness, not the piece's sound's)
  run(1);
  const [L, R] = run(SECS), name = str(ex.web_snd_name(part, v)).replace(/[^A-Za-z0-9]+/g, "_");
  const f = `${outDir}/${partArg}_${String(v).padStart(2, "0")}_${name}.wav`;
  wav(f, L, R); console.log(f);
}
