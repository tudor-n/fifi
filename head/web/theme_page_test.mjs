// Every word on the phone page can be read in any own theme (her Stop stays red), in a real (headless) Chrome against
// mock.mjs:  node web/theme_page_test.mjs OUTDIR
import { start } from "./harness.mjs";
const { set, js, shot, sleep, check, errors, end } = await start(8130, 9340);

// background, eyes, menus, buttons, accent, warnings
const SETS = {
  "all six the same grey": Array(6).fill("#808080"), "all six black": Array(6).fill("#000000"), "all six white": Array(6).fill("#FFFFFF"),
  "white background, dark menus": ["#FFFFFF", "#F0F0F0", "#202020", "#FFFFFF", "#F8F8F8", "#FFFFA0"],
  "eyes like the menus": ["#000000", "#E0E0E0", "#E0E0E0", "#E0E0E0", "#E0E0E0", "#000000"],
  "eyes a bit above the menus": ["#000000", "#8B8B8B", "#404040", "#8B8B8B", "#8B8B8B", "#8B8B8B"],
  "eyes a bit below the menus": ["#FFFFFF", "#757575", "#C0C0C0", "#757575", "#757575", "#757575"],
};
// every word and icon in sight: [what, its colour, what it's on] where they're less than 70 apart
const unread = `(()=>{const Y=c=>{const[r,g,b]=c.match(/[\\d.]+/g).map(Number);return(54*r+183*g+19*b)/256};
  const clear=c=>c==="rgba(0, 0, 0, 0)";const bad=[];let n=0;
  for(const e of document.querySelectorAll("body *")){
    if(!e.getClientRects().length||getComputedStyle(e).visibility==="hidden")continue;
    if(!([...e.childNodes].some(c=>c.nodeType===3&&c.textContent.trim())&&!e.matches("style,script"))&&!e.matches("input,svg.i"))continue;
    let p=e;if(e.matches("#esize"))p=e.firstElementChild;const color=getComputedStyle(p).color;
    while(p&&clear(getComputedStyle(p).backgroundColor))p=p.parentElement;
    const on=getComputedStyle(p||document.body).backgroundColor;n++;
    // a slider's fill lies under its words without being their parent
    const under=[on];const f=e.parentElement.matches(".sl")&&e.parentElement.querySelector(":scope>i");
    if(f&&f.getBoundingClientRect().right>e.getBoundingClientRect().left)under.push(getComputedStyle(f).backgroundColor);
    for(const b of under)if(Math.abs(Y(color)-Y(b))<69.5)bad.push((e.id||e.className.baseVal||e.className||e.tagName)+" "+e.textContent.trim().slice(0,16)+" "+color+" on "+b)}
  // and where a slider's fill can't be told from the slider, its edge shows the level
  for(const f of document.querySelectorAll(".sl>i")){if(!f.getClientRects().length)continue;
    const edge=getComputedStyle(f).borderRightColor,on=getComputedStyle(f.parentElement).backgroundColor;
    if(Math.abs(Y(edge)-Y(on))<69.5)bad.push(f.parentElement.id+" edge "+edge+" on "+on)}
  return{n,bad}})()`;
// the letters on the maps' marks: the disc filled last, the letter on it
const spy = `(()=>{const P=CanvasRenderingContext2D.prototype,f=P.fill,t=P.fillText;let disc;window.marks=[];
  P.fill=function(...a){disc=this.fillStyle;return f.apply(this,a)};P.fillText=function(...a){window.marks.push([this.fillStyle,disc]);return t.apply(this,a)}})()`;
const letters = `(()=>{const Y=h=>{const[r,g,b]=h.slice(1,7).match(/../g).map(v=>parseInt(v,16));return(54*r+183*g+19*b)/256};
  return{n:window.marks.length,bad:window.marks.filter(([a,b])=>Math.abs(Y(a)-Y(b))<69.5).map(String)}})()`;
// what only shows now and then, all at once
const rare = `document.querySelectorAll(".batt").forEach(b=>{b.classList.add("low");b.querySelector("span").textContent="9%"});
  document.querySelector("#safe").setAttribute("aria-checked","false");document.querySelector("#warn").textContent="Safety off";
  document.querySelector("#top i").style.width="100%"`;
const click = async s => { check("  there: " + s, await js(`!!document.querySelector('${s}')&&(document.querySelector('${s}').click(),true)`)); await sleep(700); };
const look = async (name, where) => { const r = await js(unread); check(`${name}, ${where}: every word can be read`, r.n > 0 && r.bad.length === 0, r.n, [...new Set(r.bad)]); };
const marked = async (name, where) => { const r = await js(letters); check(`  and the letters on the map`, r.n > 0 && r.bad.length === 0, r.n, [...new Set(r.bad)].slice(0, 4)); await js("window.marks=[]"); };

let i = 0;
for (const [name, six] of Object.entries(SETS)) {
  const id = "own" + i++;
  await js(`THEMES.${id}=Theme.make(${JSON.stringify(six)})`); set({ th: id }); await sleep(700);
  check(name + ": the page wears it", await js("theme") === id);
  await js(spy);
  await js(rare); await look(name, "home");
  await click("#toSet"); await look(name, "settings"); await click("#sclose");
  await click("#toDrive"); await js(rare); await look(name, "drive"); await click("#dx");
  await click("#toDraw"); await look(name, "draw"); await js("redraw=true"); await sleep(500); await marked(name, "draw");
  await click("#mname"); await look(name, "maps"); await shot(`theme-${i}-maps`);
  await click("#list .more"); await look(name, "maps, a row open");
  await click("#list [data-a=rename]"); check("  the name's input is there", await js(`!!document.querySelector("#list input")`)); await look(name, "maps, renaming");
  await click("#mclose"); await click("#toDraw"); await click("#mname"); await click("#list .more"); await click("#list [data-a=delete]");
  check("  it asks", await js(`document.querySelector("#list [data-a=delete]").textContent`) === "Sure? Tap again"); await look(name, "maps, sure?");
  await click("#mclose");
  // she's on a route: the running screen, and what's refused meanwhile
  await click("#toDraw"); await js(`say("r,1,0,0,2000,0")`); await sleep(700); check("  she's on a route", await js("running()") === true); await look(name, "a running route");
  await js(`tell("That didn't work",WHYNOT.busy)`); await sleep(300); await look(name, "a refusal");
  await click("#mname"); check("  refused while she moves", await js(`document.querySelector("#mnote").textContent`) === "Not while she's moving"); await look(name, "maps while she moves");
  await js(`say("s")`); await sleep(700); set({ x: 0, y: 0, h: 0, why: 0, nav: 0 }); await click("#mclose");
  await click("#toDraw"); await click("#mname"); await click("#mdraw");
  await js(`document.querySelector("#einfo").className="no";document.querySelector("#esay").textContent="Not that";const z=document.querySelector("#esize");z.hidden=false;z.firstChild.textContent="60 x 60 cm"`);
  await look(name, "editor"); await shot(`theme-${i}-editor`);
  await js("window.marks=[]"); await click("[data-t=start]"); await js("window.marks=window.marks.slice(-1)"); await sleep(300); await marked(name, "editor");
  await click("#eback"); if (!await js(`document.querySelector("#eask").hidden`)) await click("#eask button:last-child"); await click("#mclose");
}
check("no page errors", errors.length === 0, errors);
await end();
