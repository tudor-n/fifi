// The map editor: draw a desk, the things on it and the start points with fingers, and move her dock. Fills <main id="edit"> of page.html.
// Classic script. When it's called it uses the page's T, seenAs, thin, ctxOf, grid and swapped, and its classes. Only Editor is global.
// Editor.open(map, {sh, names, learned, moving, onSave, ask, onClose}): map = a MapDef map, or null for a new one.
//   names: names in use; learned: her cells {x0, y0, w, h, u} or null; moving(): she moves now;
//   docked(): this map's dock as it is on her, while she stands in it, else null;
//   onSave(bytes) -> {r, i}, "lost" = no answer; ask("n") -> her list, ask("n,3") -> a MapDef map, null = no answer;
//   onClose(): it has closed itself
// changed(): something would be lost. leave(): the user wants out, asks first when needed. close(): away with it.
// Everything in here is in her map's frame, in mm: x up on the screen, y to the left. On the screen it's cm.
const Editor = (() => {
  "use strict";
  const DESK = 1, THING = 2, EDGE = 3, STEPS = 50, L = MapDef.limits, FAR = L.coord;
  const DOCK_OUT = 280;                                  // mm in front of the docked place she has to fit, to turn (map.c)
  const MOVING = "Not while she's moving", FAILED = "Not saved. Try again", FULL = "10 maps is the most. Delete one first", TIP = "Tap Line again to select";
  const PARKED = "She's in her dock. Drive her out to move it";
  const HTML = `<style>
#edit{gap:8px}
#edit .head{gap:8px;padding:0}
#edit .title{flex:1;min-width:0;text-align:center;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;font-size:20px}
#esave{background:var(--primary);color:var(--onPrimary);font-weight:600}
#edit button:disabled{opacity:.4}
#earea{flex:1;min-height:0;border-radius:16px;background:var(--surface);position:relative;overflow:hidden;touch-action:none}
#earea canvas{position:absolute;inset:0;width:100%;height:100%;touch-action:none}
#esize{position:absolute;left:0;top:0;height:44px;touch-action:none}
#esize span{display:block;padding:0 12px;border-radius:16px;background:var(--okOnBg);color:var(--bg);font-weight:600;line-height:32px;white-space:nowrap;font-variant-numeric:tabular-nums}
#etype{position:absolute;left:8px;right:8px;top:8px;max-width:380px;margin:auto;padding:12px;border-radius:16px;background:var(--bg);display:flex;gap:8px;align-items:flex-end}
#etype label{flex:1;min-width:0;color:var(--muted);font-size:14px}
#etype input{display:block;width:100%;height:44px;margin-top:4px;padding:0 12px;border:2px solid var(--obstacleOnBg,var(--obstacle));border-radius:12px;background:var(--surface);color:var(--onSurface);font:600 18px Inter,system-ui,sans-serif;outline:0;-webkit-user-select:text;user-select:text}
#etype input:focus{border-color:var(--okOnBg)}#etype .bad:focus{border-color:var(--cautionOnBg)}
#einfo{flex:none;height:44px;display:flex;align-items:center;gap:8px;font-size:15px;line-height:1.3;color:var(--muted)}
#einfo.no{color:var(--cautionOnBg);font-weight:600}
#esay{flex:1;min-width:0;padding:0 4px}
#ekind,#etools,#elast{display:flex;gap:6px;flex:none}
#etools .chip,#elast .chip{flex:1 1 auto;padding:0 6px;min-width:44px}
#ekind{color:var(--onBg);font-weight:400}#ekind .chip{padding:0 12px}
#elast .sw{padding:0 9px 0 14px;gap:8px}
#elast .sw[aria-checked=false]{color:var(--onSurface)}#elast .sw[aria-checked=false] i:after{background:var(--knobIdle,var(--mutedS))}
#eask{position:absolute;inset:0;background:#000A;display:flex;align-items:flex-end;justify-content:center}
#eask>div{width:100%;max-width:560px;padding:28px 16px max(28px,env(safe-area-inset-bottom));border-radius:24px 24px 0 0;background:var(--bg)}
#eask .big{font-size:26px;padding:0 8px}
@media (max-width:374px){#edit .chip,#einfo{font-size:14px}}
@media (orientation:landscape) and (max-height:480px){
#edit{display:grid;grid-template:44px minmax(0,1fr) auto auto/minmax(0,1fr) 256px;gap:6px 12px;padding-top:max(8px,env(safe-area-inset-top));padding-bottom:max(8px,env(safe-area-inset-bottom))}
#edit .head{grid-area:1/1/2/3}#earea{grid-area:2/1/5/2}#einfo{grid-area:2/2;height:auto}#etools{grid-area:3/2}#elast{grid-area:4/2}
#etools,#elast{flex-wrap:wrap}#elast .sw{flex-basis:100%}}
</style>
<div class="head"><button class="link" id="eback">‹ Maps</button><span class="title" id="ename"></span><button class="chip press" id="esave">Save</button></div>
<div id="earea"><canvas></canvas><button id="esize" hidden><span></span></button>
<form id="etype" hidden><label>Width, cm<input inputmode="numeric" enterkeyhint="done" autocomplete="off"></label><label>Depth, cm<input inputmode="numeric" enterkeyhint="done" autocomplete="off"></label><button class="chip on">OK</button></form></div>
<div id="einfo"><div id="ekind"><button class="chip press" data-k="3">Edge</button><button class="chip press" data-k="2">Obstacle</button></div><span id="esay" aria-live="polite"></span></div>
<div id="etools"><button class="chip press" data-t="desk">Desk</button><button class="chip press" data-t="thing">Obstacle</button><button class="chip press" data-t="line">Line</button><button class="chip press" data-t="start">Start</button><button class="chip press" data-t="erase">Erase</button></div>
<div id="elast"><button class="chip sw" id="elearn" role="switch">Auto learn<i></i></button><button class="chip press" id="eundo">Undo</button><button class="chip press" id="edel">Delete</button></div>
<div id="eask" role="dialog" hidden><div><div class="big"></div><div class="bar"></div></div></div>`;

  // o = what open() got, null = closed. m = the map being drawn, gone = its erase points. past = the steps back.
  // sel = {t: "rects" | "lines" | "starts", k} or {t: "dock"}. note = what was refused, until the next touch. dockNo = what's wrong where the dock is
  let o = null, m, gone, sel, tool, kind, past, base, note, busy, locked, parked, unfit, dockNo, unsure;
  let root, cv, view, W, H, dirty, theme, fingers, act, pinch, live, cells, paper;
  const $ = s => root.querySelector(s), all = s => [...root.querySelectorAll(s)];
  const clamp = (v, a, b) => Math.max(a, Math.min(b, v)), near = v => clamp(v, -FAR, FAR), cm = v => Math.round(v / 10), snap = v => cm(v) * 10;
  const dist = (a, b) => Math.hypot(a[0] - b[0], a[1] - b[1]), copy = v => JSON.parse(JSON.stringify(v));

  // ---- the one place where her map and the screen meet. view = the map's point in the middle, and how many mm across ----
  const scale = () => W / view.across;
  const to = ([x, y]) => [W / 2 - (y - view.y) * scale(), H / 2 - (x - view.x) * scale()];
  const from = ([px, py]) => [view.x + (H / 2 - py) / scale(), view.y + (W / 2 - px) / scale()];
  const onScreen = r => { const [l, t] = to([r.x1, r.y1]), [e, b] = to([r.x0, r.y0]); return { l, t, w: e - l, h: b - t, x: (l + e) / 2, y: (t + b) / 2 }; };

  const widest = () => W > H ? Math.max(7000, W * 2 * FAR / Math.max(60, H - 136)) : 7000;      // a phone on its side: 6 m has to fit in its height
  function whole() {                                     // all of it in sight, with room for the handles
    const p = [...m.rects.flatMap(r => [[r.x0, r.y0], [r.x1, r.y1]]), ...m.lines.flatMap(l => l.p), ...[...Object.values(m.starts), ...(m.dock ? [m.dock] : [])].flatMap(([x, y]) => [[x - 80, y - 80], [x + 80, y + 80]])];
    const q = o.learned; if (cells) p.push([q.x0 * 20, q.y0 * 20], [(q.x0 + q.w) * 20, (q.y0 + q.h) * 20]);
    if (!p.length) p.push([-300, -600], [300, 600]);
    const [x0, x1, y0, y1] = [0, 1].flatMap(i => [Math.min(...p.map(a => a[i])), Math.max(...p.map(a => a[i]))]);
    view = { x: (x0 + x1) / 2, y: (y0 + y1) / 2, across: clamp(W * Math.max((y1 - y0) / Math.max(60, W - 56), (x1 - x0) / Math.max(60, H - 136)), 200, widest()) };
  }

  function reveal(r) { const s = onScreen(r); if (s.l < 0 || s.t < 0 || s.l + s.w > W || s.t + s.h > H) whole(); }

  // ---- the steps back ----
  const core = () => JSON.stringify([m.rects, m.lines, m.starts, m.learn, gone, m.dock]), now = () => [core(), sel];
  const it = () => sel && (sel.t === "dock" ? m.dock : m[sel.t][sel.k]);
  function restore([c, s]) { [m.rects, m.lines, m.starts, m.learn, gone, m.dock] = JSON.parse(c); sel = s; paint(); }
  function keep(was) { if (core() !== was[0]) { past.push(was); if (past.length > STEPS) past.shift(); } refresh(); }
  function change(f) { const was = now(); note = ""; f(); keep(was); }
  const free = () => o && !busy && !o.moving();

  // ---- her learned cells: cells = a byte each, paper = their picture, a pixel each ----
  const REACH = 30;                                      // mm round an erase point, as on her
  function paint() {
    const q = o.learned; cells = null; dirty = true;
    if (!q || !q.w) return;
    cells = Uint8Array.from({ length: q.w * q.h }, (_, i) => q.u[i >> 2] >> (i % 4 * 2) & 3);
    if (!cells.some(v => v)) { cells = null; return; }
    paper = document.createElement("canvas"); paper.width = q.w; paper.height = q.h;
    const g = paper.getContext("2d"), C = [0, T.onSurface + "17", seenAs(T.chip), seenAs(T.caution)];
    cells.forEach((v, i) => { if (v) { g.fillStyle = C[v]; g.fillRect(i % q.w, i / q.w | 0, 1, 1); } });
    gone.forEach(wipe);
  }
  function wipe([x, y]) {                                // -> was there anything
    const q = o.learned, a = Math.floor(x / 20) - q.x0, b = Math.floor(y / 20) - q.y0, g = paper.getContext("2d"); let any = false;
    for (let i = Math.max(0, a - 2); i <= Math.min(q.w - 1, a + 2); i++) for (let j = Math.max(0, b - 2); j <= Math.min(q.h - 1, b + 2); j++)
      if (cells[j * q.w + i] && dist([(q.x0 + i) * 20 + 10, (q.y0 + j) * 20 + 10], [x, y]) <= REACH) { any = true; cells[j * q.w + i] = 0; g.clearRect(i, j, 1, 1); }
    return any;
  }

  // ---- what's under the finger ----
  const isDesk = s => s && s.t === "rects" && m.rects[s.k].k === DESK;
  function toLine(p, a, b) { const x = b[0] - a[0], y = b[1] - a[1], u = clamp(((p[0] - a[0]) * x + (p[1] - a[1]) * y) / (x * x + y * y || 1), 0, 1); return dist(p, [a[0] + u * x, a[1] + u * y]); }
  const herSize = () => Math.max(24, o.sh[2] * scale());
  const isSpot = s => s.t === "starts" || s.t === "dock";      // [x, y, heading]: moved and turned alike
  // her dock while she's in it: moved, she'd turn inside the real one on her next way out
  const stuck = () => parked && sel?.t === "dock";
  function hit(p) {                                      // start points first, then her dock, then the nearest and smallest thing, desks last
    let best = null, least = Infinity;
    const offer = (t, k, score) => { if (score < least) { least = score; best = { t, k }; } };
    for (const c in m.starts) { const d = dist(p, to(m.starts[c])); if (d <= herSize()) offer("starts", c, d - 1e9); }
    if (m.dock) { const d = dist(p, to(m.dock)); if (d <= herSize()) offer("dock", undefined, d - 5e8); }
    m.lines.forEach((l, i) => { const q = l.p.map(to), d = Math.min(...q.slice(1).map((b, j) => toLine(p, q[j], b))); if (d < 14) offer("lines", i, Math.max(0, d - 5) * 1e6); });
    m.rects.forEach((r, i) => {
      const s = onScreen(r), d = Math.hypot(Math.max(s.l - p[0], 0, p[0] - s.l - s.w), Math.max(s.t - p[1], 0, p[1] - s.t - s.h));
      if (d <= Math.max(4, 22 - Math.min(s.w, s.h) / 2)) offer("rects", i, d * 1e6 + s.w * s.h / 1e3 + (r.k === DESK ? 1e8 : 0));
    });
    return best;
  }
  // A selected rectangle has 3 x 3 zones, none under 44 px: the middle moves it, the others pull a side or a corner.
  // On a small one they stand outside it, and its handles are drawn there too.
  const frame = s => [Math.max(44, s.w / 2), Math.max(44, s.h / 2)];
  const knob = ([x, y, h]) => { const [px, py] = to([x, y]), a = h * Math.PI / 1800, r = Math.max(o.sh[0] * scale() + 26, 54); return [px - r * Math.sin(a), py - r * Math.cos(a)]; };
  function zone(p) {                                     // [-1 0 1 to the right, -1 0 1 down], "turn", or null
    const q = it();
    if (!q || sel.t === "lines") return null;
    if (isSpot(sel)) return !stuck() && dist(p, knob(q)) <= 24 ? "turn" : dist(p, to(q)) <= herSize() ? [0, 0] : null;
    const s = onScreen(q), f = frame(s), z = [p[0] - s.x, p[1] - s.y].map((d, i) => Math.abs(d) <= f[i] - 22 ? 0 : Math.abs(d) <= f[i] + 22 ? Math.sign(d) : NaN);
    return z.some(isNaN) ? null : z;
  }
  function onIt(p) {                                     // on the selected obstacle, start point or dock itself
    if (!sel || sel.t === "lines" || isDesk(sel)) return false;
    if (isSpot(sel)) return dist(p, to(it())) <= herSize();
    const s = onScreen(it()); return Math.abs(p[0] - s.x) <= s.w / 2 && Math.abs(p[1] - s.y) <= s.h / 2;
  }
  const middle = s => { const q = s.t === "dock" ? m.dock : m[s.t][s.k]; if (isSpot(s)) return to(q); const c = onScreen(q); return [c.x, c.y]; };
  function atHandle(p, z, other) {                       // on the handle as it's drawn, and nearer to it than to what else is there
    let h; if (z === "turn") h = knob(it()); else if (z.some(v => v)) { const c = middle(sel), f = frame(onScreen(it())); h = [c[0] + z[0] * f[0], c[1] + z[1] * f[1]]; }
    return !!h && dist(p, h) <= 22 && dist(p, h) < dist(p, middle(other));
  }

  // ---- one finger: act = {was, move(p), end()}. A second finger, or her driving off, puts back what "was" ----
  function cancel() { if (act) { const w = act.was; act = live = null; restore(w); refresh(); } }
  function begin(p) {
    const was = now(); note = "";
    act = { was, ...(tool === "line" ? drawLine(p) : tool === "erase" ? rub(p) : grab(p)) };
    refresh();
  }
  const tooMany = n => { if (m.lines.reduce((s, l) => s + l.p.length, n) > L.points) note = `${L.points} points is the most. Delete a line first`; return !!note; };
  function lineRoom() { note = m.lines.length >= L.lines ? `${L.lines} lines is the most. Delete one first` : ""; return !note && !tooMany(2); }
  function drawLine(p) {
    if (!lineRoom()) return { move() { }, end() { } };
    const q = [from(p)]; let last = p; live = { k: kind, p: q }; sel = null;
    return {
      move(p) { if (dist(p, last) > 3) { q.push(from(p)); last = p; } },
      end() {
        live = null; let tol = 3, r = thin(q, tol); while (r.length > L.linePts) r = thin(q, tol *= 1.3);
        r = r.map(a => a.map(v => near(Math.round(v))));
        if (r.reduce((s, a, i) => s + (i && dist(a, r[i - 1])), 0) < 10) { const s = hit(p); if (s && s.t === "lines") note = TIP; return; }      // under 1 cm: only a tap
        if (tooMany(r.length)) return;
        m.lines.push({ k: kind, p: r }); sel = { t: "lines", k: m.lines.length - 1 };
      } };
  }
  function rub(p) {
    const dab = q => { q = q.map(Math.round); if (gone.length >= L.erase) note = "That's the most for one go. Save first"; else if (wipe(q)) gone.push(q); };
    let last = from(p); live = { rub: last }; sel = null; dab(last);
    return {
      move(p) { const q = live.rub = from(p); for (let d; (d = dist(last, q)) >= 20;) dab(last = last.map((v, i) => v + (q[i] - v) * 20 / d)); },
      end() { live = null; } };
  }
  function grab(p) {
    const under = hit(p), thing = under && under.t !== "lines" && !isDesk(under), first = from(p), before = sel; let z = zone(p), moved = false, at = p;
    // the finger on the selected one itself: that one, whatever lies under it. Beside it, and on
    // a selected desk, another start point, the dock or an obstacle comes first, except right at a handle.
    // A desk moves only once it's selected: it lies under everything
    if (!z || thing && !onIt(p) && !(under.t === sel.t && under.k === sel.k) && !atHandle(p, z, under)) { z = thing ? [0, 0] : null; sel = under; }
    const was = sel && copy(it());
    return {
      move(q) { at = q; if (moved || dist(q, p) > 5) { moved = true; if (z && !stuck()) drag(it(), was, z, from(q), first); } },
      end() {
        if (moved) { if (z && sel.t === "rects" && z.some(v => v) && (at[0] < 24 || at[1] < 24 || at[0] > W - 24 || at[1] > H - 24)) whole(); }      // pulled to the screen's edge: room to go on
        else if (!(z && (!under || isDesk(under) && !isDesk(sel)))) sel = under;       // a tap on a handle keeps it
        // a start point on the dock covers it: tapped again, it's the dock's turn
        if (!moved && m.dock && before?.t === "starts" && sel?.t === "starts" && sel.k === before.k && dist(p, to(m.dock)) <= herSize()) sel = { t: "dock" };
      } };
  }
  function drag(q, was, z, p, first) {
    const by = [p[0] - first[0], p[1] - first[1]];
    if (z === "turn") { if (dist(p, was) * scale() > 12) { const h = Math.round(Math.atan2(p[1] - q[1], p[0] - q[0]) * 12 / Math.PI) * 150; q[2] = h === -1800 ? 1800 : h; } return; }
    if (isSpot(sel)) { for (const i of [0, 1]) q[i] = near(snap(was[i] + by[i])); return; }
    const least = q.k === DESK ? 200 : 10;
    // up is the larger x, left the larger y: so to the right and down pull at the smaller one
    [["x0", "x1", z[1]], ["y0", "y1", z[0]]].forEach(([a, b, side], i) => {
      const size = was[b] - was[a], pull = (d, room) => clamp(snap(size + d), least, Math.floor(room / 10) * 10);
      if (!z[0] && !z[1]) { q[a] = clamp(snap(was[a] + by[i]), -FAR, FAR - size); q[b] = q[a] + size; }
      else if (side < 0) q[b] = was[a] + pull(by[i], FAR - was[a]);
      else if (side > 0) q[a] = was[b] - pull(-by[i], was[b] + FAR);
    });
  }
  // two fingers: the map's point between them stays between them
  function spread() { const [a, b] = [...fingers.values()]; return { d: Math.max(20, dist(a, b)), c: [(a[0] + b[0]) / 2, (a[1] + b[1]) / 2] }; }
  function rebase() { if (fingers.size < 2) { pinch = null; return; } const s = spread(); pinch = { d: s.d, p: from(s.c), across: view.across }; }
  function pinched() {
    const s = spread(); view.across = clamp(pinch.across * pinch.d / s.d, 200, widest());
    const p = from(s.c); view.x = near(view.x + pinch.p[0] - p[0]); view.y = near(view.y + pinch.p[1] - p[1]); dirty = true;
  }
  function listen() {
    const area = $("#earea"), at = e => { const b = cv.getBoundingClientRect(); return [e.clientX - b.left, e.clientY - b.top]; };
    cv.addEventListener("touchstart", e => e.preventDefault(), { passive: false });      // or a tap becomes a click on what has just opened there
    area.onpointerdown = e => {                          // the size label lies on the drawing: alone a finger there is a tap on it, with another one it zooms
      if (e.button || !view || e.target.closest("#etype")) return;
      if (e.isPrimary) { cancel(); fingers.clear(); pinch = null; }                       // the first finger: whatever's still in the list never got its end
      if (e.target === cv) try { cv.setPointerCapture(e.pointerId); } catch (_) { }
      fingers.set(e.pointerId, at(e));
      if (fingers.size > 1) { cancel(); rebase(); } else if (e.target === cv && free() && typed()) begin(at(e));
    };
    area.onpointermove = e => {
      if (!fingers.has(e.pointerId)) return;
      fingers.set(e.pointerId, at(e));
      if (pinch) pinched(); else if (act) { act.move(at(e)); refresh(); }
    };
    area.onpointerup = area.onpointercancel = area.onlostpointercapture = e => {
      if (!fingers.delete(e.pointerId)) return;
      if (pinch) rebase(); else if (act && e.type === "pointerup" && free()) { const a = act; a.end(); act = null; keep(a.was); } else cancel();
    };
  }

  // ---- the tools ----
  function add(k, deep, wide) {
    if (m.rects.length >= L.rects) { note = `${L.rects} shapes is the most. Delete one first`; return; }
    let x = clamp(snap(view.x - deep / 2), -FAR, FAR - deep), y = clamp(snap(view.y - wide / 2), -FAR, FAR - wide);
    while (m.rects.some(r => r.k === k && r.x0 === x && r.y0 === y) && x > 40 - FAR && y > 40 - FAR) { x -= 40; y -= 40; }      // never right on top of the last one
    m.rects.push({ k, x0: x, y0: y, x1: x + deep, y1: y + wide }); sel = { t: "rects", k: m.rects.length - 1 }; reveal(it());
  }
  function addStart() {
    const c = [..."ABCDEF"].find(c => !m.starts[c]), x = near(snap(view.x)); let y = near(snap(view.y));
    if (!c) { note = `${L.starts} start points is the most. Delete one first`; return; }
    while (Object.values(m.starts).some(s => s[0] === x && s[1] === y) && y > 40 - FAR) y -= 40;
    m.starts[c] = [x, y, 0]; sel = { t: "starts", k: c };
  }
  const TOOL = {
    desk() { tool = null; add(DESK, 600, 1200); }, thing() { tool = null; add(THING, 200, 200); }, start() { tool = null; addStart(); },
    line() { if (tool === "line") tool = null; else if (lineRoom()) { tool = "line"; sel = null; } },
    erase() { tool = tool === "erase" ? null : "erase"; sel = null; } };

  // the size, typed
  function typing() {
    const r = it(), i = all("#etype input");
    [r.y1 - r.y0, r.x1 - r.x0].forEach((v, n) => { i[n].value = i[n].defaultValue = cm(v); i[n].className = ""; });
    $("#etype").hidden = false; refresh(); i[0].focus(); i[0].select();
  }
  // sure: OK or Save, so what can't be read keeps the fields open; else it's dropped. Both say so: -> false = there's something to read
  function typed(sure) {
    if ($("#etype").hidden) return true;
    note = "";
    const i = all("#etype input"), v = i.map(e => /^\s*\d+([.,]\d+)?\s*(cm)?\s*$/.test(e.value) ? parseFloat(e.value.replace(",", ".")) : NaN), bad = i[v.findIndex(isNaN)];
    if (bad && sure) { note = "Type a number, in cm"; bad.className = "bad"; bad.focus(); bad.select(); refresh(); return false; }
    if (bad) note = "Not a number, so the size stays"; else change(() => {
      const r = it(), least = r.k === DESK ? 200 : 10;
      [["y0", "y1"], ["x0", "x1"]].forEach(([a, b], n) => {
        if (i[n].value === i[n].defaultValue) return;
        const want = snap(v[n] * 10), size = clamp(want, least, 2 * FAR);
        if (size !== want) note = size > want ? `${cm(least)} cm is the smallest` : `${cm(size)} cm is the most`;
        r[a] = clamp(snap((r[a] + r[b] - size) / 2), -FAR, FAR - size); r[b] = r[a] + size;          // its middle stays
      });
      reveal(r);
    });
    i.forEach(e => e.blur()); $("#etype").hidden = true; refresh();
    return !note;
  }

  // ---- words and buttons ----
  function words() {                                     // [what it says, 1 = in the warning colour]
    if (locked) return [MOVING, 1];
    if (note) return [note, note !== TIP];
    if (busy) return ["Saving"];
    if (unfit.length) return ["She doesn't fit there" + (sel && unfit.includes(sel.k) ? "" : ": " + unfit.join(", ")), 1];
    if (tool === "line") return ["Draw with one finger"];
    if (tool === "erase") return ["Rub out what she learned. What you drew stays"];
    if (sel?.t === "starts") return [MapDef.setDown(m, sel.k, o.sh)];
    if (stuck()) return [PARKED];
    if (dockNo) return [dockNo, 1];
    if (!sel) return ["Tap something to change it, or add something"];
    if (sel.t === "dock") return ["Put the real dock like this. Or dock her and tap “The dock has moved here”"];
    return [sel.t === "lines" ? (it().k === EDGE ? "An edge" : "An obstacle") + ". Delete takes it away" : "Drag it to move it, or a side to resize it"];
  }
  // she turns out in front of it, and it stands on a desk. It doesn't stop a Save: the dock itself is nearer the edge than
  // she may be put, and one set where she stood needn't match the drawn desk
  function dockWrong() {
    if (!m.dock) return "";
    const [x, y, h] = m.dock, a = h * Math.PI / 1800;
    if (!MapDef.fits({ rects: m.rects.filter(r => r.k === DESK) }, m.dock, [0, 0, 0])) return "Her dock isn't on a desk";
    return MapDef.fits(m, [x + DOCK_OUT * Math.cos(a), y + DOCK_OUT * Math.sin(a), h], o.sh) ? "" : "No room for her in front of the dock";
  }
  function refresh() {
    unfit = Object.keys(m.starts).filter(c => !MapDef.fits(m, m.starts[c], o.sh)).sort(); dockNo = dockWrong(); dirty = true;
    const [t, no] = words(), off = locked || busy, say = $("#esay");
    if (say.textContent !== t) say.textContent = t;
    $("#einfo").classList.toggle("no", !!no); $("#ename").textContent = m.name; $("#ekind").hidden = tool !== "line";
    for (const b of all("#edit button")) b.disabled = off;
    for (const b of all("#ekind button")) b.classList.toggle("on", +b.dataset.k === kind);
    for (const b of all("#etools button")) b.classList.toggle("on", b.dataset.t === tool);
    $("[data-t=erase]").hidden = !o.learned; $("#elearn").setAttribute("aria-checked", !!m.learn);
    $("#esave").disabled = off || unfit.length > 0; $("#eundo").disabled = off || !past.length; $("#edel").disabled = off || !sel || sel.t === "dock";      // her dock goes only where she says
    for (const b of all("#eback,#eask button")) b.disabled = false;
  }
  function ask(t, buttons) {
    $("#eask .big").textContent = t; $("#eask").hidden = false; swapped();
    $("#eask .bar").replaceChildren(...buttons.map(([t, f], i) => {
      const b = document.createElement("button"); b.className = "pill press" + (i ? " main" : ""); b.textContent = t; b.onclick = () => { $("#eask").hidden = true; swapped(); if (f) f(); }; return b; }));
  }

  // ---- the drawing ----
  function draw() {
    const [g] = ctxOf(cv), s = scale(), sq = r => { const q = onScreen(r); return [q.l, q.t, q.w, q.h]; }, desks = m.rects.filter(r => r.k === DESK);
    const mesh = () => grid(g, W, H, ...to([0, 0]), s, view.across > 2500 ? 500 : 100), desk = () => { g.beginPath(); for (const r of desks) g.rect(...sq(r)); };
    const pale = tool === "erase" ? .3 : 1;              // so it shows what the eraser can take
    mesh(); g.globalAlpha = pale;                        // desks: a line only round all of them together, that's where the edge is
    g.strokeStyle = seenAs(T.caution); g.lineWidth = 8; for (const r of desks) g.strokeRect(...sq(r));
    g.globalAlpha = 1; desk(); for (const c of [T.surface, T.onSurface + "17"]) { g.fillStyle = c; g.fill(); }
    g.save(); g.clip(); mesh(); g.restore();
    g.strokeStyle = T.mutedS; g.lineWidth = 1; g.strokeRect(...sq({ x0: -FAR, y0: -FAR, x1: FAR, y1: FAR }));             // nothing goes further
    if (cells) {
      g.save(); g.imageSmoothingEnabled = false; g.transform(0, -20 * s, -20 * s, 0, ...to([o.learned.x0 * 20, o.learned.y0 * 20])); g.drawImage(paper, 0, 0); g.restore(); }
    g.globalAlpha = pale; g.fillStyle = seenAs(T.chip); for (const r of m.rects) if (r.k === THING) g.fillRect(...sq(r));
    [...m.lines, ...(live && live.p ? [live] : [])].forEach((l, i) => {
      const on = sel && sel.t === "lines" && sel.k === i; g.beginPath(); l.p.forEach(p => g.lineTo(...to(p)));
      for (const [c, w] of [...(on ? [[seenAs(T.ok), 15], [T.surface, 9]] : []), [seenAs(l.k === EDGE ? T.caution : T.chip), 5]]) { g.strokeStyle = c; g.lineWidth = w; g.stroke(); }
    });
    if (m.dock) drawDock(g, m.dock, s);
    for (const c in m.starts) drawStart(g, c, m.starts[c], s);
    if (m.dock && sel?.t === "dock" && !parked) grip(g, m.dock, dockInk());      // over a start point, not under it
    g.globalAlpha = 1;
    if (live && live.rub) { g.strokeStyle = seenAs(T.ok); g.lineWidth = 3; g.beginPath(); g.arc(...to(live.rub), REACH * s, 0, 7); g.stroke(); }
    drawFrame(g);
    cv.dataset.view = [view.x, view.y, s];               // for the tests: where on the screen is what
  }
  function arrow(g, x, y, a, r) { g.save(); g.translate(x, y); g.rotate(a); g.beginPath(); g.moveTo(-r, r * .7); g.lineTo(0, -r * .9); g.lineTo(r, r * .7); g.fill(); g.restore(); }
  function disc(g, x, y, r, C) { g.fillStyle = C; g.beginPath(); g.arc(x, y, r, 0, 7); g.fill(); g.fillStyle = T.surface; }
  // the handle of the selected start point or dock, to turn it with: its stem, and the grip at its end
  function stem(g, at, C) { g.strokeStyle = C; g.lineWidth = 3; g.beginPath(); g.moveTo(...to(at)); g.lineTo(...knob(at)); g.stroke(); }
  function grip(g, at, C) { const q = knob(at); disc(g, ...q, 15, C); arrow(g, ...q, -at[2] * Math.PI / 1800, 7); }
  const dockInk = () => dockNo ? seenAs(T.caution) : sel?.t === "dock" ? seenAs(T.ok) : T.mutedS;
  function drawDock(g, at, s) {                          // as the page's, and never smaller
    const C = dockInk(), k = Math.max(s, .17);
    g.save(); g.translate(...to(at)); g.rotate(-at[2] * Math.PI / 1800); g.scale(k, k);
    g.strokeStyle = C; g.lineWidth = 14; MapDef.dockPath(g); g.stroke(); g.restore();
    if (sel?.t === "dock" && !parked) stem(g, at, C);
  }
  function drawStart(g, c, at, s) {
    const on = sel && sel.k === c, C = unfit.includes(c) ? seenAs(T.caution) : on ? seenAs(T.ok) : T.onSurface, [x, y] = to(at), [front, back, side] = o.sh.map(v => v * s);
    const a = -at[2] * Math.PI / 1800;
    g.fillStyle = C + "33"; g.strokeStyle = C; g.lineWidth = on ? 3 : 2;
    g.save(); g.translate(x, y); g.rotate(a); g.beginPath(); g.roundRect(-side, -front, 2 * side, front + back, 14 * s); g.fill(); g.stroke(); g.restore();
    if (on) { stem(g, at, C); grip(g, at, C); }
    else { const r = Math.max(front, 14) + 10; g.fillStyle = C; arrow(g, x + r * Math.sin(a), y - r * Math.cos(a), a, 7); }
    const small = clamp(side * .75, 10, 14); disc(g, x, y, small, C); g.font = `600 ${small + 3}px Inter`;      // her shell shows round it
    g.textAlign = "center"; g.textBaseline = "middle"; g.fillText(c, x, y + .5);
  }
  function drawFrame(g) {
    const size = $("#esize"), r = sel && sel.t === "rects" && it();
    size.hidden = !r || !$("#etype").hidden;
    if (!r) return;
    const s = onScreen(r), [fx, fy] = frame(s);
    g.strokeStyle = seenAs(T.ok); g.lineWidth = 3; g.strokeRect(s.l, s.t, s.w, s.h);
    if (fx > s.w / 2 || fy > s.h / 2) { g.lineWidth = 1.5; g.strokeRect(s.x - fx, s.y - fy, 2 * fx, 2 * fy); }
    g.fillStyle = seenAs(T.ok); g.strokeStyle = T.surface; g.lineWidth = 3;
    for (const i of [-1, 0, 1]) for (const j of [-1, 0, 1]) if (i || j) { g.beginPath(); g.arc(s.x + i * fx, s.y + j * fy, i && j ? 10 : 8, 0, 7); g.fill(); g.stroke(); }
    // its size stands above it, clear of the handles; no room there: below it; or else in the middle of what's in sight
    const t = `${cm(r.y1 - r.y0)} x ${cm(r.x1 - r.x0)} cm`, y = [s.y - fy - 44, s.y + fy + 44].find(v => v >= 22 && v <= H - 22) ?? clamp(s.y, 24, H - 24);
    if (size.textContent !== t) size.firstChild.textContent = t;
    const w = size.offsetWidth;
    size.style.transform = `translate(${clamp(s.x - w / 2, 4, W - w - 4)}px,${y - 22}px)`;
  }
  const stands = () => { if (note === MOVING && !o.moving()) { note = ""; refresh(); } };
  function loop(me) {
    if (o !== me) return;
    const mv = !!o.moving(), w = cv.clientWidth, h = cv.clientHeight;
    if (mv !== locked) { locked = mv; cancel(); stands(); refresh(); }
    if (!!o.docked() !== parked) { parked = !parked; if (parked && sel?.t === "dock") cancel(); else if (note === PARKED) note = ""; refresh(); }
    if (w !== W || h !== H) { W = w; H = h; dirty = true; }
    if (theme !== T) { theme = T; paint(); }
    if (W && H) { if (!view) whole(); if (dirty) { dirty = false; draw(); } }
    requestAnimationFrame(() => loop(me));
  }

  // ---- saving ----
  // No answer doesn't mean not saved. So before it's sent again: is it on her already? Else there would be two maps, or
  // her own save would look like another phone's.
  async function arrived(d, me) {                        // -> her copy, null = it isn't there, undefined = can't tell
    const plain = q => String(MapDef.pack({ ...q, i: 0, rev: 0 })), isNew = d.i === 255, l = await me.ask("n");
    if (!l || !l.maps) return;
    for (const { i } of l.maps.filter(q => isNew ? q.n === d.name : q.i === d.i)) {
      const q = await me.ask("n," + i); if (!q) return;
      if (plain(q) === plain(d) && (isNew || q.rev !== d.rev)) return q;
    }
    return null;
  }
  async function deliver(me, d) {
    if (unsure) {
      const q = await arrived(unsure.map, me);
      if (q === undefined || o !== me) return;
      const all = q && unsure.core === core(), isNew = unsure.map.i === 255; unsure = null;
      if (q) { m.i = q.i; m.rev = q.rev; m.name = q.name; }
      if (q && isNew) { me.learned = null; if (tool === "erase") tool = null; paint(); }      // what she learned stays with the old one
      if (all) return { r: "ok" };
    }
    unsure = { map: copy(d), core: core() };
    const a = await me.onSave(MapDef.pack(d, d === m && me.learned ? gone : []));
    if (o === me && a && a.r !== "lost") unsure = null;
    return a;
  }
  async function save(d = m) {                           // d: what goes to her. The drawing itself, or it as a new map
    if (!free()) return;
    cancel();
    if (!typed(true) || unfit.length) return;            // not the size that was typed: first to be read, the next Save sends it
    const hers = d === m && m.dock && o.docked();        // she got into it after it was moved here
    if (hers && String(hers) !== String(m.dock)) { note = PARKED; refresh(); return; }
    const me = o; let a; busy = true; note = ""; refresh();
    try { a = await deliver(me, d); } catch (_) { }      // as good as no answer
    if (o !== me) return;                                // closed meanwhile
    busy = false; const r = a ? a.r : "lost";
    if (r === "ok") { done(); return; }
    const other = r === "old" ? "Changed on another phone." : r === "bad" && d.i !== 255 ? "This map was deleted on another phone." : "";
    if (other) ask(other + " Save as a new map?", [["Not now"], ["Save as new", asNew]]); else note = r === "moving" ? MOVING : r === "full" ? FULL : FAILED;
    if (note === MOVING) setTimeout(() => { if (o === me) stands(); }, 2000);      // she may have stood again before the phone saw her move
    refresh();
  }
  function asNew() {
    const fit = end => { const c = [...m.name]; while (c.length + end.length > L.name || new TextEncoder().encode(c.join("") + end).length > L.nameBytes) c.pop(); return c.join("") + end; };
    let n = 2; while (o.names.includes(fit(" " + n))) n++;
    save({ ...copy(m), name: fit(" " + n), i: 255, rev: 0 });                  // the drawing stays the old map until that has worked
  }
  function close() { if (o) { o = null; root.replaceChildren(); } }
  function done() { const f = o.onClose; close(); if (f) f(); }
  const changed = () => !!o && (busy || !!unsure || core() !== base);

  return {
    open(map, opts) {
      close();
      o = { sh: [80, 59, 59], names: [], moving: () => false, docked: () => null, ask: async () => null, ...opts };
      let n = 1; while (o.names.includes("Desk " + n)) n++;
      m = map ? copy(map) : { i: 255, learn: 0, rev: 0, name: "Desk " + n, rects: [{ k: DESK, x0: -300, y0: -600, x1: 300, y1: 600 }], lines: [], starts: {}, dock: null };
      m.i ??= 255; gone = []; past = []; sel = map ? null : { t: "rects", k: 0 }; kind = EDGE; note = ""; busy = locked = parked = false;
      tool = view = act = pinch = live = unsure = null; W = H = 0; fingers = new Map(); theme = T; base = core();
      root = document.querySelector("#edit"); root.innerHTML = HTML; cv = $("canvas");
      paint(); if (!cells) o.learned = null;
      const on = (s, f, over) => $(s).onclick = () => { if (free()) { cancel(); const t = typed() ? "" : note; f(); if (t && !note && !over) { note = t; refresh(); } } };
      for (const t in TOOL) on(`[data-t=${t}]`, () => change(TOOL[t]));
      for (const k of [EDGE, THING]) on(`[data-k="${k}"]`, () => { kind = k; note = ""; refresh(); });
      on("#elearn", () => change(() => m.learn = m.learn ? 0 : 1));
      on("#eundo", () => { note = ""; if (past.length) restore(past.pop()); refresh(); }, true);        // true: what was said about a size just typed is over with it
      on("#edel", () => change(() => { if (!sel) return; if (sel.t === "starts") delete m.starts[sel.k]; else m[sel.t].splice(sel.k, 1); sel = null; }), true);
      on("#esize", typing);
      $("#etype").onsubmit = e => { e.preventDefault(); if (free()) typed(true); };
      $("#esave").onclick = () => save(); $("#eback").onclick = () => Editor.leave();
      listen(); refresh(); loop(o);
    },
    close, changed,
    leave() {
      if (!o || busy) return;                            // on its way to her: it closes by itself, or says what's wrong
      cancel(); if (free()) typed();
      if (changed()) ask("Leave without saving?", [["Leave", done], ["Stay"]]); else done();
    },
  };
})();
