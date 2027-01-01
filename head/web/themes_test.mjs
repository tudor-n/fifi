// Own colour themes on the phone: the list and the editor, in a real (headless) Chrome with real touches against mock.mjs:
//   node web/themes_test.mjs OUTDIR
import fs from "node:fs"; import path from "node:path"; import { fileURLToPath } from "node:url";
import { start, unread } from "./harness.mjs";
const { her, got, asked, set, book, another, sleep, cdp, js, size, shot, touch, mid, tap, second, taps, txt, check, errors, end } = await start(8132, 9342);
const Theme = (await import("./theme.js"), globalThis.Theme), str = JSON.stringify;
const hex = six => six.map(c => c.slice(1)).join(""), FIFI = Theme.six("fifi"), SUNSET = "2B1420FFD9B04A2436FF8800FFB347FF5A5A", MINT = "F4FFF900503CDDF5E8007A5A00A37AB04A00";
const till = async (s, ms = 4000, on = js) => { for (let i = 0; i < ms / 50 && !(await on(s)); i++) await sleep(50); return on(s); };
const tries = () => got.filter(g => /^t,try/.test(g)).map(g => g.slice(6)), sent = () => got.filter(g => typeof g === "string" && !/^t,try/.test(g));
const shown = s => js(`(()=>{const e=document.querySelector(${str(s)});return!!e&&e.getClientRects().length>0})()`);
const tile = id => `#tgrid [data-id="${id}"]`, names = () => js(`[...document.querySelectorAll("#tgrid .use span")].map(e=>e.textContent)`);
const inUse = () => js(`[...document.querySelectorAll("#tgrid .tile.on")].map(e=>e.dataset.id).join()`);
const code = k => js(`document.querySelectorAll("#trows small")[${k}].textContent`), codes = async () => (await Promise.all([0, 1, 2, 3, 4, 5].map(code))).join("").replaceAll("#", "");
const row = async k => { await js(`document.querySelector('#trows [data-k="${k}"]').scrollIntoView({block:"nearest"})`); await tap(`#trows [data-k="${k}"]`); };
const type = async (s, t, enter) => { await js(`{const i=document.querySelector(${str(s)});i.focus();i.select()}`); await cdp("Input.insertText", { text: t }); if (enter) for (const q of ["keyDown", "keyUp"]) await cdp("Input.dispatchKeyEvent", { type: q, key: "Enter", code: "Enter", text: q === "keyDown" ? "\r" : undefined, windowsVirtualKeyCode: 13 }); await sleep(150); };
const say = () => txt("#tsay"), note = () => txt("#tnote"), asks = () => js(`document.querySelector("#task")?.hidden!==false?"":document.querySelector("#task .big").textContent`);
const answer = n => tap(`#task button:nth-child(${n})`), page = async () => (await js(`getComputedStyle(document.body).backgroundColor`)).match(/\d+/g).map(v => (+v).toString(16).padStart(2, "0")).join("").toUpperCase();
// at(x, y): a spot in the field, 0..1 from the left and the top; beyond that it's outside
const field = async () => { const [x, y, w, h] = await mid("#tfield"); return (a, b) => [x + w * (a - .5), y + h * (b - .5)]; };
// from p0, inside, to p: a finger that slides to the edge
const slide = async (p0, p) => { await touch("touchStart", [p0]); await sleep(40); await touch("touchMove", [p]); await sleep(40); await touch("touchEnd", []); await sleep(300); };
const poke = p => slide([p[0] + 1, p[1] + 1], p);
const list = async () => { await js(`history.replaceState("home","");show("home")`); await tap("#toSet"); await tap("#toThemes"); await till(`!!document.querySelector("#tgrid .use:not(:disabled)")`); await sleep(150); };
const more = async (id, a) => { await tap(tile(id) + " .more"); if (a) await tap(`#tgrid [data-a=${a}]`); };
const fresh = async (o = {}) => { set({ themes: [], th: "fifi", st: 1, nav: 0, f: 0, refuse: null, silent: false, late: 0, ...o }); await sleep(300); await list(); got.length = 0; asked.length = 0; };

// ---- the list ----
await fresh({ themes: [{ i: 1, n: "Sunset", c: SUNSET }, { i: 4, n: "<b>Mint</b>, 2", c: MINT }] }); await shot("list");
check("list: the five, then the own ones, names as they were typed", str(await names()) === str(["appy", "appy mono", "fifi", "fifi black", "System", "Sunset", "<b>Mint</b>, 2"]), await names());
check("  the one in use is marked, nothing was sent", await inUse() === "fifi" && sent().length === 0, await inUse(), got);
check("  in their own colours", await js(`getComputedStyle(document.querySelector(${str(tile("own1"))})).backgroundColor`) === "rgb(43, 20, 32)");
check("  only own ones have a …", await js(`document.querySelectorAll("#tgrid .more").length`) === 2);
await tap(tile("own1") + " .use"); await sleep(300); check("a tap uses it, the page follows", got.join() === "t,use,own1" && her.th === "own1" && await inUse() === "own1" && await page() === "2B1420", got, await page()); await shot("list-own");
await tap(tile("system") + " .use"); await sleep(300); check("  a built-in one too", her.th === "system" && await inUse() === "system" && await page() === "000000", her.th);
set({ th: "own4" }); await sleep(400); check("chosen on her screen: the mark moves", await inUse() === "own4"); await shot("list-white");
await more("own1"); await shot("list-more"); check("…: Edit, Rename, Delete", str(await js(`[...document.querySelectorAll("#tgrid .acts button")].map(b=>b.textContent)`)) === str(["Edit", "Rename", "Delete"]));
check("  all at least 44 high", await js(`[...document.querySelectorAll("#themes button")].filter(b=>b.offsetHeight).every(b=>b.offsetHeight>=44&&b.offsetWidth>=44)`));
// rename
got.length = 0; await tap("#tgrid [data-a=rename]"); await shot("list-rename"); await type("#tgrid input", "fifi black", true); check("rename: a built-in's name is refused, with words", sent().length === 0 && await note() === "That name is taken", await note());
await type("#tgrid input", "<b>Mint</b>, 2", true); check("  one that's taken too", sent().length === 0 && await note() === "That name is taken");
await type("#tgrid input", `  Dawn "red", \\ and more than 16`); check("  16 letters, no quotes", await js(`document.querySelector("#tgrid input").value.trim()`) === "Dawn red,  and", await js(`document.querySelector("#tgrid input").value`));
await type("#tgrid input", "Dawn, red", true); await sleep(300); check("  a good one: same colours, same place", sent().join() === `t,save,1,${SUNSET},Dawn, red` && (await names()).includes("Dawn, red") && !(await shown("#tgrid .acts")), got);
check("  the one in use stays", her.th === "own4");
await more("own1", "rename"); set({ themes: [{ i: 4, n: "Mint", c: MINT }] }); await sleep(500); check("deleted elsewhere while its name is typed: words, no error", await note() === "Deleted on another phone" && !(await shown("#tgrid form")), await note());
// the row was opened for one theme, and another phone puts a different one in its place
const swap = { i: 4, n: "Other", c: SUNSET };
set({ themes: [{ i: 4, n: "Mint", c: MINT }] }); await sleep(500); await more("own4", "delete"); got.length = 0; set({ late: 250 }); await sleep(300); { const [x, y] = await mid("#tgrid [data-a=delete]"); set({ themes: [swap] }); await touch("touchStart", [[x, y]]); await touch("touchEnd", []); } await sleep(1300); set({ late: 0 }); await sleep(300);
check("another theme in its place: Delete leaves it", !sent().some(g => g.startsWith("t,del")) && book().themes.length === 1 && await note() === "Changed on another phone. Look again", got, await note());
for (let i = 0; i < 2; i++) if (await shown("#tgrid [data-a=delete]")) { await tap("#tgrid [data-a=delete]"); await sleep(200); } await sleep(400); check("  asked again for that one: gone", book().themes.length === 0, got);
set({ themes: [{ i: 4, n: "Mint", c: MINT }] }); await sleep(500); await more("own4", "rename"); await type("#tgrid input", "Mine"); got.length = 0; set({ themes: [swap] }); await sleep(400); await tap("#tgrid [data-a=save]"); await sleep(400);
check("  Rename leaves it too, what's typed stays", !sent().some(g => g.startsWith("t,save")) && book().themes[0].n === "Other" && await js(`document.querySelector("#tgrid input")?.value`) === "Mine", got, await note());
set({ th: "own4", themes: [{ i: 1, n: "Sunset", c: SUNSET }, { i: 4, n: "Mint", c: MINT }] }); await js(`document.querySelector("#tclose").click()`); await sleep(300); await tap("#toThemes"); await sleep(400);
// delete
set({ themes: [{ i: 1, n: "Sunset", c: SUNSET }, { i: 4, n: "Mint", c: MINT }] }); await sleep(500); got.length = asked.length = 0;
await more("own4", "delete"); check("delete asks once", sent().length === 0 && await txt("#tgrid [data-a=delete]") === "Sure? Tap again"); await sleep(200); await tap("#tgrid [data-a=delete]"); await sleep(300);
check("  the one in use deleted: back to appy", got.join() === "t,del,4" && her.th === "appy" && await inUse() === "appy" && !(await names()).includes("Mint"), got, her.th, await inUse()); check("  the list is asked for once or twice, not on and on", asked.filter(t => t === "t").length < 12, asked.length);
await more("own1", "delete"); await sleep(3200); check("  not tapped again: it stays", await txt("#tgrid [data-a=delete]") === "Delete" && book().themes.length === 1); await more("own1");
set({ refuse: "busy" }); await tap(tile("fifi") + " .use"); await sleep(200); check("refused: it says why", (await note()).startsWith("She's still busy") && await inUse() === "appy", await note()); set({ refuse: null });

// ---- a new one from "fifi" ----
await fresh(); await tap("#tnew"); await sleep(300); await shot("edit");
check("new: named, her colours from fifi", await txt("#tedit .title") === "Theme 1" && await codes() === hex(FIFI), await codes());
check("  her face is on top, six parts", await js(`document.querySelectorAll("#tface ellipse").length`) === 2 && str(await js(`[...document.querySelectorAll("#trows span")].map(e=>e.textContent)`)) === str(["Background", "Eyes", "Menus", "Buttons", "Accent", "Warnings"]));
check("  no browser picker anywhere", !(await js(`!!document.querySelector("input[type=color]")`)));
got.length = 0; const want = ["#102030", "#F0E0D0", "#304050", "#40C080", "#8060FF", "#FF4020"];
for (const k of [0, 1, 2, 3, 4, 5]) { await row(k); await sleep(150); if (k === 2) await shot("edit-open"); await type("#thex", [want[k], want[k].slice(1).toLowerCase(), ` ${want[k]}  `][k % 3]); }
await sleep(300); check("each of the six by its code, with and without #, small, with spaces", await codes() === hex(want), await codes());
check("  she wears it, and so does the page", her.th === "fifi" && book().trying === hex(want) && await page() === "102030", book().trying, await page());
check("  the face on top has the eyes' colour", await js(`getComputedStyle(document.querySelector("#tface ellipse")).fill`) === "rgb(240, 224, 208)");
// wrong codes
got.length = 0; for (const t of ["#12345", "#12345G", "red", "#1234567", "12 34 56", "", "#abc"]) { await type("#thex", t); if (!await js(`document.querySelector("#thex").matches(".bad[aria-invalid=true]")`) || await codes() !== hex(want)) check("  wrong code " + t, false, await codes()); }
await type("#thex", "#12345G", true); await shot("edit-wrong"); check("a wrong code: marked, says so, changes nothing", (await say()).startsWith("That's no colour") && await codes() === hex(want) && tries().every(t => t === hex(want)), await say(), tries());
await tap("#tsave"); check("  Save waits for it", sent().length === 0 && await js(`scr`) === "tedit" && (await say()).startsWith("That's no colour"), got);
await type("#thex", "#FF4020"); check("  put right: no mark", await say() === "" && !(await js(`!!document.querySelector(".bad")`)), await say());
// the field and the hue bar
await js(`document.activeElement.blur()`); await row(3); await sleep(200); let at = await field(); const to = (a, b) => slide(at(.5, .5), at(a, b)); await to(1, 0); const vivid = await code(3);
check("the field: top right = full strength and brightness", /^#(?=.*FF)(?=.*00)/.test(vivid), vivid);
await to(0, 0); check("  top left = white", await code(3) === "#FFFFFF", await code(3)); await to(.5, 1); check("  bottom = black", await code(3) === "#000000", await code(3));
await to(1, 0); check("  the hue is remembered through white and black", await code(3) === vivid, await code(3), vivid);
{ const [x, y, w, h] = await mid("#thue"); check("  the bar is a finger high", h >= 44, h); await poke([x - w / 2 + w / 3, y]); const c = (await code(3)).slice(1).match(/../g).map(v => parseInt(v, 16)); check("the bar: a third along = green", c[1] === 255 && c[0] < 12 && c[2] < 12, c);
  await poke([x + w / 2 - 1, y]); check("  its end = red again", (await code(3)).startsWith("#FF00"), await code(3)); await shot("edit-field"); }
{ await size(390, 620); await sleep(300); await row(3); await row(3); await sleep(200); at = await field(); const top = await js(`document.querySelector("#trows").scrollTop`); got.length = 0;
  await touch("touchStart", [at(.5, .5)]); const t0 = Date.now(); for (let i = 0; Date.now() - t0 < 2000; i++) { await touch("touchMove", [at(.5 + .45 * Math.sin(i / 9), .5 + .45 * Math.cos(i / 7))]); await sleep(12); } const n = tries().length;
  check("a drag of 2 s: at most 21 changes, more than 8", n <= 21 && n > 8, n);
  await touch("touchMove", [at(.3, -1.2)]); await sleep(60); await touch("touchMove", [at(1.6, -2)]); await touch("touchEnd", []); const last = await code(3); await sleep(350);
  check("  the finger may leave the field: it stays at the edge", last === await code(3) && /FF/.test(last) && /00/.test(last), last); check("  the last one is the final colour", tries().at(-1) === await codes() && book().trying === await codes(), tries().at(-1), await codes());
  check("  the page didn't scroll", await js(`document.querySelector("#trows").scrollTop`) === top); await size(390, 844); await sleep(300); }
got.length = 0; await sleep(6300); check("left alone for 6 s: said again every 2 s, she still wears it", tries().length >= 3 && tries().length <= 4 && book().trying === await codes(), tries().length);
// leaving
got.length = 0; await tap("#tback"); await shot("edit-leave"); check("leaving with changes asks", await asks() === "Leave without saving?"); await answer(2); check("  Stay", await asks() === "" && await js("scr") === "tedit");
await js("history.back()"); await sleep(300); check("  the phone's own back asks too", await asks() === "Leave without saving?" && await js("scr") === "tedit"); await answer(1); await sleep(400);
check("  Leave: t,end, the old one is back, nothing saved", sent().join() === "t,end" && got.at(-1) === "t,end" && await js("scr") === "themes" && await page() === "0E1116" && book().themes.length === 0 && await inUse() === "fifi", got.slice(-3), await page());
await tap("#tnew"); await sleep(300); got.length = 0; await tap("#tback"); await sleep(300); check("nothing changed: no question, t,end all the same", await js("scr") === "themes" && got.at(-1) === "t,end", got);
await js("history.forward()"); await sleep(500); check("  forward doesn't open an empty editor", await js("scr") === "themes", await js("scr"));
await tap("#tclose"); check("Close: back to Settings", await js("scr") === "settings"); await tap("#sclose"); check("  and home", await js("scr") === "home");

// ---- saving ----
await fresh(); await tap("#tnew"); await row(0); await type("#thex", "#203040"); await sleep(200); got.length = 0; await tap("#tsave"); await sleep(400); const first = "203040" + hex(FIFI).slice(6);
check("save: kept and in use", sent().join("|") === `t,save,255,${first},Theme 1|t,use,own0` && her.th === "own0" && await js("scr") === "themes" && await inUse() === "own0", got);
await sleep(300); got.length = 0; await sleep(2500); check("  then it's quiet", tries().length === 0);
await cdp("Page.reload"); await sleep(1500); check("  loaded again: the page has the saved theme", await page() === "203040", await page());
await list(); await cdp("Page.reload"); await sleep(1500); await js("history.back()"); await sleep(900); await js("history.forward()"); await js("history.back()"); await sleep(600); check("  loaded again on the list, then back: no empty screen", await js("scr") === "settings" || (await names()).length === 6, await js("scr"));
await list(); await tap("#tnew"); await sleep(200); check("the next one: Theme 2, from the one in use", await txt("#tedit .title") === "Theme 2" && await codes() === first, await txt("#tedit .title"), await codes()); await tap("#tback");
// the phone dies while picking
await more("own0", "edit"); await row(1); await type("#thex", "#112233"); await sleep(300); check("edit: she wears the change", book().trying?.slice(6, 12) === "112233"); check("  eyes hard to see: the warning, Save stays on", await txt("#tdim") === "Her eyes are hard to see on this background" && !(await js(`document.querySelector("#tsave").disabled`))); await shot("edit-dim");
got.length = 0; await js(`connect=()=>{}`); set({ drop: true }); await sleep(3000); check("  the link is gone: for now she keeps them", book().trying !== null && !got.includes("t,end")); await sleep(2400); check("the phone goes away: after 5 s the saved one is back", book().trying === null && book().themes[0].c === first); await cdp("Page.navigate", { url: "http://localhost:8132/" }); await sleep(1500); check("  and on the page", await page() === "203040", await page());
// the link is lost
await list(); await more("own0", "edit"); await row(3); await type("#thex", "#C0FFEE"); await sleep(200); got.length = 0; set({ silent: true }); await tap("#tsave"); await till(`document.querySelector("#tsay").textContent.startsWith("Not saved")`, 9000); await shot("edit-lost");
check("no answer: Not saved. Try again, the colours stay", await say() === "Not saved. Try again" && await code(3) === "#C0FFEE" && book().themes[0].c === first, await say());
set({ silent: false, drop: true }); await sleep(1800); check("  she's back: she wears them again by herself", book().trying?.slice(18, 24) === "C0FFEE", book().trying); await tap("#tsave"); await sleep(500); check("  and Save works", book().themes[0].c.slice(18, 24) === "C0FFEE" && await js("scr") === "themes", await js("scr"));
// another tab in front, or the phone locked: she doesn't stay in colours that aren't saved
{ await tap("#tnew"); await row(0); await type("#thex", "#123456"); await js("document.activeElement.blur()"); await sleep(400); const was = book().trying; got.length = 0;
  const other = await fetch("http://127.0.0.1:9342/json/new?about:blank", { method: "PUT" }).then(r => r.json()); await till("document.hidden", 3000); await sleep(400); const n = tries().length, off = book().trying; await sleep(3000);
  check("another tab in front: t,end, and no more tries", was.startsWith("123456") && await js("document.hidden") && sent().includes("t,end") && off === null && book().trying === null && tries().length === n, was, off, n, got);
  const me = (await fetch("http://127.0.0.1:9342/json").then(r => r.json())).find(t => t.url.includes(":8132")); await fetch("http://127.0.0.1:9342/json/activate/" + me.id); await till("!document.hidden", 3000); await sleep(350);
  check("  back: she wears them again at once", book().trying?.startsWith("123456") && await code(0) === "#123456", book().trying); await fetch("http://127.0.0.1:9342/json/close/" + other.id); await tap("#tback"); await answer(1); await sleep(300); }
// saved, but the answer didn't come: no second one
await tap("#tnew"); await row(4); await type("#thex", "#ABCDEF"); await sleep(400); set({ late: 500 }); await tap("#tsave"); check("while it's being saved the code can't be changed", await js(`document.querySelector("#thex").readOnly`)); for (let i = 0; i < 60 && book().themes.length < 2; i++) await sleep(25); set({ drop: true, late: 0 });
await sleep(200); check("saved but the answer got lost: says Not saved", await say() === "Not saved. Try again" && book().themes.length === 2, await say(), book().themes); await sleep(1700); check("  the link is back, and it did arrive: says so", await say() === "Saved", await say());
await tap("#tback"); await sleep(300); check("  nothing left to ask", await asks() === "" && await js("scr") === "themes" && her.th === "own1", await asks()); if (await asks()) { await answer(1); await sleep(300); } await more("own1", "edit"); await tap("#tsave"); await sleep(600);
check("  Save again: still one, in use", book().themes.length === 2 && her.th === "own1" && await js("scr") === "themes", book().themes, her.th);
// full
await fresh({ themes: Array.from({ length: 7 }, (_, i) => ({ i, n: "Mine " + i, c: SUNSET })) }); await tap("#tnew"); set({ themes: [...book().themes, { i: 7, n: "Mine 7", c: MINT }] }); await sleep(400); await tap("#tsave"); await sleep(400);
check("a ninth: says so, stays open", await say() === "8 of your own is the most. Delete one first" && await js("scr") === "tedit" && book().themes.length === 8, await say()); await shot("edit-full"); await tap("#tback"); await sleep(300); await shot("list-full");
check("  the list doesn't offer one", await js(`document.querySelector("#tnew").disabled`) && await txt("#tnew") === "8 of your own is the most", await txt("#tnew"));
// two phones
await fresh({ themes: [{ i: 0, n: "Sunset", c: SUNSET }] }); const b = await another();
await tap("#tnew"); set({ themes: [...book().themes, { i: 3, n: "Theme 1", c: MINT }] }); await sleep(500); check("another phone took the name: the next one", await txt("#tedit .title") === "Theme 2", await txt("#tedit .title")); await tap("#tback"); await sleep(200);
await b.tap("#toSet"); await b.tap("#toThemes"); await sleep(400); await more("own0", "edit"); await row(0); await type("#thex", "#001122"); await sleep(500);
check("the other phone's page follows while she tries one", await b.js(`getComputedStyle(document.body).backgroundColor`) === "rgb(0, 17, 34)");
await b.tap(tile("own0") + " .more"); await b.tap("#tgrid [data-a=delete]"); await sleep(200); await b.tap("#tgrid [data-a=delete]"); await sleep(500);
check("deleted there while it's open here: words, the editor stays", await js("scr") === "tedit" && await say() === "Deleted on another phone. Save makes it a new one" && await code(0) === "#001122", await say()); await shot("edit-deleted");
got.length = 0; await tap("#tsave"); await sleep(500); check("  Save: a new one with its name", sent()[0] === `t,save,255,001122${SUNSET.slice(6)},Sunset` && book().themes.some(t => t.n === "Sunset") && await js("scr") === "themes", got);
await sleep(300); check("  the other phone's list has it", (await b.js(`[...document.querySelectorAll("#tgrid .use span")].map(e=>e.textContent)`)).includes("Sunset"));
{ const i = book().themes.find(t => t.n === "Sunset").i; await more("own" + i, "edit"); await row(0); await type("#thex", "#003300"); set({ themes: book().themes.map(t => t.i === i ? { ...t, c: MINT } : t) }); await sleep(500);
  check("changed there: words", await say() === "Changed on another phone. Save puts yours in its place", await say()); await tap("#tsave"); await sleep(500); check("  Save puts mine there", book().themes.find(t => t.i === i).c.startsWith("003300"), book().themes);
  await more("own" + i, "edit"); await row(0); await type("#thex", "#440000"); set({ themes: book().themes.map(t => t.i === i ? { i, n: "Not mine", c: MINT } : t) }); await sleep(400); await tap("#tsave"); await sleep(500);
  check("its place has another one now: that one isn't written over", book().themes.find(t => t.i === i).n === "Not mine" && book().themes.some(t => t.c.startsWith("440000")), book().themes); }
await b.cdp("Page.close"); await sleep(300);

// ---- Stop ----
await fresh({ themes: [{ i: 0, n: "Sunset", c: SUNSET }], x: 0, y: 0, h: 0 }); const red = s => js(`getComputedStyle(document.querySelector(${str(s)})).backgroundColor`);
const go = async () => { set({ x: 0, y: 0, h: 0, why: 0 }); await js(`say("r,1,0,0,300,0,0,0,300,0")`); await sleep(450); };
check("she stands: no Stop", !(await shown("#themes [data-stop]"))); await go(); await shot("list-stop"); check("on a route: Stop on the list", await shown("#themes [data-stop]")); got.length = 0; await tap("#themes [data-stop]"); check("  a tap stops her", got.includes("s") && her.st === 1, got); await sleep(900);
// typing goes on: Enter in the name's field right after a Stop
await more("own0", "rename"); await type("#tgrid input", "Dusk"); await go(); got.length = 0; { const t0 = Date.now(); await taps("#themes [data-stop]", 0, 1); await sleep(150); const on = await js("document.activeElement.tagName"); await type("#tgrid input", "Dusk 2", true); const ms = Date.now() - t0; await sleep(500);
  check("  a name typed then is saved with Enter", ms < 750 && got[0] === "s" && book().themes[0].n === "Dusk 2", ms, on, got); } await sleep(600);
// New theme takes Stop's place
for (const gap of [120, 250, 400]) { await go(); got.length = 0; await taps("#themes [data-stop]", gap); await sleep(400); const s = await js("scr"); check(`  Stop tapped twice, ${gap} ms apart: no new theme opens`, s === "themes" && her.st === 1 && sent().every(g => g === "s"), s, got); await sleep(700); if (s !== "themes") await list(); }
await tap("#tnew"); check("  a second later it opens as usual", await js("scr") === "tedit"); await list();
await more("own0", "edit"); await row(0); const [, y0] = await mid("#tfield"); await type("#thex", "#FF0000"); await js("document.activeElement.blur()"); await go(); await shot("edit-stop");
check("in the editor too, in its own red, and the field stays where it is", await shown("#tedit [data-stop]") && await red("#tedit [data-stop]") === "rgb(196, 37, 28)" && (await mid("#tfield"))[1] === y0, await red("#tedit [data-stop]"));
{ const n = async s => { const { result } = await cdp("Runtime.evaluate", { expression: `document.querySelector(${JSON.stringify(s)})` }); return (await cdp("DOMDebugger.getEventListeners", { objectId: result.objectId })).listeners.filter(l => l.type === "touchstart").length; };
  const a = await n("#themes [data-stop]"), b = await n("#tedit [data-stop]"); check("  every Stop listens once, however often the editor was opened", a === 1 && b === 1, a, b); }
check("  a thin ring gives it a shape on its own red", /rgb\(255, 255, 255\).*inset/.test(await js(`getComputedStyle(document.querySelector("#tedit [data-stop]")).boxShadow`)), await js(`getComputedStyle(document.querySelector("#tedit [data-stop]")).boxShadow`));
await js(`say("s")`); await sleep(500);
for (const [what, s] of [["the field", "#tfield"], ["the hue bar", "#thue"]]) {
  // the finger drags for 3 s, she drives off after 1 s. Then the other thumb
  await type("#thex", "#00C080"); await js("document.activeElement.blur()"); const [x, y, w] = await mid(s), p = i => [x + w * .4 * Math.sin(i / 8), y]; await touch("touchStart", [p(0)]); const t0 = Date.now(); let gone = 0, seen = 0, i = 0;
  for (; Date.now() - t0 < 3000; i++) { await touch("touchMove", [p(i)]); if (!gone && Date.now() - t0 > 1000) { set({ x: 0, y: 0, h: 0, why: 0, st: 3 }); gone = Date.now(); } if (gone && !seen && await shown("#tedit [data-stop]")) seen = Date.now(); await sleep(12); }
  check(`she drives off while a finger drags in ${what}: Stop within 500 ms`, seen && seen - gone < 500, seen && seen - gone); if (!seen) { await touch("touchEnd", []); await sleep(500); await touch("touchStart", [p(i)]); }
  got.length = 0; await second(p(i), "#tedit [data-stop]"); check("  and a second finger on it: one s", got.filter(g => g === "s").length === 1, sent()); await touch("touchEnd", []); await sleep(300); set({ st: 1 });
}
await type("#thex", "#FF0000"); await js("document.activeElement.blur()"); await go();
await tap("#tback"); await shot("edit-leave-stop"); got.length = 0; await tap("#tedit [data-stop]"); check("  also while it asks", sent().join() === "s" && her.st === 1 && await asks() !== "", got); await sleep(900);
// the question drops when Stop goes: Leave, or Stay, is under the finger
for (const gap of [120, 250, 400]) for (const at of [.25, .75]) { if (await js("scr") !== "tedit") { await list(); await more("own0", "edit"); await row(0); await type("#thex", "#FF0000"); await js("document.activeElement.blur()"); } if (!(await asks())) await tap("#tback"); await go(); got.length = 0;
  await taps("#tedit [data-stop]", gap, 2, at); await sleep(400); check(`  Stop tapped twice, ${gap} ms apart, over ${at < .5 ? "Leave" : "Stay"}: it still asks`, await js("scr") === "tedit" && await asks() !== "" && her.st === 1 && got.includes("s"), await js("scr"), await asks(), sent()); await sleep(900); }
await answer(1); check("  a second later Leave works as usual", await js("scr") === "themes", await js("scr"));

// ---- small, and sideways ----
await fresh({ themes: [{ i: 0, n: "Sunset", c: SUNSET }, { i: 1, n: "Sixteen letters!", c: MINT }] });
for (const [w, h] of [[320, 568], [844, 390], [568, 320]]) {
  await size(w, h); await sleep(300); const at = `${w}x${h}`, inside = s => js(`[...document.querySelectorAll(${str(s)})].filter(e=>e.getClientRects().length).every(e=>{const r=e.getBoundingClientRect();return r.left>=0&&r.right<=innerWidth+.5&&r.top>=0&&r.bottom<=innerHeight+.5})`);
  await tap("#tclose"); await shot("settings-" + at); const s = await js(`(()=>{const q=[...document.querySelectorAll("#settings .title,#settings #toThemes,#settings .sl,#sclose")].map(e=>e.getBoundingClientRect());return q.every((a,i)=>a.bottom<=innerHeight&&q.every((b,j)=>i===j||a.right<=b.left||b.right<=a.left||a.bottom<=b.top||b.bottom<=a.top))})()`); check(at + ": Settings, nothing on top of each other", s);
  await tap("#toThemes"); await shot("list-" + at); check("  \"in use\" stands clear of the dots", await js(`(()=>{const t=document.querySelector("#tgrid .tile.on");return t.querySelector(".use b").getBoundingClientRect().left-t.querySelector(".dots i:last-child").getBoundingClientRect().right})()`) >= 8); check("  the list's buttons are in sight", await inside("#themes .bar button,#tclose") && await js(`document.querySelector("#tgrid").scrollWidth<=document.querySelector("#tgrid").clientWidth`));
  await go(); await tap("#tnew"); await row(5); await sleep(300); await shot("edit-" + at);
  check("  the editor: face, picker, Save and Stop all in sight", await inside("#tface,#tback,#tsave,#tedit [data-stop]") && await js(`(()=>{const a=document.querySelector("#trows").getBoundingClientRect();return["#tfield","#thue","#thex"].every(s=>{const r=document.querySelector(s).getBoundingClientRect();return r.top>=a.top-.5&&r.bottom<=a.bottom+.5&&r.height>=44})})()`), await js(`JSON.stringify(["#trows","#tfield","#thex","#tface"].map(s=>{const r=document.querySelector(s).getBoundingClientRect();return[s,r.top|0,r.bottom|0]}))`));
  await type("#thex", "#00FF00"); await js("document.activeElement.blur()"); await tap("#tback"); await shot("leave-" + at); check("  the question too", await inside("#task button")); await js(`say("s")`); await answer(1); await sleep(300);
}
await size(390, 844);

// ---- every word, and what tells where she may drive, in hard themes ----
const Y = c => (54 * c[0] + 183 * c[1] + 19 * c[2]) / 256, apart = (a, b) => Math.abs(Y(a) - Y(b)) >= 69;
const css = (s, p, pseudo) => js(`getComputedStyle(document.querySelector(${str(s)}),${str(pseudo ?? null)})[${str(p)}]`), rgb = c => c.match(/[\d.]+/g).map(Number);
const look = async where => { const r = await js(unread); check(`  ${where}: every word can be read`, r.n > 0 && r.bad.length === 0, r.n, [...new Set(r.bad)]); };
const desk = { i: 0, learn: 1, rev: 1, name: "Desk", rects: [{ k: 1, x0: -300, y0: -600, x1: 300, y1: 600 }, { k: 2, x0: 100, y0: 200, x1: 220, y1: 320 }], lines: [], starts: { A: [0, 0, 0], B: [-150, -350, 0] }, dock: null };
// the pixel at a point of her map, [x up, y left] in mm
const pixel = (canvas, p) => js(`(()=>{const c=document.querySelector(${str(canvas)}),r=c.width/c.clientWidth;return[...c.getContext("2d").getImageData(Math.round(${p[0]}*r),Math.round(${p[1]}*r),1,1).data].slice(0,3)})()`);
for (const [name, c] of Object.entries({ "white background": "FFFFFFF8F8F0FFFFFFFFFFFFFFFFF0FFFFD0", "all six the same": "808080".repeat(6), "black eyes on black": "0000000000001010100000000A0A0A100000" })) {
  set({ maps: [desk], cur: 0, lost: 0, x: 0, y: 0, h: 0 }); await fresh({ themes: [{ i: 0, n: "Hard", c }], th: "own0" }); console.log(name); const on = rgb(await css("#tnew", "backgroundColor"));
  await look("the list"); await more("own0"); await look("…"); await tap("#tgrid [data-a=rename]"); await look("a new name"); await more("own0"); await more("own0", "edit"); await row(4); await type("#thex", "#12"); await js("document.activeElement.blur()"); await go();
  check("  Stop is red", await red("#tedit [data-stop]") === "rgb(196, 37, 28)"); await look("the editor, a wrong code"); await shot("hard-edit-" + c.slice(0, 6)); await type("#thex", "#808081"); await js("document.activeElement.blur()"); await tap("#tback"); await look("the question"); await answer(1); await tap("#themes [data-stop]"); await sleep(300); await shot("hard-list-" + c.slice(0, 6));
  await go(); await js(`show("settings")`); await look("Settings, with Stop"); await js(`show("home")`); await look("home, with Stop"); check("  Stop is red there too", await red("#hstop") === "rgb(196, 37, 28)"); check("  the battery's level", apart(rgb(await css("#batt b", "backgroundColor")), rgb(await css("body", "backgroundColor")))); await tap("#hstop"); set({ x: 0, y: 0, h: 0 }); await sleep(400);
  await tap("#toDraw"); await sleep(900); const to = p => js(`V().to([${p}])`); await js("redraw=true"); await sleep(200); await shot("hard-map-" + c.slice(0, 6));
  for (const [w, p] of [["the desk's edge", [306, -100]], ["an obstacle", [160, 260]], ["a start point", [-150, -350 + 24]]]) { let q = await pixel("#map canvas", await to(p)); check(`  on the map: ${w}`, apart(q, on), q, on); }
  await tap("#mname"); await sleep(300); await tap("#list .more"); await tap("#list [data-a=edit]"); await sleep(500); await shot("hard-drawing-" + c.slice(0, 6));
  const px = p => js(`(()=>{const c=document.querySelector("#edit canvas"),[x,y,k]=c.dataset.view.split(",").map(Number);return[c.clientWidth/2-(${p[1]}-y)*k,c.clientHeight/2-(${p[0]}-x)*k]})()`);
  for (const [w, p] of [["the desk's edge", [306, -100]], ["an obstacle", [160, 260]]]) { const q = await pixel("#edit canvas", await px(p)); check(`  where it's drawn: ${w}`, apart(q, on), q, on); }
  await js(`document.querySelector("#etype").hidden=false`); check("  the size's fields have an edge", apart(rgb(await css("#etype input", "borderTopColor")), rgb(await css("#etype", "backgroundColor"))));
  for (const yes of [true, false]) { await js(`document.querySelector("#elearn").setAttribute("aria-checked",${yes});document.querySelector("#safe").setAttribute("aria-checked",${yes})`); await sleep(250);
    for (const s of ["#elearn", "#safe"]) { const track = rgb(await css(s + " i", "backgroundColor")), knob = rgb(await css(s + " i", "backgroundColor", "::after"));
      check(`  switch ${s} ${yes ? "on" : "off"}: track and knob`, apart(track, on) && apart(knob, track), track, knob); } }
  await js(`Editor.close();editing=false`);
}
set({ tv: undefined }); await js(`show("settings")`); await sleep(400); check("older firmware: no Themes", !(await shown("#toThemes"))); set({ tv: 9 });
check("goes into the page", !/<\/script|<!--/i.test(fs.readFileSync(path.join(path.dirname(fileURLToPath(import.meta.url)), "themes.js"), "utf8")));
check("no page errors", errors.length === 0, errors);
await end();
