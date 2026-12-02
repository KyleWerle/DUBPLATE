// SPDX-License-Identifier: GPL-3.0-only
// Screenshots of the real UI (the wasm): a piece selected, stopped first, then playing, the screen saved as PPM.
//   node tests/dark/shot_screen.mjs build/emu/amb.wasm outdir g:i [shots=16] [every_ms=107] [stopped_ms=1500]
// Writes outdir/stopped.ppm, then outdir/play_00.ppm ... one every every_ms after PLAY.
import fs from "fs";
const [, , wasmPath, outDir, sel, shotsArg, everyArg, stoppedArg] = process.argv;
const [g, i] = sel.split(":").map(Number);
const SHOTS = +(shotsArg || 16), EVERY = +(everyArg || 107), STOPPED = +(stoppedArg || 1500);
const wasm = fs.readFileSync(wasmPath); let mem;
const wasi = new Proxy({ clock_time_get: (id, p, out) => { new DataView(mem.buffer).setBigUint64(out, 0n, true); return 0; },
  fd_write: (fd, iov, n, out) => { new DataView(mem.buffer).setUint32(out, 0, true); return 0; } }, { get: (t, k) => k in t ? t[k] : () => 0 });
const { instance } = await WebAssembly.instantiate(wasm, { wasi_snapshot_preview1: wasi, env: new Proxy({}, { get: () => () => 0 }) });
const ex = instance.exports; mem = ex.memory; ex._initialize && ex._initialize();
const run = (ms) => { for (let n = Math.round(ms * 44.1 / 128); n > 0; n--) ex.web_render(128); };
const B_PLAY = 10;                                       // (plat.h)
const save = (name) => {
  const fb = new Uint16Array(mem.buffer, ex.web_fb(), 240 * 240), px = Buffer.alloc(240 * 240 * 3);
  for (let k = 0; k < fb.length; k++) {
    const v = ((fb[k] & 0xff) << 8) | (fb[k] >> 8);      // the panel's byte order back to RGB565
    px[k * 3] = (v >> 11) << 3; px[k * 3 + 1] = ((v >> 5) & 63) << 2; px[k * 3 + 2] = (v & 31) << 3;
  }
  fs.writeFileSync(`${outDir}/${name}.ppm`, Buffer.concat([Buffer.from("P6\n240 240\n255\n"), px]));
};
fs.mkdirSync(outDir, { recursive: true });
ex.web_seed(1); ex.web_boot();
run(4000);
ex.web_select(g, i);
run(STOPPED);
save("stopped");
ex.web_buttons(1 << B_PLAY); run(100); ex.web_buttons(0);
for (let s = 0; s < SHOTS; s++) {
  run(EVERY);
  save(`play_${String(s).padStart(2, "0")}`);
}
