// The real phone page against her real display code, no mock in between:  node web/bridge_test.mjs OUTDIR
// Her body is a simple one on a flat desk (sim/bridge/her.c), so this is about what the two say to each other.
import { start } from "./harness.mjs";
const { ask, on, off, another, out, sleep, js, shot, tap, touch, txt, check, errors, end } = await start(8126, 9335, "../sim/bridge/her.mjs");
const till = async (s, ms = 6000, on = js) => { for (let i = 0; i < ms / 50 && !(await on(s)); i++) await sleep(50); return on(s); };
const says = (s, ms) => till(`$("#rbig").textContent===${JSON.stringify(s)}`, ms), row = name => js(`$$("#list .use").findIndex(b=>b.firstChild.textContent===${JSON.stringify(name)})+1`);
const spot = async (x, y) => { const p = await js(`(()=>{const b=box(),p=V().to([${x},${y}]);return[b.left+p[0],b.top+p[1]]})()`); await touch("touchStart", [p]); await sleep(40); await touch("touchEnd", []); await sleep(200); };
const use = async name => { await tap("#mname"); await till(`list&&$$("#list .use").length===list.maps.length`); await tap(`#list .row:nth-child(${await row(name)}) .use`); await till(`scr==="draw"&&def&&def.name===${JSON.stringify(name)}`); await sleep(300); };
const save = b => js(`sendMap(MapDef.pack(${b},[])).then(a=>a.r)`);
const answer = n => js(`$$("#eask button")[${n}].click()`), asked = () => js(`$("#eask").hidden?"":$("#eask .big").textContent`);
const ended = async () => { let s; for (let i = 0; i < 400 && (s = await ask()).nav === 1; i++) await sleep(50); await sleep(900); return s; };   // 900: just after she stopped a tap on #run is still a Stop

// the first start with the older firmware's map
await tap("#toDraw"); check("first start: her old map is \"My map\", and she asks", await says("Where is she?") && (await txt("#mname")).startsWith("My map"), await txt("#rbig"), await txt("#mname"));
await tap("#run"); check("  She's on A", await says("Where to?") && !(await ask()).lost, await txt("#rbig"));
// draw, save, use
await tap("#mname"); await till("list"); await tap("#mdraw"); await tap("[data-t=start]"); await tap("#esave"); await till(`scr==="maps"&&list.maps.length===2`); await shot("bridge-list");
check("a map drawn and saved: it's on the list", await row("Desk 1") === 2, await txt("#list"));
await tap("#mclose"); await use("Desk 1"); let s = await ask();
check("used: she's on it, and lost", s.lost && s.cur === 1 && await txt("#rbig") === "Where is she?" && await txt("#rsub") === "A: 54 cm from the left edge, 22 cm from the back, facing away from you", s, await txt("#rsub"));
await tap("#run"); await says("Where to?"); s = await ask(); check("  She's on A", !s.lost && s.xyh.join() === "0,0,0", s);
// a trip
await spot(100, -300); await tap("#run"); s = await ended(); check("a trip: she's there", s.nav === 2 && Math.hypot(s.at[0] - 100, s.at[1] + 300) < 30 && !s.fell && await txt("#rbig") === "She's there", s, await txt("#rbig"));
// the real desk is 20 cm shorter than the drawn one
await ask("desk -300 -600 300 400"); await spot(-80, 480); await tap("#run"); s = await ended(); await shot("bridge-short");
check("the desk ends sooner: two edges, she stops, both say so", s.nav === 7 && s.edges === 2 && s.lost && !s.fell && await txt("#rbig") === "The desk ends sooner than you drew it", s, await txt("#rbig"));
await ask("desk -300 -600 300 600");
// off and on
while ((await ask()).sv) await sleep(200);
await off(); await sleep(300); on(); await till("link()&&list&&list.maps.length===2", 8000); await sleep(600); s = await ask();
check("off and on: still on Desk 1, she asks", s.cur === 1 && s.lost && await txt("#rbig") === "Where is she?" && (await txt("#mname")).startsWith("Desk 1"), s, await txt("#rbig"));
// two phones
const b = await another(); await ask("at 0 0 0"); await tap("#run"); await says("Where to?"); await spot(-100, -400); await tap("#run");
check("two phones: the other one can stop her", await till(`!$("#hstop").hidden`, 3000, b.js), await b.txt("#hbig")); await b.tap("#hstop"); s = await ended();
check("  she stands, and the first one knows", s.nav === 6 && s.st === 1 && Math.hypot(s.at[0] + 100, s.at[1] + 400) > 50 && await txt("#run") !== "Stop", s, await txt("#run"));
// changed, deleted and full, for the phone that has it open
const other = (name, f) => b.js(`(async()=>{const l=await lookUp("n"),i=l.maps.find(m=>m.n===${JSON.stringify(name)}).i;return(${f})(i)})()`);
for (let i = 1; i < 9; i++) await save(`{...def,i:255,name:"More ${i}",rects:[],lines:[],starts:{A:[0,500,0]}}`);
check("ten maps, the eleventh: full", await save(`{...def,i:255,name:"More 9"}`) === "full" && (await js(`lookUp("n").then(l=>l.maps.length)`)) === 10);
await tap("#mname"); await till("list.maps.length===10"); await js(`edit(list.maps.find(m=>m.n==="My map").i)`); await till(`scr==="edit"&&!!$("#esave")`); await sleep(200); await tap("#elearn");
check("changed on another phone meanwhile", await other("My map", `async i=>{const m=await getMap(i);m.learn=0;return(await sendMap(MapDef.pack(m,[]))).r}`) === "ok" && (await tap("#esave"), await till(`!$("#eask").hidden`)) && await asked() === "Changed on another phone. Save as a new map?", await asked());
await answer(1); await till(`$("#esay").textContent.includes("10 maps")`); await shot("bridge-full"); check("  Save as new: full, it's still My map", await txt("#esay") === "10 maps is the most. Delete one first" && await txt("#ename") === "My map", await txt("#esay"), await txt("#ename"));
check("  then it's deleted there", await other("My map", `i=>ask("x,"+i).then(a=>a.r)`) === "ok" && (await sleep(500), await tap("#esave"), await till(`!$("#eask").hidden`)) && await asked() === "This map was deleted on another phone. Save as a new map?", await asked());
await answer(1); check("    Save as new: now there's room", await till(`scr==="maps"&&list.maps.some(m=>m.n==="My map 2")`) && await js("list.maps.length") === 10, await txt("#list"));
// nothing drawn, nothing learned, A at 0, 500: after a switch-off she must not think she's at 0, 0
await tap("#mclose"); await use("More 1"); await ask("at 0 500 0"); await tap("#run"); await says("Where to?"); s = await ask(); check("a floor, A at 0, 500: she's on it", !s.lost && s.xyh.join() === "0,500,0", s);
while ((await ask()).sv) await sleep(200);
await off(); await sleep(300); on(); await till("link()&&def&&S.lost", 8000); await sleep(400); s = await ask();
check("  off and on: she asks, and can't be sent anywhere", s.lost && s.xyh.join() === "0,0,0" && await txt("#rbig") === "Where is she?" && await txt("#rsub") === "Put her on A, facing the way its arrow points", s, await txt("#rbig"));
// what's in her: the page and load.c, two phones, off and on
await js(`history.back()`); await till(`scr==="home"`); await till(`$("#toLoad b").textContent==="Nothing"`); await js(`$("#toLoad").click()`); await till(`scr==="load"&&$$("#lput button").length===3`);
const inHer = () => js(`$$("#lthings .row .top>div").length?[...$$("#lthings .row .top>div")].map(d=>[...d.children].map(c=>c.textContent).join("|")).join():""`);
const press = (w, t) => js(`[...$$("${w} button")].find(b=>b.textContent===${JSON.stringify(t)}).click()`), rows = n => till(`$$("#lthings .row").length===${n}`);
const type = (w, t) => js(`{const i=$("${w}");i.value=${JSON.stringify(t)};i.dispatchEvent(new Event("input"));i.form.requestSubmit()}`);
await press("#lput", "+ Drink"); await rows(1); await sleep(300); await press("#lput", "+ Tool"); await rows(2); check("in her: a drink and a tool", await inHer() === "Drink,Tool", await inHer());
await sleep(300); await press("#lthings", "Name"); await type("#lthings input", "Țuică, rece"); await till(`!$("#lthings input")`); await sleep(300); check("  a name with a comma and accents", await inHer() === "Țuică, rece|Drink,Tool", await inHer());
await type("#lnew", "Cable"); check("  a new preset", await till(`$$("#lput button").length===4`)); await sleep(300); await type("#lnew", "cable"); check("  not twice", await till(`$("#lnote").textContent==="That one's there already"`));
check("  the other phone sees it", await till(`$("#toLoad b").textContent==="Țuică, rece, Tool"`, 3000, b.js), await b.txt("#toLoad b"));
await sleep(1500); await off(); await sleep(300); on(); await till("link()", 8000); await sleep(800); check("  off and on: still in her", await inHer() === "Țuică, rece|Drink,Tool" && await js(`$$("#lput button").length`) === 4, await inHer());
await press("#lthings", "Take out"); await rows(1); check("  taken out", await inHer() === "Tool", await inHer());
check("no page errors", errors.length === 0, errors);
await end();
