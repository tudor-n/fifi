// The map editor in a real (headless) Chrome with real touches, against mock.mjs:  node web/editor_test.mjs OUTDIR
// What counts is the map that arrives at the pretend fifi. Where to touch comes from the canvas's data-view (middle, px per mm).
import fs from "node:fs"; import path from "node:path"; import { fileURLToPath } from "node:url";
import { start } from "./harness.mjs";
const { her, got, set, book, wall, sleep, cdp, js, size, shot, touch, mid, calm, tap, txt, check, errors, end } = await start(8125, 9334);
const M = globalThis.MapDef, SH = [80, 59, 59], str = JSON.stringify;

// #edit and sendMap come from the page once it has the Maps list; until then this stands in for them. The back button is
// always handled here, as the page has to do it (R1): the page's own is for test.mjs
const prep = () => js(`(() => {
  window.shut = 0;
  if (!document.querySelector("#edit")) document.body.insertAdjacentHTML("beforeend", '<main class="scr" id="edit" hidden></main>');
  window.showIt = () => { show("edit"); document.querySelector("#edit").hidden = false; };
  addEventListener("popstate", () => { if (Editor.changed()) { history.pushState("edit", ""); showIt(); Editor.leave(); } else Editor.close(); });
  window.tellHer = m => new Promise(done => {
    const w = new WebSocket("ws://" + location.host + "/ws"), end = v => { done(v); w.close(); }; w.binaryType = "arraybuffer"; setTimeout(end, 3000, { r: "lost" });
    w.onopen = () => w.send(m); w.onmessage = e => end(typeof e.data === "string" ? JSON.parse(e.data) : e.data); });
  window.saveIt = b => typeof sendMap === "function" ? sendMap(b) : tellHer(b);
  window.askIt = async t => { const a = await tellHer(t); return !a || a.r ? null : t === "n" ? a : MapDef.unpack(a); };      // as the page's (R13)
  window.openIt = async (map, names, cells) => {
    let learned = null;
    if (cells) { const b = await tellHer("m"), d = new DataView(b); learned = { x0: d.getInt16(2, true), y0: d.getInt16(4, true), w: d.getInt16(6, true), h: d.getInt16(8, true), u: new Uint8Array(b, 10) }; }
    Editor.close(); history.pushState("edit", ""); showIt(); shut = 0;
    Editor.open(map, { sh: [80, 59, 59], names, learned, docked: () => window.parkedIn?.(map?.i ?? null), moving: () => !!S && ([2, 3, 8].includes(S.st) || S.nav === 1), onSave: b => saveIt(b), ask: t => askIt(t), onClose: () => { shut++; } });
  };
})()`);
await prep();
const last = () => { const b = got.findLast(g => Buffer.isBuffer(g) && g[0] === 68); return b && M.unpack(b); };
const saves = () => got.filter(g => Buffer.isBuffer(g)).length, off = s => js(`!!document.querySelector(${str(s)})?.disabled`), say = () => txt("#esay");
const edit = async (map = null, cells = false, names = book().maps.map(m => m.name)) => { got.length = 0; await js(`openIt(${str(map)}, ${str(names)}, ${cells})`); await sleep(350); };
const save = async () => { await tap("#esave"); await sleep(250); return last() ?? { rects: [{}, {}, {}], lines: [], starts: {}, erase: [] }; };      // nothing sent: the checks fail, the run goes on
const isOpen = () => js(`!!document.querySelector("#esave")`);
// the map's point on the screen: x up, y left
const px = async (x, y) => { const [vx, vy, k, l, t, w, h] = await js(`(()=>{const c=document.querySelector("#edit canvas"),b=c.getBoundingClientRect();return[...c.dataset.view.split(",").map(Number),b.left,b.top,b.width,b.height]})()`); return [l + w / 2 - (y - vy) * k, t + h / 2 - (x - vx) * k]; };
const scale = async () => +(await js(`document.querySelector("#edit canvas").dataset.view`)).split(",")[2];
const drag = async (a, b, n = 8) => { await calm(); await touch("touchStart", [a]); for (let i = 1; i <= n; i++) { await sleep(16); await touch("touchMove", [[a[0] + (b[0] - a[0]) * i / n, a[1] + (b[1] - a[1]) * i / n]]); } await sleep(30); await touch("touchEnd", []); await sleep(120); };
const poke = async p => { await calm(); await touch("touchStart", [p]); await sleep(40); await touch("touchEnd", []); await sleep(120); };
const move = async (a, b) => drag(await px(...a), await px(...b));
const tool = t => tap(`#etools [data-t=${t}]`), rect = r => [r.x0, r.y0, r.x1, r.y1].join();
const type = async (n, t) => { await js(`document.querySelectorAll("#etype input")[${n}].select(); document.querySelectorAll("#etype input")[${n}].focus()`); await cdp("Input.insertText", { text: t }); };
const DESK = { k: 1, x0: -300, y0: -700, x1: 300, y1: 700 }, plain = (more = {}) => ({ i: 0, learn: 0, rev: 0, name: "Desk 1", rects: [DESK], lines: [], starts: {}, dock: null, ...more });
const fresh = (...maps) => set({ maps: maps.length ? maps : [plain({ name: "My map", rects: [], learn: 1, starts: { A: [0, 0, 0] } })], cur: 0, st: 1, nav: 0, f: 0 });

// her maps' revs: a new map's starts anywhere (R12), so only "as it was" and "exactly one more" say something
const revOf = i => book().maps[i]?.rev, more = (now, was) => now === ((was + 1) & 65535);

// ---- a new one ----
fresh(); await edit(); await shot("new");
check("new: named, desk selected, its size stands on it", await txt("#ename") === "Desk 1" && await txt("#esize") === "120 x 60 cm", await txt("#ename"), await txt("#esize"));
check("  nothing to erase: no Erase", !(await js(`document.querySelector("[data-t=erase]").offsetWidth`)));
{ const m = await save(); check("saved untouched: 120 x 60 in the middle, auto learn off, a new map", m && m.i === 255 && m.name === "Desk 1" && !m.learn && m.rects.length === 1 && rect(m.rects[0]) === "-300,-600,300,600" && m.rects[0].k === 1 && !m.lines.length && str(m.erase) === "[]", str(m));
  check("  it's on her, the editor has closed, told once", book().maps.length === 2 && !(await isOpen()) && await js("shut") === 1, book().maps.length, await js("shut")); }
await edit(); check("  the next one is Desk 2", await txt("#ename") === "Desk 2", await txt("#ename"));

// ---- size: dragged and typed ----
await move([0, -600], [0, -800]); check("right side dragged: 140 x 60", await txt("#esize") === "140 x 60 cm", await txt("#esize")); await shot("desk-140");
{ const [x] = await px(0, -800); check("  pulled past the screen: it's all in sight again", x < 390 - 16, x); }
{ const m = await save(); check("  right = the smaller y", rect(m.rects[0]) === "-300,-800,300,600", rect(m.rects[0])); }
await edit(); await move([300, 600], [400, 700]); { const m = await save(); check("top left corner dragged", rect(m.rects[0]) === "-300,-600,400,700", rect(m.rects[0])); }
await edit(); await move([-300, 0], [250, 0]); check("no smaller than 20", await txt("#esize") === "120 x 20 cm", await txt("#esize"));
await edit(); await tap("#esize"); await type(0, "140"); await shot("typing"); await type(1, "60"); await tap("#etype button");
{ const m = await save(); check("typed 140 x 60", rect(m.rects[0]) === "-300,-700,300,700", rect(m.rects[0])); }
await edit(); await tap("#esize"); await type(0, "15"); await tap("#etype button"); check("typed 15: 20 is the smallest desk, and it says so", await txt("#esize") === "20 x 60 cm" && (await say()).includes("20 cm is the smallest"), await txt("#esize"), await say());
await tap("#esize"); await type(1, "abc"); await tap("#etype button"); check("typed abc: says so, stays open, nothing changes", await say() === "Type a number, in cm" && await js(`!document.querySelector("#etype").hidden`), await say()); await shot("typed-abc");
await type(1, "9999"); for (const t of ["keyDown", "keyUp"]) await cdp("Input.dispatchKeyEvent", { type: t, key: "Enter", code: "Enter", windowsVirtualKeyCode: 13, ...(t === "keyDown" && { text: "\r" }) }); await sleep(200);
check("typed 9999, Enter: 600 is the most", await txt("#esize") === "20 x 600 cm", await txt("#esize"), await say());
{ const m = await save(); check("  as it arrives", rect(m.rects[0]) === "-3000,-100,3000,100", rect(m.rects[0])); }

// Save, or a tap on the drawing, with the fields still open: never another size than the one typed without saying so
fresh(plain()); await edit(book().maps[0]); await poke(await px(0, 0)); await tap("#esize"); await type(0, "1.2 m"); await tap("#esave");
check("1.2 m, then Save: said, stays open, not sent", await say() === "Type a number, in cm" && saves() === 0 && await isOpen() && await js(`!document.querySelector("#etype").hidden`), await say(), saves());
await type(0, "15"); await tap("#esave"); check("  15, then Save: 20 is the smallest, not sent yet", (await say()).includes("20 cm is the smallest") && saves() === 0 && await isOpen() && await txt("#esize") === "20 x 60 cm", await say(), saves());
{ const m = await save(); check("  the next Save sends it", saves() === 1 && m && rect(m.rects[0]) === "-300,-100,300,100" && !(await isOpen()), m && str(m.rects)); }
fresh(plain()); await edit(book().maps[0]); await poke(await px(0, 0)); await tap("#esize"); await type(0, "15"); await poke(await px(-900, 0)); check("  15, then a tap on the drawing: still readable", (await say()).includes("20 cm is the smallest") && await txt("#esize") === "20 x 60 cm", await say());
await tap("#esize"); await type(1, "7"); await tap("#elearn"); check("  15, then another button: too", (await say()).includes("20 cm is the smallest"), await say());
await tap("#esize"); await type(0, "1.2 m"); await poke(await px(-900, 0)); check("  what can't be read is dropped, and that's said", (await say()).startsWith("Not a number") && await txt("#esize") === "20 x 20 cm", await say());
for (const b of ["#eundo", "#edel"]) { await edit(book().maps[0]); await tap("#elearn"); await poke(await px(0, 0)); await tap("#esize"); await type(0, "15"); await tap(b);
  check(`  15, then ${b === "#eundo" ? "Undo" : "Delete"}: nothing left to say about it`, !(await say()).includes("smallest") && await js(`document.querySelector("#esize").hidden ? "" : document.querySelector("#esize").textContent`) === (b === "#eundo" ? "140 x 60 cm" : ""), await say(), await txt("#esize")); }
await js("Editor.close()");

// ---- things on it ----
fresh(plain()); await edit(book().maps[0]);
await tool("thing"); check("obstacle: 20 x 20 in the middle, selected", await txt("#esize") === "20 x 20 cm", await txt("#esize")); await shot("obstacle");
await move([0, 0], [100, -700]); await shot("obstacle-half-off");
{ const was = revOf(0), m = await save(); check("half off the desk is allowed; her map keeps its id", m.i === 0 && rect(m.rects[1]) === "0,-800,200,-600" && m.rects[1].k === 2 && rect(m.rects[0]) === rect(DESK), str(m.rects)); check("  no second map, rev went up", book().maps.length === 1 && more(revOf(0), was), was, revOf(0)); }
await edit(book().maps[0]); await move([-100, 300], [100, 300]); check("a desk that isn't selected doesn't move, it gets selected", await txt("#esize") === "140 x 60 cm" && !(await js("Editor.changed()")), await txt("#esize"));
await move([100, -700], [100, 0]); check("what stands on it comes before the selected desk", await txt("#esize") === "20 x 20 cm", await txt("#esize"));
await poke(await px(-150, 500)); await move([-150, 500], [-50, 500]);
{ const m = await save(); check("  the selected desk moves", rect(m.rects[0]) === "-200,-700,400,700" && rect(m.rects[1]) === "0,-100,200,100", str(m.rects)); }
fresh(plain({ rects: [DESK, { k: 2, x0: 0, y0: 0, x1: 10, y1: 10 }] })); await edit(book().maps[0]); await poke(await px(5, 5)); check("1 x 1 cm can be picked", await txt("#esize") === "1 x 1 cm", await txt("#esize")); await shot("tiny");
{ const [x, y] = await px(5, 5), k = await scale(); await drag([x, y], [x + 100 * k, y]); await drag([x + 100 * k + 44, y], [x + 144 * k + 44, y]);
  const m = await save(); check("  moved, and pulled wider at its handle", rect(m.rects[1]) === "0,-140,10,-90", rect(m.rects[1])); }
await edit(book().maps[0]); await poke(await px(5, -115)); await tap("#edel"); { const m = await save(); check("Delete takes only that one", m.rects.length === 1 && m.rects[0].k === 1, str(m.rects)); }

// what's next to a selected small one comes before its handles, except right at a handle
fresh(plain({ starts: { A: [0, -250, 0] } })); await edit(book().maps[0]); await tool("thing"); await move([0, -250], [-150, -400]);
{ const m = await save(); check("start point beside a selected obstacle: it moves, the obstacle stays", str(m.starts.A) === "[-150,-400,0]" && rect(m.rects[1]) === "-100,-100,100,100", str(m.starts), str(m.rects[1])); }
fresh(plain({ rects: [DESK, { k: 2, x0: -50, y0: -50, x1: 50, y1: 50 }, { k: 2, x0: -50, y0: -310, x1: 50, y1: -210 }] })); await edit(book().maps[0]); await poke(await px(0, 0)); await move([0, -260], [200, -260]);
{ const m = await save(); check("  an obstacle too", rect(m.rects[2]) === "150,-310,250,-210" && rect(m.rects[1]) === "-50,-50,50,50", str(m.rects)); }
fresh(plain({ starts: { A: [0, -330, 0] } })); await edit(book().maps[0]); await tool("thing"); { const [x, y] = await px(0, 0), k = await scale(); await drag([x + 46, y], [x + 46 + 100 * k, y]);
  const m = await save(); check("  at its handle: that one", str(m.starts.A) === "[0,-330,0]" && rect(m.rects[1]) === "-100,-200,100,100", str(m.starts), str(m.rects[1])); }

// with the finger on the selected one itself, that one goes, whatever lies under it
for (const [w, d] of [[1200, 600], [2000, 800]]) {
  fresh(plain({ rects: [{ k: 1, x0: -d / 2, y0: -w / 2, x1: d / 2, y1: w / 2 }] })); await edit(book().maps[0]); await tool("thing"); await tool("thing"); await move([-40, -40], [-40, 260]);
  const m = await save(); check(`Obstacle twice on ${w / 10} x ${d / 10}: the selected one is dragged by its middle`, rect(m.rects[2]) === "-140,160,60,360" && rect(m.rects[1]) === "-100,-100,100,100", str(m.rects.slice(1))); }
fresh(plain({ starts: { A: [0, 0, 0] } })); await edit(book().maps[0]); await tool("thing"); await move([0, 0], [0, 300]);
{ const m = await save(); check("  a start point under it stays", rect(m.rects[1]) === "-100,200,100,400" && str(m.starts.A) === "[0,0,0]", str(m.starts), str(m.rects[1])); }
for (const by of [10, 30]) {
  fresh(plain({ starts: { A: [0, 0, 0] } })); await edit(book().maps[0]); await tool("start"); await move([0, by - 40], [0, by - 340]);
  const m = await save(); check(`  Start twice: B moves, ${by / 10} cm beside its middle`, str(m.starts) === '{"A":[0,0,0],"B":[0,-340,0]}', str(m.starts)); }

// the size label leaves the handles alone, above and below
fresh(plain()); await edit(book().maps[0]); await tool("thing");
for (const [where, x] of [["above", 0], ["below", 1200]]) {
  if (x) await move([0, 0], [x, 0]); const [, y, , h] = await mid("#esize"), k = await scale(), c = (await px(x, 0))[1], f = Math.max(44, 100 * k);
  check(`label ${where}: 44 px from the frame`, x ? y - c - f >= 43.9 && y > c : c - f - y >= 43.9, y, c, f, h); }

// a drag to the border, and one that's taken away
fresh(plain({ rects: [{ k: 1, x0: -1500, y0: -2500, x1: 1500, y1: 2500 }, { k: 2, x0: -100, y0: -100, x1: 100, y1: 100 }] })); await edit(book().maps[0]); await move([0, 0], [0, -4000]); await shot("border");
await poke(await px(1000, 1000)); { const a = await px(0, 2500); await drag(a, [2, a[1]]); } await move([1500, 0], [6000, 0]);
{ const m = await save(); check("nothing goes past 300 cm, moved or pulled", rect(m.rects[1]) === "-100,-3000,100,-2800" && rect(m.rects[0]) === "-1500,-2500,3000,3000", str(m.rects)); }
fresh(plain()); await edit(book().maps[0]); await tool("thing"); { const a = await px(0, 0); await touch("touchStart", [a]); for (let i = 1; i < 6; i++) await touch("touchMove", [[a[0] + 12 * i, a[1]]]); await touch("touchCancel", []); await sleep(100);
  const m = await save(); check("touch taken away by the phone: back where it was", rect(m.rects[1]) === "-100,-100,100,100", rect(m.rects[1])); }
// a finger whose end never came doesn't turn the next one into a pinch
fresh(plain()); await edit(book().maps[0]); await tool("thing"); { const [x, y] = await px(-250, 600);
  await js(`document.querySelector("#edit canvas").dispatchEvent(new PointerEvent("pointerdown", { pointerId: 77, isPrimary: true, bubbles: true, pointerType: "touch", clientX: ${x}, clientY: ${y} }))`); await sleep(60); await poke(await px(0, 0)); await move([0, 0], [100, 0]);
  const m = await save(); check("a lost touch end doesn't block the next touch", rect(m.rects[1]) === "0,-100,200,100", rect(m.rects[1])); }

// ---- start points ----
fresh(plain()); await edit(book().maps[0]); await tool("start"); await shot("start");
check("start: A in the middle, how to put her there", (await say()).startsWith("A: 64 cm from the"), await say());
await move([0, 0], [-200, 580]);
{ const [x, y] = await px(-200, 580), k = await scale(), r = Math.max(80 * k + 26, 54); await drag([x, y - r], [x + 80, y + 3]); await shot("start-corner"); }
{ const m = await save(), t = M.setDown(m, "A", SH); check("near the corner, turned right", str(m.starts) === '{"A":[-200,580,-900]}' && t === "A: 6 cm from the left edge, 4 cm from the front, facing right", str(m.starts), t); }
await edit(book().maps[0]); await tool("start"); await move([0, 0], [0, -690]); await shot("start-off");
got.length = 0; check("half off the desk: said, Save is off", await say() === "She doesn't fit there" && await off("#esave"), await say()); await tap("#esave"); check("  nothing sent", saves() === 0);
await poke(await px(200, 0)); check("  still said when something else is selected", (await say()) === "She doesn't fit there: B" && await off("#esave"), await say());
await move([0, -690], [0, -300]); check("  back on: Save is on", !(await off("#esave")), await say()); { const m = await save(); check("  B arrives, facing up", str(m.starts.B) === "[0,-300,0]", str(m.starts)); }

// ---- lines ----
fresh(plain()); await edit(book().maps[0]); await tool("line"); await shot("line-tool");
const stroke = async (n, f) => { await touch("touchStart", [f(0)]); for (let i = 1; i <= n; i++) await touch("touchMove", [f(i / n)]); await touch("touchEnd", []); await sleep(120); };
{ const a = await px(300, -400), b = await px(200, -550), c = await px(0, -700), on = (p, q, u) => [p[0] + (q[0] - p[0]) * u, p[1] + (q[1] - p[1]) * u];
  await stroke(60, u => u < .5 ? on(a, b, 2 * u) : on(b, c, 2 * u - 1)); await shot("line");
  await tap('#ekind [data-k="2"]'); await stroke(20, u => on([a[0] + 60, a[1] + 60], [a[0] - 60, a[1] + 60], u));
  const m = await save(), [l, q] = m.lines, d = (p, x, y) => Math.hypot(p[0] - x, p[1] - y);
  check("an edge, then an obstacle", m.lines.length === 2 && l.k === 3 && q.k === 2, str(m.lines)); check("  where the finger went, thinned", l.p.length >= 3 && l.p.length < 8 && d(l.p[0], 300, -400) < 6 && d(l.p.at(-1), 0, -700) < 6 && l.p.some(p => d(p, 200, -550) < 12), str(l.p)); }
await edit(book().maps[0]); await tool("line"); { const [x, y] = await px(0, 0); await stroke(400, u => [x + 150 * Math.sin(u * 91), y + 100 * Math.cos(u * 67)]); await poke([x, y]);
  const m = await save(); check("a scribble: at most 60 points; a tap draws nothing", m.lines.length === 3 && m.lines[2].p.length <= 60 && m.lines[2].p.length > 20, m.lines.length, m.lines[2]?.p.length); }
await edit(book().maps[0]); await tool("line"); await poke(await px(100, -625)); check("Line on, a tap on a line: how to select it", (await say()).includes("Tap Line again") && !(await js("Editor.changed()")), await say()); await shot("line-hint"); await tool("line");
await edit(book().maps[0]); await poke(await px(100, -625)); check("a tap on a line selects it", (await say()).startsWith("An edge"), await say()); await tap("#edel"); check("  and Delete", (await save()).lines.length === 2);

// ---- erase ----
fresh(plain({ learn: 1 })); wall(100, -300, 120, 300, 2); await edit(book().maps[0], true); await shot("learned");
const ink = async (x, y) => { const [vx, vy, k] = (await js(`document.querySelector("#edit canvas").dataset.view`)).split(",").map(Number); return js(`(()=>{const c=document.querySelector("#edit canvas"),r=c.width/c.clientWidth;return[...c.getContext("2d").getImageData((c.clientWidth/2-(${(y - vy) * k}))*r,(c.clientHeight/2-(${(x - vx) * k}))*r,1,1).data].slice(0,3).reduce((a,b)=>a+b)})()`); };
{ await tool("thing"); await move([0, 0], [-150, 0]); await poke(await px(-290, 600)); const [drawn, learned] = [await ink(-150, 0), await ink(110, 200)]; await tool("erase"); await sleep(60);
  check("Erase on: what's drawn gets faint, what she learned doesn't", await ink(-150, 0) < drawn * .7 && await ink(110, 200) === learned, drawn, await ink(-150, 0), learned, await ink(110, 200)); await shot("erase-on"); await tool("erase"); await tap("#eundo"); await tap("#eundo"); }
{ await tool("erase"); const [x, y] = await px(110, 200), [x2] = await px(110, 0); await touch("touchStart", [[x, y]]); for (let i = 1; i <= 10; i++) await touch("touchMove", [[x + (x2 - x) * i / 10, y]]); await sleep(60); await shot("erase"); await touch("touchEnd", []); await sleep(100);
  await stroke(10, u => [x + (x2 - x) * 1.8 - u * 20, y]); await tap("#eundo"); await shot("erased");
  const m = await save(), e = m.erase; check("erase: a point every 20 mm, the undone stroke isn't in it", (e.length === 10 || e.length === 11) && e.every(p => Math.abs(p[0] - 110) < 4 && p[1] < 205 && p[1] > -5) && e.slice(1).every((p, i) => Math.abs(Math.hypot(p[0] - e[i][0], p[1] - e[i][1]) - 20) < 1.5), str(e));
  check("  drawn shapes stay", rect(m.rects[0]) === rect(DESK));
  await js(`tellHer("m").then(b => { const d = new DataView(b), w = d.getInt16(6, true), h = d.getInt16(8, true), y0 = d.getInt16(4, true), u = new Uint8Array(b, 10), r = []; for (let i = 0; i < w * h; i++) if (u[i >> 2] >> (i % 4 * 2) & 3) r.push(20 * (y0 + Math.floor(i / w)) + 10); window.left = r; })`); await sleep(300);
  const left = await js("left"); check("  gone on her too, the rest is there", left.length > 20 && !left.some(y => y > -10 && y < 210) && left.some(y => y > 230) && left.some(y => y < -40), left.length); }
await edit(plain({ i: 1, name: "Other" })); check("another map: no cells, no Erase", !(await js(`document.querySelector("[data-t=erase]").offsetWidth`)));

// ---- undo ----
fresh(plain()); await edit(book().maps[0]); check("nothing to undo, nothing selected", await off("#eundo") && await off("#edel"));
await tool("thing"); await move([0, 0], [100, 100]); await tool("start"); await tap("#edel"); await tool("line"); { const [x, y] = await px(-150, 0); await drag([x, y], [x + 80, y]); }
const quick = async s => { const [x, y] = await mid(s); await touch("touchStart", [[x, y]]); await sleep(15); await touch("touchEnd", []); await sleep(40); };
for (let i = 0; i < 45; i++) await quick("#elearn");
check("50 changes", await js("Editor.changed()") && await js(`document.querySelector("#elearn").getAttribute("aria-checked")`) === "true");
for (let i = 0; i < 49; i++) await quick("#eundo"); check("  49 back: one is left", !(await off("#eundo")) && await js("Editor.changed()")); await quick("#eundo");
check("  50 back: the beginning", await off("#eundo") && !(await js("Editor.changed()"))); { const m = await save(); check("  as it arrives", str({ ...m, erase: 0 }) === str({ ...plain(), erase: 0 }), str(m)); }

// ---- two fingers ----
await edit(book().maps[0]); await tool("thing"); { const k0 = await scale(), a = await px(0, 0), b = await px(150, 200);
  await touch("touchStart", [a]); for (let i = 1; i <= 5; i++) await touch("touchMove", [[a[0] + (b[0] - a[0]) * i / 5, a[1] + (b[1] - a[1]) * i / 5]]); await sleep(60);
  const under = [b[0] + 50, b[1] + 100]; await touch("touchStart", [b, under]); await sleep(50); const c = [(b[0] + under[0]) / 2, (b[1] + under[1]) / 2];
  for (let i = 1; i <= 5; i++) await touch("touchMove", [[b[0] - 6 * i, b[1] - 12 * i], [under[0] + 6 * i, under[1] + 12 * i]]); await sleep(80); await shot("zoomed");
  const k1 = await scale(); check("two fingers zoom", k1 > k0 * 1.8, k0, k1); await touch("touchEnd", []); await sleep(100);
  const m = await save(); check("  the shape is back where it was", rect(m.rects[1]) === "-100,-100,100,100", rect(m.rects[1])); }
await edit(book().maps[0]); await poke(await px(100, 100)); if (await txt("#esize") !== "20 x 20 cm") await poke(await px(0, 0)); { const k0 = await scale(), a = await px(0, 0), b = [a[0] + 40, a[1] + 60];
  await touch("touchStart", [a]); for (let i = 1; i <= 5; i++) await touch("touchMove", [[a[0] + 8 * i, a[1] + 12 * i]]); await sleep(80); const [lx, ly] = await mid("#esize");
  await touch("touchStart", [b, [lx, ly]]); await sleep(50); for (let i = 1; i <= 6; i++) await touch("touchMove", [[b[0], b[1] + 12 * i], [lx, ly - 12 * i]]); await sleep(80); const k1 = await scale(); await touch("touchEnd", []); await sleep(100);
  const c = await js(`Editor.changed()`); check("the second finger on the size: zooms, the shape is back", k1 > k0 * 1.3 && !c, k0, k1, c);
  const [sx, sy] = await mid("#esize"); await touch("touchStart", [[sx, sy]]); await touch("touchStart", [[sx, sy], [sx, sy + 200]]); for (let i = 1; i <= 6; i++) await touch("touchMove", [[sx, sy + 8 * i], [sx, sy + 200 - 8 * i]]); await sleep(80); const k2 = await scale(); await touch("touchEnd", []); await sleep(300);
  check("  the first one on it too, and the fields stay shut", k2 < k1 * .8 && await js(`document.querySelector("#etype").hidden`), k1, k2);
  await tap("#esize"); check("  a tap on it still opens them", await js(`!document.querySelector("#etype").hidden`)); }
await edit(book().maps[0]); { const [x, y, w] = await mid("#earea"), across = async () => w / await scale();
  const pinch = async (d0, d1) => { const at = d => [[x - d, y], [x + d, y]]; await touch("touchStart", at(d0)); for (let i = 1; i <= 6; i++) await touch("touchMove", at(d0 + (d1 - d0) * i / 6)); await touch("touchEnd", []); await sleep(60); };
  for (let i = 0; i < 4; i++) await pinch(20, 170); const near = await across(); for (let i = 0; i < 6; i++) await pinch(170, 20); const far = await across(); await shot("far"); check("  20 cm to 7 m across", Math.round(near) === 200 && Math.round(far) === 7000, near, far);
  const p0 = await js(`document.querySelector("#edit canvas").dataset.view`); await touch("touchStart", [[x - 50, y], [x + 50, y]]); await touch("touchMove", [[x - 10, y + 40], [x + 90, y + 40]]); await touch("touchEnd", []); await sleep(60); check("  and move", p0 !== await js(`document.querySelector("#edit canvas").dataset.view`) && Math.round(await across()) === 7000);
  await tool("line"); await touch("touchStart", [[x, y]]); for (let i = 1; i < 6; i++) await touch("touchMove", [[x + 10 * i, y]]); await touch("touchStart", [[x + 50, y], [x, y + 90]]); await touch("touchEnd", []); await sleep(60); check("  a line it lands in is gone", !(await js("Editor.changed()"))); }

// ---- she says no ----
const NO = "Not saved. Try again", FULL = "10 maps is the most. Delete one first", CHANGED = "Changed on another phone. Save as a new map?", GONE = "This map was deleted on another phone. Save as a new map?";
fresh(plain()); await edit(book().maps[0]); await tool("thing");
for (const [r, t] of [["moving", "Not while she's moving"], ["full", FULL], ["busy", NO]]) { set({ refuse: r }); await save(); check(`"${r}": said, the drawing stays`, await say() === t && await isOpen() && await js("Editor.changed()"), await say()); }
await shot("refused"); set({ refuse: "moving" }); await save(); await sleep(2300); check('  "moving" goes away once she stands', await say() !== "Not while she's moving", await say());
await save(); set({ st: 3 }); await sleep(500); set({ st: 1 }); await sleep(500); check("  also after a drive", await say() !== "Not while she's moving", await say()); set({ refuse: null });
{ const m = await save(); check("  then it goes", m.rects.length === 2 && !(await isOpen()) && book().maps[0].rects.length === 2); }
fresh(plain({ rev: 4 })); await edit(plain({ rev: 3 })); await tool("thing"); await save(); await sleep(200); await shot("old");
check('"old": asks', await txt("#eask .big") === "Changed on another phone. Save as a new map?" && await isOpen(), await txt("#eask .big"));
const answer = async n => { await calm(); const p = await js(`(()=>{const b=document.querySelectorAll("#eask button")[${n}]?.getBoundingClientRect();return b&&[b.x+b.width/2,b.y+b.height/2]})()`); if (p) await poke(p); await sleep(400); };
await answer(0); check("  Not now: still there, her map as it was", await isOpen() && book().maps.length === 1 && book().maps[0].rects.length === 1);
await save(); await sleep(200); await answer(1); check("  Save as new: two maps, two names", !(await isOpen()) && book().maps.length === 2 && book().maps[1].rects.length === 2 && book().maps[0].rects.length === 1 && book().maps[1].name === "Desk 1 2", str(book().maps.map(m => m.name)));

// deleted on another phone: the same two buttons
fresh(plain({ i: 1, name: "Other" })); set({ cur: 1 }); await edit(plain()); await tool("thing"); await save(); await sleep(200); await shot("deleted");
check("deleted on another phone: asks", await txt("#eask .big") === GONE && await txt("#eask .bar") === "Not nowSave as new" && await isOpen(), await txt("#eask .big"), await say());
await answer(0); check("  Not now: still there, nothing on her", await isOpen() && book().maps.length === 1 && await js("Editor.changed()"));
await save(); await sleep(200); await answer(1); check("  Save as new", !(await isOpen()) && book().maps.length === 2 && book().maps.find(m => m.i !== 1).rects.length === 2, str(book().maps.map(m => [m.i, m.name])));
fresh(); await edit(); set({ refuse: "bad" }); await save(); check("  a new map can't have been deleted", await say() === NO && await js(`document.querySelector("#eask").hidden`), await say()); set({ refuse: null });
// "Save as new" that doesn't work: the drawing is still the map it was
const ten = many10 => Array.from({ length: many10 }, (_, i) => plain({ i, name: "Desk " + (i + 1), rev: 4, learn: 1 }));
fresh(...ten(10)); wall(100, -100, 120, 100, 2); await edit(plain({ rev: 3 }), true); await tool("thing"); await save(); await sleep(200); await answer(1); await shot("full-as-new");
check("Save as new with ten maps: says why", await say() === FULL && await isOpen() && book().maps.length === 10, await say());
check("  still Desk 1, with what she learned", await txt("#ename") === "Desk 1" && await js(`document.querySelector("[data-t=erase]").offsetWidth`) > 0, await txt("#ename"));
{ const m = await save(); check("  Save again: her map 0, so it's asked again", m.i === 0 && m.name === "Desk 1" && m.rev === 3 && await txt("#eask .big") === CHANGED && !(await js(`document.querySelector("#eask").hidden`)), str(m)); }
set({ maps: ten(9) }); await answer(1); check("  one deleted: now it goes, as Desk 1 2", !(await isOpen()) && book().maps.length === 10 && book().maps[9].name === "Desk 1 2" && book().maps[9].rects.length === 2 && book().maps[0].rects.length === 1, str(book().maps.map(m => m.name)));
fresh(...ten(10)); await edit(); await save(); check("a new one with ten maps: the same words", await say() === FULL && await isOpen() && last().i === 255, await say());
for (const more of [false, true]) {
  fresh(plain({ rev: 4 })); await edit(plain({ rev: 3 })); await tool("thing"); await save(); await sleep(200); set({ silent: true }); await answer(1); await sleep(3400); const lost = await say(); set({ silent: false }); await sleep(1800); if (more) await tap("#elearn"); await tap("#esave"); await sleep(1200);
  const q = book().maps; check(`Save as new, the answer is lost${more ? ", drawn on" : ""}: one new map, the old one as it was`, lost === NO && !(await isOpen()) && q.length === 2 && q[0].rects.length === 1 && !q[0].learn && q[1].name === "Desk 1 2" && q[1].rects.length === 2 && q[1].learn === +more, lost, str(q)); }
fresh(plain({ rev: 4 })); await edit(plain({ rev: 3 })); await tool("thing"); await save(); await sleep(200); await js("window.real = saveIt; saveIt = async () => ({ r: 'lost' })"); await answer(1); await js("saveIt = real"); await tap("#esave"); await sleep(600);
check("  it never got there: asks again", await txt("#eask .big") === CHANGED && !(await js(`document.querySelector("#eask").hidden`)) && book().maps.length === 1, await say()); await answer(1); check("    then one new map", !(await isOpen()) && book().maps.length === 2, book().maps.length);

// ---- the answer gets lost ----
fresh(); await edit(); await tool("thing"); set({ silent: true }); await tap("#esave"); await sleep(200); await shot("saving"); check("no answer yet: nothing can be changed", await off("#eundo") && await off("[data-t=thing]") && await js("Editor.changed()")); await sleep(3200);
check("lost: said, the drawing stays", await say() === NO && await isOpen() && book().maps.length === 2, await say(), book().maps.length); const first = book().maps[1];
await tap("#esave"); await sleep(3400); check("  still no answer: still not sent twice", await say() === NO && book().maps.length === 2, await say(), book().maps.length);
set({ silent: false }); await sleep(1800); await tap("#esave"); await sleep(1200); check("  Save again: one map, not two, and not saved a second time", book().maps.length === 2 && str(book().maps[1]) === str(first) && !(await isOpen()) && await js("shut") === 1, first?.rev, str(book().maps.map(m => [m.name, m.rev])));
let before; fresh(); await edit(); set({ silent: true }); await tap("#esave"); await sleep(3400); check("lost, nothing drawn since: counts as changed", await js("Editor.changed()")); set({ silent: false }); await sleep(1800);
await js("window.realAsk = askIt; askIt = async t => t === 'n' ? realAsk(t) : null"); await tap("#esave"); await sleep(900); check("  the list comes, the map doesn't: still not known, not sent", await say() === NO && saves() === 1 && await isOpen(), await say(), saves()); await js("askIt = realAsk"); before = book().maps[1]; await tool("thing"); await tap("#esave"); await sleep(1200);
check("  drawn on in between: the same map, with that", book().maps.length === 2 && book().maps[1].i === before.i && more(revOf(1), before.rev) && book().maps[1].rects.length === 2 && !(await isOpen()), before.rev, str(book().maps));
fresh(plain({ rev: 65535 })); before = book().maps[0]; await edit(before); await tool("thing"); set({ silent: true }); await tap("#esave"); await sleep(3400); set({ silent: false }); await sleep(1800); await tap("#esave"); await sleep(1200);
check("  an old map: not taken for another phone's change", !(await isOpen()) && book().maps.length === 1 && more(revOf(0), before.rev) && book().maps[0].rects.length === 2, before.rev, str(book().maps));
fresh(); await edit(); await js("window.real = saveIt; saveIt = async () => ({ r: 'lost' })"); await tap("#esave"); await sleep(200); check("never got there", await say() === NO && book().maps.length === 1); await js("saveIt = real"); await tap("#esave"); await sleep(900); check("  Save again: it's there, once", book().maps.length === 2 && !(await isOpen()), book().maps.length);

// ---- the dock's spot: what's done to other things leaves it as it came ----
{ const DOCK = [-500, 200, 900], docked = (more = {}) => plain({ rects: [{ k: 1, x0: -700, y0: -700, x1: 300, y1: 700 }], dock: DOCK, ...more }), kept = m => str(m?.dock) === str(DOCK);
  fresh(docked()); await edit(book().maps[0]); await tool("thing"); let m = await save(); check("dock: goes back out as it came", m.rects.length === 2 && kept(m) && kept(book().maps[0]), str(m.dock));
  await edit(book().maps[0]); await tool("thing"); await tool("start"); await tap("#eundo"); await tap("#eundo"); await tap("#elearn"); m = await save(); check("  after an undo", m.rects.length === 2 && m.learn === 1 && !m.starts.A && kept(m), str(m));
  fresh(docked({ rev: 4 })); await edit(docked({ rev: 3 })); await tool("thing"); await save(); await sleep(200); await answer(1); await sleep(300); m = last(); check("  saved as new", m.i === 255 && m.rects.length === 2 && kept(m) && book().maps.length === 2 && kept(book().maps[1]), str(m));
  fresh(docked()); const was = revOf(0); await edit(book().maps[0]); await tool("thing"); set({ silent: true }); await tap("#esave"); await sleep(3400); set({ silent: false }); await sleep(1800); await tool("thing"); await tap("#esave"); await sleep(1200);
  m = last(); check("  after a lost answer, and drawn on", saves() === 2 && m.rects.length === 3 && kept(m) && kept(book().maps[0]) && revOf(0) === was + 2 && !(await isOpen()), saves(), was, revOf(0), str(m)); }

// ---- her dock, moved and turned like a start point ----
{ const AT = [-103, -207, 37], docked = (dock = AT, more = {}) => plain({ dock, ...more });
  const open = async (...a) => { fresh(docked(...a)); await edit(book().maps[0]); };
  const dk = () => str(last()?.dock), send = async () => { await save(); return dk(); }, chosen = async () => (await say()).includes("The dock has moved here");
  const knobAt = async ([x, y, h]) => { const [px0, py0] = await px(x, y), a = h * Math.PI / 1800, r = Math.max(80 * await scale() + 26, 54); return [px0 - r * Math.sin(a), py0 - r * Math.cos(a)]; };
  const turnTo = async (from, h) => { const [x, y] = await px(from[0], from[1]), a = h * Math.PI / 1800; await drag(await knobAt(from), [x - 80 * Math.sin(a), y - 80 * Math.cos(a)]); };
  // the colour on the canvas at a point of the map, and what a theme's colour would be there
  const col = async (x, y) => { const [X, Y] = await px(x, y); return js(`(()=>{const c=document.querySelector("#edit canvas"),b=c.getBoundingClientRect(),r=c.width/b.width;return"#"+[...c.getContext("2d").getImageData(Math.round((${X}-b.left)*r),Math.round((${Y}-b.top)*r),1,1).data].slice(0,3).map(v=>v.toString(16).padStart(2,"0")).join("").toUpperCase()})()`); };
  const as = s => js(`(${s}).slice(0,7).toUpperCase()`), WALL = [-268, -300];      // 68 mm behind a dock at -200, -300 that looks up

  await open([-200, -300, 0]); await shot("dock"); check("dock: drawn, in the grey of the start points' kind", await col(...WALL) === await as("T.mutedS"), await col(...WALL));
  await poke(await px(-200, -300)); await shot("dock-selected"); check("  a tap selects it: how to put the real one there", await chosen() && (await say()).startsWith("Put the real dock like this"), await say());
  check("  in the selected colour, no Delete, nothing changed", await col(...WALL) === await as("seenAs(T.ok)") && await off("#edel") && await off("#eundo") && !(await js("Editor.changed()")), await col(...WALL));
  await tap("#eback"); check("  leaves without asking", !(await isOpen()));
  await open(); await poke(await px(AT[0], AT[1])); await poke(await knobAt(AT)); check("tapped, its knob too: sent as it was", await send() === str(AT), dk());

  await open(); await move([AT[0], AT[1]], [AT[0], AT[1] + 300]); check("dragged: moved at once, selected", await chosen() && await js("Editor.changed()"), await say()); await shot("dock-moved");
  check("  Save sends the new spot, to the cm, the heading exactly as it was", await send() === "[-100,90,37]" && str(book().maps[0].dock) === "[-100,90,37]", dk());
  await open(); await poke(await px(AT[0], AT[1])); await turnTo(AT, 900); await shot("dock-turned"); check("turned by the knob: x and y exactly as they were", await send() === "[-103,-207,900]", dk());
  await open(); await poke(await px(AT[0], AT[1])); await turnTo(AT, -900); await move([AT[0], AT[1]], [AT[0] + 100, AT[1]]); await tap("#eundo"); check("Undo takes back the move", await send() === "[-103,-207,-900]", dk());
  await open(); await move([AT[0], AT[1]], [0, 300]); await tap("#eundo"); check("  and all of it: nothing to lose, no more Undo", !(await js("Editor.changed()")) && await off("#eundo"));
  check("  sent as it came", await send() === str(AT), dk());
  await open(); await move([AT[0], AT[1]], [0, 300]); await tap("#eback"); check("moved: Leave without saving?", await isOpen() && await txt("#eask .big") === "Leave without saving?"); await answer(0); check("  left: hers as it was", str(book().maps[0].dock) === str(AT) && saves() === 0);
  await open(); set({ silent: true }); await move([AT[0], AT[1]], [0, 300]); await tap("#esave"); await sleep(3400); set({ silent: false }); await sleep(1800); await move([0, 300], [0, 400]); await tap("#esave"); await sleep(1200);
  check("only the dock, the answer lost, moved again: one map, with the last spot", !(await isOpen()) && book().maps.length === 1 && str(book().maps[0].dock) === "[0,400,37]", str(book().maps[0].dock), await say());
  fresh(docked(AT, { rev: 4 })); await edit(docked(AT, { rev: 3 })); await move([AT[0], AT[1]], [0, 300]); await save(); await sleep(200); await answer(1); await sleep(900);
  check("Save as a new map: the moved dock in it, the old one as it was", book().maps.length === 2 && str(book().maps[1].dock) === "[0,300,37]" && str(book().maps[0].dock) === str(AT), str(book().maps.map(m => m.dock)));

  // a start point on top of it: each can be picked, and each moves alone
  const both = () => open([-100, -200, 0], { starts: { A: [-100, -200, 0] } }), isA = async () => /^(Put her on )?A[:,]/.test(await say());
  await both(); await poke(await px(-100, -200)); await shot("dock-under-A"); check("a start point on the dock: first the start point", await isA(), await say());
  await poke(await px(-100, -200)); check("  tapped again: the dock", await chosen(), await say()); await poke(await px(-100, -200)); check("  and again: the start point", await isA(), await say());
  await move([-100, -200], [0, 200]); { const m = await save(); check("  the selected start point moves alone", str(m.starts.A) === "[0,200,0]" && str(m.dock) === "[-100,-200,0]", str(m.starts), str(m.dock)); }
  await both(); await poke(await px(-100, -200)); await poke(await px(-100, -200)); await move([-100, -200], [0, 200]);
  { const m = await save(); check("  the selected dock moves alone", str(m.starts.A) === "[-100,-200,0]" && str(m.dock) === "[0,200,0]", str(m.starts), str(m.dock)); }

  // room in front of it (280 mm out, DOCK_OUT in map.c) and a desk under it. Said, in the warning colour, but Save works
  const warned = async (why, dock, more) => { await open(dock, more); const t = await say(); const no = await js(`document.querySelector("#einfo").classList.contains("no")`);
    check(`${why[0]}: said, Save still works`, t === why[1] && no && !(await off("#esave")), t); };
  const ROOM = "No room for her in front of the dock", OFF = "Her dock isn't on a desk";
  await warned(["the desk ends in front of it", ROOM], [100, 0, 0]); await shot("dock-no-room"); check("  the dock in the warning colour", await col(32, 0) === await as("seenAs(T.caution)"), await col(32, 0));
  await poke(await px(100, 0)); check("  still said when it's selected", await say() === ROOM, await say()); check("  and it's sent", await send() === "[100,0,0]" && !(await isOpen()), dk());
  await warned(["something in front of it", ROOM], [-200, -300, 0], { rects: [DESK, { k: 2, x0: 100, y0: -350, x1: 150, y1: -250 }] });
  await warned(["off the desk", OFF], [360, 0, 1800]); await shot("dock-off-desk");
  await open([360, 0, 1800]); await move([360, 0], [200, 0]); check("  dragged back onto it: the warning goes", await chosen(), await say());
  await open([-227, -612, 0]); check("73 mm from the desk's edge, as a real one: no warning", !(await js(`document.querySelector("#einfo").classList.contains("no")`)), await say());
  await open([0, 0, 0], { rects: [] }); check("no desk drawn: nothing to be off", !(await js(`document.querySelector("#einfo").classList.contains("no")`)), await say());

  await open(null); await poke(await px(-100, -200)); check("no dock: nothing there, the desk is what was tapped", await txt("#esize") === "140 x 60 cm" && !(await say()).includes("dock") && !(await js("Editor.changed()")), await say()); check("  sent without", await send() === "null", dk());

  // the map's limits, and in sight when it's off the desks
  await open([2950, 2950, 37], { rects: [{ k: 1, x0: 2400, y0: 2400, x1: 3000, y1: 3000 }] }); await move([2950, 2950], [3200, 3300]); check("no further than the map goes", await send() === "[3000,3000,37]", dk());
  await open([900, 0, 0]); { const [, y] = await px(900, 0), [, cy, , ch] = await mid("#earea"); check("a dock off the desks is in sight", y > cy - ch / 2, y); }

  // the words fit on a small phone, and an own theme
  for (const [w, h] of [[390, 844], [320, 568]]) { await size(w, h); await open([-200, -300, 0], { starts: { A: [0, 300, 0] } }); await shot(`dock-${w}`);
    await poke(await px(-200, -300)); await shot(`dock-${w}-selected`);
    check(`${w}: the dock's words fit`, await chosen() && await js(`document.querySelector("#esay").getBoundingClientRect().height<=document.querySelector("#einfo").getBoundingClientRect().height`), await js(`document.querySelector("#esay").getBoundingClientRect().height`)); }
  await size(390, 844);
  await js(`THEMES.dockown=Theme.make(["#2B1420","#FFD9B0","#4A2436","#FF8800","#FFB347","#FF5A5A"])`); set({ th: "dockown" }); await sleep(500);
  await open([-200, -300, 0]); await shot("dock-own-theme"); check("own theme: drawn in its grey", await col(...WALL) === await as("T.mutedS") && await js("theme") === "dockown", await col(...WALL), await as("T.mutedS"));
  await poke(await px(-200, -300)); await shot("dock-own-theme-selected");
  await open([100, 0, 0]); await shot("dock-own-theme-no-room"); set({ th: "appy" }); await sleep(500);
  // a wobble is a tap, a second finger takes a drag back, and a map with no dock key at all
  const wobble = async p => { await touch("touchStart", [p]); await sleep(30); for (const d of [[3, 3.9], [-4.9, 0], [0, -4.9]]) await touch("touchMove", [[p[0] + d[0], p[1] + d[1]]]); await touch("touchEnd", []); await sleep(150); };
  await open(); await wobble(await px(AT[0], AT[1])); check("5 px of wobble on the dock selects it, no more", await chosen() && !(await js("Editor.changed()")), await say());
  await wobble(await knobAt(AT)); check("  on its knob too", await chosen() && !(await js("Editor.changed()")) && await off("#eundo")); check("  sent as it was", await send() === str(AT), dk());
  await open(); { const a = await px(AT[0], AT[1]), to2 = [a[0] + 60, a[1] + 40]; await touch("touchStart", [a]); for (let i = 1; i <= 5; i++) await touch("touchMove", [[a[0] + 12 * i, a[1] + 8 * i]]);
    await touch("touchStart", [to2, [a[0] - 90, a[1] - 90]]); await touch("touchMove", [to2, [a[0] - 120, a[1] - 120]]); await touch("touchEnd", []); await sleep(200);
    check("a second finger: the dock's drag is taken back", !(await js("Editor.changed()")) && await off("#eundo")); check("  sent as it was", await send() === str(AT), dk()); }
  { const bare = plain(); delete bare.dock; got.length = 0; await js(`openIt(${str(bare)}, [], false)`); await sleep(350);
    await tool("thing"); await tap("#eundo"); check("no dock key: opens, nothing to lose after an undo", !(await js("Editor.changed()")) && errors.length === 0, errors); await tool("thing"); check("  sent without", await send() === "null" && last().rects.length === 2, dk()); }

  // the selected dock's knob lies over a start point
  await open([-200, -300, 0]); { const over = -200 + Math.round(((await px(-200, -300))[1] - (await knobAt([-200, -300, 0]))[1]) / await scale());
    await open([-200, -300, 0], { starts: { A: [over, -300, 0] } }); await poke(await px(-200, -300)); await shot("dock-knob-over-A");
    const [x, y] = await knobAt([-200, -300, 0]), c = await js(`(()=>{const v=document.querySelector("#edit canvas"),b=v.getBoundingClientRect(),r=v.width/b.width;return"#"+[...v.getContext("2d").getImageData(Math.round((${x}-9-b.left)*r),Math.round((${y}+3-b.top)*r),1,1).data].slice(0,3).map(v=>v.toString(16).padStart(2,"0")).join("").toUpperCase()})()`);
    check("the selected dock's knob is drawn over a start point", await chosen() && c === await as("seenAs(T.ok)"), c, await say()); }

  // she stands in it: it stays where it is, or her next trip would turn inside the real one
  const D = [-200, -300, 0], SHE = "She's in her dock. Drive her out to move it", at = (x, y, h, more = {}) => set({ x, y, h, lost: 0, st: 1, nav: 0, td: 0, ...more });
  const inIt = async (dock = D, more) => { fresh(docked(dock, more)); at(...dock); await sleep(300); await edit(book().maps[0]); await sleep(500); };
  await inIt(); await poke(await px(-200, -300)); await shot("dock-parked"); check("she's in it: it's selected, and says why it stays", await say() === SHE, await say());
  { const [x, y] = await knobAt(D); check("  no knob", await js(`(()=>{const v=document.querySelector("#edit canvas"),b=v.getBoundingClientRect(),r=v.width/b.width;return[...v.getContext("2d").getImageData(Math.round((${x}-9-b.left)*r),Math.round((${y}+3-b.top)*r),1,1).data].slice(0,3).join()})()`) !== "46,196,182"); }
  await move([-200, -300], [0, 300]); check("  dragged: as it was", !(await js("Editor.changed()")) && await off("#eundo") && await say() === SHE, await say()); await turnTo(D, 900); check("  turned at the knob's place: as it was", !(await js("Editor.changed()")) && await off("#eundo"));
  await tool("thing"); check("  the rest can be drawn and saved", await send() === str(D) && !(await isOpen()), dk());
  fresh(docked(D)); at(0, 300, 0); await sleep(300); await edit(book().maps[0]); await sleep(500); await move([-200, -300], [-200, -100]); at(...D); await sleep(500);
  check("moved, then she got into the real one: said", await say() === SHE, await say()); got.length = 0; await tap("#esave"); await sleep(300); check("  Save says it, sends nothing", await say() === SHE && saves() === 0 && await isOpen() && str(book().maps[0].dock) === str(D), await say(), saves());
  at(0, 300, 0); await sleep(500); check("  driven out: it moves again", await say() !== SHE); check("  and is sent", await send() === "[-200,-100,0]" && !(await isOpen()), dk());
  fresh(docked(D)); at(0, 300, 0); await sleep(300); await edit(book().maps[0]); await sleep(500); await move([-200, -300], [-200, -100]); at(...D); await sleep(500); await tap("#eundo"); check("  or Undo, and Save works", await send() === str(D) && !(await isOpen()), dk());
  fresh(docked(D)); at(0, 300, 0); await sleep(300); await edit(book().maps[0]); await sleep(500); { const a = await px(-200, -300); await touch("touchStart", [a]); for (let i = 1; i <= 5; i++) await touch("touchMove", [[a[0] + 12 * i, a[1]]]); at(...D); await sleep(500);
    await touch("touchMove", [[a[0] + 90, a[1]]]); await touch("touchEnd", []); await sleep(200); check("she gets in under the finger: the drag is taken back", !(await js("Editor.changed()")) && await off("#eundo")); await poke(await px(-200, -300)); check("  and it says why", await say() === SHE, await say()); }
  // how near counts: map.c's in_dock()
  { fresh(docked([0, 0, 900])); await edit(book().maps[0]); await sleep(500); const is = async (x, y, h, more) => { at(x, y, h, more); await sleep(250); return js("!!window.parkedIn?.(0)"); };
    const yes = [[0, 0, 900], [0, 254, 900], [0, -59, 900], [44, 100, 900], [-44, 100, 900], [0, 0, 1149], [0, 0, 651]], no = [[0, 256, 900], [0, -61, 900], [46, 100, 900], [-46, 100, 900], [0, 0, 1151], [0, 0, 649]];
    const a = [], b = []; for (const p of yes) a.push(await is(...p)); for (const p of no) b.push(await is(...p));
    check("in it: 60 mm behind to 255 out, 45 to a side, 25 degrees", a.every(v => v) && !b.some(v => v), str(a), str(b));
    await open([0, 0, 1800]); await sleep(300); check("  turned past half round", await is(0, 0, -1790));
    await open([0, 0, 900]); await sleep(300);
    check("  not when she's lost", !(await is(0, 0, 900, { lost: 1 })));
    check("  docked by her own report, wherever she counts herself", await is(400, 400, 0, { st: 4, td: 1, nav: 2 }));
    check("  not at the end of any other way", !(await is(400, 400, 0, { st: 4, td: 0, nav: 2 })));
    fresh(docked(D), docked(D, { i: 1 })); set({ cur: 1 }); at(...D); await edit(book().maps[0]); await sleep(600); check("  not on another map than she's on", !(await js("!!window.parkedIn?.(0)"))); await poke(await px(-200, -300)); check("  so that one's dock moves", await chosen(), await say()); }
  // through the page's own Edit
  fresh(docked(D)); at(...D); await sleep(500); await js("Editor.close()"); await js(`show("maps");edit(0)`); await sleep(900); await poke(await px(-200, -300)); check("opened from her maps: the same", await say() === SHE, await say()); await tap("#eback"); await sleep(300);
  at(0, 0, 0); await sleep(300); await prep(); }

// ---- she starts to move ----
fresh(plain()); await edit(book().maps[0]); await tool("thing"); { const a = await px(0, 0); await touch("touchStart", [a]); for (let i = 1; i < 6; i++) await touch("touchMove", [[a[0] + 10 * i, a[1]]]);
  set({ st: 3, f: 2 }); await sleep(500); await shot("moving"); check("she drives: said, everything off", await say() === "Not while she's moving" && await off("#esave") && await off("#eundo") && await off("#edel") && await off("#elearn") && await off("[data-t=desk]"), await say());
  await touch("touchMove", [[a[0] + 90, a[1]]]); await touch("touchEnd", []); await sleep(80); await drag(a, [a[0] + 60, a[1]]);
  got.length = 0; await tap("#esave"); check("  Save sends nothing", saves() === 0); set({ st: 1, f: 0 }); await sleep(500);
  check("she stands: it goes on where it was", !(await off("#esave")) && await txt("#esize") === "20 x 20 cm", await say()); const m = await save(); check("  the shape is where it was", rect(m.rects[1]) === "-100,-100,100,100", rect(m.rects[1])); }

// ---- leaving ----
await edit(book().maps[0]); await tap("#eback"); check("no changes: Maps leaves at once", !(await isOpen()) && await js("shut") === 1);
await edit(book().maps[0]); await tool("thing"); await tap("#eback"); await shot("leave"); check("changes: asks", await txt("#eask .big") === "Leave without saving?" && await txt("#eask .bar") === "LeaveStay", await txt("#eask .bar"));
await answer(1); check("  Stay", await isOpen() && await js("Editor.changed()") && await js("shut") === 0);
await js("history.back()"); await sleep(300); check("  the phone's back button asks too", await isOpen() && await js(`!document.querySelector("#eask").hidden`)); await answer(0); check("  Leave: closed, told once, nothing sent", !(await isOpen()) && await js("shut") === 1 && saves() === 0 && !(await js("Editor.changed()")), await isOpen(), await js("shut"), saves());

// ---- as much as she can hold ----
const many = (n, f) => Array.from({ length: n }, (_, i) => f(i)), full = plain({ rects: [DESK, ...many(39, i => ({ k: 2, x0: 0, y0: i * 10, x1: 10, y1: i * 10 + 10 }))], lines: many(24, i => ({ k: 3, p: [[250, i * 10], [250, i * 10 + 9]] })), starts: Object.fromEntries([..."ABCDEF"].map((c, i) => [c, [-200, 400 - 160 * i, 0]])) });
fresh(full); await edit(book().maps[0]); await shot("full");
for (const [t, w] of [["desk", "40 shapes is the most"], ["thing", "40 shapes is the most"], ["line", "24 lines is the most"], ["start", "6 start points is the most"]]) { await tool(t); check(`${t}: ${w}`, (await say()).startsWith(w) && !(await js("Editor.changed()")), await say()); }
fresh(plain({ lines: many(10, i => ({ k: 2, p: many(i ? 60 : 58, j => [j, i * 20]) })) })); await edit(book().maps[0]); await tool("line"); { const [x, y] = await px(-200, 0); await stroke(30, u => [x + 60 * u, y + 20 * Math.sin(u * 9)]); }
check("600 points is the most", (await say()).startsWith("600 points is the most") && !(await js("Editor.changed()")), await say());

// ---- every button on the screen, big enough, none on another ----
fresh(plain({ name: "WWWWWWWWWWWWWWWW", starts: { A: [-201, 581, -900], B: [0, 0, 450] }, rects: [DESK, { k: 2, x0: 100, y0: -500, x1: 250, y1: -50 }] })); wall(-100, -300, -80, 300, 3);
for (const [w, h] of [[320, 568], [390, 844], [844, 390], [568, 320]]) {
  await size(w, h); await edit(book().maps[0], true); await tool("line"); await shot(`fits-${w}-line`);
  const b = await js(`[...document.querySelectorAll("#edit button")].filter(b => b.offsetWidth).map(b => { const r = b.getBoundingClientRect(); return [b.textContent, r.left, r.top, r.right, r.bottom, b.scrollWidth > b.clientWidth]; })`);
  const wrong = b.filter(([, l, t, r, q, cut]) => l < 0 || t < 0 || r > w || q > h || q - t < 43.9 || r - l < 43.9 || cut), on = b.filter((p, i) => b.some((q, j) => i !== j && p[1] < q[3] - .5 && q[1] < p[3] - .5 && p[2] < q[4] - .5 && q[2] < p[4] - .5));
  check(`${w} x ${h}: every button on the screen`, b.length === 12 && !wrong.length && !on.length, b.length, str(wrong), str(on));
  await tool("line"); await poke(await px(-201, 581)); await shot(`fits-${w}`);
  const [, , aw, ah] = await mid("#earea"); check("  and room to draw", aw >= 250 && ah >= 180, aw, ah);
  const cut = await js(`(()=>{const e=document.querySelector("#esay"),i=document.querySelector("#einfo");return e.getBoundingClientRect().height-i.getBoundingClientRect().height})()`); check("  the longest words fit", cut <= 0, cut, await say());
  await js("Editor.leave()"); await sleep(100); }
await size(390, 844);
// a whole 6 m desk, however the phone is held
fresh(plain({ rects: [{ k: 1, x0: -3000, y0: -3000, x1: 3000, y1: 3000 }] }));
for (const [w, h] of [[844, 390], [568, 320], [390, 844], [320, 568]]) { await size(w, h); await edit(book().maps[0]); const [cx, cy, cw, ch] = await mid("#earea"), [l, t] = await px(3000, 3000), [r, b] = await px(-3000, -3000);
  check(`${w} x ${h}: 6 x 6 m in sight`, l > cx - cw / 2 && r < cx + cw / 2 && t > cy - ch / 2 && b < cy + ch / 2, l, t, r, b); if (w === 844) await shot("deep-844"); }
await size(390, 844); fresh(plain({ starts: { A: [-201, 581, -900] } }));
// turned while drawing: nothing is lost
await edit(book().maps[0]); await tool("thing"); await size(844, 390); await sleep(300); check("phone turned: the drawing is still there", await js("Editor.changed()") && await txt("#esize") === "20 x 20 cm"); await size(390, 844);
for (const t of ["fifi", "system", "appy-mono", "appy"]) { set({ th: t }); await sleep(500); if (t !== "appy") await shot("theme-" + t); }

// names are only ever text
await edit(plain({ name: "<b>x</b>" })); check("a name is text", await txt("#ename") === "<b>x</b>");
const file = fs.readFileSync(path.join(path.dirname(fileURLToPath(import.meta.url)), "editor.js"), "utf8");
check("no line of its own to her", !file.includes("WebSocket"));
check("goes into the page", !/<\/script|<!--/i.test(file) && file.length < 37000, file.length);
check("no page errors", errors.length === 0, errors);
await end();
