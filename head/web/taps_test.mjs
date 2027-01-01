// Quick taps, and a Stop without a link, in a real (headless) Chrome with real touches against mock.mjs:  node web/taps_test.mjs OUTDIR
// A tap meant for one page mustn't press what the next one puts under the finger, and no such rule may ever hold back a Stop.
import { start } from "./harness.mjs";
const { her, got, set, book, sleep, cdp, js, size, shot, touch, mid, tap, second, taps, txt, check, errors, end } = await start(8134, 9344);
const str = JSON.stringify, SUNSET = "2B1420FFD9B04A2436FF8800FFB347FF5A5A";
const till = async (s, ms = 4000) => { for (let i = 0; i < ms / 20 && !(await js(s)); i++) await sleep(20); return js(s); };
const shown = s => js(`(()=>{const e=document.querySelector(${str(s)});return!!e&&e.getClientRects().length>0})()`);
const desk = { i: 0, learn: 0, rev: 0, name: "Desk 1", rects: [{ k: 1, x0: -300, y0: -700, x1: 300, y1: 700 }], lines: [], starts: { A: [0, 0, 0], B: [150, -300, 0] }, dock: null };
const stands = { x: 0, y: 0, h: 0, v: 0, st: 1, f: 0, why: 0, l: 0, nav: 0, lost: 0, kp: 0, busy: 0, scr: 0, th: "appy", edge: 5000 };
const home = async (o = {}) => { set({ ...stands, maps: [desk, { ...desk, i: 1, name: "Desk 2" }], cur: 0, themes: [], ...o }); await cdp("Page.navigate", { url: "http://localhost:8134/" }); await sleep(1000); got.length = 0; };
const go = async () => { set({ x: 0, y: 0, h: 0, why: 0, st: 1, nav: 0 }); await js(`say("r,1,0,0,2000,0")`); await till("running()"); got.length = 0; };
// two taps of 50 ms on p, the second one lands ms after the first
const twice = async (p, ms) => { for (let i = 0; i < 2; i++) { if (i) await sleep(ms - 50); await touch("touchStart", [p]); await sleep(50); await touch("touchEnd", []); } await sleep(450); };
// a point that's on both: a = [x, y, w, h] as mid() gives it
const both = (a, b) => [0, 1].map(i => (Math.max(a[i] - a[i + 2] / 2, b[i] - b[i + 2] / 2) + Math.min(a[i] + a[i + 2] / 2, b[i] + b[i + 2] / 2)) / 2);
const over = (a, b) => [0, 1].every(i => Math.abs(a[i] - b[i]) < (a[i + 2] + b[i + 2]) / 2 - 4);
const spot = async (x, y) => { const p = await js(`(()=>{const b=box(),p=V().to([${x},${y}]);return[b.left+p[0],b.top+p[1]]})()`); await touch("touchStart", [p]); await sleep(40); await touch("touchEnd", []); await sleep(150); };
const GAPS = [120, 200, 300];

// ---- a double tap on a button that opens a page ----
for (const ms of GAPS) {
  await home({ lost: 1 }); await tap("#toDraw"); await sleep(600); const run = await mid("#run"), on = await txt("#run"); await tap("#dclose"); await sleep(500); const p = both(await mid("#toDraw"), run); got.length = 0;
  await twice(p, ms); check(`lost, Send her twice, ${ms} ms apart: she isn't put on A`, on === "She's on A" && await js("scr") === "draw" && got.length === 0 && her.lost === 1, on, got);
  await tap("#run"); await sleep(300); check("  a moment later the button works", got.join() === "a,1,0" && her.lost === 0, got);
}
for (const ms of GAPS) {
  await home(); await tap("#toDraw"); await sleep(600); const run = await mid("#run"); await js("history.back()"); await sleep(500); const p = both(await mid("#toDraw"), run); got.length = 0;
  await js(`$("#toDraw").addEventListener("click",()=>{B=[100,0];drawText()})`);      // as if the spot was still there
  await twice(p, ms); check(`a spot is chosen, Send her twice, ${ms} ms apart: she stays`, await txt("#run") === "Go there" && !(await js(`$("#run").disabled`)) && got.length === 0 && her.nav === 0, await txt("#run"), got);
}
await size(844, 390); await home(); await tap("#toDrive"); await sleep(500); const safe = await mid("#safe"), top = await mid("#top"); await tap("#dx"); await sleep(500);
{ const drive = await mid("#toDrive"); check("sideways: Safety and the speed come up under Drive", over(drive, safe) && over(drive, top), drive, safe, top);
  for (const ms of GAPS) for (const [what, q] of [["Safety stays on", safe], ["the speed stays", top]]) {
    await twice(both(drive, q), ms); check(`  Drive twice, ${ms} ms apart: ${what}`, await js("scr") === "drive" && await js("safe") === true && await js("vmax") === 100, await js("scr"), await js("safe"), await js("vmax")); await tap("#dx"); await sleep(500); }
  await tap("#toDrive"); await tap("#safe"); check("  a moment later Safety can be switched", await js("safe") === false); await tap("#top"); check("    and the speed", await js("vmax") > 100, await js("vmax")); await tap("#dx"); await sleep(400);
  // a stick isn't a tap. (Not full screen here: headless Chrome takes the finger away when it goes there)
  { const [x, y] = await mid("#toDrive"); await js("document.documentElement.requestFullscreen=undefined"); await touch("touchStart", [[x, y]]); await touch("touchEnd", []); await till(`scr==="drive"`); const t0 = Date.now(), [a, b] = await js(`(r=>[r.x+r.width/2,r.y+r.height/2])($("#thr").getBoundingClientRect())`); got.length = 0;
    await touch("touchStart", [[a, b]]); await touch("touchMove", [[a, b - 60]]); await sleep(120); const ms = Date.now() - t0; check("  a stick pushed right after Drive opens: she goes", ms < 320 && /^d,[1-9]/.test(got.at(-1)), ms, got.at(-1));
    await touch("touchEnd", []); await sleep(100); check("    and letting go stops her", /^d,0,0,/.test(got.at(-1)), got.at(-1)); }
  // the finger is down on the button's place when the page comes
  await sleep(400); await tap("#dx"); await sleep(600); { const p = both(drive, safe); await touch("touchStart", [p]); await sleep(100); await js(`$("#toDrive").onclick()`); await sleep(500); await touch("touchEnd", []); await sleep(300); check("  a finger that was down before Drive came, lifted long after: nothing", await js("scr") === "drive" && await js("safe") === true, await js("scr"), await js("safe")); }
  await js("history.back()"); await sleep(400); }
await size(390, 844);
for (const ms of GAPS) { await home(); await tap("#toSet"); await sleep(300); const a = await mid("#toThemes"); await twice([a[0], a[1]], ms); await sleep(300); check(`Themes › twice, ${ms} ms apart: her theme stays`, await js("scr") === "themes" && her.th === "appy" && !got.some(g => /^t,use/.test(g)), await js("scr"), got); }
// the map: a row tapped twice, and what comes up is the drawing
for (const ms of GAPS) { await home(); await tap("#toDraw"); await sleep(600); await tap("#mname"); await sleep(400); const a = await mid("#list .use"); await js(`history.pushState("maps","")`); await js(`history.back()`); await sleep(400);
  await twice([a[0], a[1] + 10], ms); check(`the map in use tapped twice, ${ms} ms apart: no spot is placed`, await js("scr") === "draw" && await js("B") === null, await js("scr"), await js("B")); }
await spot(100, 0); check("  a moment later a tap places one", await js("!!B"), await js("B"));
// the map editor: Edit twice, and a finger that drags right away
for (const ms of [200, 300]) { await home(); await tap("#toDraw"); await sleep(600); await tap("#mname"); await sleep(400); await tap("#list .more"); await js(`$("#list [data-a=edit]").click()`); await till(`scr==="edit"`); await sleep(ms - 120);
  const p = await js(`(()=>{const c=$("#edit canvas");if(!c.dataset.view)return null;const b=c.getBoundingClientRect(),[x,y,k]=c.dataset.view.split(",").map(Number);return[b.left+b.width/2+y*k,b.top+b.height/2+x*k]})()`);
  await touch("touchStart", [p]); for (let i = 1; i < 6; i++) await touch("touchMove", [[p[0], p[1] - 12 * i]]); await touch("touchEnd", []); await sleep(100);
  check(`the editor is ${ms} ms old: a finger on A doesn't move it`, !(await js("Editor.changed()"))); await sleep(400);
  await touch("touchStart", [p]); for (let i = 1; i < 6; i++) { await sleep(16); await touch("touchMove", [[p[0], p[1] - 12 * i]]); } await touch("touchEnd", []); await sleep(200); check("  a moment later it does", await js("Editor.changed()")); }
// its question: what was selected isn't deleted
for (const ms of GAPS) { if (!(await shown("#eask"))) await tap("#eback"); const stay = await mid("#eask button:nth-child(2)"), del = await mid("#edel"), n = await js("$('#ename').textContent"); await twice(both(stay, del), ms);
  check(`Stay twice, ${ms} ms apart: what was selected is still there`, over(stay, del) && !(await shown("#eask")) && await js(`!$("#edel").disabled`) && n === "Desk 1", stay, del); if (await js(`$("#edel").disabled`)) { await tap("#eundo"); } }
await tap("#edel"); check("  a moment later Delete works", await js(`$("#edel").disabled`));
await tap("#eback"); await js(`window.old=$("#eask button:nth-child(1)")`); { const [x, y] = await mid("#eback"); await js(`$("#eask button:nth-child(2)").click()`); await sleep(500); await twice([x, y], 200); check("‹ Maps twice: the question stays up", await shown("#eask") && await js("scr") === "edit"); }
// the theme editor's question: under Stay are the colours
for (const [w, h] of [[390, 844], [844, 390]]) { await size(w, h); await home({ themes: [{ i: 0, n: "Sunset", c: SUNSET }] }); await tap("#toSet"); await tap("#toThemes"); await sleep(400); await tap("#tnew"); await sleep(300); await tap('#trows [data-k="5"]'); await sleep(400); await js("window.six=()=>[...document.querySelectorAll('#trows small')].map(e=>e.textContent).join()"); { const [x, y] = await mid("#tfield"); await touch("touchStart", [[x, y]]); await touch("touchEnd", []); await sleep(400); }
  for (const ms of GAPS) { await js(`$("#trows").scrollTop=1e4`); await tap("#tback"); const six = await js("six()"), stay = await mid("#task button:nth-child(2)"), hits = []; for (const s of ["#thue", "#tfield", "#thex"]) if (over(stay, await mid(s))) hits.push(s);
    await twice(hits[0] ? both(stay, await mid(hits[0])) : stay.slice(0, 2), ms); check(`${w} wide, the theme's Stay twice, ${ms} ms apart: ${hits[0]} under it does nothing`, hits.length > 0 && await js("six()") === six && !(await shown("#task")) && await js("document.activeElement.id") !== "thex", six, await js("six()"), await js("document.activeElement.id")); await js("document.activeElement.blur()"); }
}
await size(390, 844);

// ---- the chosen spot is forgotten when Send her is closed ----
await home(); await tap("#toDraw"); await sleep(600); await spot(100, 100); await cdp("Emulation.setFocusEmulationEnabled", { enabled: true });
await js(`document.dispatchEvent(new Event("visibilitychange"));dispatchEvent(new Event("blur"))`); await sleep(200); check("the phone is locked: the spot stays", await js("!!B") && await js("scr") === "draw");
await tap("#mname"); await sleep(300); await tap("#mclose"); await sleep(400); check("  the maps are looked at: it stays", await js("!!B"));
await tap("#dclose"); await sleep(500); await tap("#toDraw"); await sleep(500); check("Send her closed: the spot is forgotten", await js("B") === null && await js(`$("#run").disabled`) && await txt("#rbig") === "Where to?", await js("B"), await txt("#rbig"));
await spot(200, 400); await tap("#run"); await sleep(900); await tap("#dclose"); await sleep(500); await tap("#toDraw"); await sleep(500); check("  not while she's on her way there", await js("!!B") && await txt("#run") === "Stop", await js("B"), await txt("#run"));
await tap("#dclose"); await sleep(500); await tap("#hstop"); await sleep(1200); await tap("#toDraw"); await sleep(500); check("  stopped from home: forgotten too", await js("B") === null && await js(`$("#run").disabled`), await js("B"));

// ---- no rule holds back a Stop: on every page that has one, right after it came up, and with a second finger ----
const PAGES = { home: [async () => { await js(`$("#toSet").onclick()`); await sleep(500); await js(`show("home")`); }, "#hstop"], Settings: [() => js(`$("#toSet").onclick()`), "#sstop"], "Send her": [() => js(`$("#toDraw").onclick()`), "#run"],
  Themes: [() => js("Themes.open()"), "#themes [data-stop]"], "the theme editor": [async () => { await js("Themes.open()"); await till(`!!$("#tnew")&&!$("#tnew").disabled`); await js(`$("#tnew").onclick()`); await till(`scr==="tedit"`); }, "#tedit [data-stop]"],
  "its question": [async () => { await PAGES["the theme editor"][0](); await sleep(300); await js(`$('#trows [data-k="5"]').onclick()`); await sleep(400); const [x, y] = await mid("#tfield"); await touch("touchStart", [[x, y]]); await touch("touchEnd", []); await sleep(500); await js(`$("#tback").onclick()`); }, "#tedit [data-stop]"] };
for (const [name, [opens, stop]] of Object.entries(PAGES)) for (const two of [false, true]) {
  await home(); await go(); if (two && name !== "its question") await touch("touchStart", [[4, 300]]); await opens(); if (two && name === "its question") await touch("touchStart", [[4, 300]]);
  const t0 = await js("typeof newAt==='undefined'?0:performance.now()-newAt"), on = await shown(stop); got.length = 0;
  if (two) await second([4, 300], stop); else { const [x, y] = await mid(stop); await touch("touchStart", [[x, y]]); await sleep(50); await touch("touchEnd", []); } await sleep(150);
  check(`${name}, ${Math.round(t0)} ms old${two ? ", a second finger" : ""}: Stop stops her`, on && t0 < 250 && got.filter(g => g === "s").length === 1 && her.st === 1, on, t0, got); if (two) await touch("touchEnd", []);
}
// "Go there" turns into Stop while a finger that came too early is on it
await home(); await js(`$("#toDraw").onclick();B=[100,0];drawText()`); { const [x, y] = await mid("#run"); await touch("touchStart", [[x, y]]); await js(`say("r,1,0,0,2000,0")`); await till("running()"); got.length = 0; await touch("touchEnd", []); await sleep(200); check("the button turns into Stop under a finger that came too early: it stops her", got.join() === "s" && her.st === 1, got); }
// and once more after a Stop: an old "held" mustn't swallow it
await go(); { const [x, y] = await mid("#run"); await touch("touchStart", [[x, y]]); await sleep(50); await touch("touchEnd", []); await sleep(1000); await js(`show("home")`); await sleep(300); await js(`$("#toDraw").onclick();B=[100,0];drawText()`); await touch("touchStart", [[x, y]]); await js(`say("r,1,0,0,2000,0")`); await till("running()"); got.length = 0; await touch("touchEnd", []); await sleep(200); check("  also after an earlier Stop", got.join() === "s" && her.st === 1, got); }
// typing right after a change
await home(); await js(`$("#toDraw").onclick()`); await sleep(600); await js(`open("maps")`); await sleep(400); await tap("#list .more"); await tap("#list [data-a=rename]"); await js(`newAt=performance.now()`); await js(`$("#list input").select()`); await cdp("Input.insertText", { text: "Table" }); for (const type of ["keyDown", "keyUp"]) await cdp("Input.dispatchKeyEvent", { type, key: "Enter", code: "Enter", windowsVirtualKeyCode: 13, text: type === "keyDown" ? "\r" : undefined }); await sleep(500);
check("typing and Enter are never held back", book().maps[0].name === "Table", book().maps[0].name);

// ---- a Stop while the link is made again ----
// outs: [what was said, on which link]
const log = () => js("window.outs=[];window.socks=[ws];if(!window.hooked){window.hooked=1;const f=WebSocket.prototype.send;WebSocket.prototype.send=function(m){if(!socks.includes(this))socks.push(this);outs.push([m,socks.indexOf(this)]);return f.call(this,m)}}0");
for (const ms of [30, 300, 650]) { await home(); await go(); await log(); const p = await mid("#hstop"); set({ drop: true }); await till("ws.readyState!==1", 500); await sleep(ms); const closed = await js("ws.readyState!==1"); await touch("touchStart", [p]); await touch("touchEnd", []); const said = [await txt("#hbig"), await txt("#hsub")]; await till("socks.length>1", 2500); await sleep(300); const first = await js("outs.find(o=>o[1]===1)?.[0]");
  check(`the link drops, Stop ${ms} ms later: it goes out first on the new link, she stops`, closed && first === "s" && her.st === 1 && got.join() === "s", closed, first, got, her.st); check("  and the page said there's no link", ms > 600 || said[0] === "No connection" && /Stop/.test(said[1]), said); }
const WORDS = { home: () => txt("#hbig"), Settings: () => txt("#settings .title"), "Send her": () => txt("#rbig"), Themes: () => txt("#tnote"), "the theme editor": () => txt("#tsay"), "its question": () => txt("#tsay") };
for (const [name, [opens, stop]] of Object.entries(PAGES)) {
  await home(); await go(); await opens(); await sleep(600); await shot("link-before-" + name.replaceAll(" ", "-")); got.length = 0; set({ away: true }); await sleep(2300); const on = await shown(stop), said = await WORDS[name](); await shot("link-away-" + name.replaceAll(" ", "-"));
  check(`${name}: no link for 2.3 s, she was on her way: Stop stays, and the page says so`, on && /No connection/.test(said), on, said); if (on) await tap(stop); await shot("link-stop-" + name.replaceAll(" ", "-")); check("  still there after a tap", await shown(stop)); set({ away: false }); await sleep(1500);
  check("  the link is back: she stops, nothing else is sent, Stop goes", got.filter(g => !/^t/.test(g)).join() === "s" && her.st === 1 && (name === "Send her" ? await txt(stop) !== "Stop" : !(await shown(stop))), got, her.st); }
await home(); await go(); set({ away: true }); await sleep(2000); set({ st: 1, nav: 0, drop: true }); await js(`say("s")`); her.st = 1; await sleep(100); set({ away: false }); await till("link()"); await sleep(300); check("no Stop tapped: none is sent on the new link", !got.includes("s"), got);
await home(); await go(); set({ away: true }); await sleep(300); await tap("#hstop"); await sleep(5200); const late = await txt("#hsub"); set({ away: false }); await till("link()"); await sleep(600); check("a Stop of more than 5 s ago isn't sent any more, and the page didn't promise it", got.length === 0 && await shown("#hstop") && !/Stop (goes|is)/.test(late), got, late); await tap("#hstop"); check("  tapped again it is", got.join() === "s" && her.st === 1, got);
await home(); set({ away: true }); await sleep(2300); check("she stood: no Stop without a link", !(await shown("#hstop")) && await txt("#hbig") === "No connection"); set({ away: false }); await sleep(900);
// only Stop is kept: anything else said without a link is gone
await home(); set({ away: true }); await sleep(300); await js(`say("g,1,100,0");say("r,1,0,0,300,0");say("d,50,0,1")`); set({ away: false }); await sleep(1600); check("nothing that starts her is kept", got.length === 0 && her.st === 1, got);

// ---- "Sure? Tap again" isn't passed by a double tap ----
const sure = async (name, opens, s, sent) => {
  for (const ms of [120, 250, 400]) { await opens(); got.length = 0; const [x, y] = await mid(s); await twice([x, y], ms); await sleep(200); const q = await shown(s) ? await txt(s) : ""; check(`${name}, tapped twice ${ms} ms apart: it still asks`, got.length === 0 && /Sure/.test(q), got, q); if (ms > 120) continue; await sleep(2900); check("  and then not any more", await shown(s) && !/Sure/.test(await txt(s))); }
  await opens(); got.length = 0; await tap(s); await sleep(300); await tap(s); await sleep(500); check("  a second tap after more than 500 ms does it", got.join() === sent, got); };
const draws = async o => { await home(o); await js(`$("#toDraw").onclick()`); await sleep(700); }, lastChip = async () => { await js(`{const f=chips;chips=()=>{f();$("#chips").lastChild.id="lastchip";$("#chips").scrollLeft=1e4};chips()}`); await sleep(200); };
await sure("a map's Delete", async () => { await draws(); await js(`open("maps")`); await sleep(500); await tap("#list .row:nth-child(2) .more"); }, "#list [data-a=delete]", "x,1");
for (const [w, h] of [[390, 844], [320, 568], [844, 390]]) await sure(`${w} wide, a theme's Delete`, async () => { await size(w, h); await home({ themes: [{ i: 0, n: "Sunset", c: SUNSET }] }); await js("Themes.open()"); await sleep(500); await js(`$("#tgrid .more").scrollIntoView({block:"center"})`); await tap("#tgrid .more"); await js(`$("#tgrid [data-a=delete]").scrollIntoView({block:"nearest"})`); }, "#tgrid [data-a=delete]", "t,del,0");
await size(390, 844);
await sure("Her dock is here", async () => { await draws(); await lastChip(); }, "#lastchip", "a,4");
const older = { map: undefined, rev: undefined, lv: undefined, learn: undefined, kp: undefined, sv: undefined };
for (const lost of [0, 1]) await sure(lost ? "New map from here" : "an older firmware's New map", async () => { await home(); set({ ...older, lost }); await sleep(300); await js(`$("#toDraw").onclick()`); await sleep(600); await lastChip(); }, "#lastchip", "a,0");
set({ map: 0, rev: 0, lv: 0, learn: 1, kp: 0, sv: 0, lost: 0 });

// ---- a refused start says why at once ----
for (const [o, b] of [[{ busy: 1 }, "She's busy, or another phone is driving her"], [{ scr: 1 }, "She's being driven from her own screen"]]) {
  await home(o); await js(`$("#toDraw").onclick()`); await sleep(600); await spot(100, 0); got.length = 0; const [x, y] = await mid("#run"); await touch("touchStart", [[x, y]]); await touch("touchEnd", []); await sleep(350); const a = [await txt("#rbig"), await txt("#rsub")]; await shot("refused"); await sleep(1500);
  check("refused: said at once, and it stays", got[0]?.startsWith("g,") && a[0] === "She didn't start" && a[1] === b && await txt("#rbig") === "She didn't start" && await txt("#rsub") === b && her.nav === 0, a, await txt("#rbig"), got); check("  and she can be sent again", await txt("#run") === "Go there" && !(await js(`$("#run").disabled`)));
  set({ busy: 0, scr: 0 }); await sleep(300); await tap("#run"); await sleep(600); check("    that works", await txt("#run") === "Stop" && her.nav === 1, await txt("#run")); await tap("#run"); await sleep(300); }

// ---- the pretend fifi refuses what net.c refuses ----
{ const phone = async () => { const w = new WebSocket("ws://localhost:8134/ws"), q = []; await new Promise(r => w.onopen = r); w.onmessage = e => q.shift()(typeof e.data === "string" ? JSON.parse(e.data) : e.data); return { say: m => new Promise(r => { q.push(r); w.send(m); }), close: () => w.close() }; };
  await js("connect=()=>{};ws.close()"); const a = await phone(), b = await phone(), R = "r,1,0,0,300,0", G = "g,1,100,0", s = async m => (await a.say(m)).no, ready = o => set({ ...stands, maps: [{ ...desk, dock: [-200, 0, 0] }], cur: 0, ...o });
  const said = []; for (const o of [{ st: 2 }, { st: 3 }, { st: 8 }, { busy: 1 }, { scr: 1 }]) { ready(o); const x = []; for (const m of [R, G, "h,1"]) { x.push(await s(m)); } said.push(x.join("") + her.nav); } check("moving, another phone, her own screen: r, g and h are refused", said.every(x => x === "1110"), said);
  ready(); check("  lost: g and h", (ready({ lost: 1 }), await s(G) === 1 && await s("h,1") === 1)); ready(); check("  too far, or no such speed: nothing happens", await s("g,1,5000,0") === 0 && await s("g,3,10,10") === 0 && her.nav === 0, her.nav);
  for (const m of [R, G, "h,1"]) { ready(); const x = await s(m); await sleep(700); const on = her.st === 3; await s("s"); await sleep(100); check(`  ${m} is taken while she stands, and s ends it`, x === 0 && on && her.st === 1 && her.nav !== 1, x, on, her.st, her.nav); }
  for (const st of [2, 3, 8]) { ready({ st }); await s("s"); check(`  s ends state ${st}`, her.st === 1, her.st); }
  ready(); await b.say("d,50,0,1"); const mine = await a.say("p"), his = await b.say("p"); ready(); const no = await s(G); check("  the other phone has the sticks: busy for this one only, no start", mine.busy === 1 && his.busy === 0 && no === 1, mine.busy, his.busy, no); { const x = her.x; await a.say("d,-100,0,1"); await sleep(100); check("    and these sticks do nothing", her.x >= x, her.x - x); }
  await sleep(1600); ready(); check("    1.5 s after its last push they're free", await s(G) === 0); await s("s");
  check("  no theme may be called as a built-in one", (await Promise.all(["System", "system", "appy mono", "appy-mono", "fifi"].map(n => a.say(`t,save,255,${SUNSET},${n}`)))).every(r => r.r === "bad") && (await a.say(`t,save,255,${SUNSET},Mine`)).r === "ok"); a.close(); b.close(); }
check("no page errors", errors.length === 0, errors);
await end();
