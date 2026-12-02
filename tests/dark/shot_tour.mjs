// SPDX-License-Identifier: GPL-3.0-only
// Screenshots of the real UI's main screens, for comparing looks (a font set, a theme):
//   node tests/dark/shot_tour.mjs build/emu/amb.wasm outdir g:i
// Writes outdir/<screen>.ppm: boot_spin, boot_ready (the boot card), picker (the style's card, stopped), play, label (the next piece's white label), savemap, mix, flip_turn, flip, queued, picker_next, perform, env, lfo, seq, glo, fx, turn.
import fs from "fs";
const [, , wasmPath, outDir, sel] = process.argv;
const [g, i] = sel.split(":").map(Number);
const wasm = fs.readFileSync(wasmPath); let mem;
const wasi = new Proxy({ clock_time_get: (id, p, out) => { new DataView(mem.buffer).setBigUint64(out, 0n, true); return 0; },
  fd_write: (fd, iov, n, out) => { new DataView(mem.buffer).setUint32(out, 0, true); return 0; } }, { get: (t, k) => k in t ? t[k] : () => 0 });
const { instance } = await WebAssembly.instantiate(wasm, { wasi_snapshot_preview1: wasi, env: new Proxy({}, { get: () => () => 0 }) });
const ex = instance.exports; mem = ex.memory; ex._initialize && ex._initialize();
const run = (ms) => { for (let n = Math.round(ms * 44.1 / 128); n > 0; n--) ex.web_render(128); };
const B = { FX: 0, ENV: 2, LFO: 3, GLO: 5, HOME: 6, SAVE: 7, SEQ: 9, PLAY: 10 };   // (plat.h)
const KEY_FLIP = 25;                                     // F#5
const EN_K1 = 3, EN_K4 = 6;
const press = (b) => { ex.web_buttons(1 << b); run(80); ex.web_buttons(0); run(600); };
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
run(1000); save("boot_spin");                             // the boot card: coming up to speed, then ready
run(1700); save("boot_ready");
run(1300);
ex.web_select(g, i);
run(300);
save("picker");
run(1500);
press(B.PLAY);
run(2500);
save("play");
ex.web_select(g, i + 1); run(700);                       // the next piece: its white label, held
save("label");
ex.web_select(g, i); run(3000);
const hold = (b, name) => { ex.web_buttons(1 << b); run(700); save(name); ex.web_buttons(0); run(400); };
hold(B.SAVE, "savemap");
hold(B.GLO, "mix");
ex.web_keys(1 << KEY_FLIP); run(60); ex.web_keys(0); run(100);
save("flip_turn");                                       // FLIP: the record turning over, then its list
run(800); save("flip");
run(2500);
ex.web_buttons(1 << B.SAVE); run(60); ex.web_buttons(0); run(150);   // SAVE tapped: the next section queued, its frame closing
save("queued");
run(3000);
ex.web_enc(EN_K4, 1); run(200);                          // STYLE turned while playing: the picker, the style coming next bar
save("picker_next");
run(4000);
press(B.HOME);
run(900);                                               // (HOME waits to tell one press from two)
save("perform");
press(B.HOME);
for (const [name, b] of [["env", B.ENV], ["lfo", B.LFO], ["seq", B.SEQ], ["glo", B.GLO], ["fx", B.FX]]) {
  press(b);
  save(name);
}
press(B.FX);
press(B.HOME);
press(B.HOME);
ex.web_enc(EN_K1, 3);
run(150);
save("turn");
