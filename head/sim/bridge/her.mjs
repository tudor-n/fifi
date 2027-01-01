// Her real display code (her.c) behind the page, in the place of web/mock.mjs. Same port argument; each of a phone's
// messages goes into the program, its answer goes back. on(), off() = the power, ask(s) = the test's own line to her
import http from "node:http"; import crypto from "node:crypto"; import fs from "node:fs"; import os from "node:os"; import path from "node:path"; import { execFileSync, spawn } from "node:child_process"; import { fileURLToPath } from "node:url";
const dir = path.dirname(fileURLToPath(import.meta.url)), web = path.join(dir, "../../web"), port = +process.argv[2];
const build = fs.mkdtempSync(path.join(os.tmpdir(), "fifi-bridge-"));
process.on("exit", () => { her?.kill(); fs.rmSync(build, { recursive: true, force: true }); });
execFileSync("sh", [path.join(dir, "build.sh"), build], { stdio: "inherit" });

let her = null, waiting = [], phones = 0; const links = new Set;
export function on() {
  const me = her = spawn(path.join(build, "her"), [path.join(build, "flash")], { stdio: ["pipe", "pipe", "inherit"] }); let b = Buffer.alloc(0);
  me.stdout.on("data", c => { b = Buffer.concat([b, c]); while (b.length >= 3 && b.length >= 3 + b.readUInt16LE(0)) { const n = 3 + b.readUInt16LE(0); waiting.shift()?.([b[2], b.subarray(3, n)]); b = b.subarray(n); } });
  me.on("exit", code => { if (code) console.log("FAIL her program ended:", code); if (her === me) her = null; for (const f of waiting.splice(0)) f(null); links.forEach(s => s.destroy()); });
}
const tell = (type, phone, data) => new Promise(done => {       // -> [type, bytes], null = she's off
  if (!her) { done(null); return; }
  waiting.push(done); her.stdin.write(Buffer.concat([Buffer.from([data.length & 255, data.length >> 8, type, phone]), data])); });
export const ask = async (s = "?") => JSON.parse((await tell(9, 0, Buffer.from(s)))[1]);
export const off = () => new Promise(done => { her.on("exit", done); tell(9, 0, Buffer.from("off")); });

const file = { "/": ["page.html", "text/html; charset=utf-8"], "/font": ["inter.woff2", "font/woff2"], "/font2": ["grotesk.woff", "font/woff"], "/mapdef.js": ["mapdef.js", "text/javascript"], "/theme.js": ["theme.js", "text/javascript"], "/editor.js": ["editor.js", "text/javascript"], "/themes.js": ["themes.js", "text/javascript"], "/load.js": ["load.js", "text/javascript"] };
const server = http.createServer((q, r) => { const f = file[q.url]; if (!f) { r.writeHead(404).end(); return; } r.writeHead(200, { "Content-Type": f[1] }).end(fs.readFileSync(path.join(web, f[0]))); });
server.on("upgrade", (q, s) => {
  if (!her) { s.destroy(); return; }
  const phone = 10 + phones++ % 200; let b = Buffer.alloc(0); links.add(s); s.on("close", () => links.delete(s)); s.on("error", () => { });
  s.write("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: " + crypto.createHash("sha1").update(q.headers["sec-websocket-key"] + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").digest("base64") + "\r\n\r\n");
  s.on("data", c => {
    b = Buffer.concat([b, c]);
    while (b.length > 5) {
      let n = b[1] & 127, p = 2; if (n === 126) { n = b.readUInt16BE(2); p = 4; }
      if (b.length < p + 4 + n) return;
      const op = b[0] & 15, m = b.subarray(p, p + 4), data = Buffer.from(b.subarray(p + 4, p + 4 + n).map((x, i) => x ^ m[i % 4])); b = b.subarray(p + 4 + n);
      if (op === 8) { s.end(); return; }
      tell(op, phone, data).then(a => { if (a && !s.destroyed) s.write(Buffer.concat([Buffer.from(a[1].length < 126 ? [0x80 | a[0], a[1].length] : [0x80 | a[0], 126, a[1].length >> 8, a[1].length & 255]), a[1]])); });
    }
  });
});
server.listen(port); on();
