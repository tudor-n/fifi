// A pretend fifi for trying the phone page on the PC:  web/mock.mjs [port]  ->  http://localhost:8123
// Same messages as head/main/net.c. The desk is 1.6 m wide with an edge 0.5 m ahead of her, so edges can be seen too.
// Her maps and saved lines are kept here as maps.c keeps them. For tests: set({maps, cur, lines, themes, refuse}), book() and switchOn().
import http from "node:http"; import crypto from "node:crypto"; import fs from "node:fs"; import path from "node:path"; import { fileURLToPath } from "node:url";
import "./mapdef.js";
const M = globalThis.MapDef, SH = [80, 59, 59], LETTERS = "ABCDEF";
const dir = path.dirname(fileURLToPath(import.meta.url)), port = +process.argv[2] || 8123;
export const her = { on: 1, st: 1, f: 0, mv: 7620, pc: 55, ch: 0, x: 0, y: 0, h: 0, v: 0, fr: 255, l: 0, r: 0, why: 0, tof: 1, busy: 0, no: 0, th: "appy", lost: 0, nav: 0, tr: 0, bx: 0, by: 0, ver: 1, vol: 100, li: 100, nap: 1, nm: 3, map: 0, rev: 0, lv: 0, learn: 1, kp: 0, sv: 0, dk: 0, td: 0, scr: 0, tv: 0 };
export const got = [], asked = [];             // what the phone sent: orders (text or a Buffer), and what it only asked for
const links = new Set;
let d = [0, 0, 1], at = 0, route = null, setOff, driver = null, driverAt = 0, silent = false, late = 0, away = false, edge = 500;
// ---- her maps: m.cells = what she has learned there, m.trip = the cells that are only for this trip ----
const anyRev = () => crypto.randomInt(65536);      // a new map starts at a random one: an old page's save never fits another map in the same place
const blank = i => ({ i, learn: 1, rev: anyRev(), name: "My map", rects: [], lines: [], starts: { A: [0, 0, 0] }, dock: null, cells: new Map(), trip: new Set() });
let maps = [blank(0)], cur = 0, lines = [], refuse = null, job = null, unsaved;
const find = i => maps.find(m => m.i === i), here = () => find(cur), learned = m => m.cells.size || m.k ? 1 : 0;
const tidy = () => { maps.sort((a, b) => a.i - b.i); lines.sort((a, b) => a.slot - b.slot); Object.assign(her, { map: cur, rev: here().rev, learn: here().learn, dk: here().dock ? 1 : 0 }); };
const changed = () => { her.lv++; her.ver++; her.sv = 1; clearTimeout(unsaved); unsaved = setTimeout(() => her.sv = 0, 500); tidy(); };
tidy();
// ---- her own themes: 8 places, and what's being tried on her, 5 s from the last one ----
const BUILTIN = ["appy", "appy-mono", "fifi", "fifi-black", "system"], SHOWN = ["appy", "appy mono", "fifi", "fifi black", "System"];
let themes = Array(8).fill(null), trying = null, runOut;
const wears = () => trying ?? themes[her.th.match(/^own([0-7])$/)?.[1]]?.c;         // six colours, or nothing: a built-in one
const noTry = () => { trying = null; clearTimeout(runOut); };
export const book = () => structuredClone({ themes: themes.flatMap((t, i) => t ? [{ i, ...t }] : []), trying, maps: maps.map(({ cells, trip, ...m }) => ({ ...m, k: learned({ ...m, cells }) })), cur, lines, lv: her.lv });
export const set = o => {
  if ("silent" in o) silent = o.silent; if ("edge" in o) edge = o.edge; if ("late" in o) late = o.late;   // late: every answer comes that many ms later, still in order
  if ("away" in o) away = o.away;                                                                // away: out of reach, so no new link either
  if (o.drop || o.away) links.forEach(s => s.destroy());                                         // drop: every link is cut, and made again
  if ("refuse" in o) refuse = o.refuse;   // refuse: every change gets this answer
  if (o.maps) maps = o.maps.map((m, n) => ({ ...blank(m.i ?? n), ...structuredClone(m), i: m.i ?? n, cells: new Map(), trip: new Set() }));
  if ("cur" in o) cur = o.cur;
  if (o.lines) lines = structuredClone(o.lines);
  if (o.maps || "cur" in o || o.lines) { if (!here()) cur = maps[0].i; her.lv++; her.ver++; tidy(); }
  if (o.themes) { noTry(); themes = Array(8).fill(null); o.themes.forEach((t, n) => themes[t.i ?? n] = { n: t.n, c: t.c }); her.tv++; }
  Object.assign(her, Object.fromEntries(Object.entries(o).filter(([k]) => k in her)));                           // last: a test may override map, lv, ...
};
const wrap = a => ((a + 180) % 360 + 360) % 360 - 180;
const put = (x, y, v, trip) => {
  const k = Math.floor(x / 20) + "," + Math.floor(y / 20), m = here();
  if ((m.cells.get(k) || 0) < v) { m.cells.set(k, v); if (trip) m.trip.add(k); her.ver++; }
};
let way = [];
// "M" version 2: her cells, which of them are only for this trip, her way
function pack() {
  const m = here(), q = [...m.cells].map(([k, v]) => [...k.split(",").map(Number), v, m.trip.has(k)]), X = q.map(c => c[0]), Y = q.map(c => c[1]);
  const x0 = q.length ? Math.min(...X) : 0, y0 = q.length ? Math.min(...Y) : 0, w = q.length ? Math.max(...X) - x0 + 1 : 0, h = q.length ? Math.max(...Y) - y0 + 1 : 0;
  const two = (w * h + 3) >> 2, one = (w * h + 7) >> 3, b = Buffer.alloc(10 + two + one + 1 + 4 * way.length); b.write("M\x02"); [x0, y0, w, h].forEach((v, i) => b.writeInt16LE(v, 2 + 2 * i));
  for (const [x, y, v, trip] of q) { const k = (y - y0) * w + x - x0; b[10 + (k >> 2)] |= v << (k % 4 * 2); if (trip) b[10 + two + (k >> 3)] |= 1 << (k % 8); }
  let n = 10 + two + one; b[n++] = way.length; for (const p of way) { b.writeInt16LE(Math.round(p[0]), n); b.writeInt16LE(Math.round(p[1]), n + 2); n += 4; } return b;
}
export const wall = (x0, y0, x1, y1, v, trip) => { for (let x = x0; x <= x1; x += 20) for (let y = y0; y <= y1; y += 20) put(x, y, v, trip); };

// ---- maps and saved lines: the answer is an object (JSON) or a Buffer (binary) ----
const ok = { r: "ok" }, no = r => ({ r });
const moving = () => [2, 3, 8].includes(her.st) || her.nav === 1;                 // gesture, route, driven, or finding a way
const cant = () => refuse || (moving() ? "moving" : null);                        // for everything that changes something
const freeId = (used, n) => [...Array(n).keys()].find(i => !used.includes(i));
const fit = (base, end) => { const c = [...base]; while ([...c, ...end].length > 16 || Buffer.byteLength(c.join("") + end) > 48) c.pop(); return c.join("") + end; };
const taken = name => maps.some(m => m.name === name);
const home = () => { her.x = her.y = her.h = 0; her.lost = 0; her.kp = 0; way = []; };      // she stands at 0,0,0 and knows it
// Off and on again, by map.c's rule: she places herself only on a map that begins where she stands (nothing drawn or learned, no start point but A at 0,0,0, no dock)
export const switchOn = () => {
  const m = here(); route = null; home(); Object.assign(her, { v: 0, st: 1, f: 0, why: 0, l: 0, nav: 0, tr: 0, ver: her.ver + 1 });
  her.lost = +!!(m.dock || m.rects.length + m.lines.length + learned(m) > 0 || JSON.stringify(m.starts) !== '{"A":[0,0,0]}');
};
const jobs = {                                                                     // one at a time, done 200 ms later
  u(i) { if (i !== cur) { cur = i; her.lost = 1; her.kp = 0; way = []; } },
  x(i) {
    maps = maps.filter(m => m.i !== i);
    if (!maps.length) { maps = [blank(freeId([i], 10))]; cur = maps[0].i; home(); }
    else if (i === cur) { cur = maps[0].i; her.lost = 1; her.kp = 0; way = []; }
  },
  c(i) {
    const m = find(i); let n = 2; while (taken(fit(m.name, " " + n))) n++;
    maps.push({ ...structuredClone(m), i: freeId(maps.map(q => q.i), 10), rev: anyRev(), name: fit(m.name, " " + n) });
  },
  w() { let n = 1; while (taken("Map " + n)) n++; cur = freeId(maps.map(q => q.i), 10); maps.push({ ...blank(cur), name: "Map " + n }); home(); },
};
function start(kind, i) {
  const why = cant() || (job ? "busy" : kind !== "w" && !find(i) || kind === "u" && !Object.keys(find(i).starts).length && !find(i).dock ? "bad" : "cw".includes(kind) && maps.length >= 10 ? "full" : null);
  if (why) return no(why);
  job = kind; setTimeout(() => { job = null; if (!moving() && (kind === "w" || find(i)) && !("cw".includes(kind) && maps.length >= 10)) { jobs[kind](i); changed(); } }, 200);   // dropped: a trip started, or a save took the last place
  return ok;
}
function saveMap(b) {
  if (cant()) return no(cant());
  let d; try { d = M.unpack(b); } catch { return no("bad"); }
  const { i, erase, ...def } = d; let m = find(i);
  if (!erase) return no("bad");                                                    // a save carries the erase part, also an empty one
  if (i === 255) {
    if (maps.length >= 10) return no("full");
    maps.push(m = { ...blank(freeId(maps.map(q => q.i), 10)), ...def, rev: anyRev() });
  } else {
    if (!m) return no("bad");
    if (m.rev !== def.rev) return no("old");
    Object.assign(m, def, { rev: (m.rev + 1) & 65535 });
  }
  if (m.i === cur) for (const k of [...m.cells.keys()]) {                          // learned cells within 30 mm of the eraser go
    const [x, y] = k.split(",").map(v => v * 20 + 10);
    if (erase.some(p => Math.hypot(p[0] - x, p[1] - y) <= 30)) { m.cells.delete(k); m.trip.delete(k); }
  }
  changed(); return { r: "ok", i: m.i };
}
function saveLine(b) {
  if (cant()) return no(cant());
  let d; try { if (b[1] !== 1) throw 0; [d] = M.unpackLines(Buffer.from([76, 1, 1, 0, ...b.subarray(3)])); } catch { return no("bad"); }   // "R" is one line of "L"
  const slot = b[2] === 255 ? freeId(lines.map(l => l.slot), 12) : b[2];
  if (slot === undefined) return no("full");
  if (slot >= 12) return no("bad");
  lines = [...lines.filter(l => l.slot !== slot), { ...d, slot }];
  changed(); return { r: "ok", i: slot };
}
// ---- what's in her, as load.c keeps it. Tests change it by hand and count her.ld up ----
export const load = { things: [], presets: ["Drink", "Tool", "Snack"] }; let nextId = 40; her.ld = 5;
function inHer(t) {
  if (t === "l") return structuredClone(load);
  const [, k, a] = t.match(/^l([xnp+-]),(.+)$/s) ?? [], done = r => { if (r) her.ld++; return r ? ok : no("bad"); };
  const same = p => p.toLowerCase() === a.toLowerCase(), i = load.things.findIndex(q => q.id === parseInt(a));
  if (k === "x") return done(i >= 0 && load.things.splice(i, 1));
  if (k === "n") { const name = a.slice(a.indexOf(",") + 1); return done(i >= 0 && (name || load.things[i].kind) && ((load.things[i].name = name), true)); }
  if (k === "p") return load.things.length >= 8 ? no("full") : done(load.things.push({ id: nextId++, name: "", kind: a }));
  if (k === "+") return load.presets.length >= 6 ? no("full") : done(!load.presets.some(same) && load.presets.push(a));
  if (k === "-") { const j = load.presets.findIndex(same); return done(j >= 0 && load.presets.splice(j, 1)); }
  return no("bad");
}
// "t...": colours may change while she drives, so "moving" isn't one of the refusals here
function theme(t) {
  let q; const deny = refuse && refuse !== "moving" ? no(refuse) : null, sane = n => n && n === n.trim() && [...n].length <= 16 && Buffer.byteLength(n) <= 48 && !/[\x00-\x1f"\\]/.test(n);
  if (t === "t") return { themes: themes.flatMap((t, i) => t ? [{ i, ...t }] : []), cur: her.th, tv: her.tv };
  if (t === "t,end") { noTry(); return ok; }
  if ((q = t.match(/^t,try,([0-9A-F]{36})$/i))) { noTry(); trying = q[1].toUpperCase(); runOut = setTimeout(noTry, 5000); return ok; }
  if (deny) return deny;
  if ((q = t.match(/^t,use,(.+)$/))) {
    if (!BUILTIN.includes(q[1]) && !themes[q[1].match(/^own([0-7])$/)?.[1]]) return no("bad");
    noTry(); her.th = q[1]; return ok;
  }
  if ((q = t.match(/^t,del,([0-7])$/))) {
    if (!themes[q[1]]) return no("bad");
    themes[q[1]] = null; if (her.th === "own" + q[1]) her.th = "appy"; her.tv++; return ok;
  }
  if ((q = t.match(/^t,save,(\d+),([0-9A-F]{36}),(.*)$/i))) {
    const [, i, c, n] = q, at = +i === 255 ? themes.indexOf(null) : +i;
    if (+i !== 255 && !themes[i] || !sane(n) || BUILTIN.includes(n) || SHOWN.includes(n) || themes.some((t, k) => t && k !== at && t.n === n)) return no("bad");
    if (at < 0) return no("full");
    themes[at] = { n, c: c.toUpperCase() }; her.tv++;
    if (trying === c.toUpperCase()) { noTry(); her.th = "own" + at; }                          // what's being tried is put on too, anything else is only kept
    return { r: "ok", i: at };
  }
  return no("bad");
}
// -> the answer, or nothing for "her state"
function answer(t) {
  if (typeof t !== "string") return t[0] === 68 ? saveMap(t) : t[0] === 82 ? saveLine(t) : no("bad");
  let q;
  if (/^t(,|$)/.test(t)) return theme(t);
  if (t[0] === "l") return inHer(t);
  if (t === "n") return { maps: maps.map(m => ({ i: m.i, n: m.name, a: m.learn, s: Object.keys(m.starts).length, k: learned(m), d: m.dock ? 1 : 0 })), cur, lv: her.lv, sh: SH };
  if ((q = t.match(/^n,(\d+)$/))) return find(+q[1]) ? Buffer.from(M.pack(find(+q[1]))) : no("bad");
  if (t === "k") return Buffer.concat([Buffer.from([76, 1, lines.length]), ...lines.map(l => M.packLine(l.slot, l.name, l.points).subarray(2))]);
  if ((q = t.match(/^([uxc]),(\d+)$/))) return start(q[1], +q[2]);
  if (t === "w") return start("w");
  if ((q = t.match(/^y,(\d+)$/))) {
    if (cant()) return no(cant());
    if (!lines.some(l => l.slot === +q[1])) return no("bad");
    lines = lines.filter(l => l.slot !== +q[1]); changed(); return ok;
  }
  if (t === "a,2") {                                                               // she hasn't moved: only when she knows where that was
    const why = cant() || (her.lost && !her.kp ? "bad" : null);
    if (why) return no(why);
    her.lost = 0; her.ver++; return ok;
  }
  if (t === "a,3") {                                                               // she stands in the dock
    const why = cant() || (here().dock ? null : "bad"); if (why) return no(why);
    [her.x, her.y, her.h] = here().dock; her.lost = 0; her.kp = 0; way = []; her.ver++; return ok;
  }
  if (t === "a,4") {                                                               // the dock is where she stands
    const why = cant() || (her.lost ? "bad" : null); if (why) return no(why);
    const m = here(); m.dock = [her.x, her.y, her.h].map(Math.round); m.rev = (m.rev + 1) & 65535; changed(); return ok;
  }
  if (t[0] === "a") {                                                              // a,1,k: she stands on start point k. An old page's a,0 and a,1 are bad
    q = t.match(/^a,1,([0-5])$/);
    const at = q && here().starts[LETTERS[+q[1]]];
    const why = !q ? "bad" : cant() || (job && job !== "c" ? "busy" : at && M.fits(here(), at, SH) ? null : "bad");   // a use, delete or new first: she isn't on that map yet
    if (why) return no(why);
    [her.x, her.y, her.h] = at; her.lost = 0; her.kp = 0; way = []; her.ver++; return ok;
  }
}
const frame = (op, o) => Buffer.concat([Buffer.from(o.length < 126 ? [0x80 | op, o.length] : [0x80 | op, 126, o.length >> 8, o.length & 255]), o]);
setInterval(() => {
  const dt = .02, now = Date.now(); let v = 0, w = 0;
  if (route) {
    const [tx, ty] = route[0], dx = tx - her.x, dy = ty - her.y, off = wrap(Math.atan2(dy, dx) * 180 / Math.PI - her.h / 10);
    if (Math.hypot(dx, dy) < 5) { route.shift(); if (!route.length) { route = null; way = []; her.ver++; her.st = 4; her.f = 7; her.why = 10; if (her.nav === 1) her.nav = 2; setTimeout(() => her.f = 0, 4000); } }
    else if (Math.abs(off) > 20) { w = 110 * Math.sign(off); her.f = off > 0 ? 4 : 3; } else { v = 100; w = off * 6; her.f = 2; }
  } else if (now - at < 300 && (d[0] || d[1])) { her.st = 8; const top = (d[2] >> 3) / 5 || (d[2] & 3); v = d[0] * top; if (v < -100) v = -100; w = -d[1] * .6 * top; her.f = v ? 2 : 0; }
  else if (her.st === 8 && !her.scr && now - at > 1500) { her.st = 1; her.f = 0; }
  const a = her.h / 1800 * Math.PI, nx = her.x + v * dt * Math.cos(a);
  if (nx > edge - 62 && v > 0 && (route || !(d[2] & 4))) { v = 0; her.why = 1; her.l = 255; if (route) { route = null; her.st = 5; } her.f = 9; } else if (v || w) { if (v < 0 || nx < edge - 90) { her.why = 0; her.l = 0; } }
  her.x += v * dt * Math.cos(a); her.y += v * dt * Math.sin(a); her.h = wrap(her.h / 10 + w * dt) * 10; her.v = Math.round(v);
  if (v || w) for (let i = -40; i <= 40; i += 20) for (let j = -40; j <= 40; j += 20) put(her.x + i, her.y + j, 1);
  if (her.why === 1) put(edge + 5, her.y + 62, 3);
}, 20);
const file = { "/": ["page.html", "text/html; charset=utf-8"], "/font": ["inter.woff2", "font/woff2"], "/font2": ["grotesk.woff", "font/woff"],
  "/mapdef.js": ["mapdef.js", "text/javascript; charset=utf-8"], "/theme.js": ["theme.js", "text/javascript; charset=utf-8"], "/editor.js": ["editor.js", "text/javascript; charset=utf-8"], "/themes.js": ["themes.js", "text/javascript; charset=utf-8"], "/load.js": ["load.js", "text/javascript; charset=utf-8"],
  "/packed": ["page.html.gz", "text/html; charset=utf-8", "gzip"] };                 // as her display serves it (pack.sh)
export const server = http.createServer((q, r) => { const f = file[q.url]; if (!f) { r.writeHead(404).end(); return; } r.writeHead(200, { "Content-Type": f[1], ...(f[2] && { "Content-Encoding": f[2] }) }).end(fs.readFileSync(path.join(dir, f[0]))); });
server.on("upgrade", (q, s) => {
  if (away) { s.destroy(); return; }
  links.add(s); s.on("close", () => links.delete(s));
  s.write("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: " +
    crypto.createHash("sha1").update(q.headers["sec-websocket-key"] + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").digest("base64") + "\r\n\r\n");
  let held = 0, line = Promise.resolve(), pushing = false;      // pushing: while her own screen had the sticks. First it lets go
  const mine = () => !her.busy && (driver === s || Date.now() - driverAt > 1500);      // else another phone has the sticks. set({busy: 1}): as if
  const goes = () => [2, 3, 8].includes(her.st);                 // then no r, g or h is taken
  const send = o => {
    if (!late && !held) { s.write(o); return; }
    const due = Date.now() + late; held++;
    line = line.then(() => new Promise(r => setTimeout(r, Math.max(0, due - Date.now())))).then(() => { held--; if (!s.destroyed) s.write(o); });
  };
  let b = Buffer.alloc(0); s.on("error", () => { });
  s.on("data", c => {
    b = Buffer.concat([b, c]);
    while (b.length > 6) {
      let n = b[1] & 127, p = 2; if (n === 126) { n = b.readUInt16BE(2); p = 4; }
      const op = b[0] & 15; if ((b[1] & 127) === 127 || n > (op === 2 ? M.limits.air : 800)) { console.log("TOO LONG", n); s.destroy(); return; }
      if (b.length < p + 4 + n) return;
      const m = b.subarray(p, p + 4), data = Buffer.from(b.subarray(p + 4, p + 4 + n).map((x, i) => x ^ m[i % 4])); b = b.subarray(p + 4 + n);
      if (op === 8) { s.end(); return; } if (op !== 1 && op !== 2) continue;
      const t = op === 1 ? data.toString() : data;
      if (t !== "p" && t !== "m") (op === 1 && /^(n(,|$)|k$|t$|l$)/.test(t) ? asked : got).push(t);
      her.no = 0;
      let a;
      if (op === 2) a = answer(t);
      else if (t === "s") { clearTimeout(setOff); if (her.nav === 1) her.nav = 6; way = []; if (route || goes()) { route = null; her.st = 1; her.why = 9; her.f = 0; } d = [0, 0, 1]; at = 0; }
      else if (t[0] === "d" && (pushing = /^d,0,0,/.test(t) ? false : pushing || !!her.scr)) her.no = 0;
      else if (her.scr && "drgh".includes(t[0])) her.no = +(t[0] !== "d");             // the arrows are open on her own screen
      else if (t[0] === "d") { if (mine()) { const q = t.split(",").slice(1).map(Number); if (q[0] || q[1] || driver === s) { driver = s; driverAt = Date.now(); } d = q; at = Date.now(); } }
      else if (t[0] === "r" && (clearTimeout(setOff), her.nav === 1 && (her.nav = 6), !mine() || goes())) her.no = 1;      // finding a way ends first, also when this is refused
      else if (t[0] === "r") {
        const q = t.split(",").slice(2).map(Number), a = her.h / 1800 * Math.PI, [x0, y0] = [her.x, her.y]; route = [];
        for (let i = 2; i < q.length; i += 2) route.push([x0 + q[i] * Math.cos(a) - q[i + 1] * Math.sin(a), y0 + q[i] * Math.sin(a) + q[i + 1] * Math.cos(a)]);
        her.st = 3; her.why = 0; }
      else if (/^h,[12]$/.test(t)) {
        const p = here().dock;
        if (!mine() || goes() || !p || her.lost) her.no = 1;
        else { clearTimeout(setOff); const a = p[2] / 1800 * Math.PI, o = [p[0] + 280 * Math.cos(a), p[1] + 280 * Math.sin(a)]; her.nav = 1; her.td = 1; her.tr = 0; [her.bx, her.by] = o; her.why = 0; way = [[her.x, her.y], o]; her.ver++; setOff = setTimeout(() => { if (her.nav === 1) { route = [o, p.slice(0, 2)]; her.st = 3; } }, 500); } }
      else if (t[0] === "g") { const q = t.match(/^g,([12]),(-?\d+),(-?\d+)/)?.map(Number); if (!q || Math.max(Math.abs(q[2]), Math.abs(q[3])) >= 5000) her.no = 0; else if (!mine() || goes() || her.lost) her.no = 1; else { clearTimeout(setOff); her.td = 0; her.nav = 1; her.tr = 0; [her.bx, her.by] = q.slice(2); her.why = 0; way = [[her.x, her.y], [(her.x + q[2]) / 2, (her.y + q[3]) / 2 + 160], [q[2], q[3]]]; her.ver++; setOff = setTimeout(() => { if (her.nav === 1) { route = way.slice(1); her.st = 3; } }, 500); } }
      else if (t[0] === "v") { const q = t.match(/^v,(\d+),[01]$/); if (q && q[1] <= 100) her.vol = +q[1]; }
      else if (t[0] === "b") { const q = t.match(/^b,(\d+)$/); if (q && q[1] >= 10 && q[1] <= 100) her.li = +q[1]; }
      else if (/^z,[01]$/.test(t)) her.nap = +t[2];
      else if (/^zm,\d+$/.test(t)) { const m = +t.slice(3); if (m >= 1 && m <= 20) her.nm = m; }
      else a = answer(t);
      if (silent) continue;
      const o = t === "m" ? pack() : a ?? { ...her, busy: +!mine(), tc: wears() ?? "", let: her.scr === undefined ? undefined : +pushing, x: Math.round(her.x), y: Math.round(her.y), h: Math.round(her.h) };
      send(Buffer.isBuffer(o) ? frame(2, o) : frame(1, Buffer.from(JSON.stringify(o))));
    }
  });
});
server.listen(port, () => console.log(`pretend fifi: http://localhost:${port}`));
