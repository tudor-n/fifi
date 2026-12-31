// A pretend fifi for trying the phone page on the PC:  web/mock.mjs [port]  ->  http://localhost:8123
// Same messages as head/main/net.c. The desk is 1.6 m wide with an edge 0.5 m ahead of her, so edges can be seen too.
import http from "node:http"; import crypto from "node:crypto"; import fs from "node:fs"; import path from "node:path"; import { fileURLToPath } from "node:url";
const dir = path.dirname(fileURLToPath(import.meta.url)), port = +process.argv[2] || 8123;
export const her = { on: 1, st: 1, f: 0, mv: 7620, pc: 55, x: 0, y: 0, h: 0, v: 0, fr: 255, l: 0, r: 0, why: 0, tof: 1, busy: 0, no: 0, th: "appy", lost: 0, nav: 0, tr: 0, bx: 0, by: 0, ver: 1, vol: 100, li: 100 };
export const got = [];
let d = [0, 0, 1], at = 0, route = null, silent = false, edge = 500;
export const set = o => { if ("silent" in o) silent = o.silent; if ("edge" in o) edge = o.edge; Object.assign(her, Object.fromEntries(Object.entries(o).filter(([k]) => k in her))); };
const wrap = a => ((a + 180) % 360 + 360) % 360 - 180;
const cells = new Map(), put = (x, y, v) => { const k = Math.floor(x / 20) + "," + Math.floor(y / 20); if ((cells.get(k) || 0) < v) { cells.set(k, v); her.ver++; } };
let way = [];
function pack() {
  const q = [...cells].map(([k, v]) => [...k.split(",").map(Number), v]), X = q.map(c => c[0]), Y = q.map(c => c[1]);
  const x0 = q.length ? Math.min(...X) : 0, y0 = q.length ? Math.min(...Y) : 0, w = q.length ? Math.max(...X) - x0 + 1 : 0, h = q.length ? Math.max(...Y) - y0 + 1 : 0;
  const b = Buffer.alloc(10 + ((w * h + 3) >> 2) + 1 + 4 * way.length); b.write("M\x01"); [x0, y0, w, h].forEach((v, i) => b.writeInt16LE(v, 2 + 2 * i));
  for (const [x, y, v] of q) { const k = (y - y0) * w + x - x0; b[10 + (k >> 2)] |= v << (k % 4 * 2); }
  let n = 10 + ((w * h + 3) >> 2); b[n++] = way.length; for (const p of way) { b.writeInt16LE(Math.round(p[0]), n); b.writeInt16LE(Math.round(p[1]), n + 2); n += 4; } return b;
}
export const wall = (x0, y0, x1, y1, v) => { for (let x = x0; x <= x1; x += 20) for (let y = y0; y <= y1; y += 20) put(x, y, v); };
setInterval(() => {
  const dt = .02, now = Date.now(); let v = 0, w = 0;
  if (route) {
    const [tx, ty] = route[0], dx = tx - her.x, dy = ty - her.y, off = wrap(Math.atan2(dy, dx) * 180 / Math.PI - her.h / 10);
    if (Math.hypot(dx, dy) < 5) { route.shift(); if (!route.length) { route = null; way = []; her.ver++; her.st = 4; her.f = 7; her.why = 10; if (her.nav === 1) her.nav = 2; setTimeout(() => her.f = 0, 4000); } }
    else if (Math.abs(off) > 20) { w = 110 * Math.sign(off); her.f = off > 0 ? 4 : 3; } else { v = 100; w = off * 6; her.f = 2; }
  } else if (now - at < 300 && (d[0] || d[1])) { her.st = 8; const top = (d[2] >> 3) / 5 || (d[2] & 3); v = d[0] * top; if (v < -100) v = -100; w = -d[1] * .6 * top; her.f = v ? 2 : 0; }
  else if (her.st === 8 && now - at > 1500) { her.st = 1; her.f = 0; }
  const a = her.h / 1800 * Math.PI, nx = her.x + v * dt * Math.cos(a);
  if (nx > edge - 62 && v > 0 && (route || !(d[2] & 4))) { v = 0; her.why = 1; her.l = 255; if (route) { route = null; her.st = 5; } her.f = 9; } else if (v || w) { if (v < 0 || nx < edge - 90) { her.why = 0; her.l = 0; } }
  her.x += v * dt * Math.cos(a); her.y += v * dt * Math.sin(a); her.h = wrap(her.h / 10 + w * dt) * 10; her.v = Math.round(v);
  if (v || w) for (let i = -40; i <= 40; i += 20) for (let j = -40; j <= 40; j += 20) put(her.x + i, her.y + j, 1);
  if (her.why === 1) put(edge + 5, her.y + 62, 3);
}, 20);
const file = { "/": ["page.html", "text/html; charset=utf-8"], "/font": ["inter.woff2", "font/woff2"], "/font2": ["grotesk.woff", "font/woff"] };
export const server = http.createServer((q, r) => { const f = file[q.url]; if (!f) { r.writeHead(404).end(); return; } r.writeHead(200, { "Content-Type": f[1] }).end(fs.readFileSync(path.join(dir, f[0]))); });
server.on("upgrade", (q, s) => {
  s.write("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: " +
    crypto.createHash("sha1").update(q.headers["sec-websocket-key"] + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").digest("base64") + "\r\n\r\n");
  let b = Buffer.alloc(0); s.on("error", () => { });
  s.on("data", c => {
    b = Buffer.concat([b, c]);
    while (b.length > 6) {
      let n = b[1] & 127, p = 2; if (n === 126) { n = b.readUInt16BE(2); p = 4; } if (b.length < p + 4 + n) return;
      const m = b.subarray(p, p + 4), t = Buffer.from(b.subarray(p + 4, p + 4 + n)).map((x, i) => x ^ m[i % 4]).toString(), op = b[0] & 15; b = b.subarray(p + 4 + n);
      if (op === 8) { s.end(); return; } if (op !== 1) continue;
      if (n > 800) { console.log("TOO LONG", n); s.destroy(); return; }
      if (t !== "p" && t !== "m") got.push(t);
      her.no = 0;
      if (t === "s") { if (her.nav === 1) her.nav = 6; way = []; if (route) { route = null; her.st = 1; her.why = 9; her.f = 0; } d = [0, 0, 1]; }
      else if (t[0] === "d") { d = t.split(",").slice(1).map(Number); at = Date.now(); }
      else if (t[0] === "r") {
        const q = t.split(",").slice(2).map(Number), a = her.h / 1800 * Math.PI, [x0, y0] = [her.x, her.y]; route = [];
        for (let i = 2; i < q.length; i += 2) route.push([x0 + q[i] * Math.cos(a) - q[i + 1] * Math.sin(a), y0 + q[i] * Math.sin(a) + q[i + 1] * Math.cos(a)]);
        her.st = 3; her.why = 0; }
      else if (t[0] === "g") { const q = t.split(",").map(Number); her.nav = 1; her.tr = 0; [her.bx, her.by] = q.slice(2); her.why = 0; way = [[her.x, her.y], [(her.x + q[2]) / 2, (her.y + q[3]) / 2 + 160], [q[2], q[3]]]; her.ver++; setTimeout(() => { if (her.nav === 1) { route = way.slice(1); her.st = 3; } }, 500); }
      else if (t[0] === "a") { if (t[2] === "0") cells.clear(); if (t[2] !== "2") her.x = her.y = her.h = 0; her.lost = 0; her.ver++; }
      else if (t[0] === "v") { const q = t.match(/^v,(\d+),[01]$/); if (q && q[1] <= 100) her.vol = +q[1]; }
      else if (t[0] === "b") { const q = t.match(/^b,(\d+)$/); if (q && q[1] >= 10 && q[1] <= 100) her.li = +q[1]; }
      if (silent) continue;
      if (t === "m") { const o = pack(); s.write(Buffer.concat([o.length < 126 ? Buffer.from([0x82, o.length]) : Buffer.from([0x82, 126, o.length >> 8, o.length & 255]), o])); continue; }
      const o = Buffer.from(JSON.stringify({ ...her, x: Math.round(her.x), y: Math.round(her.y), h: Math.round(her.h) }));
      s.write(Buffer.concat([o.length < 126 ? Buffer.from([0x81, o.length]) : Buffer.from([0x81, 126, o.length >> 8, o.length & 255]), o]));
    }
  });
});
server.listen(port, () => console.log(`pretend fifi: http://localhost:${port}`));
