// SPDX-License-Identifier: GPL-3.0-only
// The browser's update path (web/fm1ota.js) against a fake FM-1 over a fake WebMIDI, and the package check
// (web/fm1pkg.js packageProblem). A resumed install must wait for the restart and check the identity, as a full
// install does.   node tests/web_ota_test.mjs
import { Updater, WAIT, pack7, unpack7 } from "../web/fm1ota.js";
import { packageProblem, sha256Hex } from "../web/fm1pkg.js";

Object.assign(WAIT, { upgrade: 5, loader: 5, findLoader: 500, reboot: 5, back: 300, poll: 10 });
const PRODUCT = "FM-1_38000000";
const OTA_ID = "ota-fm1_1";
const UPGRADE = [0xF0, 0x22, 0x24, 0x35, 0x7F, 0xF7];
const HS_QUERY = [0xF0, 0x00, 0x32, 0x45, 0x00, 0x00, 0x00, 0x40, 0x7F, 0xF7];
const same = (a, b) => a.length === b.length && a.every((x, i) => x === b[i]);
let bad = 0;
const check = (name, ok) => { console.log((ok ? "  ok   " : "  FAIL ") + name); if (!ok) bad++; };

function identity(text) {
  const d = [0x00, 0x59, 0x11, 0, 0, 0, ...[...text.padEnd(27, "\0")].map((c) => c.charCodeAt(0)), 0];
  return [0xF0, ...pack7(d), 0xF7];
}
function request(addr, len) {
  const u = [0x00, 0x59, 0x30, 0, 0, 0, 0, addr & 0xFF, (addr >>> 8) & 0xFF, (addr >>> 16) & 0xFF, addr >>> 24, len & 0xFF, len >> 8, 0];
  u.push(~u.slice(6).reduce((s, b) => s + b, 0) & 0xFF);
  return [0xF0, ...pack7(u), 0xF7];
}

// state: app (names itself as app), ota (the loader), gone (restarting or unplugged: the ports are disconnected).
// back: the identity after the loader's write (null: never comes back). loseAt: the loader's write stops after that many reads.
class FakeFM1 {
  constructor({ state = "ota", app = "FM-1_1500", back = PRODUCT, loseAt = -1, image }) {
    Object.assign(this, { state, app, back, loseAt, image, reads: 0, wrong: 0, restarts: 0 });
    const dev = this;
    this.input = { name: "FM-1", get state() { return dev.state === "gone" ? "disconnected" : "connected"; }, open: async () => {}, onmidimessage: null };
    this.output = {
      name: "FM-1", get state() { return dev.input.state; }, open: async () => {},
      send(bytes) { if (dev.state === "gone") throw new Error("disconnected"); dev.receive(Array.from(bytes)); },
    };
    this.access = { inputs: new Map([["i", this.input]]), outputs: new Map([["o", this.output]]) };
  }
  reply(bytes) { setTimeout(() => this.input.onmidimessage && this.input.onmidimessage({ data: Uint8Array.from(bytes) }), 0); }
  restart(next) { this.state = "gone"; this.restarts++; if (next) setTimeout(() => { Object.assign(this, next); }, 20); }
  receive(b) {
    if (same(b, HS_QUERY)) return this.reply(identity(this.state === "ota" ? OTA_ID : this.app));
    if (same(b, UPGRADE)) { this.finish = this.state === "ota" ? 0xF0000000 : 0xE0000000; this.next = 0; return this.reply(request(0, 16)); }
    const u = unpack7(b.slice(1, -1));
    const addr = (u[7] | (u[8] << 8) | (u[9] << 16) | (u[10] << 24)) >>> 0;
    if (addr === this.finish) {
      return this.state === "ota" ? this.restart(this.back && { state: "app", app: this.back }) : this.restart({ state: "ota" });
    }
    this.reads++;
    if (!same(u.slice(14, 14 + 16), Array.from(this.image.subarray(addr, addr + 16)))) this.wrong++;
    if (this.state === "ota" && this.reads === this.loseAt) return this.restart(null);
    this.next += 16;
    this.reply(this.next < 64 ? request(this.next, 16) : request(this.finish, 0));
  }
}

const image = Uint8Array.from({ length: 256 }, (_, i) => (i * 7 + 3) & 0xFF);
const steps = [];
const step = (k) => steps.push(k);
const caught = async (p) => { try { await p; return null; } catch (e) { return e; } };

let dev = new FakeFM1({ image });
let got = await new Updater(dev.access).resume(image, PRODUCT, step);
check("resume: waits for the restart and returns the identity", got === PRODUCT && steps.includes("reboot") && steps.at(-1) === "done");
check("resume: the loader read the image", dev.reads === 4 && dev.wrong === 0);

dev = new FakeFM1({ image, back: "FM-1_1500" });
let e = await caught(new Updater(dev.access).resume(image, PRODUCT, step));
check("resume: another identity after the restart -> mismatch", e && e.code === "mismatch" && e.detail === "FM-1_1500");

dev = new FakeFM1({ image, back: null });
e = await caught(new Updater(dev.access).resume(image, PRODUCT, step));
check("resume: no device after the restart -> noreturn", e && e.code === "noreturn");

dev = new FakeFM1({ image, loseAt: 2 });
got = await new Updater(dev.access).resume(image, PRODUCT, step);
check("resume: the loader lost in the write -> null, no restart wait", got === null && dev.restarts === 1);

dev = new FakeFM1({ image, state: "app" });
check("resume: no loader -> null", (await new Updater(dev.access).resume(image, PRODUCT, step)) === null);

dev = new FakeFM1({ image, state: "app" });
got = await new Updater(dev.access).install(image, PRODUCT, step);
check("install: app -> loader -> restart, returns the identity", got === PRODUCT && dev.restarts === 2 && dev.wrong === 0);

const pkg = Uint8Array.from({ length: 2000 }, (_, i) => (i * 13) & 0xFF);
for (let i = 0; i < 20; i++) pkg[i * 0x30 + 0x2F] = 0x7D;                 // no identity markers: product ""
const meta = { size: pkg.length, sha256: await sha256Hex(pkg), product: "" };
check("package: the release's bytes -> no problem", (await packageProblem(pkg, meta)) === "");
const torn = pkg.slice(0, 1999);
check("package: short -> the size", /size 1999/.test(await packageProblem(torn, meta)));
const flipped = pkg.slice(); flipped[1500] ^= 1;
check("package: a byte changed -> the SHA-256", /SHA-256/.test(await packageProblem(flipped, meta)));

console.log(bad ? `OTA TESTS FAILED (${bad})` : "ota tests passed");
process.exit(bad ? 1 : 0);
