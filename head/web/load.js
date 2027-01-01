// What's in her, on the phone: put in, take out, name it, and the presets. Fills <main id="load"> of page.html; the row on the home screen opens it.
// Classic script. When it's called it uses the page's S, ask, link, open, back, el, text, cleanName and its classes. Only Load is global.
// Load.update(): with every answer of hers. Her list comes anew when S.ld says it's another one (head/main/load.c, net.c: "l").
const Load = (() => {
  "use strict";
  const $ = s => document.querySelector(s), ROOT = $("#load");
  const WHY = { lost: "No answer. Try again", full: "She's full. Take something out first", bad: "That's not in her any more" };
  let list = null, lv = null, asked = 0, busy = false, naming = null, name = "", said = null, shown = new Map(), presetsFor = "";
  ROOT.innerHTML = `<style>
#load .scroll{flex:1;min-height:0;overflow-y:auto;scrollbar-width:none;margin-top:8px}
#load .row{background:var(--surface);color:var(--onSurface);border-radius:16px;margin-bottom:8px;padding:8px 8px 8px 16px}
#load .top{display:flex;align-items:center;gap:8px;min-height:52px}
#load .top>div{flex:1;min-width:0}
#load .top span{display:block;font-weight:600;font-size:18px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
#load .top small{display:block;font-size:14px;color:var(--mutedS);overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
#load .row .chip,#load .pre .chip{background:var(--bg);color:var(--onBg);padding:0 16px}
#load form{display:flex;gap:8px}#load .row form{padding:4px 0 4px}
#load input{flex:1;min-width:0;font:inherit;letter-spacing:inherit;color:var(--onSurface);background:var(--surface);border:0;border-radius:22px;height:44px;padding:0 18px;-webkit-user-select:text;user-select:text}
#load .row input{background:var(--bg);color:var(--onBg);margin-left:-8px}
#load input::placeholder{color:var(--mutedS);opacity:1}
#load input:focus{outline:2px solid var(--accent);outline-offset:-2px}
#load button:disabled{opacity:.4}
#lput,#lpresets{display:flex;flex-wrap:wrap;gap:8px}
#lput .chip{background:var(--primary);color:var(--onPrimary);font-weight:600}
#lput .chip,#lpresets .pre{max-width:100%;overflow:hidden;text-overflow:ellipsis}
#lpresets .pre{display:flex;align-items:center;height:44px;border-radius:22px;background:var(--surface);color:var(--onSurface);padding-left:18px}
#lpresets .pre span{overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
#lpresets .pre button{width:44px;height:44px;flex:none;color:var(--mutedS);font-size:20px}
#load form.new{margin:8px 0 4px}
#load .none{color:var(--muted);padding:16px 8px}
#lnote{min-height:30px;flex:none}
#toLoad{display:flex;align-items:center;justify-content:space-between;gap:16px;flex:none;height:52px;margin-top:12px;padding:0 20px;border-radius:26px;background:var(--surface);color:var(--onSurface);font-weight:500}
#toLoad span{flex:none}
#toLoad b{font-weight:500;color:var(--mutedS);min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
@media (max-height:640px){#toLoad{height:44px}}
@media (max-height:480px){#toLoad{height:40px;margin-top:8px}}
</style>
<div class="head"><span class="title">In her</span><button class="link" id="lclose">Close</button></div>
<div class="scroll" id="lbody"><div id="lthings"></div>
<div class="lbl"><span>Put in</span></div><div id="lput"></div>
<div class="lbl"><span>Presets</span></div><div id="lpresets"></div>
<form class="new"><input id="lnew" placeholder="New preset" aria-label="New preset" autocomplete="off" enterkeyhint="done"><button class="chip press" id="ladd" type="submit">Add</button></form></div>
<div class="tip" id="lnote" aria-live="polite"></div>`;
  const says = t => t.name || t.kind;
  const tell = s => { said = { s, till: performance.now() + 4000 }; setTimeout(update, 4050); update(); };

  async function fetchList() {
    if (asked && performance.now() - asked < 4000) return;
    asked = performance.now();
    const at = S.ld, a = await ask("l");
    asked = 0;
    if (a.things) { list = a; lv = at; update(); }
  }
  // one message -> did she do it? If not, the note says why
  async function send(m, why = {}) {
    if (busy) return false;
    busy = true; said = null; update();
    const a = await ask(m);
    busy = false;
    if (a.r === "ok") { await fetchList(); update(); return true; }
    tell(why[a.r] || WHY[a.r] || WHY.bad);
    if (a.r === "bad") fetchList();                     // what's on the screen was old
    return false;
  }
  const typed = (i, then) => {                          // at most what fits. A word being composed isn't touched
    const f = e => { const v = cleanName(i.value); if (v !== i.value && !e.isComposing) i.value = v; then(v); };
    i.addEventListener("input", f); i.addEventListener("compositionend", f);
  };

  function row(t) {
    const r = el("div", "row"), top = el("div", "top"), words = el("div", "");
    words.append(el("span", "", says(t))); if (t.name && t.kind) words.append(el("small", "", t.kind));
    top.append(words, el("button", "chip press", "Name", () => { const on = naming !== t.id; naming = on ? t.id : null; name = t.name; update(); if (on) { const i = $("#lthings input"); i.focus(); i.select(); } }),
      el("button", "chip press", "Take out", () => send("lx," + t.id)));
    r.append(top);
    if (naming !== t.id) return r;
    const f = el("form", ""), i = el("input", ""), b = el("button", "chip press", "Save");
    i.value = name; i.autocomplete = "off"; i.enterKeyHint = "done"; i.setAttribute("aria-label", "Name"); b.dataset.save = t.kind ? "any" : "name";
    typed(i, v => { name = v; update(); });
    f.onsubmit = async e => { e.preventDefault(); if (b.disabled) return; if (await send(`ln,${t.id},${name.trim()}`)) { if (naming === t.id) naming = null; update(); } };
    f.append(i, b); r.append(f);
    return r;
  }
  function draw() {
    const box = $("#lthings"), things = list ? list.things : [];
    if (!things.some(t => t.id === naming)) naming = null;
    const next = new Map(things.map(t => { const k = t.id + (naming === t.id ? "naming" : JSON.stringify(t)); return [k, shown.get(k) || row(t)]; }));
    if (!things.length) next.set("none", shown.get("none") || el("div", "none", list ? "Nothing in her" : ""));
    for (const [k, r] of shown) if (next.get(k) !== r) r.remove();
    [...next.values()].forEach((r, n) => { if (box.children[n] !== r) box.insertBefore(r, box.children[n] || null); });     // the row somebody types in never moves
    shown = list ? next : new Map(); if (!list) box.replaceChildren();
    const presets = list ? list.presets : [], now = JSON.stringify(presets);
    if (now === presetsFor) return;
    presetsFor = now;
    $("#lput").replaceChildren(...presets.map(p => el("button", "chip press", "+ " + p, () => send("lp," + p))));
    $("#lpresets").replaceChildren(...presets.map(p => { const d = el("div", "pre"), x = el("button", "", "×", () => send("l-," + p, { bad: "It's gone already" })); x.setAttribute("aria-label", "Remove " + p); d.append(el("span", "", p), x); return d; }));
  }
  function update() {
    const on = link(), known = !!S && S.ld !== undefined, here = scr === "load";
    const to = $("#toLoad");
    to.hidden = !!S && !known;
    to.disabled = !on || !known;
    if (on && known && (here || scr === "home") && S.ld !== lv) fetchList();
    text($("#toLoad b"), list ? list.things.map(says).join(", ") || "Nothing" : "");
    if (!here) return;
    draw();
    ROOT.querySelectorAll("#lbody button").forEach(b => b.disabled = !on || busy || !list);
    const s = $("#lthings [data-save]"); if (s && s.dataset.save === "name" && !name.trim()) s.disabled = true;
    if (!cleanName($("#lnew").value).trim()) $("#ladd").disabled = true;
    text($("#lnote"), !on ? "No connection" : said && performance.now() < said.till ? said.s : "");
  }
  $("#toLoad").onclick = () => { naming = said = null; open("load"); };
  $("#lclose").onclick = () => back();
  typed($("#lnew"), () => update());
  ROOT.querySelector("form.new").onsubmit = async e => {
    e.preventDefault();
    const i = $("#lnew"), v = cleanName(i.value).trim();
    if (v && !$("#ladd").disabled && await send("l+," + v, { full: "6 presets is the most. Remove one first", bad: "That one's there already" })) { i.value = ""; update(); }
  };
  return { update };
})();
