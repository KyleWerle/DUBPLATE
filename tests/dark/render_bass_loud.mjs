// SPDX-License-Identifier: GPL-3.0-only
// DUBPLATE: every bass sound alone at one level, held and as the style's riff, in one piece (the same key and tempo),
// for DRONE_LOUD (tools/measure/bass_loud.py measures them).
//   node tests/dark/render_bass_loud.mjs build/emu/amb.wasm outdir g:i [seconds=8] [P_BL_MODE=149] [P_BASS=2]
// Each sound is made home (web_bass_home), so it plays at its own loudness, not the piece's sound's.
import fs from "fs";
const [, , wasmPath, outDir, selArg, secArg, modeArg, bassArg] = process.argv;
const [g, i] = selArg.split(":").map(Number), SECS = +(secArg || 8);
const P_BL_MODE = +(modeArg || 149), P_BASS = +(bassArg || 2), LEVEL = +(process.env.LEVEL || 35);   // low: the master compressor stays out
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
const par = ex.web_snd_par(1);
for (const [how, mode] of [["held", 0], ["riff", 6]])
  for (let v = 0; v < 30; v++) {
    ex.web_select(g, i);
    ex.web_trk(0, 16);
    ex.web_set(P_BL_MODE, mode);
    ex.web_set(P_BASS, LEVEL);
    ex.web_set(par, v);
    ex.web_bass_home();
    run(2);
    const [L, R] = run(SECS), name = str(ex.web_snd_name(1, v)).replace(/[^A-Za-z0-9]+/g, "_");
    const f = `${outDir}/${how}_${String(v).padStart(2, "0")}_${name}.wav`;
    wav(f, L, R); console.log(f);
  }
