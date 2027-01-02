// The phone page in a real (headless) Chrome with real touches, against mock.mjs:  node web/test.mjs OUTDIR
import fs from "node:fs"; import path from "node:path"; import zlib from "node:zlib"; import { execFileSync } from "node:child_process"; import { fileURLToPath } from "node:url";
import { start, crowded } from "./harness.mjs";
const { her, got, asked, set, switchOn, book, wall, server, out, sleep, cdp, js, size, shot, touch, mid, tap, second, taps, txt, check, errors, end } = await start(8124, 9333);
check("home: ready, battery", await txt("#hbig") === "Ready when you are" && await txt("#batt") === "55%", await txt("#hbig"), await txt("#batt")); await shot("home");
{ set({ pc: 85, ch: 1 }); await sleep(500); check("plugged in: says Charging, no number", await txt("#batt") === "Charging" && await txt("#dbatt") === "Charging", await txt("#batt")); await shot("home-charging");
  set({ pc: 4 }); await sleep(500); check("  not in the warning colour", !await js(`document.querySelector("#batt").classList.contains("low")`));
  set({ pc: 55, ch: 0 }); await sleep(500); check("  pulled out: her % again", await txt("#batt") === "55%", await txt("#batt")); }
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
  const nap = a => js(`document.querySelector("#nap").getAttribute("aria-${a}")`);
  check("sleep when alone: on, as she says", await nap("checked") === "true" && await nap("disabled") === "false"); got.length = 0; await tap("#nap"); await sleep(500);
  check("  a tap switches it off, told once", got.join() === "z,0" && her.nap === 0 && await nap("checked") === "false", got); await shot("settings-sleep-off");
  check("  the time's slider is off too", await js(`document.querySelector("#after").getAttribute("aria-disabled")`) === "true" && await txt("#afterv") === "Sleep when alone", await txt("#afterv"));
  await sleep(1100); set({ nap: 1 }); await sleep(500); check("  set on her screen: follows", await nap("checked") === "true");
  check("after 3 min, as she says", await txt("#afterv") === "Sleep after 3 min alone", await txt("#afterv"));
  { const [x, y, w] = await mid("#after"); got.length = 0; await touch("touchStart", [[x, y]]); await touch("touchMove", [[x + w / 2 + 20, y]]); await sleep(150); await touch("touchEnd", []); await sleep(300);
    check("  dragged to the end: 20 min", got.at(-1) === "zm,20" && her.nm === 20 && await txt("#afterv") === "Sleep after 20 min alone", got); await shot("settings-sleep-20");
    got.length = 0; await touch("touchStart", [[x - w / 2 + 2, y]]); await touch("touchEnd", []); await sleep(300); check("  the left end: 1 min", got.at(-1) === "zm,1" && her.nm === 1, got); set({ nm: 3 }); await sleep(1200); }
  set({ vol: undefined, li: undefined, nap: undefined, nm: undefined }); await sleep(500); check("older firmware: no sleep switch to press", await nap("disabled") === "true"); got.length = 0; await tap("#nap"); check("  no reaction", got.length === 0, got);
  check("older firmware: no undefined, sliders off", !(await js("document.querySelector('#settings').textContent")).includes("undefined") && await off("#vol") === "true" && await off("#light") === "true", await txt("#volv"), await txt("#lightv"));
  set({ vol: 70, li: 100, nap: 1, nm: 3 }); await sleep(500); check("  back", await off("#vol") === "false" && await txt("#volv") === "70 %", await txt("#volv"));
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
  // the other thumb on Stop while the first one holds a slider; and what comes under the finger when Stop goes away isn't pressed
  { const [vx, vy] = await mid("#vol"); set({ x: 0, y: 0, h: 0, why: 0 }); await js(`say("r,1,0,0,300,0")`); await sleep(400); await touch("touchStart", [[vx, vy]]); got.length = 0; await second([vx, vy], "#sstop");
    check("  Stop with a second finger while the first holds the volume: one s", got.filter(g => g === "s").length === 1 && her.st === 1, got, her.st); await touch("touchEnd", []); await sleep(1300); set({ vol: 70 });
    await tap("#sclose"); set({ x: 0, y: 0, h: 0, why: 0 }); await js(`say("r,1,0,0,300,0")`); await sleep(400); got.length = 0; const [hx, hy] = await mid("#hstop");
    await touch("touchStart", [[hx + 60, hy]]); await sleep(700); await touch("touchEnd", []); await sleep(400); check("  home: Stop works when it's touched, one s, Drive under the finger isn't pressed", got.join() === "s" && her.st === 1 && await js("scr") === "home", got, await js("scr"));
    set({ x: 0, y: 0, h: 0, why: 0 }); await js(`say("r,1,0,0,300,0")`); await sleep(400); got.length = 0; await js(`document.querySelector("#hstop").focus()`); for (const type of ["keyDown", "keyUp"]) await cdp("Input.dispatchKeyEvent", { type, key: "Enter", code: "Enter", windowsVirtualKeyCode: 13, text: type === "keyDown" ? "\r" : undefined }); await sleep(300); check("  from the keyboard too: one s", got.join() === "s", got); await sleep(900);
    // Send her and Drive take Stop's place: tapped again there, nothing opens
    const ride = async () => { set({ x: 0, y: 0, h: 0, why: 0 }); await js(`say("r,1,0,0,300,0")`); await sleep(400); got.length = 0; };
    for (const gap of [120, 250, 400]) for (const at of [.25, .75]) { await ride(); await taps("#hstop", gap, 3, at); await sleep(400); const s = await js("scr");
      check(`  home: three taps on Stop, ${gap} ms apart, ${at < .5 ? "left" : "right"}: nothing opens, nothing starts`, s === "home" && got.length > 0 && got.every(g => g === "s") && her.st === 1, s, got); if (s !== "home") await js("history.back()"); await sleep(900); }
    await tap("#toDraw"); check("  a second later Send her opens as usual", await js("scr") === "draw", await js("scr")); await tap("#dclose"); await sleep(300);
    // the sticks don't wait (the page opens Drive here, a finger couldn't that fast)
    await ride(); await taps("#hstop", 0, 1); const t0 = Date.now(); await sleep(250); await js(`document.querySelector("#toDrive").click()`); await sleep(50); const [tx, ty] = await mid("#thr"); await touch("touchStart", [[tx, ty]]); await touch("touchMove", [[tx + 60, ty]]); await sleep(150); const ms = Date.now() - t0;
    check("  right after a Stop the sticks work at once", ms < 750 && /^d,[1-9]/.test(got.at(-1)), ms, got.slice(-2)); await touch("touchEnd", []); await sleep(900); await tap("#dx"); await sleep(400); got.length = 0; await tap("#toSet"); }
  // every button, slider and switch: all of it on the screen, none on top of another
  for (const [w, h] of [[568, 320], [320, 480], [320, 568], [360, 640], [375, 667], [390, 844], [667, 375], [844, 390]]) { await size(w, h); const bad = [];
    for (const go of [false, true]) for (const p of ["home", "settings", "draw", "drive"]) {
      set({ x: 0, y: 0, h: 0, why: 0, st: 1, nav: 0 }); await js(`show("home")`); if (go) { await js(`say("r,1,0,0,2000,0")`); await sleep(150); } await js(`show("${p}");centre();chips()`); await sleep(300);
      if (p !== "drive" && await js(`[...document.querySelectorAll(".stop")].some(b=>b.getClientRects().length)`) !== go) bad.push(p + ": Stop?"); bad.push(...(await js(crowded)).map(b => p + (go ? ", driving: " : ": ") + b)); if (p === "settings") await shot(`settings-${w}x${h}${go ? "-stop" : ""}`);
      if (go) { await js(`say("s")`); await sleep(100); } }
    check(`${w} x ${h}: everything on the screen, nothing touches`, bad.length === 0, bad); }
  await size(390, 844); set({ x: 0, y: 0, h: 0, why: 0, st: 1, nav: 0 }); await js(`show("settings")`); await sleep(300);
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
// off2: what she may not be sent by a second tap on Stop
const off2 = () => got.filter(g => /^[grha],/.test(g)), still = () => her.nav !== 1 && her.st !== 3;
const key = async () => { for (const type of ["keyDown", "keyUp"]) await cdp("Input.dispatchKeyEvent", { type, key: "Enter", code: "Enter", windowsVirtualKeyCode: 13, text: type === "keyDown" ? "\r" : undefined }); };
// A to B
wall(300, -60, 320, 100, 2); wall(-140, -240, 700, -240, 3);
{ const [bx, by] = [mx - 60, hy - 230]; await touch("touchStart", [[bx, by]]); await sleep(50); await touch("touchEnd", []); await sleep(600); await shot("send-spot");
  check("B: distance shown", (await txt("#rbig")).endsWith("away"), await txt("#rbig")); got.length = 0; await tap("#run"); await sleep(100);
  const g = got.at(-1).split(",").map(Number), a = 3 * Math.PI / 18, f = 230 / k, l = 60 / k; check("  sent in the map's frame (she's turned 30 deg)", got.at(-1)[0] === "g" && Math.abs(g[2] - (f * Math.cos(a) - l * Math.sin(a))) < 3 && Math.abs(g[3] - (f * Math.sin(a) + l * Math.cos(a))) < 3, got.at(-1));
  await sleep(3500); check("  Stop while she drives", await txt("#run") === "Stop", await txt("#rbig")); await shot("send-going"); await sleep(9000); check("  there", await txt("#rbig") === "She's there", await txt("#rbig")); await shot("send-there");
  await tap("#run"); await sleep(1000); await tap("#run"); await sleep(300); check("  Stop is sent", got.at(-1) === "s" && her.nav === 6, got.at(-1));
  // Stop held a bit: she stops at the touch, and the lift doesn't send her off again
  await sleep(700); got.length = 0; await tap("#run"); await sleep(900); { const [rx, ry] = await mid("#run"), on = await txt("#run"); got.length = 0; await touch("touchStart", [[rx, ry]]); await sleep(700); const at = got.join(); await touch("touchEnd", []); await sleep(500); check("  Stop held: s at the touch, the lift starts nothing", on === "Stop" && at === "s" && got.join() === "s" && her.nav === 6, on, at, got); }
  await sleep(500); await tap("#run"); await sleep(900); { got.length = 0; await touch("touchStart", [[mx, my]]); await second([mx, my], "#run"); check("  Stop with a second finger on the map", got.join() === "s" && her.nav === 6, got); await touch("touchEnd", []); await sleep(300); }
  // Stop turns into "Go there" under the finger: for a moment a tap there doesn't send her off again
  for (const gap of [40, 120, 250, 500]) { await sleep(1200); set({ x: 0, y: 0, h: 300 }); got.length = 0; await tap("#run"); await sleep(600); const went = got.join().startsWith("g,") && await txt("#run") === "Stop"; got.length = 0; await taps("#run", gap); await sleep(500);
    check(`  Stop tapped twice, ${gap} ms apart: she stays stopped`, went && off2().length === 0 && got[0] === "s" && still() && await txt("#run") === "Go there" && !(await js(`document.querySelector("#run").disabled`)), went, got, her.nav); set({ nav: 6, st: 1 }); }
  await js(`say("s")`);
  for (const ms of [100, 250, 500]) { set({ nav: 1, st: 3 }); await sleep(600); const on = await txt("#run"); got.length = 0; set({ nav: 5, st: 1 }); await sleep(ms); await tap("#run"); await sleep(200);
    check(`  she stopped by herself ${ms} ms before the tap: nothing starts`, on === "Stop" && off2().length === 0 && still(), on, got); await js(`say("s")`); set({ nav: 5, st: 1 }); }
  await sleep(1200); await js(`document.querySelector("#run").focus()`); got.length = 0; await key(); await sleep(900); const keyGo = got.join().startsWith("g,"); got.length = 0; await key(); await sleep(250); await key(); await sleep(500);
  check("  the same with the keyboard", keyGo && off2().length === 0 && got[0] === "s" && still(), keyGo, got);
  await sleep(700); got.length = 0; await tap("#run"); await sleep(300); check("  1.2 s after the last one a tap starts her as usual", got.length === 1 && got[0].startsWith("g,") && her.nav === 1, got); await js(`say("s")`); await sleep(400);
  set({ nav: 5, st: 5 }); await sleep(300); check("  gave up is said", await txt("#rbig") === "She gave up"); }
set({ lost: 1, st: 1, nav: 0 }); await sleep(500); check("moved by hand: asks", await txt("#rbig") === "Where is she?" && await txt("#run") === "She's on A"); await shot("send-lost"); got.length = 0; await tap("#run"); await sleep(400); check("  on A", got[0] === "a,1,0" && her.x === 0 && await txt("#rbig") !== "Where is she?", got);
check("New map isn't here any more", !(await txt("#chips")).includes("New map"), await txt("#chips"));
set({ x: 0, y: 0, h: 300, st: 1, why: 0, f: 0, nav: 0 }); await sleep(300); await chip("Draw a line"); await chip("Centre"); await sleep(200);
await touch("touchStart", [[mx, hy]]); for (let i = 1; i <= 60; i++) await touch("touchMove", [[mx + 90 * Math.sin(i / 12), hy - i * 4]]); await touch("touchEnd", []); await sleep(300); await shot("draw-line");
check("length + time shown", /cm|m, about/.test(await txt("#rbig")), await txt("#rbig"));
got.length = 0; await tap("#run"); await sleep(200);
{ const r = (got.find(g => g[0] === "r") || "").split(",").map(Number), n = (r.length - 2) / 2; check("route sent: starts at her, few points, fits", r[1] === 1 && r[2] === 0 && r[3] === 0 && n >= 4 && n <= 52, n, "points", got.find(g => g[0] === "r")?.length, "letters");
  const ex = 240 / k, ey = -90 * Math.sin(5) / k; check("  end point right (mm)", Math.abs(r.at(-2) - ex) < 12 && Math.abs(r.at(-1) - ey) < 12, r.slice(-2), ex.toFixed(0), ey.toFixed(0)); }
await sleep(2500); await shot("draw-running"); check("Stop button while she drives", await txt("#run") === "Stop", await txt("#rbig"));
got.length = 0; await taps("#run", 120); await sleep(400); check("  a line's Stop tapped twice: not sent off again", off2().length === 0 && still(), got);
check("Stop is sent", got.at(-1) === "s" && await txt("#run") === "Run route", await txt("#rbig"), "/", await txt("#rsub")); await sleep(600);
await tap("#save"); check("saved", (await txt("#chips")).includes("Route 1")); await tap("#undo"); await chip("Route 1"); await sleep(200); check("saved route comes back", !(await js("document.querySelector('#run').disabled"))); await shot("draw-saved");
await tap("#run"); await sleep(14000); check("arrives", (await txt("#rbig")) === "She's there", await txt("#rbig")); await shot("draw-there");
await tap("#save"); check("deleted", !(await txt("#chips")).includes("Route 1"));
for (let i = 0; i < 6; i++) { await touch("touchStart", [[mx, my]]); for (let j = 0; j < 80; j++) await touch("touchMove", [[mx + 150 * Math.sin(j * 1.7), my + 120 * Math.cos(j * 2.3 + i)]]), await sleep(8); await sleep(150); await touch("touchMove", [[mx, my]]); await sleep(150); await touch("touchEnd", []); }   // held still before the lift: after a fling Chrome swallows the next tap (Close)
await sleep(300); check("wild scribble: says so, can't run", await txt("#rbig") === "Too many bends" && await js("document.querySelector('#run').disabled")); await shot("send-wild");
await tap("#dclose"); set({ silent: true }); await sleep(2200); check("she's gone: says so, buttons off", await txt("#hbig") === "No connection" && await js("document.querySelector('#toDrive').disabled")); await shot("home-offline"); check("  and what to look at", await txt("#hsub") === "Is she switched on, and is your phone on the same WiFi, or on her own?", await txt("#hsub")); set({ silent: false, st: 6, f: 10, pc: 4, why: 6 }); await sleep(500); await shot("home-low");
set({ st: 1, f: 0, pc: 55, why: 0 }); for (const t of ["fifi", "fifi-black", "appy-mono", "system"]) { set({ th: t }); await sleep(500); await shot("home-" + t); }
await size(320, 568);
await shot("home-small"); await shot("home-gear-small"); check("small phone: battery and gear fit", await js("(()=>{const[t,b,g]=['#home .title','#batt','#toSet'].map(s=>document.querySelector(s).getBoundingClientRect());return t.right<b.left&&b.right<g.left&&g.right<=320&&g.width===44})()"), await js("JSON.stringify([innerWidth,...['#home .title','#batt','#toSet'].map(s=>{const r=document.querySelector(s).getBoundingClientRect();return[Math.round(r.left),Math.round(r.right),Math.round(r.width)]})])")); await tap("#toDraw"); await sleep(300); await shot("draw-small");
// Settings opened before she has said anything at all
set({ silent: true }); await cdp("Page.navigate", { url: "http://localhost:8124/" }); await sleep(1500); await tap("#toSet"); await shot("settings-unheard");
{ const q = await js(`[...["vol","light"]].map(n=>{const e=document.querySelector("#"+n);return[document.querySelector("#"+n+"v").textContent,e.getAttribute("aria-valuenow"),e.getAttribute("aria-disabled")]})`);
  check("nothing heard yet: blank values, sliders off", await js("scr") === "settings" && q.every(([t, now, off]) => t === "" && now === null && off === "true"), JSON.stringify(q)); }
set({ silent: false }); await sleep(2500); check("  then she answers: her values", await txt("#volv") === "70 %" && await txt("#lightv") === "100 %", await txt("#volv"), await txt("#lightv"));
// ---- maps ----
const home = async () => { await cdp("Page.navigate", { url: "http://localhost:8124/" }); await sleep(1200); };
const stands = { x: 0, y: 0, h: 0, v: 0, st: 1, f: 0, why: 0, l: 0, nav: 0, lost: 0, kp: 0, busy: 0, th: "appy" };
const desk = { i: 0, learn: 0, rev: 0, name: "Desk 1", rects: [{ k: 1, x0: -300, y0: -700, x1: 300, y1: 700 }, { k: 2, x0: -280, y0: -100, x1: -130, y1: 350 }],
  lines: [{ k: 3, p: [[300, -400], [200, -550], [0, -700]] }, { k: 2, p: [[100, 100], [180, 300], [120, 420]] }], starts: { A: [-201, 581, -900], B: [150, -300, 0], D: [-200, -600, 900] }, dock: null };
const floor = { i: 1, learn: 1, rev: 0, name: "My map", rects: [], lines: [], starts: { A: [0, 0, 0] }, dock: null };
const row = (n, s = ".use") => `#list .row:nth-child(${n}) ${s}`, off = s => js(`document.querySelector(${JSON.stringify(s)}).disabled`);
const rows = () => js(`[...document.querySelectorAll("#list .row")].map(r=>[...r.querySelectorAll(".use span, .use small, .use b")].map(e=>e.textContent).join("|"))`);
const chips = () => js(`[...document.querySelectorAll("#chips button")].map(b=>b.textContent)`);
const inside = () => js(`[...document.querySelectorAll("main:not([hidden]) *")].filter(e=>!e.closest(".chips")&&e.getClientRects().length).every(e=>{const r=e.getBoundingClientRect();return r.left>=0&&r.right<=innerWidth})&&document.documentElement.scrollWidth<=innerWidth`);
const toMaps = async () => { await tap("#toDraw"); await sleep(400); await tap("#mname"); await sleep(400); };
const spotOn = async (x, y, dx = 0) => { const [px, py] = await js(`(()=>{const b=box(),p=V().to([${x},${y}]);return[b.left+p[0],b.top+p[1]]})()`); await touch("touchStart", [[px + dx, py]]); await sleep(40); await touch("touchEnd", []); await sleep(300); };
await size(390, 844); set({ ...stands, maps: [desk, floor], cur: 0, lines: [] }); await home(); asked.length = 0; set({ lv: her.lv + 1 }); await sleep(400);
check("home doesn't ask for maps", asked.length === 0, asked);
await tap("#toDraw"); await sleep(500); await shot("maps-send-desk");
check("Send her: the map's name on top", (await txt("#mname")).startsWith("Desk 1"), await txt("#mname"));
check("  asked once for each: list, map, lines", asked.slice().sort().join() === "k,n,n,0", asked);
{ const p = await js(`(()=>{const v=V(),c=document.querySelector("#map");return[[-300,-700],[300,700]].map(p=>v.to(p)).concat([[c.clientWidth,c.clientHeight]])})()`), [[x0, y0], [x1, y1], [w, h]] = p;
  check("a desk opens upright and whole", x0 > x1 && y0 > y1 && x1 >= 0 && y1 >= 0 && x0 <= w && y0 <= h && (y0 - y1 > h * .7 || x0 - x1 > w * .7), JSON.stringify(p)); }
check("  Whole desk / Around her, no widths", (await chips()).join() === "To a spot,Draw a line,Crawl,Whole desk,Around her,Her dock is here", await chips());
await chip("Around her"); await sleep(300); await shot("maps-send-around"); check("  Around her: she's at the usual place", await js(`(()=>{const p=V().to([S.x,S.y]),c=document.querySelector("#map");return Math.abs(p[0]-c.clientWidth/2)<2&&Math.abs(p[1]-c.clientHeight*.72)<2})()`)); await chip("Whole desk"); await sleep(200);
// shapes and cells
wall(-60, -300, 20, -300, 2); wall(-60, -400, 20, -400, 2, true); await sleep(900); await shot("maps-cells");
const [full, half] = await js(`(()=>{const a=(x,y)=>map.cv.getContext("2d").getImageData(Math.floor(x/20)-map.x0,Math.floor(y/20)-map.y0,1,1).data[3];return[a(0,-300),a(0,-400)]})()`); check("cells of this trip in half strength", full === 255 && Math.abs(half - 128) < 3, full, half);
// a start point as the goal
await spotOn(150, -300, 20); await shot("maps-to-start"); check("a tap 20 px beside B picks B", await txt("#rbig") === "To B", await txt("#rbig"));
got.length = 0; await tap("#run"); await sleep(100); check("  she's sent exactly there", got[0] === "g,1,150,-300", got); await tap("#run"); await sleep(300);
await spotOn(150, -300, 40); check("  40 px beside it is a spot", (await txt("#rbig")).endsWith("away"), await txt("#rbig"));
// D and the list are asked for again when they change
set({ ...stands }); asked.length = 0; set({ maps: [{ ...desk, rev: 4, name: "Desk 9" }, floor] }); await sleep(900); check("rev and lv change: asked again", asked.includes("n") && asked.includes("n,0") && (await txt("#mname")).startsWith("Desk 9"), asked, await txt("#mname"));
asked.length = 0; await sleep(900); check("  and then not any more", asked.length === 0, asked);
// lost: which start point
set({ ...stands, maps: [desk, floor], cur: 0, lost: 1 }); await sleep(900); await shot("maps-lost");
check("lost: a chip per start point, first one picked, no \"She hasn't moved\"", (await chips()).join() === "A,B,D" && await txt("#chips .on") === "A", await chips());
check("  how to put her down", await txt("#rbig") === "Where is she?" && await txt("#rsub") === "A: 6 cm from the left edge, 4 cm from the front, facing right" && await txt("#run") === "She's on A", await txt("#rsub"));
await chip("D"); await sleep(200); await shot("maps-lost-d"); check("  D: its own words", await txt("#rsub") === MapDef.setDown(desk, "D", [80, 59, 59]) && await txt("#run") === "She's on D", await txt("#rsub"));
got.length = 0; await tap("#run"); await sleep(500); check("  sends a,1,3", got.join() === "a,1,3" && her.x === -200 && her.y === -600 && her.lost === 0 && await txt("#rbig") === "Where to?", got, await txt("#rbig"));
set({ lost: 1, kp: 1 }); await sleep(500); await shot("maps-lost-kp"); check("  with kp: She hasn't moved", (await chips()).join() === "A,B,D,She hasn't moved", await chips());
got.length = 0; await chip("She hasn't moved"); await sleep(600); check("    sends a,2", got.join() === "a,2" && her.lost === 0, got);
set({ maps: [{ ...desk, rects: [...desk.rects, { k: 2, x0: -260, y0: 520, x1: -150, y1: 640 }] }, floor], lost: 1 }); await sleep(900);
check("  A doesn't fit any more: it's off, B is picked", await js(`document.querySelector("#chips button").classList.contains("off")`) && await txt("#chips .on") === "B", await txt("#chips .on"));
await chip("A"); await sleep(200); await shot("maps-lost-nofit"); check("    and it says so", await txt("#rsub") === "She doesn't fit there any more" && await off("#run"), await txt("#rsub"));
set({ maps: [{ ...desk, starts: {} }, floor], lost: 1 }); await sleep(900); await shot("maps-lost-nostart"); check("  no start point: says so, can't go on", (await txt("#rsub")).startsWith("No start point yet") && await off("#run") && await txt("#run") === "No start point", await txt("#rsub"));
// off and on again, by map.c's rule: she places herself only on an empty map whose one start point is A at 0,0,0
{ const said = []; for (const m of [floor, { ...floor, starts: { A: [0, 500, 0] } }, { ...floor, starts: { A: [0, 0, 0], B: [300, 0, 0] } }, { ...floor, starts: { A: [0, 0, 900] } }, { ...floor, starts: { B: [0, 0, 0] } }, { ...floor, starts: {} }, { ...floor, k: 1 }, desk, { ...floor, dock: [0, 0, 0] }]) {
    set({ ...stands, maps: [{ ...m, i: 0 }], cur: 0 }); await sleep(300); switchOn(); await sleep(700); said.push(await txt("#rbig") + (her.lost ? "" : " " + [her.x, her.y, her.h])); }
  await shot("maps-switched-on"); check("switched on: only an empty map with nothing but A at 0,0,0 (no dock) needs no question", said.shift() === "Where to? 0,0,0" && said.length === 8 && said.every(s => s === "Where is she?"), said); }
// the free goal spot: "B" only on a map without start points. What's written on the drawing, and two of its pixels
const free = async (x, y) => { await spotOn(x, y); return js(`(()=>{const P=CanvasRenderingContext2D.prototype,f=P.fillText,l=[];P.fillText=function(t){l.push(t);return f.apply(this,arguments)};drawMap();P.fillText=f;
    const c=document.querySelector("#map canvas"),r=c.width/c.clientWidth,p=V().to(B),at=d=>[...c.getContext("2d").getImageData(Math.round((p[0]+d)*r),Math.round(p[1]*r),1,1).data].slice(0,3).join();return[l.sort().join(""),at(0)===at(3),at(0)!==at(9),at(9)===at(-9)].join()})()`); };
set({ ...stands, maps: [desk, floor], cur: 0 }); await sleep(900); { const a = await free(100, -150); await shot("maps-free-goal"); check("a free goal on a map with start points: a circle with a dot, no letter", a === "ABD,true,true,true", a); }
check("  Crawl", await txt("#rsub") === "She goes round everything on her map", await txt("#rsub")); await chip("Crawl"); await sleep(200);
check("  Normal, with a desk drawn: what she really does", await txt("#rsub") === "Normal speed where she's been and on the desk you drew", await txt("#rsub"));
{ await spotOn(150, -300); await sleep(200); check("  on start point B: its letter", await txt("#rbig") === "To B", await txt("#rbig")); }
set({ maps: [desk, floor], cur: 1 }); await sleep(900); { const a = await free(200, 100); check("  without a desk: a dot too, and the words as before", a === "A,true,true,true" && await txt("#rsub") === "Normal speed only where she's been before", a, await txt("#rsub")); } await chip("Normal");
set({ maps: [desk, { ...floor, starts: {} }], cur: 1 }); await sleep(900); { const a = await free(200, 100); check("  no start points: it's B", a.startsWith("B,"), a); }
// why she didn't get there
for (const [nav, a, b] of [[3, "As close as she can get", "Something's there, or it's too close to an edge"], [4, "No way there", "It's blocked all round on her map, or the desk ends there"]]) {
  set({ ...stands, maps: [desk, floor], cur: 0 }); await sleep(900); await spotOn(0, 0); await js(`$("#run").click()`); for (let i = 0; i < 40 && !(await js("running()&&done")); i++) await sleep(10); set({ nav, st: 1 }); await sleep(500); await shot("maps-nav" + nav);
  check(`nav ${nav}: ${a}`, await txt("#rbig") === a && await txt("#rsub") === b, await txt("#rbig"), "/", await txt("#rsub")); }
// an L of two desks: one edge round both. Sideways too
set({ ...stands, maps: [{ ...desk, rects: [{ k: 1, x0: -300, y0: -700, x1: 300, y1: 200 }, { k: 1, x0: -900, y0: 200, x1: 300, y1: 700 }, { k: 1, x0: -400, y0: -100, x1: 100, y1: 300 }] }, floor], cur: 0 }); await sleep(900); await shot("maps-two-desks");
check("desks that touch: no edge between them", await js(`(()=>{const c=document.querySelector("#map canvas"),r=c.width/c.clientWidth,at=(x,y)=>{const p=V().to([x,y]).map(v=>Math.round(v*r));return[...c.getContext("2d").getImageData(p[0]-9,p[1]-9,19,19).data].reduce((n,v,i,d)=>n+(i%4===0&&v>200&&d[i+2]<120),0)};return at(250,200)===0&&at(-350,250)===0&&at(300,450)>50})()`));
await size(844, 390); await sleep(400); await shot("maps-sideways"); check("sideways: the button is on the screen", await js(`document.querySelector("#run").getBoundingClientRect().bottom<=innerHeight`)); await size(390, 844);
// the desk ends too soon
set({ ...stands, maps: [desk, floor], cur: 0, lost: 1, nav: 7, st: 5, why: 1 }); await sleep(900); await shot("maps-nav7");
check("nav 7: its words", await txt("#rbig") === "The desk ends sooner than you drew it" && await txt("#rsub") === "Is she on the right start point?", await txt("#rbig"), "/", await txt("#rsub"));
await chip("B"); await sleep(200); check("  a start point picked: how to put her there", await txt("#rbig") === "Where is she?" && (await txt("#rsub")).startsWith("B: "), await txt("#rsub"));
await tap("#run"); await sleep(500); check("  and on she goes", await txt("#rbig") === "Where to?" && her.lost === 0, await txt("#rbig"));
// Drive's little map
set({ ...stands, x: -100, y: 450 }); await tap("#dclose"); await tap("#toDrive"); await size(844, 390); await sleep(900); await shot("maps-drive"); await tap("#dx"); await size(390, 844); await sleep(500);
// the list
set({ ...stands, maps: [desk, floor], cur: 0 }); await toMaps(); await shot("maps-list");
check("the list: two maps", JSON.stringify(await rows()) === JSON.stringify(["Desk 1|3 start points|in use", "My map|Auto learn, 1 start point"]), await rows());
got.length = 0; await tap(row(2)); await sleep(800); check("a tap uses it, back to Send her", got[0] === "u,1" && book().cur === 1 && await js("scr") === "draw" && (await txt("#mname")).startsWith("My map"), got, await txt("#mname"));
check("  now she doesn't know where she is", await txt("#rbig") === "Where is she?" && await txt("#rsub") === "Put her on A, facing the way its arrow points", await txt("#rsub")); await shot("maps-used-floor");
await tap("#run"); await sleep(500); check("  without a desk: the widths are back", (await chips()).includes("1 m wide") && (await chips()).includes("Centre"), await chips());
await tap("#mname"); await sleep(300); got.length = 0; await tap(row(2)); await sleep(400); check("the one in use: just back", got.length === 0 && await js("scr") === "draw", got);
// rename
await tap("#mname"); await sleep(300); await tap(row(1, ".more")); await shot("maps-row"); check("the row's buttons", (await js(`[...document.querySelectorAll("#list .acts button")].map(b=>b.textContent).join()`)) === "Edit,Rename,Copy,Delete");
const type = async t => { await js(`document.querySelector("#list input").select()`); if (t) await cdp("Input.insertText", { text: t }); else await js(`(i=>{i.value="";i.dispatchEvent(new Event("input"))})(document.querySelector("#list input"))`); await sleep(100); };
await tap(row(1, "[data-a=rename]")); got.length = 0; await type(""); await shot("maps-rename-empty"); check("rename: empty is refused", await off(row(1, "[data-a=save]"))); await type("   "); await js(`document.querySelector("#list form").requestSubmit()`); await sleep(400); check("  only spaces too, also with Enter", got.length === 0 && book().maps[0].name === "Desk 1", got);
await type('Tudor\'s "big" desk by the wall'); check("  16 characters at most, no quotes", await js(`document.querySelector("#list input").value`) === "Tudor's big desk", await js(`document.querySelector("#list input").value`)); await shot("maps-rename");
await tap(row(1, "[data-a=save]")); await sleep(700); check("  renamed, the shapes are as they were", book().maps[0].name === "Tudor's big desk" && JSON.stringify(book().maps[0].rects) === JSON.stringify(desk.rects) && (await rows())[0].startsWith("Tudor's big desk|"), await rows());
await tap(row(1, ".more")); await tap(row(1, "[data-a=rename]")); await type("<b>ț</b>😀"); await tap(row(1, "[data-a=save]")); await sleep(700); check("  a name is text, never HTML", (await rows())[0].startsWith("<b>ț</b>😀|") && await js(`!document.querySelector("#list b b, #list span b")`), await rows());
// copy
await tap(row(2, ".more")); got.length = 0; await tap(row(2, "[data-a=copy]")); await sleep(700); await shot("maps-copied"); check("copy", got.join() === "c,1" && (await rows())[2] === "My map 2|Auto learn, 1 start point", got, await rows());
// delete
await js("openRow=null;update()"); await tap(row(3, ".more")); got.length = 0; await tap(row(3, "[data-a=delete]")); await shot("maps-delete"); check("delete asks once", got.length === 0 && await txt(row(3, "[data-a=delete]")) === "Sure? Tap again");
await sleep(3300); check("  not tapped again: nothing happens", got.length === 0 && await txt(row(3, "[data-a=delete]")) === "Delete" && (await rows()).length === 3);
await tap(row(3, "[data-a=delete]")); await sleep(200); await tap(row(3, "[data-a=delete]")); await sleep(700); check("  the second tap deletes", got.join() === "x,2" && (await rows()).length === 2, got, await rows());
set({ refuse: "busy" }); await tap(row(2, ".more")); await tap(row(2, "[data-a=copy]")); await shot("maps-refused"); check("refused: it says why", (await txt("#mnote")).startsWith("She's still busy"), await txt("#mnote")); set({ refuse: null });
// not while moving
set({ st: 2 }); await sleep(500); await shot("maps-moving"); check("she's moving: says so, buttons off", await txt("#mnote") === "Not while she's moving" && await js(`[...document.querySelectorAll("#maps button")].filter(b=>b.id!=="mclose").every(b=>b.disabled)`) && !(await off("#mclose")), await txt("#mnote"));
set({ st: 1 }); await sleep(4200); check("  she stands: on again", await txt("#mnote") === "" && !(await off("#mdraw")) && !(await off(row(1))), await txt("#mnote"));
// new by driving
got.length = 0; await tap("#mdrive"); await sleep(900); await shot("maps-by-driving"); check("new map by driving: in use, she knows where she is", got.join() === "w" && (await txt("#mname")).startsWith("Map 1") && her.lost === 0 && await js("scr") === "draw", got, await txt("#mname"));
// ten
set({ ...stands, maps: Array.from({ length: 10 }, (_, i) => ({ ...(i ? floor : desk), i, name: i === 3 ? "WWWWWWWWWWWWWWWW" : "Map " + (i + 1) })), cur: 3 }); await sleep(900); await shot("maps-long-name"); await tap("#mname"); await sleep(400); await shot("maps-ten");
check("ten maps: both new buttons say so", await txt("#mdraw") === "10 maps is the most" && await txt("#mdrive") === "10 maps is the most" && await off("#mdraw") && await off("#mdrive"));
await tap(row(2, ".more")); check("  and no copy", await off(row(2, "[data-a=copy]")));
await size(320, 568); await sleep(400); await shot("maps-ten-small"); check("320 px: nothing sideways in the list", await inside());
const cut = s => js(`(e=>e.scrollWidth>e.clientWidth&&getComputedStyle(e).textOverflow==="ellipsis")(document.querySelector(${JSON.stringify(s)}))`);
check("  a long name is cut off", await cut(row(4, ".use span"))); const show = s => js(`document.querySelector(${JSON.stringify(s)}).scrollIntoView({block:"center"})`); await show(row(4)); await tap(row(4, ".more")); await show(row(4, "[data-a=rename]")); await tap(row(4, "[data-a=rename]")); check("  nor while renaming", await inside()); await shot("maps-rename-small");
await tap("#mclose"); await sleep(400); await shot("maps-send-small"); check("  nor on Send her", await inside() && await cut("#mname span")); set({ lost: 1, kp: 1 }); await sleep(500); await shot("maps-lost-small"); check("  nor when she's lost", await inside());
const all = s => js(`(r=>r.top>=0&&r.bottom<=innerHeight)(document.querySelector("${s}").getBoundingClientRect())`); check("  the button is on the screen", await all("#run")); await size(390, 844);
// the last map deleted: hers is an empty one then, in another place
set({ ...stands, maps: [desk], cur: 0 }); await sleep(900); await tap("#mname"); await sleep(300); await tap(row(1, ".more")); await tap(row(1, "[data-a=delete]")); await sleep(200); await tap(row(1, "[data-a=delete]")); await sleep(900); const left = await rows(); await tap("#mclose"); await sleep(500);
check("the last one deleted: an empty map, nothing left of the old one", left.join() === "My map|Auto learn, 1 start point|in use" && (await txt("#mname")).startsWith("My map") && await js("def.rects.length") === 0 && await js("def.i") !== 0 && her.map === await js("def.i") && (await chips()).includes("Centre"), left, await txt("#mname"));
// the editor, a pretend one
await js(`window.ed={left:0,closed:0,dirty:false};Object.assign(Editor,{open(m,o){ed.m=m;ed.o=o},close(){ed.closed++},changed:()=>ed.dirty,leave(){ed.left++}})`);
set({ ...stands, maps: [desk, { ...floor, starts: {} }], cur: 0 }); await sleep(900); wall(0, 0, 100, 0, 2); await sleep(900); await tap("#mname"); await sleep(400); check("no start point: said in the list", (await rows())[1] === "My map|No start point yet", await rows());
got.length = 0; await tap(row(2)); await sleep(400); check("  tapped: opens in the editor, isn't used", got.length === 0 && await js("scr") === "edit" && await js("ed.m.name") === "My map" && await js("ed.o.learned") === null && !(await js(`document.querySelector("#edit").hidden`)), got, await js("scr"));
check("  R1's opts", await js(`JSON.stringify([ed.o.sh,ed.o.names,ed.o.moving(),typeof ed.o.onSave,typeof ed.o.onClose])`) === '[[80,59,59],["Desk 1","My map"],false,"function","function"]', await js(`JSON.stringify(ed.o)`));
await js("ed.dirty=true;history.back()"); await sleep(400); await js("history.back()"); await sleep(400); check("back with changes: the editor asks, every time", await js("scr") === "edit" && await js("ed.left") === 2 && await js("ed.closed") === 0);
await js("ed.dirty=false;history.back()"); await sleep(400); check("back without: closed, the list", await js("scr") === "maps" && await js("ed.closed") === 1);
await tap(row(1, ".more")); await tap(row(1, "[data-a=edit]")); await sleep(400); check("Edit: the map she's on, with what she learned", await js("ed.m.name") === "Desk 1" && await js("ed.o.learned.w>0&&ed.o.learned.u.length>0"));
got.length = 0; const saved = await js(`(async()=>{ed.m.name="Desk 5";return ed.o.onSave(MapDef.pack(ed.m,[]))})()`); check("  onSave saves it", saved?.r === "ok" && saved.i === 0 && book().maps[0].name === "Desk 5" && book().maps[0].rev === 1, saved);
await js("ed.o.onClose()"); await sleep(600); check("  onClose: the list, with the new name", await js("scr") === "maps" && (await rows())[0].startsWith("Desk 5|"), await rows()); set({ st: 2 }); await sleep(400); check("  moving() knows it", await js("ed.o.moving()") === true); set({ st: 1 }); await sleep(400);
await tap("#mdraw"); await sleep(300); check("Draw a map: a new one", await js("ed.m") === null && await js("ed.o.learned") === null && await js("scr") === "edit"); await js("history.back()"); await sleep(400);
set({ silent: true }); check("no answer in 3 s: lost", (await js(`sendMap(MapDef.pack({name:"X",rects:[],lines:[],starts:{}},[]))`)).r === "lost"); set({ silent: false }); await sleep(1500);
check("  the next answers fit their questions again", await js(`(async()=>{const[a,b,c]=await Promise.all([ask("n"),ask("y,11"),ask("n,0")]);return!!a.maps&&b.r==="bad"&&c instanceof ArrayBuffer})()`));
await tap("#mclose"); await sleep(300); await js("history.back()"); await sleep(400); check("back, back: home", await js("scr") === "home", await js("scr"));
// saved lines live on her. The phone's own go to her once, also when answers get lost on the way
const pt = (n, m = 1) => Array.from({ length: n }, (_, i) => [20 * (i + 1), Math.round(90 * Math.sin(i * m))]), keptHere = () => js(`JSON.parse(localStorage.fifiRoutes||"[]").map(r=>r.n)`);
{ const socks = new Set; server.on("connection", s => { socks.add(s); s.on("close", () => socks.delete(s)); });
  const local = [{ n: "Route 1", s: [pt(3), [[80, 0], [90, 10]]], w: 1000 }, { n: "Route 2", s: [pt(400, 2)], w: 2000 }, { n: "Route 3", s: [pt(5)], w: 1000 }, { n: "Route 4", s: [pt(6)], w: 1000 }];
  set({ ...stands, maps: [desk, floor], cur: 0, lines: [{ slot: 0, name: "Route 4", points: pt(6) }] }); await js(`localStorage.fifiRoutes=${JSON.stringify(JSON.stringify(local))}`); await home(); got.length = 0;
  let n = 0; got.push = function (...a) { if (a[0][0] === 82) { n++; if (n === 2) set({ silent: true }); if (n === 3) setTimeout(() => socks.forEach(s => s.destroy()), 0), set({ silent: true }); } return Array.prototype.push.apply(this, a); };
  await tap("#toDraw"); await sleep(3600); set({ silent: false }); await sleep(3000); set({ silent: false }); await sleep(5000); delete got.push;
  const l = book().lines; check("the phone's lines went over once, two answers lost: no doubles", l.length === 4 && l.map(q => q.name).sort().join() === "Route 1,Route 2,Route 3,Route 4" && n === 3, n, l.map(q => q.name));
  check("  strokes joined, long ones thinned", JSON.stringify(l.find(q => q.name === "Route 1").points) === JSON.stringify([...pt(3), [80, 0], [90, 10]]) && l.find(q => q.name === "Route 2").points.length <= 255 && l.find(q => q.name === "Route 2").points.length > 20, l.map(q => q.points.length));
  check("  gone from the phone, all on the screen", (await keptHere()).length === 0 && ["Route 1", "Route 2", "Route 3", "Route 4"].every(r => l.some(q => q.name === r)), await keptHere()); await chip("Draw a line"); await sleep(300);
  check("  as chips", (await chips()).filter(c => c.startsWith("Route")).length === 4, await chips()); await chip("Route 1"); await sleep(300); await shot("maps-line"); check("  and she can follow one", !(await off("#run")) && (await txt("#rbig")).includes(", about"), await txt("#rbig")); }
{ set({ lines: Array.from({ length: 11 }, (_, i) => ({ slot: i, name: "Route " + (i + 1), points: pt(3 + i) })) }); await js(`localStorage.fifiRoutes=${JSON.stringify(JSON.stringify([{ n: "Route 30", s: [pt(3)], w: 1000 }, { n: "Route 31", s: [pt(4)], w: 1000 }]))}`); await home(); got.length = 0; await tap("#toDraw"); await sleep(1200);
  check("one fits, the other stays on the phone", book().lines.length === 12 && (await keptHere()).join() === "Route 31", await keptHere()); got.length = 0; await home(); await tap("#toDraw"); await sleep(900); check("  and isn't sent again", got.length === 0, got);
  await chip("Draw a line"); await sleep(200); check("  it can still be used from here", (await chips()).includes("Route 31")); const [cx, cy] = await mid("#map"); await touch("touchStart", [[cx, cy]]); for (let i = 1; i <= 10; i++) await touch("touchMove", [[cx + 5 * i, cy - 8 * i]]); await touch("touchEnd", []); await sleep(400);      // Chrome makes no click of a tap within some 200 ms of a drag
  await tap("#save"); await shot("maps-lines-full"); check("a 13th line", await txt("#rsub") === "12 lines is the most. Delete one first" && book().lines.length === 12, await txt("#rsub"));
  await chip("Route 2"); await sleep(200); got.length = 0; await tap("#save"); await sleep(400); check("  delete one on her", got.join() === "y,1" && book().lines.length === 11 && !(await chips()).includes("Route 2"), got); await js("localStorage.removeItem('fifiRoutes')"); }
// the link, and answers that come late
const till = async (s, ms = 4000) => { for (let i = 0; i < ms / 25 && !(await js(s)); i++) await sleep(25); return js(s); };
const opened = async o => { set({ ...stands, lines: [], ...o }); await home(); await tap("#toDraw"); await sleep(900); };
const finger = async (n, x0 = 0) => { const [cx, cy] = await mid("#map"); if (!x0) await touch("touchStart", [[cx, cy]]); for (let i = 1; i <= n; i++) await touch("touchMove", [[cx + x0 + 4 * i, cy - 6 * i]]); };
const links = new Set; server.on("connection", s => { links.add(s); s.on("close", () => links.delete(s)); });
await opened({ maps: [desk, floor], cur: 0, lost: 1 }); await chip("D"); await sleep(100);
set({ silent: true }); await sleep(2200); set({ silent: false }); await sleep(900); check("picked D, 2.2 s without answers: still D", await txt("#run") === "She's on D" && await txt("#chips .on") === "D", await txt("#run"));
links.forEach(s => s.destroy()); await sleep(1800); check("  also over a new link", await txt("#run") === "She's on D" && await txt("#chips .on") === "D", await txt("#run"), await chips());
set({ late: 3600 }); await js(`window.first=0;ask("n,0").then(a=>window.first=a);0`); await sleep(100); set({ late: 0 }); await till("first", 5000); const lateOne = await js("first.r"); await till("ws.readyState===1");
{ const a = await js(`(async()=>{const[a,b,c]=await Promise.all([ask("y,11"),ask("n"),ask("n,1")]);return[a.r,!!b.maps,c.byteLength>0]})()`); check("an answer after 3.6 s: lost, and it isn't taken for the next question's", lateOne === "lost" && a.join() === "bad,true,true", lateOne, a); }
// a question waits: everything else keeps going out
await js(`window.out=[];{const f=WebSocket.prototype.send;WebSocket.prototype.send=function(m){out.push(m);return f.call(this,m)}}`);
const waits = async f => { set({ late: 1200 }); await js(`out.length=0;window.waiting=true;ask("n,1").then(()=>window.waiting=false);0`); await f(); const o = await js("waiting?out:null"); set({ late: 0 }); await sleep(1500); return o ?? []; };
{ const o = await waits(() => sleep(700)); check("a question waits: her state is still asked for", o.filter(m => m === "p").length >= 2, o); }
set({ lost: 0 }); await sleep(500); await spotOn(150, -300); await tap("#run"); await sleep(300); { const o = await waits(() => tap("#run")); check("  Stop goes out", o.includes("s"), o); }
await js("history.back()"); await sleep(400); await tap("#toDrive"); await size(844, 390); await sleep(400);
{ const [x, y] = await mid("#thr"), o = await waits(async () => { await touch("touchStart", [[x, y]]); await touch("touchMove", [[x, y - 50]]); await sleep(500); await touch("touchEnd", []); await sleep(100); }), d = o.filter(m => /^d,/.test(m)); check("  so do the sticks, and letting go", d.length >= 6 && /^d,[1-9]/.test(d[2]) && d.at(-1).startsWith("d,0,0,"), d); }
// Drive's little map, and the way the arrows point
const rgb = { muted: "142,142,147", chip: "199,197,197", caution: "255,181,71" };
const paint = async (v, el, spots) => js(`(()=>{const c=document.querySelector("${el}"),r=c.width/c.clientWidth,w=c.clientWidth,h=c.clientHeight,v=${v};return ${JSON.stringify(spots)}.map(([x,y,dx,dy])=>{const[a,b]=v.to([x,y]);return[...c.getContext("2d").getImageData(Math.round((a+dx)*r),Math.round((b+dy)*r),1,1).data].slice(0,3).join()})})()`);
const tips = [[-201, 581, 18, 0], [-201, 581, -18, 0], [150, -300, 0, -18], [150, -300, 0, 18]];              // A looks right, B away from you
set({ ...stands, maps: [desk, floor], cur: 0, x: 0, y: 200 }); await sleep(1500); await shot("maps-drive-shapes");
{ const v = "seen([cam[0],cam[1],0],.22,w/2,h/2+16)", p = await paint(v, "#card canvas", [[-200, 100, 0, 0], [-300, 300, 0, 2], ...tips]);
  check("Drive's little map: obstacle and the desk's edge", p[0] === rgb.chip && p[1] === rgb.caution, p); check("  start points, their arrows the right way", p[2] === rgb.muted && p[3] !== rgb.muted && p[4] === rgb.muted && p[5] !== rgb.muted, p.slice(2)); }
await tap("#dx"); await size(390, 844); await sleep(500); await opened({ maps: [desk, floor], cur: 0 });
{ const p = await paint("V()", "#map canvas", tips); check("  the same on Send her", p[0] === rgb.muted && p[1] !== rgb.muted && p[2] === rgb.muted && p[3] !== rgb.muted, p); }
set({ x: 0, y: -200, h: 900 }); await chip("Around her"); await sleep(600); { const p = await paint("V()", "#map canvas", [[150, -300, 18, 0], [150, -300, -18, 0]]); check("  and when the drawing is turned: she looks left, B's arrow points right", p[0] === rgb.muted && p[1] !== rgb.muted, p); await shot("maps-turned"); }
// the start point's place comes from the map as it is now
const place = async (o, w) => { set({ late: 1000 }); set(o); return till(w); };
const moved = { ...desk, rev: 1, starts: { ...desk.starts, A: [0, 100, 0], B: [100, -500, 0] } };
await opened({ maps: [desk, floor], cur: 0, lost: 1 }); got.length = 0; await place({ maps: [moved, floor], lost: 1 }, "S.rev===1");
check("the map changed, its new shape isn't here yet: button off", await off("#run") && await js("def.rev") === 0 && await txt("#rsub") === "", await txt("#rsub")); await js(`$("#run").disabled=false`); await js(`$("#run").onclick()`); await sleep(100); check("  and no a,1,k", got.length === 0, got);
set({ late: 0 }); await sleep(2000); check("  then it's on, with the new place", !(await off("#run")) && await txt("#rsub") === MapDef.setDown(moved, "A", [80, 59, 59]), await txt("#rsub"));
await opened({ maps: [desk, floor], cur: 0 }); await spotOn(150, -300); await place({ maps: [moved, floor] }, "S.rev===1"); check("on the way to B, B is moved: button off until it's here", await off("#run") && await js("def.rev") === 0); set({ late: 0 }); await sleep(2000);
check("  then the goal is B's new place", await js("B.join()") === "100,-500" && await txt("#rbig") === "To B" && !(await off("#run")), await js("B"));
set({ maps: [{ ...moved, rev: 2, starts: { A: [0, 100, 0] } }, floor] }); await sleep(1200); check("  B is gone: no goal", await js("B") === null && await txt("#rbig") === "Where to?", await js("B"));
// another phone switches maps
await spotOn(100, -200); await js("ran=[[0,0]]"); set({ cur: 1, lost: 0 }); await sleep(900); check("another map: what was placed on the old one is gone", await js("B===null&&ran===null") && await txt("#rbig") === "Where to?", await txt("#rbig"));
set({ cur: 0, lost: 0 }); await sleep(900); await chip("Draw a line"); { const n = errors.length; await finger(8); check("  with a finger down in a line", await js("strokes.length") === 1); set({ cur: 1, lost: 0 }); await sleep(700); await finger(8, 40); await touch("touchEnd", []); await sleep(200); check("    the line ends, nothing breaks", await js("strokes.length===0&&drawing===null") && errors.length === n, errors.slice(n), await js("strokes.length")); }
// the shell's size comes after the map
const blocked = { ...desk, rects: [...desk.rects, { k: 2, x0: -260, y0: 520, x1: -150, y1: 640 }] };
for (const hand of [false, true]) { set({ ...stands, maps: [blocked, floor], cur: 0, lost: 1, lines: [] }); await home(); set({ late: 900 }); await tap("#toDraw"); await till("def&&!list&&onto", 5000); const before = await js("onto"); if (hand) await chip("A"); set({ late: 0 }); await sleep(2500);
  check(hand ? "  unless A was picked by hand" : "A picked before her size is known, she doesn't fit: B then", before === "A" && await txt("#chips .on") === (hand ? "A" : "B"), before, await txt("#chips .on")); }
// a long line widens the view only while it's picked
await opened({ maps: [desk, floor], cur: 0, lines: [{ slot: 0, name: "Route 1", points: [[900, 0], [1800, 900]] }] }); await chip("Draw a line"); await chip("Around her"); await chip("Route 1"); await sleep(100); const wide = await js("width"); await chip("Route 1"); await sleep(100); check("a long line put back: the width of before", wide === 4000 && await js("width") === 1000, wide, await js("width"));
// Stop doesn't wait behind a big message
await opened({ maps: [desk, floor], cur: 0 }); await spotOn(150, -300); await tap("#run"); await sleep(300); await js(`Object.defineProperty(ws,"bufferedAmount",{value:5000,configurable:true})`); got.length = 0; await tap("#run"); const stopped = got.join(); await js("delete ws.bufferedAmount"); check("5 KB on their way out: Stop is sent all the same", stopped === "s", got); await sleep(400);
// the phone's lines while she's busy
await js(`localStorage.fifiRoutes=${JSON.stringify(JSON.stringify([{ n: "Route 1", s: [pt(3)], w: 1000 }]))}`); set({ ...stands, maps: [desk, floor], cur: 0, lines: [], refuse: "busy" }); await home(); got.length = 0; await tap("#toDraw"); await sleep(3500);
{ const n = got.filter(g => g[0] === 82).length; check("she's busy: a line is tried again after 1 to 2 s, not at once", n >= 2 && n <= 4, n); } check("  its name isn't free", await js("freeName()") === "Route 2", await js("freeName()")); set({ refuse: null }); await sleep(2500); check("  then it goes over", book().lines.length === 1 && (await keptHere()).length === 0);
// a new name while the list changes, and while a word is still being composed
set({ maps: [desk, floor] }); await tap("#mname"); await sleep(300); await tap(row(2, ".more")); await tap(row(2, "[data-a=rename]")); await type("Kitchen"); await js(`(i=>{i.mine=1;i.setSelectionRange(3,3)})(document.querySelector("#list input"))`);
set({ maps: [desk, floor, { ...floor, i: 2, name: "Third" }] }); await sleep(700); check("the list changes while a name is typed: field, cursor and text stay", await js(`(i=>i.mine===1&&i===document.activeElement&&i.selectionStart===3&&i.value==="Kitchen")(document.querySelector("#list input"))`) && (await rows())[2]?.startsWith("Third|"), await rows());
await type(""); await cdp("Input.imeSetComposition", { text: "Küche", selectionStart: 5, selectionEnd: 5 }); await sleep(150); check("  composing: it counts already", await js("naming") === "Küche" && !(await off(row(2, "[data-a=save]"))), await js("naming"));
set({ maps: [desk, floor] }); await sleep(700); await cdp("Input.insertText", { text: "Küche 2" }); await sleep(100); await tap(row(2, "[data-a=save]")); await sleep(700); check("  and is saved", book().maps[1].name === "Küche 2" && (await rows()).length === 2, book().maps.map(m => m.name));
// R12, R13
set({ maps: [desk] }); { const revs = []; for (let i = 0; i < 3; i++) { await js(`ask("c,0")`); await sleep(400); revs.push(book().maps.at(-1).rev); } check("a new map's rev is any number", new Set(revs).size > 1, revs); }
set({ maps: [{ ...floor, i: 0, rev: 7 }], cur: 0, lost: 0 }); await js("history.back()"); await sleep(700); await spotOn(200, 0); set({ maps: [{ ...floor, i: 0, rev: 60000 }] }); await sleep(1200); check("another map with the same number: nothing placed stays", await js("B") === null, await js("B")); await tap("#mname"); await sleep(300);
set({ maps: [desk, { ...floor, starts: {} }], cur: 0 }); await sleep(500); check("a map without a start point can't be used", await js(`ask("u,1").then(a=>a.r)`) === "bad");
set({ maps: [desk, { ...floor, starts: {}, dock: [100, 0, 1800] }], cur: 0 }); await sleep(900); check("  with a dock it can: the list says so", (await rows())[1] === "My map|Auto learn, dock", await rows());
await tap(row(2, ".use")); await sleep(1200); await shot("maps-dock-only"); check("    used: she's put in the dock", her.map === 1 && await js("scr") === "draw" && await txt("#run") === "She's in the dock" && !(await off("#run")), her.map, await txt("#run")); await tap("#mname"); await sleep(400);
await js(`Object.assign(Editor,{open(m,o){window.ed={o}},changed:()=>false,close(){}})`); await tap("#mdraw"); await sleep(300);
check("opts.ask: the list, a map, null", await js(`(async()=>{const a=ed.o.ask;return JSON.stringify([(await a("n")).maps.length,(await a("n,0")).name,await a("n,7")])})()`) === '[2,"Desk 1",null]'); set({ silent: true }); check("  no answer: null", await js(`Promise.all([ed.o.ask("n"),ed.o.ask("n,0")]).then(a=>a.every(q=>q===null))`)); set({ silent: false }); await sleep(1500); await js("history.back()"); await sleep(400);
// the pretend fifi as maps.c's maps_put: "busy" while a use, delete or new waits (she isn't on the map that comes yet); a copy changes nothing under her
{ const said = []; for (const m of ["u,1", "x,0", "w", "c,0"]) { set({ ...stands, maps: [desk, floor], cur: 0 }); await sleep(400); said.push(await js(`Promise.all([ask("${m}"),ask("a,1,0")]).then(a=>a.map(q=>q.r).join(" "))`)); await sleep(400); }
  check("a,1,k while a use, delete or new waits: busy", said.join() === "ok busy,ok busy,ok busy,ok ok", said); }
// the real editor, the page's own way to her: the save arrives, its answer doesn't
await opened({ maps: [floor], cur: 0 }); await tap("#mname"); await sleep(300); await tap("#mdraw"); await sleep(300);
got.length = 0; set({ late: 3600 }); await tap("#esave"); set({ late: 0 }); await till(`document.querySelector("#esay").textContent==="Not saved. Try again"`, 6000);
check("a save's answer is lost: said, the editor stays, the map is on her", await txt("#esay") === "Not saved. Try again" && await js("scr") === "edit" && book().maps.length === 2, await txt("#esay"), book().maps.length);
// only this second Save makes the editor ask her, through the page's own lookUp, whether the map arrived: "n", then the new map, "n,0"
await till("link()&&ws.readyState===1"); asked.length = 0; await tap("#esave"); await till(`scr==="maps"`, 6000); await sleep(600); await shot("maps-after-lost-save");
check("  Save again: the editor asks her for that map", asked.includes("n") && asked.includes("n,0"), asked);
check("  and closes: one map, not two, not sent a second time, back on the list", book().maps.length === 2 && got.filter(g => g[0] === 68).length === 1 && await js(`!document.querySelector("#esave")`) && await js("scr") === "maps" && (await rows()).length === 2 && (await rows())[0].startsWith("Desk 1|"), book().maps.map(m => m.name), await js("scr"), await rows());
// the dock: say where it is, go there, she's put in it
await opened({ ...stands, maps: [desk, floor], cur: 0, x: 0, y: -350, h: 1800 });
{ const has = async t => (await chips()).includes(t);
  check("a map without a dock: no way there", !await has("To the dock") && await has("Her dock is here")); got.length = 0;
  await chip("Her dock is here"); await sleep(600); check("  where it is: asks first", got.length === 0 && await has("Sure? She's in it now"), got);
  await chip("Sure? She's in it now"); await sleep(1200); check("  then it's on the map", got[0] === "a,4" && /^0,-350,-?1800$/.test(book().maps[0].dock?.join()) && await has("To the dock") && !await has("Her dock is here"), got, await chips()); await shot("dock-set");
  set({ x: 60, y: 100, h: 0 }); await sleep(400); got.length = 0; await chip("To the dock"); await sleep(200); await shot("dock-to");
  check("To the dock", await txt("#rbig") === "To the dock" && !(await off("#run")) && got.length === 0, await txt("#rbig")); await tap("#run"); await sleep(300); check("  sends h", got.join() === "h,1", got); await sleep(900); await shot("dock-way");
  for (let i = 0; i < 40 && her.nav === 1; i++) await sleep(300); await sleep(500); check("  there: says so", await txt("#rbig") === "In the dock", await txt("#rbig"));
  const p = await js(`(()=>{const b=box(),q=V().to(def.dock);return[q[0]+b.left,q[1]+b.top]})()`); await js("clean()"); await touch("touchStart", [p]); await touch("touchEnd", []); await sleep(200); check("a tap on it means it", await js("goal") === "dock", await js("goal"));
  set({ st: 5, why: 17, nav: 6 }); await sleep(400); await js(`history.back()`); await sleep(700); check("didn't get in: home says why", (await txt("#hsub")).startsWith("She couldn't get into the dock"), await txt("#hsub")); set({ st: 1, why: 0, nav: 0 }); await sleep(300); await tap("#toDraw"); await sleep(700);
  set({ lost: 1 }); await sleep(600); check("lost: the dock is a place to put her", await has("In the dock"), await chips()); await chip("In the dock"); await sleep(200); await shot("dock-put"); check("  how", await txt("#rsub") === "Push her all the way back into the dock" && await txt("#run") === "She's in the dock", await txt("#rsub"), await txt("#run"));
  got.length = 0; await tap("#run"); await sleep(600); check("  sends a,3, she knows where she is", got[0] === "a,3" && her.lost === 0 && her.y === -350, got); }
// her own screen has the sticks ("scr"): no phone drives her, every phone may stop her
{ const OWN = "She's being driven from her own screen", hid = s => js(`document.querySelector("${s}").hidden`);
  set({ ...stands, maps: [desk, floor], cur: 0, scr: 1 }); await home(); await sleep(400); await shot("own-screen-home");
  check("the arrows are open: home says so, no Stop while she stands", await txt("#hbig") === OWN && await txt("#hsub") === "" && await hid("#hstop") && !await hid("#toDrive"), await txt("#hbig"));
  set({ st: 8, why: 3 }); await sleep(300); await shot("own-screen-moves"); check("  she moves: Stop is there, and why she stopped", await txt("#hbig") === OWN && await txt("#hsub") === "Something's in front of her" && !await hid("#hstop"), await txt("#hsub"), await hid("#hstop"));
  await tap("#toSet"); await sleep(200); check("  in Settings too", !await hid("#sstop")); await tap("#sclose"); got.length = 0; await tap("#hstop"); check("  a tap sends s", got[0] === "s", got);
  set({ st: 1, why: 0 }); await sleep(900); await tap("#toDrive"); await sleep(400); check("Drive says so", await txt("#warn") === OWN, await txt("#warn")); set({ busy: 1 }); await sleep(300); check("  it isn't another phone", await txt("#warn") === OWN); set({ busy: 0 }); await size(844, 390); await sleep(300); await shot("own-screen-drive");
  const x0 = her.x, [x, y] = await mid("#thr"); await touch("touchStart", [[x, y]]); await touch("touchMove", [[x, y - 60]]); await sleep(600); check("  a push does nothing", her.x === x0 && await txt("#warn") === OWN, her.x);
  set({ scr: 0 }); await sleep(500); await shot("own-screen-let-go"); check("  she closes the arrows, the stick is still pushed: says to let go", her.x === x0 && await txt("#warn") === "Let go of the sticks first", her.x, await txt("#warn"));
  await touch("touchEnd", []); await sleep(300); check("    let go: the line is gone", await txt("#warn") !== "Let go of the sticks first", await txt("#warn"));
  { const [x, y] = await mid("#thr"); await touch("touchStart", [[x, y]]); await touch("touchMove", [[x, y - 60]]); await sleep(500); check("    pushed again: she goes", her.x > x0 + 5, her.x); await touch("touchEnd", []); await sleep(1800); }
  { set({ scr: 1 }); const [x, y] = await mid("#thr"); await touch("touchStart", [[x, y]]); await touch("touchMove", [[x, y - 60]]); await sleep(300); await js(`dispatchEvent(new Event("blur"))`); await sleep(200); check("  the page loses the finger (a call comes in): she's told it's let go", /^d,0,0,/.test(got.at(-1)), got.at(-1)); await touch("touchEnd", []); set({ scr: 0 }); await sleep(400); check("    so nothing to let go of", await txt("#warn") !== "Let go of the sticks first", await txt("#warn")); set({ scr: 1, st: 1 }); } await size(390, 844); await home(); set({ ...stands });
  await tap("#toDraw"); await sleep(700); await spotOn(200, 0); got.length = 0; await tap("#run"); await sleep(300); await till(`$("#rbig").textContent==="She didn't start"`, 6000); await shot("own-screen-send"); check("Go there: refused, says why", her.nav === 0 && her.st === 1 && got.some(g => String(g).startsWith("g,")) && await txt("#rsub") === OWN, await txt("#rbig"), await txt("#rsub"));
  set({ st: 8 }); await sleep(300); check("  she moves: Stop is there", await txt("#run") === "Stop" && await txt("#rbig") === OWN, await txt("#run")); set({ st: 1, scr: 0 }); await sleep(500); check("  closed: as before", await txt("#run") === "Go there" && !(await off("#run")), await txt("#run"), await txt("#rbig"));
  await home(); set({ scr: undefined }); await js(`say("d,0,0,1")`); await sleep(100); set({ st: 8 }); await sleep(300); check("an older display says nothing of it: as before", await txt("#hbig") === "Being driven" && await hid("#hstop"), await txt("#hbig")); await sleep(1800); check("  ready", await txt("#hbig") === "Ready when you are"); set({ scr: 0 }); }
// an older firmware: no maps
set({ ...stands, maps: [floor], cur: 1, lines: [] }); set({ map: undefined, rev: undefined, lv: undefined, learn: undefined, kp: undefined, sv: undefined }); await home(); got.length = asked.length = 0; await tap("#toDraw"); await sleep(600); await shot("maps-old-firmware");
check("older firmware: no name, no questions, the chips of before", await js(`document.querySelector("#mname").hidden`) && asked.length === 0 && (await chips()).join() === "To a spot,Draw a line,Crawl,1 m wide,Centre,New map", asked, await chips());
set({ lost: 1 }); await sleep(500); check("  lost: as before", (await chips()).join() === "She hasn't moved,New map from here" && await txt("#run") === "She's on A", await chips()); got.length = 0; await tap("#run"); await sleep(300); check("  sends a,1", got[0] === "a,1", got); set({ lost: 0 }); await sleep(600);
{ const a = await free(200, 100); check("  her one start point is A, the goal is B", a.startsWith("AB,"), a); await tap("#undo"); }
got.length = 0; await chip("New map"); await sleep(600); check("  New map asks first", got.length === 0 && (await txt("#chips")).includes("Sure?")); await chip("Sure? Tap again"); await sleep(700); check("    then clears", got[0] === "a,0", got);
await chip("Draw a line"); { const [cx, cy] = await mid("#map"); await touch("touchStart", [[cx, cy]]); for (let i = 1; i <= 10; i++) await touch("touchMove", [[cx + 4 * i, cy - 6 * i]]); await touch("touchEnd", []); await sleep(300); got.length = 0; await tap("#save"); check("  lines are kept on the phone", got.length === 0 && (await keptHere()).join() === "Route 1" && (await chips()).includes("Route 1"), got, await keptHere()); }
set({ ...stands, maps: [floor], cur: 1, rev: 0, learn: 1, sv: 0 });
// what goes into her display: one file, the scripts inside it
const web = path.dirname(fileURLToPath(import.meta.url));
execFileSync("sh", [path.join(web, "pack.sh")]);
const packed = zlib.gunzipSync(fs.readFileSync(path.join(web, "page.html.gz"))).toString();
check("page.html.gz: the scripts are inside", !packed.includes('src="/') && packed.includes("globalThis.MapDef") && packed.includes("const Editor"), packed.match(/src="\/[^"]*"/g));
await size(390, 844); await cdp("Page.navigate", { url: "http://localhost:8124/packed" }); await sleep(1500);
check("  and it opens", await js("typeof MapDef === 'object' && typeof Editor === 'object'") && await txt("#hbig") === "Ready when you are", await txt("#hbig"));
check("no page errors", errors.length === 0, errors);
await end();
