// SPDX-License-Identifier: GPL-3.0-only
// Host render time of pieces in one engine, interleaved (every piece once a round, ROUNDS rounds) so the machine's load falls on
// all of them alike: the best round of each, as a ratio to the first piece named (the reference).
//   node tools/measure/bench_ratio.mjs WASM [seconds=30] [rounds=5] REF g:i ...      (e.g. 8:0 2:0 11:0 11:1)
import fs from "fs";
const [, , wasmPath, secArg, roundArg, ...sel] = process.argv;
const SECS = +(secArg || 30), ROUNDS = +(roundArg || 5), B_PLAY = 10;
const wasm = fs.readFileSync(wasmPath);

async function engine() {
  let mem;
  const wasi = new Proxy({ clock_time_get: (id, p, out) => { new DataView(mem.buffer).setBigUint64(out, 0n, true); return 0; },
    fd_write: (fd, iov, n, out) => { new DataView(mem.buffer).setUint32(out, 0, true); return 0; } }, { get: (t, k) => k in t ? t[k] : () => 0 });
  const { instance } = await WebAssembly.instantiate(wasm, { wasi_snapshot_preview1: wasi, env: new Proxy({}, { get: () => () => 0 }) });
  const ex = instance.exports; mem = ex.memory; ex._initialize && ex._initialize();
  return ex;
}

async function timed(s) {
  const ex = await engine(), [g, i] = s.split(":").map(Number), blocks = Math.round(SECS * 44100 / 128);
  ex.web_master(1024); ex.web_seed(1); ex.web_boot();
  for (let k = 0; k < 1378; k++) ex.web_render(128);   // four seconds of boot
  ex.web_buttons(1 << B_PLAY); ex.web_render(128); ex.web_buttons(0);
  ex.web_select(g, i);
  for (let k = 0; k < 345; k++) ex.web_render(128);    // a second to settle
  const t0 = process.hrtime.bigint();
  for (let k = 0; k < blocks; k++) ex.web_render(128);
  return Number(process.hrtime.bigint() - t0) / 1e6;
}

const best = Object.fromEntries(sel.map((s) => [s, Infinity]));
for (let r = 0; r < ROUNDS; r++)
  for (const s of sel)
    best[s] = Math.min(best[s], await timed(s));
const ref = best[sel[0]];
for (const s of sel)
  console.log(`${s.padEnd(6)} ${best[s].toFixed(0).padStart(6)} ms  ${(best[s] / ref).toFixed(2)} x ${sel[0]}`);
