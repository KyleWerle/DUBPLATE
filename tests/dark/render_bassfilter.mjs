// SPDX-License-Identifier: GPL-3.0-only
// DUBPLATE: the bass filter's types side by side: each piece named, rendered with each type (LP 24, LP 48, Ladder), the bass alone and
// the whole mix. Each piece starts from the same seed, so only the filter differs. For listening and for measuring.
//   node tests/dark/render_bassfilter.mjs build/emu/amb.wasm outdir [seconds=16] g:i ...
// Writes outdir/<piece>_<type>_bass.wav and outdir/<piece>_<type>_mix.wav.
import fs from "fs";
const [, , wasmPath, outDir, secArg, ...sel] = process.argv;
const SECS = +(secArg || 16), TYPES = [[1, "LP24"], [2, "LP48"], [3, "Ladder"]], SOLO_BASS = 16, B_PLAY = 10;
const wasm = fs.readFileSync(wasmPath);

async function engine() {
  let mem;
  const wasi = new Proxy({ clock_time_get: (id, p, out) => { new DataView(mem.buffer).setBigUint64(out, 0n, true); return 0; },
    fd_write: (fd, iov, n, out) => { new DataView(mem.buffer).setUint32(out, 0, true); return 0; } }, { get: (t, k) => k in t ? t[k] : () => 0 });
  const { instance } = await WebAssembly.instantiate(wasm, { wasi_snapshot_preview1: wasi, env: new Proxy({}, { get: () => () => 0 }) });
  const ex = instance.exports; mem = ex.memory; ex._initialize && ex._initialize();
  return { ex, mem };
}

function wav(file, L, R) {
  const n = L.length, buf = Buffer.alloc(44 + n * 4);
  buf.write("RIFF", 0); buf.writeUInt32LE(36 + n * 4, 4); buf.write("WAVEfmt ", 8); buf.writeUInt32LE(16, 16); buf.writeUInt16LE(1, 20);
  buf.writeUInt16LE(2, 22); buf.writeUInt32LE(44100, 24); buf.writeUInt32LE(44100 * 4, 28); buf.writeUInt16LE(4, 32); buf.writeUInt16LE(16, 34);
  buf.write("data", 36); buf.writeUInt32LE(n * 4, 40);
  for (let k = 0; k < n; k++) {
    buf.writeInt16LE(Math.max(-32768, Math.min(32767, Math.round(L[k] * 32767))), 44 + k * 4);
    buf.writeInt16LE(Math.max(-32768, Math.min(32767, Math.round(R[k] * 32767))), 46 + k * 4);
  }
  fs.writeFileSync(file, buf);
}

async function render(g, i, type, solo) {
  const { ex, mem } = await engine();
  const str = (p) => { const m = new Uint8Array(mem.buffer); let s = ""; while (m[p]) s += String.fromCharCode(m[p++]); return s; };
  const run = (s) => {
    const n = Math.round(s * 44100 / 128), L = new Float32Array(n * 128), R = new Float32Array(n * 128);
    for (let k = 0; k < n; k++) {
      ex.web_render(128);
      L.set(new Float32Array(mem.buffer, ex.web_out_l(), 128), k * 128);
      R.set(new Float32Array(mem.buffer, ex.web_out_r(), 128), k * 128);
    }
    return [L, R];
  };
  ex.web_master(1024); ex.web_seed(1); ex.web_boot(); run(4);
  ex.web_buttons(1 << B_PLAY); run(0.1); ex.web_buttons(0); run(0.5);
  ex.web_select(g, i);
  ex.web_bass_filter(type);
  if (solo) ex.web_trk(0, SOLO_BASS);
  run(1);
  const name = `${String(g).padStart(2, "0")}_${str(ex.web_genre_name(g))}_${str(ex.web_piece_name(g, i))}`;
  return [name, run(SECS)];
}

fs.mkdirSync(outDir, { recursive: true });
for (const s of sel) {
  const [g, i] = s.split(":").map(Number);
  for (const [type, tname] of TYPES)
    for (const solo of [true, false]) {
      const [name, [L, R]] = await render(g, i, type, solo);
      wav(`${outDir}/${name}_${tname}_${solo ? "bass" : "mix"}.wav`, L, R);
    }
}
