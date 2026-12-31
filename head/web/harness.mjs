// For the page tests: the pretend fifi and the phone page in a real (headless) Chrome with real touches.
// start(webPort, chromePort) -> { the pretend fifi's exports, out, the helpers, end }. Pictures go to argv[2].
// Each test file has its own two ports, so that two of them can run at the same time.
import { spawn } from "node:child_process"; import fs from "node:fs"; import os from "node:os"; import path from "node:path";

export const sleep = ms => new Promise(r => setTimeout(r, ms));

export async function start(webPort, chromePort) {
  const out = process.argv[2] ?? os.tmpdir(); process.argv[2] = String(webPort);      // mock.mjs takes its port from there
  const mock = await import("./mock.mjs");
  fs.mkdirSync(out, { recursive: true });
  const prof = fs.mkdtempSync(path.join(os.tmpdir(), "fifi-chrome-"));
  const chrome = spawn("google-chrome", ["--headless=new", "--remote-debugging-port=" + chromePort, "--user-data-dir=" + prof, "--no-first-run", "about:blank"], { stdio: "ignore" });
  process.on("exit", () => chrome.kill());                                          // also when a test throws
  let tabs; for (let i = 0; i < 50 && !tabs; i++) { await sleep(200); tabs = await fetch(`http://127.0.0.1:${chromePort}/json`).then(r => r.json()).catch(() => 0); }
  const ws = new WebSocket(tabs.find(t => t.type === "page").webSocketDebuggerUrl); await new Promise(r => ws.onopen = r);
  let id = 0; const wait = {}, errors = [];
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
  const tap = async s => { const [x, y] = await mid(s); await touch("touchStart", [[x, y]]); await sleep(40); await touch("touchEnd", []); await sleep(350); };
  const txt = s => js(`document.querySelector(${JSON.stringify(s)}).textContent`);
  let bad = 0; const check = (w, ok, ...i) => { bad += !ok; console.log(ok ? "ok  " : "FAIL", w, ...i); };
  const end = async () => { console.log(bad ? bad + " FAILED" : "ALL OK"); ws.close(); chrome.kill(); await sleep(500); fs.rmSync(prof, { recursive: true, force: true }); process.exit(bad ? 1 : 0); };
  await cdp("Runtime.enable"); await cdp("Page.enable"); await cdp("Emulation.setTouchEmulationEnabled", { enabled: true, maxTouchPoints: 5 });
  await size(390, 844); await cdp("Page.navigate", { url: `http://localhost:${webPort}/` }); await sleep(1500);
  return { ...mock, out, sleep, cdp, js, size, shot, touch, mid, tap, txt, check, errors, end };
}
