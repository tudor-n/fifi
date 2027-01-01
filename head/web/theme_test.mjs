// theme.js: the built-in five as before, own themes' colours, and the same bytes as her theme.c:  node web/theme_test.mjs
// The random sets come from a printed seed; SEED=123 node web/theme_test.mjs runs those of seed 123.
import "./theme.js";
import fs from "node:fs"; import os from "node:os"; import path from "node:path"; import { spawnSync, execFileSync } from "node:child_process"; import { fileURLToPath } from "node:url";
const T = globalThis.Theme;
let bad = 0; const check = (w, ok, ...i) => { bad += !ok; console.log(ok ? "ok  " : "FAIL", w, ...(ok ? [] : i)); };
const sorted = o => JSON.stringify(Object.keys(o).sort().map(k => [k, o[k]])), same = (a, b) => sorted(a) === sorted(b);

// the built-in five as they were in page.html (ok = the accent where it had none of its own)
const appy = { bg: "#181816", surface: "#242626", ink: "#E8E6E6", muted: "#8E8E93", chip: "#C7C5C5", accent: "#E8E6E6", primary: "#E8E6E6", onPrimary: "#181816", caution: "#FFB547", obstacle: "#3A3A38", stop: "#FF6B5B", onStop: "#181816", ok: "#2EC4B6" };
const fifi = { bg: "#0E1116", surface: "#1E252D", ink: "#EAF6F4", muted: "#8E979C", chip: "#C5CCD0", accent: "#2EC4B6", primary: "#2EC4B6", onPrimary: "#0E1116", caution: "#FFB547", obstacle: "#2B343E", stop: "#FF6B5B", onStop: "#0E1116", ok: "#2EC4B6" };
const TODAY = {
  "appy": appy, "appy-mono": { ...appy, ok: "#E8E6E6", caution: "#F0808A", stop: "#F0808A" },
  "fifi": fifi, "fifi-black": { ...fifi, bg: "#000000", onPrimary: "#000000", onStop: "#000000" },
  "system": { bg: "#000000", surface: "#1C1C1E", ink: "#F5F5F7", muted: "#8E8E93", chip: "#D1D1D6", accent: "#64A8FF", primary: "#F5F5F7", onPrimary: "#000000", caution: "#FFD60A", obstacle: "#3A3A3C", stop: "#C4251C", onStop: "#FFFFFF", ok: "#64A8FF" },
};
check("five built in", same(Object.keys(T.builtin).sort(), Object.keys(TODAY).sort()), Object.keys(T.builtin));
for (const [id, c] of Object.entries(TODAY)) check(id + ": as it was, words in the eyes' and the grey colour", same(T.builtin[id], { ...c, onSurface: c.ink, onBg: c.ink, mutedS: c.muted }), T.builtin[id]);

// ---- against theme.c ----
const here = path.dirname(fileURLToPath(import.meta.url)), tmp = fs.mkdtempSync(path.join(os.tmpdir(), "fifi-theme-"));
const exe = path.join(tmp, "theme_test");
execFileSync("gcc", ["-O1", "-Wall", "-Wextra", "-I" + here + "/../main", here + "/../sim/theme_test.c", here + "/../main/theme.c", "-o", exe], { stdio: "inherit" });
const c = (arg, input) => { const r = spawnSync(exe, [arg], { input, encoding: "utf8", maxBuffer: 1 << 24 }); if (r.status) throw new Error("theme_test " + arg); return r.stdout.trim().split("\n"); };
const hex6 = s => s.map(v => v.slice(1)).join(""), six = h => h.match(/.{6}/g).map(v => "#" + v);
const SIX = c("six");
check("a new theme starts from the same six on both", Object.keys(TODAY).every((id, i) => hex6(T.six(id)) === SIX[i]), Object.keys(TODAY).map(id => hex6(T.six(id))), SIX);
const a = T.six("fifi"); a[0] = "#FFFFFF";
check("  a copy: changing it leaves the built-in one", T.six("fifi")[0] === "#0E1116" && T.builtin.fifi.bg === "#0E1116");

const seed = +process.env.SEED || Date.now() % 100000; console.log("seed", seed);
let r = seed; const byte = () => (r = (Math.imul(r, 1664525) + 1013904223) >>> 0) >>> 24;
const sets = [...SIX, "00".repeat(18), "FF".repeat(18), "80".repeat(18), ...Array.from({ length: 1000 }, () => Array.from({ length: 18 }, () => byte().toString(16).padStart(2, "0")).join("").toUpperCase())];
const hers = c("make", sets.join("\n") + "\n");
const mine = h => { const m = T.make(six(h)); return [m.bg, m.ink, m.muted, m.accent, m.caution, m.surface, m.primary, m.onPrimary, m.ok, m.onSurface, m.onBg, m.mutedS].map(v => v.slice(1) + " ").join("") + +T.dimEyes(six(h)); };
const differ = sets.filter((h, i) => mine(h) !== hers[i]);
check("the same bytes as her theme.c, 1000 random sets", hers.length === sets.length && differ.length === 0, differ.length, differ[0], differ[0] && mine(differ[0]), hers[sets.indexOf(differ[0])]);
check("  small letters in, capitals out", same(T.make(six("abcdef".repeat(6))), T.make(six("ABCDEF".repeat(6)))));

// ---- the phone's own ones, and what can be read ----
const Y = h => { const [R, G, B] = h.slice(1).match(/../g).map(v => parseInt(v, 16)); return (54 * R + 183 * G + 19 * B) >> 8; };
const keys = ["bg", "surface", "ink", "muted", "chip", "accent", "primary", "onPrimary", "caution", "obstacle", "stop", "onStop", "ok", "onSurface", "onBg", "mutedS", "own"];
const unread = sets.filter(h => { const m = T.make(six(h)); return ![["muted", "bg"], ["onBg", "bg"], ["mutedS", "surface"], ["onSurface", "surface"], ["onSurface", "obstacle"], ["onPrimary", "primary"], ["onStop", "stop"]].every(([w, on]) => Math.abs(Y(m[w]) - Y(m[on])) >= 70); });
check("every set: words on the background, menus, buttons and Stop can be read", unread.length === 0, unread.length, unread[0]);
const m = T.make(six("000000" + "FFFFFF" + "640000" + "00FF00" + "0000FF" + "FFFF00"));
check("all 16 colours, marked as an own one, Stop stays red", m.own === true && same(Object.keys(m).sort(), [...keys].sort()) && m.stop === "#C4251C" && m.onStop === "#FFFFFF", m);
check("  chip = background 20, eyes 80; obstacle = menus 86, eyes 14", m.chip === "#CCCCCC" && m.obstacle === "#7A2424", m.chip, m.obstacle);
// words also stand on a slider's fill: where they couldn't be read on the usual one, it goes the other way
const fill = (surface, eye) => T.make(six("000000" + eye + surface + "000000" + "000000" + "000000")).obstacle;
check("  eyes 75 above the menus: the fill goes darker, not towards them", fill("404040", "8B8B8B") === "#373737", fill("404040", "8B8B8B"));
check("  eyes 75 below: lighter", fill("C0C0C0", "757575") === "#C9C9C9", fill("C0C0C0", "757575"));
const g = (bg, eye) => { const h = v => "#" + v.toString(16).padStart(2, "0").repeat(3); return [h(bg), h(eye), h(0), h(0), h(0), h(0)]; };
check("dimEyes: under 60 apart, darker or lighter", T.dimEyes(g(0, 59)) && !T.dimEyes(g(0, 60)) && T.dimEyes(g(200, 141)) && !T.dimEyes(g(200, 140)));
const own = T.make(g(0, 255));
check("coloured words, built in: as they are", T.word("#101010", "#101010", T.builtin.appy) === "#101010");
let threw = false; try { T.word("#101010", "#101010"); } catch { threw = true; }
check("  the theme forgotten: throws", threw);
check("  own: 70 apart stays, 69 is white on dark, black on light", T.word("#464646", "#000000", own) === "#464646" && T.word("#454545", "#000000", own) === "#FFFFFF" && T.word("#C8C8C8", "#C8C8C8", own) === "#000000");
const file = fs.readFileSync(path.join(here, "theme.js"), "utf8");
check("goes into the page", !/<\/script|<!--/i.test(file));

fs.rmSync(tmp, { recursive: true, force: true });
console.log(bad ? bad + " FAILED" : "ALL OK"); process.exit(bad ? 1 : 0);
