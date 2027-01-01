// Her colour themes on the phone: the list (fills <main id="themes"> of page.html) and the editor for your own ones (<main id="tedit">).
// Classic script, only Themes is global. When it's called it uses the page's S, T, ws, ask, link, running, words, el, cleanName,
// slider, stopper, text, open, show, swapped, meant, cut and WHYNOT, and its classes. Her side: head/main/themes.c. A theme = a name and a six (theme.js).
// Themes.open(): the list. update(): her state is new. back(): the phone's own back while the editor is open.
// While the editor is open she wears what's in it ("t,try"). She drops that by herself 5 s after the last one, so it's said again and again.
const Themes = (() => {
  "use strict";
  const ORDER = ["appy", "appy-mono", "fifi", "fifi-black", "system"], PARTS = ["Background", "Eyes", "Menus", "Buttons", "Accent", "Warnings"];
  const MOST = 8, FAILED = "Not saved. Try again", WORN = "Saved, but not in use yet. Try again", FULL = "8 of your own is the most. Delete one first", CODE = "That's no colour. Type one like #2EC4B6";
  const GONE = "Deleted on another phone. Save makes it a new one", OTHER = "Changed on another phone. Save puts yours in its place", AGAIN = "Changed on another phone. Look again", DIM = "Her eyes are hard to see on this background";
  const LIST = `<style>
#tgrid{flex:1;min-height:0;overflow-y:auto;margin-top:8px;scrollbar-width:none;display:grid;grid-template-columns:repeat(auto-fill,minmax(140px,1fr));grid-auto-flow:dense;align-content:start;gap:8px}
#tgrid .tile{position:relative;border-radius:16px;box-shadow:inset 0 0 0 1.5px var(--obstacle);background:var(--b);color:var(--w);min-width:0}
#tgrid .tile.on{box-shadow:inset 0 0 0 3px var(--w)}
#tgrid .use{display:grid;width:100%;height:116px;padding:14px 14px 12px;text-align:left;grid-template:30px 1fr auto/minmax(0,1fr) auto;column-gap:8px;align-items:end}
#tgrid svg{width:46px;height:30px;grid-area:1/1}
#tgrid .use span{grid-area:2/1/3/3;font-weight:600;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
#tgrid .dots{display:flex;gap:5px;grid-area:3/1;height:20px;align-items:center}
#tgrid .dots i{width:12px;height:12px;border-radius:6px}
#tgrid .use b{grid-area:3/2;font-weight:500;font-size:14px}
#tgrid .more{position:absolute;right:4px;top:0;width:48px;height:48px;padding-bottom:8px;font-weight:600;font-size:20px;color:var(--q)}
#tgrid .acts{grid-column:1/-1;display:flex;flex-wrap:wrap;gap:8px;padding:12px;border-radius:16px;background:var(--surface)}
#tgrid .acts .chip{flex:1 1 auto;padding:0 12px}#tgrid .acts .chip:not(.on){background:var(--bg);color:var(--onBg)}
#tgrid input{flex:1;min-width:0;height:44px;padding:0 18px;border:0;border-radius:22px;font:inherit;letter-spacing:inherit;color:var(--onBg);background:var(--bg);-webkit-user-select:text;user-select:text}
#tgrid .acts.name{flex-wrap:nowrap}#tgrid .acts.name .chip{flex:none}#tgrid input:focus{outline:2px solid var(--accent)}
#tnote{min-height:30px;flex:none}#themes .bar{margin-top:8px}
</style>
<div class="head"><span class="title">Themes</span><button class="link" id="tclose">Close</button></div>
<div id="tgrid"></div><div class="tip" id="tnote" aria-live="polite"></div>
<div class="bar"><button class="pill press" id="tnew"></button><button class="pill stop press" data-stop hidden>Stop</button></div>`;
  const EDIT = `<style>
#tedit .head{gap:8px;padding:0}
#tedit .title{flex:1;min-width:0;text-align:center;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;font-size:20px}
#tsave{background:var(--primary);color:var(--onPrimary);font-weight:600}#tsave:disabled{opacity:.4}
#tface{flex:none;height:clamp(84px,24vh - 52px,190px);margin-top:4px;border-radius:16px;overflow:hidden}#tface svg{width:100%;height:100%}
#tdim{flex:none;min-height:24px;padding:2px 0;font-size:14px;line-height:20px;font-weight:600;text-align:center;color:var(--cautionOnBg)}
#trows{flex:1;min-height:0;overflow-y:auto;scrollbar-width:none;border-radius:16px}
#trows>div{background:var(--surface);color:var(--onSurface)}#trows>div:first-child{border-radius:16px 16px 0 0}#trows>div:last-child{border-radius:0 0 16px 16px}
#trows .part{display:flex;align-items:center;gap:12px;width:100%;height:46px;padding:0 12px 0 16px;text-align:left;font-weight:500}
#trows .part span{flex:1}#trows .part small{font-size:14px;color:var(--mutedS);font-variant-numeric:tabular-nums}
#trows .part i{width:52px;height:30px;border-radius:15px;box-shadow:inset 0 0 0 1.5px var(--mutedS)}
#tpick{padding:10px 16px;display:grid;grid-template-columns:minmax(0,1fr);gap:8px}
#tfield{position:relative;height:clamp(96px,17vh,170px);border-radius:12px;touch-action:none;cursor:pointer}
#tfield:focus-visible{outline:2px solid var(--accent);outline-offset:3px}
#tfield i{position:absolute;width:28px;height:28px;margin:-14px;border-radius:14px;border:3px solid #fff;box-shadow:0 0 0 1.5px #000,inset 0 0 0 1.5px #000;pointer-events:none}
#tpick .sl{background:linear-gradient(to right,red,#ff0,#0f0,#0ff,#00f,#f0f,red)}
#tpick .sl i{background:none;border-right:7px solid #fff;filter:drop-shadow(0 0 1px #000) drop-shadow(0 0 1px #000)}
#tcode{display:flex;align-items:center;gap:12px;font-weight:500}
#tcode input{flex:1;min-width:0;height:44px;padding:0 16px;border:2px solid var(--bg);border-radius:22px;background:var(--bg);color:var(--onBg);font:inherit;letter-spacing:inherit;outline:0;-webkit-user-select:text;user-select:text}
#tcode input:focus{border-color:var(--okOnSurface)}#tcode .bad,#tcode .bad:focus{border-color:var(--cautionOnSurface)}
#tsay{flex:none;min-height:24px;padding:4px 4px 0;font-size:14px;line-height:20px;font-weight:600;color:var(--cautionOnBg)}
#tedit .bar{margin-top:8px;position:relative;z-index:1}
#task{position:absolute;inset:0;background:#000A;display:flex;align-items:flex-end;justify-content:center}
#task>div{width:100%;max-width:560px;padding:28px 16px max(28px,env(safe-area-inset-bottom));border-radius:24px 24px 0 0;background:var(--bg)}
#tedit.go #task>div{padding-bottom:calc(76px + max(28px,env(safe-area-inset-bottom)))}
#task .big{font-size:26px;padding:0 8px}#task .bar{margin-top:20px}
@media (orientation:landscape) and (max-height:480px){
#tedit{display:grid;grid-template:44px minmax(0,1fr) auto auto auto/minmax(0,2fr) minmax(0,3fr);column-gap:16px;padding-top:max(8px,env(safe-area-inset-top));padding-bottom:max(8px,env(safe-area-inset-bottom))}
#tedit .head{grid-area:1/1/2/3}#tfield{height:calc(100vh - 240px)}#tface{grid-area:2/1;height:auto}#tdim{grid-area:3/1}#trows{grid-area:2/2/6/3;margin-top:4px}#tsay{grid-area:4/1}#tedit .bar{grid-area:5/1}
#tedit.go #task>div{padding-bottom:84px}}
</style>
<div class="head"><button class="link" id="tback">‹ Themes</button><span class="title"></span><button class="chip press" id="tsave">Save</button></div>
<div id="tface"><svg class="face" viewBox="60 90 360 300" aria-hidden="true"></svg></div><div id="tdim" aria-live="polite"></div>
<div id="trows">${PARTS.map((n, k) => `<div><button class="part" data-k="${k}"><span>${n}</span><small></small><i></i></button></div>`).join("")}</div>
<div id="tsay" aria-live="polite"></div>
<div class="bar"><button class="pill stop press" data-stop hidden>Stop</button></div>
<div id="task" role="dialog" hidden><div><div class="big"></div><div class="bar"></div></div></div>`;
  const PICK = `<div id="tfield" role="slider" tabindex="0" aria-label="Strength and brightness"><i></i></div>
<div class="sl" id="thue" role="slider" tabindex="0" aria-label="Colour" aria-valuemin="0" aria-valuemax="359"><i></i></div>
<form id="tcode"><label for="thex">Code</label><input id="thex" enterkeyhint="done" autocomplete="off" autocapitalize="off" spellcheck="false"></form>`;
  const $ = s => document.querySelector(s), all = s => [...document.querySelectorAll(s)], now = () => performance.now(), clamp = v => Math.max(0, Math.min(1, v));

  // ---- six colours on the air, and a colour as hue, strength, brightness ----
  const pack = six => six.map(c => c.slice(1)).join("").toUpperCase(), unpack = c => c.match(/.{6}/g).map(h => "#" + h);
  function toHex([h, s, v]) {
    const part = n => { const k = (n + h / 60) % 6; return Math.round(255 * v * (1 - s * clamp(Math.min(k, 4 - k)))); };
    return "#" + [5, 3, 1].map(n => part(n).toString(16).padStart(2, "0")).join("").toUpperCase();
  }
  function toHsv(hex, [h, s]) {                          // a grey has no hue and black no strength: those stay as they were
    const c = [1, 3, 5].map(i => parseInt(hex.slice(i, i + 2), 16) / 255), v = Math.max(...c), d = v - Math.min(...c), [r, g, b] = c;
    if (!v) return [h, s, 0];
    return [d ? (60 * (v === r ? (g - b) / d : v === g ? 2 + (b - r) / d : 4 + (r - g) / d) + 360) % 360 : h, d / v, v];
  }

  // ---- what she has: own = [{i, n, c}], read again when her state says the list has changed, or the link is a new one ----
  // ownTv: the list's own number, and her state's when it was asked for: that one may be a bit behind
  let own = null, ownTv = [], ownWs, reading = null, again = 0;
  const read = () => reading ??= (async () => {
    const me = ws, then = S && S.tv, a = await ask("t"); reading = null;
    if (!a.themes) { again = now() + 500; return null; }
    own = a.themes; ownTv = [a.tv, then]; ownWs = me; news(); return own;
  })();
  const builtin = id => ({ id, n: id === "system" ? "System" : id.replace("-", " "), six: Theme.six(id), t: Theme.builtin[id] });
  const rows = () => [...ORDER.map(builtin), ...(own || []).map(q => ({ id: "own" + q.i, i: q.i, n: q.n, six: unpack(q.c), t: Theme.make(unpack(q.c)) }))];
  const taken = (n, but) => ORDER.some(id => n === id || n === builtin(id).n) || (own || []).some(q => q.i !== but && q.n === n);
  const freeName = () => { let n = 1; while (taken("Theme " + n)) n++; return "Theme " + n; };
  const why = r => r === "full" ? FULL : WHYNOT[r] || WHYNOT.bad;

  // ---- the list ----
  let openRow = null, seen = null, naming = null, sure = 0, working = false, said = null, listFor = "";       // seen: the theme its row was opened for. naming: what's typed for a new name
  const asking = () => sure > 0 && now() - sure < 3000;
  function tell(t) { said = { t, till: now() + 4000 }; update(); }
  async function job(f) {                                // something for her to do -> her answer
    if (working) return { r: "busy" };
    working = true; said = null; update(); const a = await f(); working = false; update(); return a;
  }
  async function use(q) { const a = await job(() => ask("t,use," + q.id)); if (a.r !== "ok") { tell(why(a.r)); if (a.r === "bad") read().then(update); } }
  // is it still the theme the row was opened for? Another phone may have changed it, or put a new one in its place -> it, or {r}
  async function still(i) {
    const list = await read(), q = list && list.find(q => q.i === i); if (!q) return { r: list ? "gone" : "lost" };
    if (q.n === seen.n && q.c === seen.c) return q;
    seen = q; return { r: "changed" };
  }
  async function drop(i) {
    const a = await job(async () => { const q = await still(i); return q.r ? q : ask("t,del," + i); });
    if (a.r === "changed") { tell(AGAIN); return; }
    if (!["ok", "bad", "gone"].includes(a.r)) { tell(why(a.r)); return; }                   // bad, gone: another phone was quicker
    openRow = null; read().then(update);
  }
  async function rename(i) {
    const n = cleanName(naming || "").trim(); if (!n) return;
    if (taken(n, i)) { tell("That name is taken"); return; }
    const a = await job(async () => {
      const q = await still(i); if (q.r) return q;
      const a = await ask(`t,save,${i},${q.c},${n}`); await read(); return a;
    });
    if (a.r === "ok") { openRow = naming = null; update(); } else if (a.r === "changed") tell(AGAIN); else if (a.r !== "gone") tell(a.r === "bad" ? "She can't use that name. Try another one" : why(a.r));
  }
  function tile(q) {
    const on = !!S && S.th === q.id, e = el("div", "tile" + (on ? " on" : "")), b = el("button", "use press", "", () => use(q)), dots = el("div", "dots");
    for (const [k, v] of [["--b", q.t.bg], ["--w", q.t.onBg], ["--q", q.t.muted]]) e.style.setProperty(k, v);
    b.innerHTML = `<svg viewBox="0 0 46 30" aria-hidden="true"><ellipse cx="11" cy="15" rx="9" ry="14"/><ellipse cx="35" cy="15" rx="9" ry="14"/></svg>`; b.firstChild.style.fill = q.six[1];
    dots.append(...q.six.slice(2).map(c => { const d = el("i", ""); d.style.background = c; return d; }));
    b.append(el("span", "", q.n), dots); if (on) b.append(el("b", "", "in use")); e.append(b); e.dataset.id = q.id; b.setAttribute("aria-pressed", on);
    if (q.i === undefined) return [e];
    const more = el("button", "more press", "…", () => { openRow = openRow === q.i ? null : q.i; seen = (own || []).find(t => t.i === openRow); naming = null; sure = 0; update(); });
    more.setAttribute("aria-label", "More for " + q.n); more.setAttribute("aria-expanded", openRow === q.i); e.append(more);
    return openRow === q.i ? [e, acts(q)] : [e];
  }
  function acts(q) {
    const chip = (a, t, f, type) => { const b = el("button", "chip press", t, f); b.dataset.a = a; b.type = type || "button"; return b; };
    if (naming !== null) {
      const f = el("form", "acts name"), i = el("input", ""); i.value = naming; i.setAttribute("aria-label", "Name"); i.enterKeyHint = "done"; i.autocomplete = "off";
      const typed = e => { const v = cleanName(i.value); if (v !== i.value && !e.isComposing) i.value = v; naming = v; update(); };          // a word being composed isn't touched
      i.oninput = typed; i.addEventListener("compositionend", typed);
      f.onsubmit = e => { e.preventDefault(); rename(q.i); }; f.append(i, chip("save", "Save", null, "submit")); return f;
    }
    const e = el("div", "acts"), del = chip("delete", asking() ? "Sure? Tap again" : "Delete", () => {
      if (asking()) { if (meant(sure)) { sure = 0; drop(q.i); } } else { sure = now(); setTimeout(update, 3050); update(); } });
    del.classList.toggle("on", asking());
    if (!asking()) e.append(chip("edit", "Edit", () => edit(q.i)), chip("rename", "Rename", () => { naming = q.n; update(); const i = $("#tgrid input"); if (i) { i.focus(); i.select(); } }));
    e.append(del); return e;                             // asking, it has the row to itself: it stays under the finger, not Rename
  }
  function drawList() {
    if (openRow !== null && own && !own.some(q => q.i === openRow)) { const typing = naming !== null; openRow = naming = null; if (typing) said = { t: "Deleted on another phone", till: now() + 4000 }; }
    const sign = JSON.stringify([own, S && S.th, openRow, naming !== null, asking()]), g = $("#tgrid");
    if (sign !== listFor) {
      listFor = sign; const e = rows().flatMap(tile), old = naming !== null && g.querySelector("form"), n = e.findIndex(q => q.matches("form"));
      if (old && n >= 0) {                               // somebody's typing there: that stays, all round it is new
        for (const q of [...g.children]) if (q !== old) q.remove();
        old.before(...e.slice(0, n)); old.after(...e.slice(n + 1));
      } else g.replaceChildren(...e);
    }
    const off = !link() || !own || working, full = !!own && own.length >= MOST;
    text($("#tnew"), full ? "8 of your own is the most" : "New theme");
    for (const b of all("#tgrid button,#tnew")) b.disabled = off;
    if (full) $("#tnew").disabled = true;
    const s = $("#tgrid [data-a=save]"); if (s && !(naming || "").trim()) s.disabled = true;
    text($("#tnote"), cut() ? words()[0] : said && now() < said.till ? said.t : "");
  }

  // ---- the editor. o = the theme in it, null = closed ----
  // i: its place on her, null = a new one. six: its colours. start: as they were when it opened, base: as she has them.
  // k: the part that's open. told: what she wears, at: since when. unsure: sent, but no answer came. kept: it did arrive. fresh: another phone was at it, just noticed
  let o = null;
  const hex = () => pack(o.six), changed = () => !!o && (o.busy || !!o.unsure || !!o.gone || hex() !== o.start);
  async function edit(i) {                               // null: a new one, from what's in use
    const list = await job(async () => await read() || { r: "lost" });
    if (list.r) { tell(why(list.r)); return; }
    if (scr !== "themes") return;
    const q = list.find(q => q.i === i), worn = list.find(q => "own" + q.i === S.th); if (i !== null && !q) { update(); return; }
    const six = q ? unpack(q.c) : worn ? unpack(worn.c) : Theme.six(S.th);
    openRow = naming = null;
    o = { i, name: q ? q.n : freeName(), six, start: pack(six), base: pack(six), hsv: six.map(c => toHsv(c, [0, 0])), k: null, told: null, at: 0, note: "" };
    $("#tedit").innerHTML = EDIT; shown = -1;              // her face is drawn into the new picture too
    $("#tback").onclick = leave; $("#tsave").onclick = save; stopper($("#tedit [data-stop]"));
    for (const b of all("#trows .part")) b.onclick = () => part(+b.dataset.k);
    open("tedit"); paint(); wear(o);
  }
  // she wears it: at most 10 a second, the last one always, and every 2 s again. One at a time, so a slow link isn't flooded.
  // Not while the phone is locked or shows something else: then she's back in the saved one
  function wear(me) {
    const t = setInterval(() => {
      if (o !== me) { clearInterval(t); return; }
      const h = hex(), n = now();
      if (document.hidden || me.busy || me.flying || n - me.at < 100 || h === me.told && n - me.at < 2000) return;
      me.at = n; me.flying = true;
      ask("t,try," + h).then(a => { me.flying = false; me.told = a.r === "lost" ? null : h; });
    }, 50);
  }
  document.addEventListener("visibilitychange", () => { if (!o) return; if (document.hidden) ask("t,end"); else { o.told = null; o.at = 0; } });
  function pick(c, hsv) { o.six[o.k] = c; o.hsv[o.k] = hsv || toHsv(c, o.hsv[o.k]); o.note = ""; o.kept = false; paint(); }
  const wrong = () => $("#thex")?.classList.contains("bad");
  function typed(e) {                                    // live: a whole code counts at once, anything else is marked and changes nothing
    const m = e.value.match(/^\s*#?([0-9a-f]{6})\s*$/i); e.classList.toggle("bad", !m); e.setAttribute("aria-invalid", !m);
    if (m) pick("#" + m[1].toUpperCase());
  }
  function part(k) {
    if (o.busy) return;
    const was = o.k; o.k = null; $("#tpick")?.remove(); o.note = ""; o.k = was === k ? null : k;
    if (o.k !== null) {
      const row = $(`#trows [data-k="${k}"]`).parentNode, p = el("div", ""); p.id = "tpick"; p.innerHTML = PICK; row.append(p);
      const f = $("#tfield"), i = $("#thex"); let id = null;
      const sv = (s, v) => { const c = [o.hsv[k][0], clamp(s), clamp(v)]; pick(toHex(c), c); };
      const at = e => { const r = f.getBoundingClientRect(); sv((e.clientX - r.left) / r.width, 1 - (e.clientY - r.top) / r.height); };
      f.onpointerdown = e => { if (id !== null || o.busy) return; id = e.pointerId; i.blur(); try { f.setPointerCapture(id); } catch (_) { } at(e); };
      f.onpointermove = e => { if (o && e.pointerId === id && !o.busy) at(e); };
      f.onpointerup = f.onpointercancel = f.onlostpointercapture = e => { if (e.pointerId === id) id = null; };
      f.onkeydown = e => { const d = { ArrowLeft: [-.02, 0], ArrowRight: [.02, 0], ArrowUp: [0, .02], ArrowDown: [0, -.02] }[e.key]; if (d && !o.busy) { e.preventDefault(); sv(o.hsv[k][1] + d[0], o.hsv[k][2] + d[1]); } };
      o.hue = slider($("#thue"), { min: 0, max: 359, step: 1, base: 0, set: h => { if (o && !o.busy) { const c = [h, o.hsv[k][1], o.hsv[k][2]]; pick(toHex(c), c); } } });
      $("#thue").addEventListener("pointerdown", () => i.blur());
      i.oninput = () => typed(i); i.onblur = () => { if (o && o.k === k) { if (wrong()) o.note = CODE; paint(); } };
      $("#tcode").onsubmit = e => { e.preventDefault(); i.blur(); };
      paint(); row.scrollIntoView({ block: "nearest" });
    } else paint();
  }
  function paint() {
    const f = $("#tface"); f.style.background = o.six[0]; f.style.setProperty("--ink", o.six[1]);
    text($("#tedit .title"), o.name); text($("#tdim"), Theme.dimEyes(o.six) ? DIM : "");
    all("#trows .part").forEach((b, k) => { b.setAttribute("aria-expanded", o.k === k); text(b.children[1], o.six[k]); b.children[2].style.background = o.six[k]; });
    if (o.k !== null) {
      const [h, s, v] = o.hsv[o.k], f = $("#tfield"), i = $("#thex");
      f.style.background = `linear-gradient(to top,#000,transparent),linear-gradient(to right,#fff,hsl(${h},100%,50%))`; f.firstChild.style.cssText = `left:${100 * s}%;top:${100 - 100 * v}%;background:${o.six[o.k]}`;
      f.setAttribute("aria-valuenow", Math.round(100 * v)); f.setAttribute("aria-valuetext", `Strength ${Math.round(100 * s)} %, brightness ${Math.round(100 * v)} %`);
      o.hue.put(Math.min(359, Math.round(h)));
      if (document.activeElement !== i && !(o.note === CODE)) { i.value = o.six[o.k]; i.classList.remove("bad"); i.setAttribute("aria-invalid", false); }
    }
    drawEdit();
  }
  function drawEdit() {
    $("#tsave").disabled = o.busy; $("#tedit").classList.toggle("go", running());
    text($("#tsay"), o.busy ? "Saving" : running() && cut() ? words()[0] : o.note || (o.gone ? GONE : !link() ? words()[0] : o.kept ? S.th === "own" + o.i ? "Saved" : WORN : ""));
    if (o.k !== null) $("#thex").readOnly = o.busy;
  }

  // ---- saving ----
  // a new list: has another phone been at the one that's open here? And has what was sent without an answer arrived?
  function news() {
    if (!o) return;
    const u = o.unsure, sent = u && own.find(q => q.c === u.c && q.n === u.n && (o.i === null || q.i === o.i)); o.unsure = null;
    if (sent) { o.i = sent.i; o.base = o.start = sent.c; o.gone = false; o.note = ""; o.kept = hex() === sent.c; }
    const q = own.find(q => q.i === o.i);
    if (o.i === null) { if (taken(o.name)) o.name = freeName(); }
    else if (!q || q.n !== o.name && q.c !== o.base) { o.i = null; o.gone = o.fresh = true; if (taken(o.name)) o.name = freeName(); }      // or its place has another one now
    else {
      o.name = q.n;
      if (q.c !== o.base) {
        if (hex() === o.base) { o.six = unpack(q.c); o.hsv = o.six.map((c, k) => toHsv(c, o.hsv[k])); o.start = q.c; } else if (hex() !== q.c) { o.note = OTHER; o.fresh = true; }
        o.base = q.c;
      }
    }
    paint();
  }
  async function save() {
    if (!o || o.busy) return;
    if (wrong()) { o.note = CODE; paint(); $("#thex").focus(); return; }      // not the colour that was typed: first to be put right
    const me = o, c = hex(), end = note => { if (o === me) { me.busy = false; if (note) me.note = note; paint(); } };
    me.busy = true; me.note = ""; me.fresh = false; paint();
    if (!await read() || o !== me) { end(FAILED); return; }
    if (me.fresh) { end(); return; }                     // the words are there now. The next tap on Save does it
    me.unsure = { n: me.name, c };
    const a = await ask(`t,save,${me.i ?? 255},${c},${me.name}`); if (o !== me) return;
    if (a.r !== "ok") {
      if (a.r !== "lost") me.unsure = null;
      if (a.r === "bad") { await read(); if (me.fresh) { end(); return; } }
      end(a.r === "full" ? FULL : a.r === "busy" ? why("busy") : FAILED); return;
    }
    me.unsure = null; me.gone = false; me.i = a.i; me.base = me.start = c;
    const b = await ask("t,use,own" + a.i); if (o !== me) return;
    if (b.r !== "ok") { end(WORN); return; }
    close(); show("themes"); history.back();
  }
  function close() { o = null; $("#tedit").replaceChildren(); }
  function drop1() { close(); ask("t,end"); }              // no answer: she drops it by herself
  function question(t, buttons) {
    $("#task .big").textContent = t; $("#task").hidden = false; swapped();
    $("#task .bar").replaceChildren(...buttons.map(([t, f], i) => el("button", "pill press" + (i ? " main" : ""), t, () => { $("#task").hidden = true; swapped(); if (f) f(); })));
  }
  function leave() {
    if (!o || o.busy) return;                            // on its way to her: it closes by itself, or says what's wrong
    const out = () => { drop1(); show("themes"); history.back(); };
    if (changed()) question("Leave without saving?", [["Leave", out], ["Stay"]]); else out();
  }

  function update() {
    if (!["themes", "tedit"].includes(scr)) return;
    if (scr === "themes" && !$("#tgrid")) { $("#themes").innerHTML = LIST; $("#tclose").onclick = () => history.back(); $("#tnew").onclick = () => edit(null); stopper($("#themes [data-stop]")); }
    if (link() && (!ownTv.includes(S.tv) || ws !== ownWs) && !reading && now() > again) read().then(update);
    for (const b of all("[data-stop]")) b.hidden = !running();
    if (scr === "themes") drawList(); else if (o) drawEdit();
  }
  return {
    update,
    open() { openRow = naming = said = null; sure = 0; open("themes"); },
    back() { if (changed()) { history.pushState("tedit", ""); leave(); } else { if (o) drop1(); show("themes"); } },
  };
})();
