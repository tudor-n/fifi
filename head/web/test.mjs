// The phone page in a real (headless) Chrome with real touches, against mock.mjs:  node web/test.mjs OUTDIR
import { spawn } from "node:child_process"; import fs from "node:fs"; import os from "node:os"; import path from "node:path";
process.argv[2] ??= os.tmpdir(); const out = process.argv[2]; process.argv[2] = "8124";
const { her, got, set, server, wall } = await import("./mock.mjs");
fs.mkdirSync(out, { recursive: true });
const prof = fs.mkdtempSync(path.join(os.tmpdir(), "fifi-chrome-"));
const chrome = spawn("google-chrome", ["--headless=new", "--remote-debugging-port=9333", "--user-data-dir=" + prof, "--no-first-run", "about:blank"], { stdio: "ignore" });
const sleep = ms => new Promise(r => setTimeout(r, ms));
let tabs; for (let i = 0; i < 50 && !tabs; i++) { await sleep(200); tabs = await fetch("http://127.0.0.1:9333/json").then(r => r.json()).catch(() => 0); }
const ws = new WebSocket(tabs.find(t => t.type === "page").webSocketDebuggerUrl); await new Promise(r => ws.onopen = r);
let id = 0; const wait = {}, errors = [];
ws.onmessage = e => { const m = JSON.parse(e.data); if (m.id) wait[m.id](m); else if (m.method === "Runtime.exceptionThrown") errors.push(m.params.exceptionDetails.exception?.description || m.params.exceptionDetails.text); else if (m.method === "Runtime.consoleAPICalled" && m.params.type === "error") errors.push(JSON.stringify(m.params.args)); };
const cdp = (method, params = {}) => new Promise(r => { wait[++id] = m => { if (m.error) console.log(method, m.error); r(m.result); }; ws.send(JSON.stringify({ id, method, params })); });
const js = async s => (await cdp("Runtime.evaluate", { expression: s, returnByValue: true, awaitPromise: true })).result.value;
const size = (w, h) => cdp("Emulation.setDeviceMetricsOverride", { width: w, height: h, deviceScaleFactor: 2, mobile: true });
const shot = async n => fs.writeFileSync(path.join(out, n + ".png"), Buffer.from((await cdp("Page.captureScreenshot", { format: "png" })).data, "base64"));
const touch = (type, pts) => cdp("Input.dispatchTouchEvent", { type, touchPoints: pts.map(([x, y], id) => ({ x, y, id })) });
const mid = s => js(`(()=>{const b=document.querySelector(${JSON.stringify(s)}).getBoundingClientRect();return[b.x+b.width/2,b.y+b.height/2,b.width,b.height]})()`);
const tap = async s => { const [x, y] = await mid(s); await touch("touchStart", [[x, y]]); await sleep(40); await touch("touchEnd", []); await sleep(350); };
let bad = 0; const check = (w, ok, ...i) => { bad += !ok; console.log(ok ? "ok  " : "FAIL", w, ...i); };
await cdp("Runtime.enable"); await cdp("Page.enable"); await cdp("Emulation.setTouchEmulationEnabled", { enabled: true, maxTouchPoints: 5 });
await size(390, 844); await cdp("Page.navigate", { url: "http://localhost:8124/" }); await sleep(1500);
const txt = s => js(`document.querySelector(${JSON.stringify(s)}).textContent`);
check("home: ready, battery", await txt("#hbig") === "Ready when you are" && await txt("#batt") === "55%", await txt("#hbig"), await txt("#batt")); await shot("home");
check("nothing sent to her by just looking", got.length === 0, got);
// settings: volume and brightness (her side: head/main/net.c)
{ const val = s => js(`document.querySelector("${s}").getAttribute("aria-valuenow")`), off = s => js(`document.querySelector("${s}").getAttribute("aria-disabled")`);
  got.length = 0; await tap("#toSet"); await shot("settings"); check("settings opens, nothing sent", await js("scr") === "settings" && got.length === 0, got);
  check("  her values", await txt("#volv") === "100 %" && await txt("#lightv") === "100 %", await txt("#volv"), await txt("#lightv"));
  const [x, y, w] = await mid("#vol"), at = q => [x + w * (q - .5), y];
  got.length = 0; await touch("touchStart", [at(.5)]); for (let i = 1; i <= 12; i++) { await sleep(30); await touch("touchMove", [at(.5 - .25 * i / 12)]); }
  check("dragging: at most 10 a second, none says it", got.length >= 2 && got.length <= 6 && got.every(g => /^v,\d+,0$/.test(g)), got);
  set({ vol: 90 }); await sleep(400); check("  her value doesn't move it under the finger", await val("#vol") === "25", await val("#vol")); set({ vol: 25 });
  await touch("touchEnd", []); await sleep(300);
  check("lift: one last message, says it", got.at(-1) === "v,25,1" && got.filter(g => g.endsWith(",1")).length === 1 && her.vol === 25, got);
  set({ vol: 90 }); await sleep(300); const held = await val("#vol"); await sleep(1100); check("  her values wait 1 s after the lift", held === "25" && await val("#vol") === "90", held, await val("#vol"));
  const [lx, ly, lw] = await mid("#light"); got.length = 0; await touch("touchStart", [[lx, ly]]); await sleep(150); await touch("touchMove", [[lx - lw, ly]]); await sleep(150); await touch("touchEnd", []); await sleep(300);
  check("brightness stops at 10", got.at(-1) === "b,10" && her.li === 10 && await txt("#lightv") === "10 %", got);
  set({ vol: 70 }); await sleep(1500); check("set on her screen: follows", await txt("#volv") === "70 %" && await val("#vol") === "70", await txt("#volv"));
  const key = async k => { for (const type of ["keyDown", "keyUp"]) await cdp("Input.dispatchKeyEvent", { type, key: k, code: k }); await sleep(250); };
  await js(`document.querySelector("#vol").focus()`); got.length = 0; await key("ArrowRight"); check("arrow keys: 5 more, says it", got.at(-1) === "v,75,1" && got.length <= 2, got);
  await key("ArrowDown"); check("  and 5 less", got.at(-1) === "v,70,1" && await txt("#volv") === "70 %", got);
  await sleep(1100); set({ vol: 0 }); await sleep(500); check("volume 0 says Off", await txt("#volv") === "Off", await txt("#volv"));
  set({ vol: undefined, li: undefined }); await sleep(500);
  check("older firmware: no undefined, sliders off", !(await js("document.querySelector('#settings').textContent")).includes("undefined") && await off("#vol") === "true" && await off("#light") === "true", await txt("#volv"), await txt("#lightv"));
  set({ vol: 70, li: 100 }); await sleep(500); check("  back", await off("#vol") === "false" && await txt("#volv") === "70 %", await txt("#volv"));
  await size(320, 568); await sleep(300); await shot("settings-small"); check("small phone: no sideways scrolling", await js("[...document.querySelectorAll('#settings *')].every(e=>e.getBoundingClientRect().right<=320)")); await size(390, 844); await sleep(300);
  set({ silent: true }); await sleep(2200); check("she's gone: sliders off", await off("#vol") === "true" && await off("#light") === "true");
  got.length = 0; await tap("#vol"); check("  no reaction", got.length === 0 && await val("#vol") === "70", got, await val("#vol")); await shot("settings-offline"); set({ silent: false }); await sleep(2000);
  // she drives while Settings is open: the same Stop as on home, and the sliders stay where they are
  const hid = () => js(`document.querySelector("#sstop").hidden`), places = async () => JSON.stringify([await mid("#vol"), await mid("#light")]);
  const before = await places(); check("she stands: no Stop on settings", await hid() === true);
  set({ x: 0, y: 0, h: 0, why: 0 }); await js(`say("r,1,0,0,300,0")`); await sleep(500);
  check("on a route: Stop, same words as home, sliders don't move", await hid() === false && await txt("#sstop") === await txt("#hstop") && await places() === before, before, await places()); await shot("settings-stop");
  for (const [w, h] of [[320, 568], [844, 340]]) { await size(w, h); await sleep(300); const [, y, , bh] = await mid("#sstop"); check(`  all of it on a ${w} x ${h} screen`, y - bh / 2 >= 0 && y + bh / 2 <= h && bh === 64, y, bh); if (h < 480) await shot("settings-stop-sideways"); }
  await size(390, 844); await sleep(300); got.length = 0; await tap("#sstop");
  check("  a tap sends s, she stops, it goes away", got.join() === "s" && her.st === 1 && await hid() === true, got, her.st);
  set({ x: 0, y: 0, h: 0, why: 0 });
  await tap("#sclose"); check("Close goes home", await js("scr") === "home"); }
await tap("#toDrive"); await sleep(300); await shot("drive-upright"); got.length = 0;
check("drive opens, still nothing sent", got.length === 0 && await js("scr") === "drive");
const last = () => (got.at(-1) || "").split(",").slice(1).map(Number);
{ // upright phone: the stage is turned, "up" on the stage = to the right on the phone
  const [x, y, w, h] = await mid("#thr"); check("turned: throttle lies on its side", w > h, w, h);
  await touch("touchStart", [[x, y]]); await touch("touchMove", [[x + 60, y]]); await sleep(700);
  check("push = forward", last()[0] > 80 && last()[1] === 0 && her.x > 20, last(), her.x);
  await touch("touchEnd", []); await sleep(200); check("let go = 0", last()[0] === 0 && last()[1] === 0, last());
}
await size(844, 390); await sleep(400);
{ const [x, y] = await mid("#thr"), [a, b] = await mid("#str"); await touch("touchStart", [[x, y]]); await touch("touchStart", [[x, y], [a, b]]);
  await touch("touchMove", [[x, y - 50], [a - 30, b]]); await sleep(1200); await shot("drive");
  check("two thumbs: forward + left", last()[0] > 40 && last()[1] < -30 && her.h > 100, last(), her.h);
  const n = got.length; await sleep(1000); check("about 20 frames a second", got.length - n > 15 && got.length - n < 26, got.length - n);
  await touch("touchMove", [[x, y - 300], [a, b]]); await sleep(300); check("never more than 100", last()[0] === 100, last());
  await touch("touchCancel", []); await sleep(200); check("touch cancelled = 0", last()[0] === 0 && last()[1] === 0, last()); }
await tap('#drive [data-m="2"]'); { const [x, y] = await mid("#thr"); await touch("touchStart", [[x, y]]); await touch("touchMove", [[x, y - 40]]); await sleep(150); check("Normal speed is sent", last()[2] === 2, last());
  await js("window.dispatchEvent(new Event('blur'))"); await sleep(150); const n = got.length; await sleep(300); check("app in the background = 0 and quiet", got.length === n && last()[0] === 0, last()); await touch("touchEnd", []); }
set({ x: 0, y: 0, h: 0 }); { const [x, y] = await mid("#thr"); await touch("touchStart", [[x, y]]); await touch("touchMove", [[x, y - 80]]); await sleep(3500); check("edge is said", (await txt("#warn")).startsWith("Edge under her left"), await txt("#warn")); await shot("drive-edge"); await touch("touchEnd", []); }
// the safety switch
const sw = () => js(`document.querySelector("#safe").getAttribute("aria-checked")`);
{ check("safety is on, frames say so", await sw() === "true" && last()[2] === 2, last()); set({ x: 0, y: 0, h: 0, why: 0, l: 0 });
  await tap("#safe"); check("  off: said on the screen", await sw() === "false" && (await txt("#warn")).startsWith("Safety is off"), await txt("#warn"));
  const [x, y] = await mid("#thr"), [a, b] = await mid("#safe"); await touch("touchStart", [[x, y]]); await touch("touchMove", [[x, y - 80]]); await sleep(3500); await shot("drive-unsafe");
  check("  off: sent with every frame, drives over the edge", last()[2] === 6 && her.x > 500, last(), her.x);
  await touch("touchStart", [[x, y - 80], [a, b]]); await sleep(60); await cdp("Input.dispatchTouchEvent", { type: "touchEnd", touchPoints: [{ x: a, y: b, id: 1 }] }); await sleep(300);
  check("  back on with the other thumb, while driving", await sw() === "true" && last()[2] === 2 && last()[0] === 100, last()); await touch("touchEnd", []); await sleep(200);
  await tap("#safe"); check("  off again", await sw() === "false"); await tap("#dx"); await sleep(400); await tap("#toDrive"); await sleep(400); check("  Drive opened again: on", await sw() === "true"); await size(844, 390); await sleep(300); await shot("drive-safe"); }
// the speed slider
{ const top = () => js("vmax"), on = () => js(`[...document.querySelectorAll("#drive .chip.on")].map(b=>b.textContent).join()`);
  check("slider follows Crawl", await top() === 100 && await on() === "Crawl", await top(), await on());
  for (const [name, w, h] of [["on its side", 844, 390], ["upright", 390, 844]]) {
    await size(w, h); await sleep(400); const [x, y, bw, bh] = await mid("#top"), p = q => w > h ? [x + bw * (q - .5), y] : [x, y + bh * (q - .5)];
    await touch("touchStart", [p(.3)]); await touch("touchMove", [p(.98)]); await sleep(60); const hi = await top(), n = await on(); await touch("touchMove", [p(.75)]); await sleep(60); const m = await top(); await touch("touchMove", [p(-.5)]); await sleep(60); const lo = await top(); await touch("touchMove", [p(.75)]); await touch("touchEnd", []); await sleep(60);
    check("  phone " + name + ": 40 to 500", hi === 500 && n === "" && lo === 40 && m === 380 && await on() === "", hi, m, lo, n); }
  await size(844, 390); await sleep(400); set({ x: 0, y: 0, h: 0, why: 0, l: 0 }); const [x, y] = await mid("#thr"); await touch("touchStart", [[x, y]]); await touch("touchMove", [[x, y - 80]]); await sleep(500); await shot("drive-slider");
  check("  sent with every frame, she drives that fast", last()[2] === 2 + 19 * 8 && her.v === 380, last(), her.v); await touch("touchEnd", []); await sleep(200);
  await tap('#drive [data-m="1"]'); check("  a preset takes over", await top() === 100 && last()[2] === 1, await top(), last()); }
{ await cdp("Input.dispatchKeyEvent", { type: "keyDown", key: "ArrowDown", code: "ArrowDown" }); await sleep(500); check("arrow keys, backwards", last()[0] < -90, last(), await txt("#warn")); await cdp("Input.dispatchKeyEvent", { type: "keyUp", key: "ArrowDown", code: "ArrowDown" }); }
await tap("#dx"); await size(390, 844); await sleep(1800); check("close = home, sticks quiet", await js("scr") === "home"); { const n = got.length; await sleep(300); check("  no frames any more", got.length === n); }
set({ x: 0, y: 0, h: 300, st: 1, why: 0, l: 0, f: 0, edge: 5000 }); await tap("#toDraw"); await sleep(300); await shot("send-empty");
const chip = t => js(`[...document.querySelectorAll("#chips button")].find(b=>b.textContent===${JSON.stringify(t)})?.click()`);
const [mx, my, mw, mh] = await mid("#map"), k = mw / 1000, hy = my - mh / 2 + mh * .72;
check("empty: can't run", await js("document.querySelector('#run').disabled"));
// A to B
wall(300, -60, 320, 100, 2); wall(-140, -240, 700, -240, 3);
{ const [bx, by] = [mx - 60, hy - 230]; await touch("touchStart", [[bx, by]]); await sleep(50); await touch("touchEnd", []); await sleep(600); await shot("send-spot");
  check("B: distance shown", (await txt("#rbig")).endsWith("away"), await txt("#rbig")); got.length = 0; await tap("#run"); await sleep(100);
  const g = got.at(-1).split(",").map(Number), a = 3 * Math.PI / 18, f = 230 / k, l = 60 / k; check("  sent in the map's frame (she's turned 30 deg)", got.at(-1)[0] === "g" && Math.abs(g[2] - (f * Math.cos(a) - l * Math.sin(a))) < 3 && Math.abs(g[3] - (f * Math.sin(a) + l * Math.cos(a))) < 3, got.at(-1));
  await sleep(3500); check("  Stop while she drives", await txt("#run") === "Stop", await txt("#rbig")); await shot("send-going"); await sleep(9000); check("  there", await txt("#rbig") === "She's there", await txt("#rbig")); await shot("send-there");
  await tap("#run"); await sleep(1000); await tap("#run"); await sleep(300); check("  Stop is sent", got.at(-1) === "s" && her.nav === 6, got.at(-1));
  set({ nav: 5, st: 5 }); await sleep(300); check("  gave up is said", await txt("#rbig") === "She gave up"); }
set({ lost: 1, st: 1, nav: 0 }); await sleep(500); check("moved by hand: asks", await txt("#rbig") === "Where is she?" && await txt("#run") === "She's on A"); await shot("send-lost"); got.length = 0; await tap("#run"); await sleep(400); check("  on A", got[0] === "a,1" && her.x === 0 && await txt("#rbig") !== "Where is she?", got);
got.length = 0; await chip("New map"); await sleep(100); check("New map asks first", got.length === 0 && (await txt("#chips")).includes("Sure?")); await chip("Sure? Tap again"); await sleep(700); check("  then clears", got[0] === "a,0", got);
set({ x: 0, y: 0, h: 300, st: 1, why: 0, f: 0, nav: 0 }); await sleep(300); await chip("Draw a line"); await chip("Centre"); await sleep(200);
await touch("touchStart", [[mx, hy]]); for (let i = 1; i <= 60; i++) await touch("touchMove", [[mx + 90 * Math.sin(i / 12), hy - i * 4]]); await touch("touchEnd", []); await sleep(300); await shot("draw-line");
check("length + time shown", /cm|m, about/.test(await txt("#rbig")), await txt("#rbig"));
got.length = 0; await tap("#run"); await sleep(200);
{ const r = (got.find(g => g[0] === "r") || "").split(",").map(Number), n = (r.length - 2) / 2; check("route sent: starts at her, few points, fits", r[1] === 1 && r[2] === 0 && r[3] === 0 && n >= 4 && n <= 52, n, "points", got.find(g => g[0] === "r")?.length, "letters");
  const ex = 240 / k, ey = -90 * Math.sin(5) / k; check("  end point right (mm)", Math.abs(r.at(-2) - ex) < 12 && Math.abs(r.at(-1) - ey) < 12, r.slice(-2), ex.toFixed(0), ey.toFixed(0)); }
await sleep(2500); await shot("draw-running"); check("Stop button while she drives", await txt("#run") === "Stop", await txt("#rbig"));
await tap("#run"); await sleep(400); check("Stop is sent", got.at(-1) === "s" && await txt("#run") === "Run route", await txt("#rbig"), "/", await txt("#rsub"));
await tap("#save"); check("saved", (await txt("#chips")).includes("Route 1")); await tap("#undo"); await chip("Route 1"); await sleep(200); check("saved route comes back", !(await js("document.querySelector('#run').disabled"))); await shot("draw-saved");
await tap("#run"); await sleep(14000); check("arrives", (await txt("#rbig")) === "She's there", await txt("#rbig")); await shot("draw-there");
await tap("#save"); check("deleted", !(await txt("#chips")).includes("Route 1"));
for (let i = 0; i < 6; i++) { await touch("touchStart", [[mx, my]]); for (let j = 0; j < 80; j++) await touch("touchMove", [[mx + 150 * Math.sin(j * 1.7), my + 120 * Math.cos(j * 2.3 + i)]]), await sleep(8); await touch("touchEnd", []); }
await sleep(300); check("wild scribble: says so, can't run", await txt("#rbig") === "Too many bends" && await js("document.querySelector('#run').disabled")); await shot("send-wild");
await tap("#dclose"); set({ silent: true }); await sleep(2200); check("she's gone: says so, buttons off", await txt("#hbig") === "No connection" && await js("document.querySelector('#toDrive').disabled")); await shot("home-offline"); set({ silent: false, st: 6, f: 10, pc: 4, why: 6 }); await sleep(500); await shot("home-low");
set({ st: 1, f: 0, pc: 55, why: 0 }); for (const t of ["fifi", "fifi-black", "appy-mono", "system"]) { set({ th: t }); await sleep(500); await shot("home-" + t); }
await size(320, 568);
for (let i = 0; i < 100 && await js("document.documentElement.clientWidth") !== 320; i++) await sleep(50);      // the new size arrives when Chrome gets to it, not after a set time
await shot("home-small"); await shot("home-gear-small"); check("small phone: battery and gear fit", await js("(()=>{const[t,b,g]=['#home .title','#batt','#toSet'].map(s=>document.querySelector(s).getBoundingClientRect());return t.right<b.left&&b.right<g.left&&g.right<=320&&g.width===44})()"), await js("JSON.stringify([innerWidth,...['#home .title','#batt','#toSet'].map(s=>{const r=document.querySelector(s).getBoundingClientRect();return[Math.round(r.left),Math.round(r.right),Math.round(r.width)]})])")); await tap("#toDraw"); await sleep(300); await shot("draw-small");
// Settings opened before she has said anything at all
set({ silent: true }); await cdp("Page.navigate", { url: "http://localhost:8124/" }); await sleep(1500); await tap("#toSet"); await shot("settings-unheard");
{ const q = await js(`[...["vol","light"]].map(n=>{const e=document.querySelector("#"+n);return[document.querySelector("#"+n+"v").textContent,e.getAttribute("aria-valuenow"),e.getAttribute("aria-disabled")]})`);
  check("nothing heard yet: blank values, sliders off", await js("scr") === "settings" && q.every(([t, now, off]) => t === "" && now === null && off === "true"), JSON.stringify(q)); }
set({ silent: false }); await sleep(2500); check("  then she answers: her values", await txt("#volv") === "70 %" && await txt("#lightv") === "100 %", await txt("#volv"), await txt("#lightv"));
check("no page errors", errors.length === 0, errors);
console.log(bad ? bad + " FAILED" : "ALL OK"); ws.close(); chrome.kill(); await sleep(500); fs.rmSync(prof, { recursive: true, force: true }); process.exit(bad ? 1 : 0);
