// SPDX-License-Identifier: GPL-3.0-only
// Screenshots of the boot card (the needle drop) across its time, in each style named:
//   node tests/dark/shot_boot.mjs build/emu/amb.wasm outdir g:i [g:i ...]
// Writes outdir/<g>_<i>_<ms>.ppm at each of TIMES ms into the card (3200 ms long; loaded at 2400).
import fs from "fs";
const [, , wasmPath, outDir, ...sels] = process.argv;
const TIMES = [300, 800, 1300, 1800, 2450, 3150];
const wasm = fs.readFileSync(wasmPath);
fs.mkdirSync(outDir, { recursive: true });
for (const sel of sels.length ? sels : ["0:0"]) {
  const [g, i] = sel.split(":").map(Number);
  let mem;
  const wasi = new Proxy({ clock_time_get: (id, p, out) => { new DataView(mem.buffer).setBigUint64(out, 0n, true); return 0; },
    fd_write: (fd, iov, n, out) => { new DataView(mem.buffer).setUint32(out, 0, true); return 0; } }, { get: (t, k) => k in t ? t[k] : () => 0 });
  const { instance } = await WebAssembly.instantiate(wasm, { wasi_snapshot_preview1: wasi, env: new Proxy({}, { get: () => () => 0 }) });
  const ex = instance.exports; mem = ex.memory; ex._initialize && ex._initialize();
  const run = (ms) => { for (let n = Math.round(ms * 44.1 / 128); n > 0; n--) ex.web_render(128); };
  const save = (name) => {
    const fb = new Uint16Array(mem.buffer, ex.web_fb(), 240 * 240), px = Buffer.alloc(240 * 240 * 3);
    for (let k = 0; k < fb.length; k++) {
      const v = ((fb[k] & 0xff) << 8) | (fb[k] >> 8);    // the panel's byte order back to RGB565
      px[k * 3] = (v >> 11) << 3; px[k * 3 + 1] = ((v >> 5) & 63) << 2; px[k * 3 + 2] = (v & 31) << 3;
    }
    fs.writeFileSync(`${outDir}/${name}.ppm`, Buffer.concat([Buffer.from("P6\n240 240\n255\n"), px]));
  };
  ex.web_seed(1); ex.web_boot();
  ex.web_select(g, i);                                   // the card shows the piece that loads
  let at = 0;
  for (const ms of TIMES) {
    run(ms - at); at = ms;
    save(`${g}_${i}_${String(ms).padStart(4, "0")}`);
  }
}
