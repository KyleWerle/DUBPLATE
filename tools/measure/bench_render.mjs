// SPDX-License-Identifier: GPL-3.0-only
// Host render time of two engines (tools/measure/bench_render.sh builds them): each piece played with the full mix, the best of RUNS.
//   node tools/measure/bench_render.mjs [seconds=60] [runs=3] [g:i ...=2:0]
import fs from "fs";
const [, , secArg, runArg, ...pieces] = process.argv;
const SECS = +(secArg || 60), RUNS = +(runArg || 3), SEL = pieces.length ? pieces : ["2:0"];
const B_PLAY = 10;                                       // (plat.h) power-up waits stopped: press PLAY

async function engine(path) {
  let mem;
  const wasi = new Proxy({ clock_time_get: (id, p, out) => { new DataView(mem.buffer).setBigUint64(out, 0n, true); return 0; },
    fd_write: (fd, iov, n, out) => { new DataView(mem.buffer).setUint32(out, 0, true); return 0; } }, { get: (t, k) => k in t ? t[k] : () => 0 });
  const { instance } = await WebAssembly.instantiate(fs.readFileSync(path), { wasi_snapshot_preview1: wasi, env: new Proxy({}, { get: () => () => 0 }) });
  const ex = instance.exports; mem = ex.memory; ex._initialize && ex._initialize();
  return ex;
}

function timed(ex, sel) {
  const [g, i] = sel.split(":").map(Number), blocks = Math.round(SECS * 44100 / 128);
  ex.web_master(1024); ex.web_seed(1); ex.web_boot();
  for (let k = 0; k < 1378; k++) ex.web_render(128);   // four seconds of boot
  ex.web_buttons(1 << B_PLAY); ex.web_render(128); ex.web_buttons(0);
  ex.web_select(g, i);
  for (let k = 0; k < 345; k++) ex.web_render(128);    // a second to settle
  const t0 = process.hrtime.bigint();
  for (let k = 0; k < blocks; k++) ex.web_render(128);
  return Number(process.hrtime.bigint() - t0) / 1e6;
}

for (const sel of SEL) {
  const best = {};
  for (const v of ["old", "new"]) {
    best[v] = Infinity;
    for (let r = 0; r < RUNS; r++) best[v] = Math.min(best[v], timed(await engine(`build/bench/${v}.wasm`), sel));
  }
  const pct = 100 * (best.new / best.old - 1);
  console.log(`${sel}  old ${best.old.toFixed(0)} ms  new ${best.new.toFixed(0)} ms  ${pct >= 0 ? "+" : ""}${pct.toFixed(1)} %`);
}
