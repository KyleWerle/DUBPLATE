// The manual's screens, HEAVY H01 playing, as shot_tour.mjs frames them: build/docshots/*.ppm (just docshots)
//   node tests/dark/shot_docs.mjs build/emu/amb.wasm outdir
import fs from "fs";
const [, , wasmPath, outDir] = process.argv;
const wasm = fs.readFileSync(wasmPath); let mem;
const wasi = new Proxy({ clock_time_get: (id, p, out) => { new DataView(mem.buffer).setBigUint64(out, 0n, true); return 0; },
  fd_write: (fd, iov, n, out) => { new DataView(mem.buffer).setUint32(out, 0, true); return 0; } }, { get: (t, k) => k in t ? t[k] : () => 0 });
const { instance } = await WebAssembly.instantiate(wasm, { wasi_snapshot_preview1: wasi, env: new Proxy({}, { get: () => () => 0 }) });
const ex = instance.exports; mem = ex.memory; ex._initialize && ex._initialize();
const run = (ms) => { for (let n = Math.round(ms * 44.1 / 128); n > 0; n--) ex.web_render(128); };
const B = { FX: 0, SEL: 1, ENV: 2, LFO: 3, EDIT: 4, GLO: 5, HOME: 6, SAVE: 7, ARP: 8, SEQ: 9, PLAY: 10, REC: 11 };
const EN_SELECT = 0, EN_PRESET = 2, EN_K1 = 3, EN_K3 = 5, EN_K4 = 6;
const KEY_FLIP = 25;
const WHITE = [0, 2, 4, 5, 7, 9, 11, 12, 14, 16, 17, 19, 21, 23, 24, 26];   // F3 G3 A3 B3 C4 ... G5 (chromatic from F3)
const press = (b) => { ex.web_buttons(1 << b); run(80); ex.web_buttons(0); run(600); };
const tap = (b) => { ex.web_buttons(1 << b); run(60); ex.web_buttons(0); };
const key = (k, ms = 90) => { ex.web_keys(1 << k); run(ms); ex.web_keys(0); };
const save = (name) => {
  const fb = new Uint16Array(mem.buffer, ex.web_fb(), 240 * 240), px = Buffer.alloc(240 * 240 * 3);
  for (let k = 0; k < fb.length; k++) {
    const v = ((fb[k] & 0xff) << 8) | (fb[k] >> 8);
    px[k * 3] = (v >> 11) << 3; px[k * 3 + 1] = ((v >> 5) & 63) << 2; px[k * 3 + 2] = (v & 31) << 3;
  }
  fs.writeFileSync(`${outDir}/${name}.ppm`, Buffer.concat([Buffer.from("P6\n240 240\n255\n"), px]));
};
const phrase = (keys, gap) => { for (const k of keys) { key(WHITE[k]); run(gap); } };
fs.mkdirSync(outDir, { recursive: true });
ex.web_seed(1); ex.web_boot();
run(4000);
ex.web_select(0, 0); run(1800);
press(B.PLAY); run(2500);
save("play");
run(1700); ex.web_enc(EN_PRESET, 1); run(300); save("cue");   // the cue, a bar on: CUEING, LOCKED, MIX IN n, then the mix's waves
run(2300); save("cue-locked");
run(1000); save("mix-in");
run(12000); save("mixing");
press(B.HOME); run(900); save("perform-mixing");      // PERFORM in the mix: the incoming line under the route
press(B.HOME); run(900);
run(30000);                                             // H02 landed: mixed back into H01, so the shots after are H01's
ex.web_enc(EN_PRESET, -1); run(45000);
ex.web_enc(EN_K4, 1); run(300); save("style");
ex.web_enc(EN_K4, -1); run(3000);
const hold = (b, ms, name) => { ex.web_buttons(1 << b); run(ms); save(name); ex.web_buttons(0); run(400); };
hold(B.SAVE, 700, "savemap");
run(1500);
key(KEY_FLIP, 60); for (let f = 0; f < 6; f++) { run(400); save("flip_" + f); }
run(3000);
// a take on the pluck (KEYS on Play): the count-in, then notes over two bars
tap(B.REC); run(400); save("rec-countin");
run(1700);
phrase([0, 2, 4, 7, 4, 9, 7, 4, 2, 4, 7, 11], 214);
save("rec");
ex.web_enc(EN_K3, 4); run(400);                        // KEYS to DRUMS: the take follows
phrase([0, 1, 0, 1, 0, 0, 1, 3, 0, 1, 0, 1], 190);
run(200); save("rec-drums");
press(B.EDIT);                                          // the lead's page: the take folds to a band, the keys play the lead
phrase([7, 9, 11, 9], 300);
save("rec-band");
press(B.HOME); run(900);
tap(B.REC); run(2500);                                  // stopped: the parts row marks what is recorded
save("play-recorded");
hold(B.HOME, 1000, "settings_held"); run(300); save("settings");
ex.web_enc(EN_SELECT, -1); run(300);                    // the dial back a page: AUTO DJ, Pieces on MID
ex.web_enc(EN_K1, 2); run(300); save("autodj");
ex.web_enc(EN_K1, -2); run(300);
ex.web_enc(EN_SELECT, 1); run(300);
press(B.HOME); run(900); save("after_settings");
press(B.HOME); run(900); save("perform");               // PERFORM, the auto-DJ's panel (HOME once from Play)
