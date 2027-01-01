// The phone page's "In her" in a real (headless) Chrome, against mock.mjs:  node web/load_page_test.mjs OUTDIR
import { start } from "./harness.mjs";
const { her, got, asked, set, load, js, size, shot, tap, txt, cdp, sleep, check, errors, end } = await start(8134, 9344);
const things = () => js(`[...document.querySelectorAll("#lthings .row")].map(r=>r.querySelector("span").textContent+"|"+(r.querySelector("small")?.textContent??"")).join()`);
const click = async (text, where = "#load") => { got.length = 0; const ok = await js(`(()=>{const b=[...document.querySelectorAll(${JSON.stringify(where + " button")})].find(b=>b.textContent===${JSON.stringify(text)}&&!b.disabled);if(!b)return false;b.click();return true})()`); await sleep(400); return ok; };
const row = i => `#lthings .row:nth-child(${i})`, type = async s => { await cdp("Input.insertText", { text: s }); await sleep(100); };
const wide = () => js(`[...document.querySelectorAll("#load *")].every(e=>e.getBoundingClientRect().right<=innerWidth+1||e.closest(".chips"))&&document.querySelector("#load").scrollWidth<=innerWidth`);

await sleep(400); check("home: nothing in her", await txt("#toLoad b") === "Nothing", await txt("#toLoad")); await shot("load-home");
load.things.push({ id: 7, name: "Cola", kind: "Drink" }, { id: 8, name: "", kind: "Tool" }); her.ld++; await sleep(900);
check("  two things, put in elsewhere", await txt("#toLoad b") === "Cola, Tool", await txt("#toLoad b"));
got.length = 0; await tap("#toLoad"); await sleep(300); check("opens, nothing sent", await js("scr") === "load" && !got.length, got); check("  the list", await things() === "Cola|Drink,Tool|", await things()); await shot("load-two");
await click("+ Snack"); check("put in", got.join() === "lp,Snack" && await things() === "Cola|Drink,Tool|,Snack|", got, await things());
await click("Take out", row(2)); check("take out: that one", got.join() === "lx,8" && await things() === "Cola|Drink,Snack|", got, await things());
await click("Name", row(2)); check("name: nothing sent yet, ready to type", !got.length && await js(`document.activeElement===document.querySelector("#lthings input")`)); await type("Chips, salt <b>x</b>"); await shot("load-naming");
check("  16 letters, no more", await js(`document.querySelector("#lthings input").value`) === "Chips, salt <b>x", await js(`document.querySelector("#lthings input").value`));
load.things.unshift({ id: 20, name: "First", kind: "" }); her.ld++; await sleep(1000);
check("  something else comes in meanwhile: still typing", await things() === "First|,Cola|Drink,Snack|" && await js(`document.activeElement===document.querySelector("#lthings input")&&document.activeElement.value`) === "Chips, salt <b>x", await things());
await click("Save"); check("  saved as typed", got.length === 1 && got[0] === `ln,${load.things[2].id},Chips, salt <b>x` && await things() === "First|,Cola|Drink,Chips, salt <b>x|Snack", got, await things());
await click("Name", row(3)); await js(`{const i=document.querySelector("#lthings input");i.value="";i.dispatchEvent(new Event("input"))}`); await click("Save"); check("  the name off again", got.length === 1 && /^ln,\d+,$/.test(got[0]) && (await things()).endsWith(",Snack|"), got, await things());
await click("Name", row(1)); await js(`{const i=document.querySelector("#lthings input");i.value="";i.dispatchEvent(new Event("input"))}`); await sleep(100); check("  not when it's all it has", !await click("Save") && !got.length);
await click("Name", row(1)); check("  Name again: closed", !await js(`!!document.querySelector("#lthings input")`));
await click("Name", row(1)); load.things.shift(); her.ld++; await sleep(1000); check("  gone while it's being named", await things() === "Cola|Drink,Snack|" && !await js(`!!document.querySelector("#lthings input")`), await things());

await js(`document.querySelector("#lnew").focus()`); await type("Cable, usb"); await click("Add"); check("a new preset", got.join() === "l+,Cable, usb" && load.presets.at(-1) === "Cable, usb" && await js(`document.querySelector("#lnew").value`) === "", got);
check("  it can be put in", await click("+ Cable, usb") && got.join() === "lp,Cable, usb"); check("  an empty one can't", !await click("Add"));
await js(`document.querySelector("#lnew").focus()`); await type("drink"); await click("Add"); check("  one that's there: says so, the word stays", got.join() === "l+,drink" && await txt("#lnote") === "That one's there already" && await js(`document.querySelector("#lnew").value`) === "drink", await txt("#lnote")); await js(`document.querySelector("#lnew").value=""`);
got.length = 0; await js(`document.querySelector('#lpresets [aria-label="Remove Cable, usb"]').click()`); await sleep(400); check("  gone again, what's in her stays", got.join() === "l-,Cable, usb" && load.presets.length === 3 && (await things()).endsWith("Cable, usb|"), got, await things());
await js(`document.querySelector("#load .scroll").scrollTop=9999`); await shot("load-presets");

while (load.things.length < 8) load.things.push({ id: 100 + load.things.length, name: "WWWWWWWWWWWWWWWW", kind: "WWWWWWWWWWWWWWWW" }); her.ld++; await sleep(900);
await click("+ Drink"); check("full", got.join() === "lp,Drink" && await txt("#lnote") === "She's full. Take something out first", got, await txt("#lnote"));
for (const [w, h] of [[320, 568], [844, 340], [390, 844]]) { await size(w, h); await sleep(300); check(`  nothing sideways on ${w} x ${h}`, await wide()); await shot(`load-full-${w}`); }
got.length = 0; const before = load.things[0].id; load.things.shift(); await click("Take out", row(1)); check("taken out elsewhere a moment ago: says so", got.join() === "lx," + before && await txt("#lnote") === "That's not in her any more" && load.things.length === 7, got, await txt("#lnote"));
set({ silent: true }); await sleep(2200); check("she's gone: nothing to press", await js(`[...document.querySelectorAll("#lbody button")].every(b=>b.disabled)`) && await txt("#lnote") === "No connection", await txt("#lnote")); set({ silent: false }); await sleep(2500);
check("  back", await js(`[...document.querySelectorAll("#lbody button")].some(b=>!b.disabled)`));
set({ on: 0 }); await sleep(500); await click("Take out", row(1)); check("her body offline: the list works all the same", got.length === 1 && load.things.length === 6, got); set({ on: 1 });
await js("history.back()"); await sleep(400); check("Back: home", await js("scr") === "home");
await tap("#toLoad"); await tap("#lclose"); check("Close: home", await js("scr") === "home");
for (const [w, h] of [[320, 568], [844, 340]]) { await size(w, h); await sleep(300); await shot(`load-home-${w}`);
  check(`the row fits on home, ${w} x ${h}`, await js(`(()=>{const a=document.querySelector("#toLoad").getBoundingClientRect();return a.top>=0&&a.bottom<=innerHeight&&a.right<=innerWidth&&[...document.querySelectorAll("#home .head,#home .words,#home .bar")].every(e=>{const b=e.getBoundingClientRect();return b.bottom<=a.top||b.top>=a.bottom||b.right<=a.left||b.left>=a.right})})()`)); }
set({ ld: undefined }); await sleep(500); check("older firmware: no row", await js(`document.querySelector("#toLoad").hidden`) && !asked.slice(-1).includes("l,"));
check("no errors on the page", !errors.length, errors); await end();
