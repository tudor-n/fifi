// For the page tests: the pretend fifi and the phone page in a real (headless) Chrome with real touches.
// start(webPort, chromePort) -> { the pretend fifi's exports, out, the helpers, another, end }. Pictures go to argv[2].
// another() = a second phone, with helpers of its own. A third argument: another module in the place of mock.mjs.
// Each test file has its own two ports, so that two of them can run at the same time.
import { spawn } from "node:child_process"; import fs from "node:fs"; import os from "node:os"; import path from "node:path";

export const sleep = ms => new Promise(r => setTimeout(r, ms));

// every word and icon in sight: [what, its colour, what it's on] where they're less than 70 apart
export const unread = `(()=>{const Y=c=>{const[r,g,b]=c.match(/[\\d.]+/g).map(Number);return(54*r+183*g+19*b)/256};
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

// every button, slider and switch in sight: what isn't wholly on the screen, or lies on another one, a title or a label. Not in what scrolls
export const crowded = `(()=>{const bad=[],q=[...document.querySelectorAll("main:not([hidden]) :is(button,[role=slider],input,.title,.lbl)")]
  .filter(e=>e.getClientRects().length&&!e.closest("main>.chips,#list,#tgrid,#trows")).map(e=>[e.id||e.textContent.trim(),e.getBoundingClientRect()]);
  for(const[n,a]of q){if(a.left<-.5||a.top<-.5||a.right>innerWidth+.5||a.bottom>innerHeight+.5)bad.push(n+" isn't all on the screen");
    for(const[m,b]of q)if(n<m&&Math.max(a.left-b.right,b.left-a.right,a.top-b.bottom,b.top-a.bottom)<2)bad.push(n+" touches "+m)}
  return q.length>1?bad:["nothing in sight"]})()`;

export async function start(webPort, chromePort, fifi = "./mock.mjs") {
  const out = process.argv[2] ?? os.tmpdir(); process.argv[2] = String(webPort);      // mock.mjs takes its port from there
  const mock = await import(fifi);
  fs.mkdirSync(out, { recursive: true });
  const prof = fs.mkdtempSync(path.join(os.tmpdir(), "fifi-chrome-"));
  const chrome = spawn("google-chrome", ["--headless=new", "--remote-debugging-port=" + chromePort, "--user-data-dir=" + prof, "--no-first-run", "about:blank"], { stdio: "ignore" });
  process.on("exit", () => chrome.kill());                                          // also when a test throws
  let tabs; for (let i = 0; i < 50 && !tabs; i++) { await sleep(200); tabs = await fetch(`http://127.0.0.1:${chromePort}/json`).then(r => r.json()).catch(() => 0); }
  const errors = [], all = [];
  const phone = async tab => {
    const ws = new WebSocket(tab.webSocketDebuggerUrl); await new Promise(r => ws.onopen = r); all.push(ws);
    let id = 0; const wait = {};
    ws.onmessage = e => { const m = JSON.parse(e.data); if (m.id) wait[m.id](m); else if (m.method === "Runtime.exceptionThrown") errors.push(m.params.exceptionDetails.exception?.description || m.params.exceptionDetails.text); else if (m.method === "Runtime.consoleAPICalled" && m.params.type === "error") errors.push(JSON.stringify(m.params.args)); };
    const cdp = (method, params = {}) => new Promise(r => { wait[++id] = m => { if (m.error) console.log(method, m.error); r(m.result); }; ws.send(JSON.stringify({ id, method, params })); });
    const js = async s => (await cdp("Runtime.evaluate", { expression: s, returnByValue: true, awaitPromise: true })).result.value;
    const size = async (w, h) => {
      await cdp("Emulation.setDeviceMetricsOverride", { width: w, height: h, deviceScaleFactor: 2, mobile: true });
      // the new size arrives when Chrome gets to it, not after a set time. about:blank has no viewport line: nothing to wait for
      for (let i = 0; i < 100 && await js(`!!document.querySelector("meta[name=viewport]") && document.documentElement.clientWidth !== ${w}`); i++) await sleep(50);
    };
    const shot = async n => fs.writeFileSync(path.join(out, n + ".png"), Buffer.from((await cdp("Page.captureScreenshot", { format: "png" })).data, "base64"));
    const touch = (type, pts) => cdp("Input.dispatchTouchEvent", { type, touchPoints: pts.map(([x, y], id) => ({ x, y, id })) });
    const mid = s => js(`(()=>{const b=document.querySelector(${JSON.stringify(s)}).getBoundingClientRect();return[b.x+b.width/2,b.y+b.height/2,b.width,b.height]})()`);
    // a person sees a page before tapping on it: for 350 ms after it came up, or a dialog did, the page takes no taps (newAt in page.html)
    const calm = () => js(`new Promise(r=>{const f=()=>typeof newAt!=="number"||performance.now()-newAt>=350?r():setTimeout(f,20);f()})`);
    const tap = async s => { await calm(); const [x, y] = await mid(s); await touch("touchStart", [[x, y]]); await sleep(40); await touch("touchEnd", []); await sleep(350); };
    // a second finger taps s while the first one stays at p
    const second = async (p, s, hold = 60) => { const [x, y] = await mid(s); await touch("touchStart", [p, [x, y]]); await sleep(hold); await cdp("Input.dispatchTouchEvent", { type: "touchEnd", touchPoints: [{ x, y, id: 1 }] }); await sleep(300); };
    // n quick taps of 50 ms on the same spot, gap ms from one to the next. at: 0 = the left edge of s, 1 = the right one
    const taps = async (s, gap, n = 2, at = .5) => { const [x, y, w] = await mid(s), p = [x + w * (at - .5), y]; for (let i = 0; i < n; i++) { if (i) await sleep(gap); await touch("touchStart", [p]); await sleep(50); await touch("touchEnd", []); } };
    const txt = s => js(`document.querySelector(${JSON.stringify(s)}).textContent`);
    await cdp("Runtime.enable"); await cdp("Page.enable"); await cdp("Emulation.setTouchEmulationEnabled", { enabled: true, maxTouchPoints: 5 });
    await size(390, 844); await cdp("Page.navigate", { url: `http://localhost:${webPort}/` }); await sleep(1500);
    return { cdp, js, size, shot, touch, mid, calm, tap, second, taps, txt };
  };
  const first = await phone(tabs.find(t => t.type === "page"));
  const another = async () => {
    const p = await phone(await fetch(`http://127.0.0.1:${chromePort}/json/new?about:blank`, { method: "PUT" }).then(r => r.json()));
    for (const q of [first, p]) await q.cdp("Emulation.setFocusEmulationEnabled", { enabled: true });      // both go on as if in front
    return p;
  };
  let bad = 0; const check = (w, ok, ...i) => { bad += !ok; console.log(ok ? "ok  " : "FAIL", w, ...i); };
  const end = async () => { console.log(bad ? bad + " FAILED" : "ALL OK"); all.forEach(w => w.close()); chrome.kill(); await sleep(500); fs.rmSync(prof, { recursive: true, force: true }); process.exit(bad ? 1 : 0); };
  return { ...mock, ...first, another, out, sleep, check, errors, end };
}
