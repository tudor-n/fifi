// mapdef.js against the reference bytes of the contract and its limits, and against her mapdef.c:  node web/mapdef_test.mjs
// The random maps come from a printed seed; SEED=123 node web/mapdef_test.mjs runs those of seed 123.
import "./mapdef.js";
import fs from "node:fs"; import os from "node:os"; import path from "node:path"; import { spawnSync } from "node:child_process"; import { fileURLToPath } from "node:url";
const M = globalThis.MapDef;
let bad = 0; const check = (w, ok, ...i) => { bad += !ok; console.log(ok ? "ok  " : "FAIL", w, ...(ok ? [] : i)); };
const same = (a, b) => JSON.stringify(a) === JSON.stringify(b);
const hex = b => Buffer.from(b).toString("hex"), ab = h => Uint8Array.from(Buffer.from(h, "hex")).buffer;
const throws = f => { try { f(); return false; } catch { return true; } };

const REF = "4401ff000000064465736b20310201d4fe44fd2c01bc0202e8fe9cff7eff5e010103032c0170fec800dafd000044fd010037ff45027cfc00";
const ERASE = "02000000000028000000";
const ex = () => ({ i: 255, learn: 0, rev: 0, name: "Desk 1", rects: [{ k: 1, x0: -300, y0: -700, x1: 300, y1: 700 }, { k: 2, x0: -280, y0: -100, x1: -130, y1: 350 }],
  lines: [{ k: 3, p: [[300, -400], [200, -550], [0, -700]] }], starts: { A: [-201, 581, -900] }, dock: null });

check("the reference example packs to its 56 bytes", hex(M.pack(ex())) === REF && M.pack(ex()) instanceof Uint8Array, hex(M.pack(ex())));
check("  and unpacks to its values", same(M.unpack(ab(REF)), ex()), M.unpack(ab(REF)));
check("  no id = new", hex(M.pack({ ...ex(), i: undefined })) === REF);
check("  with erase points", hex(M.pack(ex(), [[0, 0], [40, 0]])) === REF + ERASE, hex(M.pack(ex(), [[0, 0], [40, 0]])));
check("  an empty erase list is a part too", hex(M.pack(ex(), [])) === REF + "0000" && same(M.unpack(ab(REF + "0000")), { ...ex(), erase: [] }), hex(M.pack(ex(), [])));
check("  which come back", same(M.unpack(ab(REF + ERASE)), { ...ex(), erase: [[0, 0], [40, 0]] }), M.unpack(ab(REF + ERASE)));
check("  from a Node buffer too", same(M.unpack(Buffer.from(REF, "hex")), ex()));
const cut = []; for (let n = 0; n < REF.length / 2; n++) if (!throws(() => M.unpack(ab(REF.slice(0, 2 * n))))) cut.push(n);
check("every shorter length throws", cut.length === 0, cut);
const cut2 = []; for (let n = 57; n < 66; n++) if (!throws(() => M.unpack(ab((REF + ERASE).slice(0, 2 * n))))) cut2.push(n);
check("  in the erase part too", cut2.length === 0, cut2);
check("one byte too many", throws(() => M.unpack(ab(REF + "00"))) && throws(() => M.unpack(ab(REF + ERASE + "00"))));

// ---- the limits ----
check("the contract's numbers", same(M.limits, { maps: 10, starts: 6, rects: 40, lines: 24, linePts: 60, points: 600, erase: 500, name: 16, nameBytes: 48, coord: 3000, bytes: 3200, air: 5300, saved: 12, savedPts: 255 }), M.limits);
const good = m => !throws(() => M.unpack(M.pack(m).buffer)), refused = (w, m) => check("refused: " + w, throws(() => M.unpack(M.pack(m).buffer)));
const R = { k: 1, x0: 0, y0: 0, x1: 100, y1: 100 }, L = n => ({ k: 2, p: Array.from({ length: n }, (_, i) => [i, i]) });
refused("x0 = x1", { ...ex(), rects: [{ ...R, x1: 0 }] }); refused("y0 > y1", { ...ex(), rects: [{ ...R, y0: 200 }] });
refused("a coordinate of 3001", { ...ex(), rects: [{ ...R, x1: 3001 }] }); refused("  in a line", { ...ex(), lines: [{ k: 2, p: [[0, 0], [0, -3001]] }] });
refused("a kind of rectangle that isn't", { ...ex(), rects: [{ ...R, k: 3 }] }); refused("a kind of line that isn't", { ...ex(), lines: [{ ...L(2), k: 1 }] });
refused("heading 1801", { ...ex(), starts: { A: [0, 0, 1801] } });
refused("a line of 1 point", { ...ex(), lines: [L(1)] }); refused("a line of 61", { ...ex(), lines: [L(61)] });
refused("41 rectangles", { ...ex(), rects: Array(41).fill(R) }); refused("25 lines", { ...ex(), lines: Array(25).fill(L(2)) });
refused("601 points", { ...ex(), lines: [...Array(10).fill(L(60)), L(2)] });
refused("an empty name", { ...ex(), name: "" }); refused("17 characters", { ...ex(), name: "a".repeat(17) });
for (const c of ['"', "\\", "\n"]) refused("a name with " + JSON.stringify(c), { ...ex(), name: "a" + c });
refused("52 bytes of name in 13 characters", { ...ex(), name: "😀".repeat(13) });
refused("id 10", { ...ex(), i: 10 });
check("broken UTF-8", throws(() => M.unpack(ab(REF.replace("4465736b2031", "4465736bc331")))));
check("version 2", throws(() => M.unpack(ab("4402" + REF.slice(4)))));
check("a start letter twice", throws(() => M.unpack(ab(REF.replace("010037ff45027cfc00", "020037ff45027cfc0037ff45027cfc00")))));
check("a start letter 6", throws(() => M.unpack(ab(REF.replace("010037ff", "010637ff")))));
check("501 erase points", throws(() => M.unpack(M.pack(ex(), Array(501).fill([0, 0])).buffer)));
const big = { i: 3, learn: 1, rev: 65535, name: "€".repeat(16), rects: Array(40).fill({ k: 2, x0: -3000, y0: -3000, x1: 3000, y1: 3000 }),
  lines: [...Array(9).fill(L(60)), ...Array(15).fill(L(4))], starts: Object.fromEntries([..."ABCDEF"].map(c => [c, [3000, -3000, -1800]])), dock: [1, 2, 3] };
check("the largest one: at most 3200 bytes, and equal again", good(big) && M.pack(big).length <= 3200 && same(M.unpack(M.pack(big).buffer), big), M.pack(big).length);
check("  with 500 erase points it fits on the air", M.pack(big, Array(500).fill([1, 1])).length <= 5300, M.pack(big, Array(500).fill([1, 1])).length);

// ---- does she fit, how to set her down (sh = front, back, side from her middle) ----
const sh = [80, 59, 59], A = [-201, 581, -900];
check("fits: start A of the example", M.fits(ex(), A, sh));
check("  60 mm further left still", M.fits(ex(), [A[0], A[1] + 60, A[2]], sh));
check("  61 mm further left: no", !M.fits(ex(), [A[0], A[1] + 61, A[2]], sh));
check("  on the obstacle: no", !M.fits(ex(), [-200, 100, 0], sh));
check("  no desk: yes", M.fits({ ...ex(), rects: [] }, [2000, 2000, 450], sh));
check("  no desk, on an obstacle: no", !M.fits({ ...ex(), rects: [ex().rects[1]] }, [-200, 100, 0], sh));
check("  turned 45 degrees over the edge: no", M.fits(ex(), [200, 0, 0], sh) && !M.fits(ex(), [220, 0, 450], sh));
const open = { ...ex(), rects: [], starts: {} }, D = (x0, y0, x1, y1) => ({ k: 1, x0, y0, x1, y1 });
check("  a 40 x 40 obstacle right under her middle: no", !M.fits({ ...open, rects: [{ k: 2, x0: -20, y0: -20, x1: 20, y1: 20 }] }, [0, 0, 0], sh));
const ring = hole => ({ ...open, rects: [D(-300, -300, -hole, 300), D(hole, -300, 300, 300), D(-hole, -300, hole, -hole), D(-hole, hole, hole, 300)] });   // a square hole in the middle
check("  a 5 cm hole between desks under her: no", !M.fits(ring(25), [0, 0, 0], sh));
check("  the same desks closed up: yes", M.fits(ring(0.5), [0, 0, 0], sh));
const say = M.setDown(ex(), "A", sh);
check("set down: the example", say === "A: 6 cm from the left edge, 4 cm from the front, facing right", say);
const up = M.setDown({ ...ex(), starts: { B: [200, -600, 0] } }, "B", sh);
check("  facing up, back right corner", up === "B: 4 cm from the right edge, 2 cm from the back, facing away from you", up);
const face = h => M.setDown({ ...ex(), starts: { A: [0, 0, h] } }, "A", sh).split(", ").pop();
check("  the other ways", same([900, 1800, -1800, 150].map(face), ["facing left", "facing towards you", "facing towards you", "turned the way its arrow points"]), [900, 1800, -1800, 150].map(face));
const two = M.setDown({ ...ex(), rects: [{ k: 1, x0: 500, y0: 500, x1: 900, y1: 900 }, ex().rects[0], { k: 1, x0: -2000, y0: -2000, x1: 2000, y1: 2000 }] }, "A", sh);
check("  on a small desk inside a big one: the big one's edges", two === "A: 136 cm from the left edge, 174 cm from the front, facing right", two);
const on = (rects, at, w = "A") => M.setDown({ ...open, rects, starts: { [w]: at } }, w, sh), ARROW = "Put her on A, facing the way its arrow points", away = "facing away from you";
const down = (w, got, want) => check("  " + w, got === want, got);
{ const L = [D(-300, -700, 300, 0), D(-300, -20, 900, 700)], back = [L[1], L[0]];                    // 140 cm wide, 60 deep, the left half 120
  for (const q of [L, back]) down("an L, in its right half" + (q === L ? "" : ", drawn the other way round"), on(q, [0, -90, 0]), `A: 55 cm from the right edge, 22 cm from the back, ${away}`);
  down("  in its left half, 2 cm from where the right one begins", on(L, [-200, 60, 900], "B"), "B: 56 cm from the left edge, 4 cm from the front, facing left");
  down("  in the part that sticks out", on(L, [700, 100, 0]), `A: 6 cm from the right edge, 12 cm from the back, ${away}`);
  const M2 = [D(-900, -700, 300, 0), D(-300, -20, 300, 700)];                                           // it sticks out to the front, on the right
  down("an L the other way, in its left half", on(M2, [0, 90, 0]), `A: 55 cm from the left edge, 22 cm from the back, ${away}`);
  down("  across the corner, near the back", on(M2, [200, 0, 1800]), "A: 64 cm from the left edge, 4 cm from the back, facing towards you");
  down("  across the corner, near the step", on(M2, [-200, 0, 0]), ARROW); }
{ const side = (a, b) => [D(-300, -700, 300, a), D(-300, b, 300, 700)], long = [D(-300, -700, 300, 700)];
  for (const [w, q] of [["touching", side(0, 0)], ["overlapping by 5 cm", side(25, -25)]])
    down(`two desks side by side, ${w}: as one long one`, JSON.stringify([[0, -90, 0], [0, 0, 900], [-200, 40, 1800], [100, 500, -900], [100, -300, 150]].map(p => on(q, p))), JSON.stringify([[0, -90, 0], [0, 0, 900], [-200, 40, 1800], [100, 500, -900], [100, -300, 150]].map(p => on(long, p))));
  down("  5 cm apart, at the gap", on(side(-25, 25), [0, -90, 0]), ARROW);
  down("  5 cm apart, at the other end", on(side(-25, 25), [0, -600, 0]), `A: 4 cm from the right edge, 22 cm from the back, ${away}`); }
{ const step = [D(-300, -700, 300, 0), D(-300, 0, 500, 700)];
  down("a step behind her, within her width", on(step, [100, 0, 0]), ARROW);
  down("  turned left: the step is at her side", on(step, [200, 0, 900]), ARROW);
  down("  turned round", on(step, [200, 0, 1800]), ARROW);
  down("  beside her, not behind her", on(step, [200, 59, 0]), `A: 58 cm from the left edge, 22 cm from the back, ${away}`);
  down("  1 mm of her behind the step", on(step, [200, 58, 0]), ARROW);
  down("  the front is nearer, and straight", on(step, [-200, 0, 0]), `A: 64 cm from the left edge, 4 cm from the front, ${away}`);
  down("a notch in the edge, narrower than she is", on([D(-300, -700, 300, 700), D(300, -700, 400, -20), D(300, 20, 400, 700)], [200, 0, 0]), ARROW); }
{ // turned by 90 and 180 degrees: the whole desk with her on it, turned, gives the same distances under other names
  const L = [D(-300, -700, 300, 0), D(-300, -20, 900, 700)], turn = r => ({ k: 1, x0: -r.y1, y0: r.x0, x1: -r.y0, y1: r.x1 });
  let q = L, [x, y] = [0, -90]; const said = [];
  for (const h of [0, 900, 1800, -900]) { said.push(on(q, [x, y, h])); q = q.map(turn); [x, y] = [-y, x]; }
  down("the L and she turned together", said.join("; "), ["55 cm from the right edge, 22 cm from the back, facing away from you", "22 cm from the left edge, 55 cm from the back, facing left",
    "55 cm from the left edge, 22 cm from the front, facing towards you", "22 cm from the right edge, 55 cm from the front, facing right"].map(t => "A: " + t).join("; ")); }
const none = M.setDown({ ...ex(), rects: [] }, "A", sh);
check("  no desk", none === "Put her on A, facing the way its arrow points", none);

check("box: round the desks", same(M.box(ex()), [-300, -700, 300, 700]));
check("  two of them", same(M.box({ ...ex(), rects: [ex().rects[0], { k: 1, x0: 0, y0: 0, x1: 900, y1: 800 }] }), [-300, -700, 900, 800]));
check("  without one: round everything", same(M.box({ ...ex(), rects: [ex().rects[1]] }), [-280, -700, 300, 581]), M.box({ ...ex(), rects: [ex().rects[1]] }));
check("  nothing: none", M.box({ ...ex(), rects: [], lines: [], starts: {} }) === null);

// ---- saved lines ----
const rl = M.packLine(255, "Route 1", [[100, 0], [200, -50]]);
check("a line to save", hex(rl) === "5201ff07526f75746520310264000000c800ceff", hex(rl));
check("  no slot = new", hex(M.packLine(undefined, "Route 1", [[100, 0], [200, -50]])) === hex(rl));
const LL = "4c01" + "02" + "0007526f75746520310264000000c800ceff" + "0b02c3a901ffffff7f";
const lines = [{ slot: 0, name: "Route 1", points: [[100, 0], [200, -50]] }, { slot: 11, name: "é", points: [[-1, 32767]] }];
check("her lines", same(M.unpackLines(ab(LL)), lines), M.unpackLines(ab(LL)));
check("  none", same(M.unpackLines(ab("4c0100")), []));
const cut3 = []; for (let n = 0; n < LL.length / 2; n++) if (!throws(() => M.unpackLines(ab(LL.slice(0, 2 * n))))) cut3.push(n);
check("  damaged: throws", cut3.length === 0 && throws(() => M.unpackLines(ab(LL + "00"))) && throws(() => M.unpackLines(ab("4c02" + LL.slice(4)))), cut3);

// ---- the two languages agree: random maps go to her mapdef.c (sim/mapdef_again.c) and back ----
{
  const seed = Number(process.env.SEED || 20261231) >>> 0;
  console.log("     seed " + seed);
  let a = seed;                                                                  // mulberry32
  const rnd = () => { a = a + 0x6D2B79F5 | 0; let t = Math.imul(a ^ a >>> 15, 1 | a); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; };
  const int = (lo, hi) => lo + Math.floor(rnd() * (hi - lo + 1)), pick = q => q[int(0, q.length - 1)], some = (n, f) => Array.from({ length: n }, f);
  const co = () => rnd() < .08 ? pick([-3000, 3000]) : int(-3000, 3000), heading = () => rnd() < .5 ? pick([0, 900, -900, 1800, -1800]) : int(-1800, 1800);
  const name = n => {
    if (n % 10 === 1) return "€".repeat(16);                                     // 16 letters of 3 bytes
    if (n % 10 === 2) return "😀".repeat(12);                                     // 48 bytes of 4
    let q = some(int(1, 16), () => pick([..."abzAZ09 '-_./!?éüß€ő漢字", "😀", "\x7f"]));
    while (Buffer.byteLength(q.join("")) > 48) q.pop();
    return q.join("");
  };
  const rect = k => {                                                            // mostly desk sized, now and then the whole floor
    const w = rnd() < .1 ? int(1, 6000) : int(1, k === 1 ? 1600 : 500), h = rnd() < .1 ? int(1, 6000) : int(1, k === 1 ? 1600 : 500);
    const x0 = int(-3000, 3000 - w), y0 = int(-3000, 3000 - h);
    return { k, x0, y0, x1: x0 + w, y1: y0 + h };
  };
  const map = n => {
    const most = n % 25 === 0;                                                   // 40 rectangles, 24 lines, 600 points
    const desks = n % 7 === 0 ? 0 : most ? 30 : int(1, 3), things = most ? 40 - desks : int(0, 3);
    const lens = most ? (n % 50 ? [...Array(8).fill(60), ...Array(14).fill(2), 46, 46] : Array(24).fill(25)) : some(int(0, 4), () => int(2, 8));
    return { i: n % 11 === 0 ? 255 : int(0, 9), learn: int(0, 1), rev: n % 13 === 0 ? 65535 : int(0, 65535), name: name(n),
      rects: [...some(desks, () => rect(1)), ...some(things, () => rect(2))], lines: lens.map(l => ({ k: pick([2, 3]), p: some(l, () => [co(), co()]) })),
      starts: Object.fromEntries([..."ABCDEF"].filter(() => most || rnd() < .3).map(c => [c, [co(), co(), heading()]])), dock: n % 3 ? null : [co(), co(), heading()] };
  };
  // where to stand her: mostly right at a border, so that yes and no both happen, often to the mm
  const spot = m => {
    const h = heading(), desks = m.rects.filter(r => r.k === 1);
    if (desks.length && rnd() < .4) { const d = pick(desks), inside = (lo, hi) => hi - lo > 200 ? int(lo + 100, hi - 100) : lo + hi >> 1; return [inside(d.x0, d.x1), inside(d.y0, d.y1), h]; }
    const q = m.rects.length && rnd() < .9 ? pick(m.rects) : null;
    if (!q) return [int(-3000, 3000), int(-3000, 3000), h];
    const off = () => pick([-81, -80, -79, -60, -59, -58, 0, 58, 59, 60, 79, 80, 81, int(-150, 150)]), cap = v => Math.max(-3000, Math.min(3000, v));
    const along = (lo, hi) => rnd() < .5 ? pick([lo, hi]) + off() : int(lo, hi);
    return [cap(along(q.x0, q.x1)), cap(along(q.y0, q.y1)), h];
  };
  const maps = some(300, (_, n) => map(n)), spots = maps.map(spot);
  const erase = maps.map((m, n) => n % 2 ? undefined : some(n % 50 === 0 ? 500 : int(0, 20), () => [int(-3200, 3200), int(-3200, 3200)]));
  const sent = maps.map((m, n) => Buffer.from(M.pack(m, erase[n])));
  const one = maps[1], refusedByBoth = [["an empty name", { ...one, name: "" }], ["17 letters", { ...one, name: "a".repeat(17) }], ["13 of 4 bytes", { ...one, name: "😀".repeat(13) }],
    ["41 rectangles", { ...one, rects: Array(41).fill(rect(1)) }], ["601 points", { ...one, lines: [...Array(10).fill({ k: 2, p: some(60, () => [0, 0]) }), { k: 2, p: [[0, 0], [1, 1]] }] }],
    ["a quote in the name", { ...one, name: 'a"' }], ["x0 = x1", { ...one, rects: [{ k: 1, x0: 5, y0: 0, x1: 5, y1: 1 }] }], ["id 10", { ...one, i: 10 }]];

  const web = path.dirname(fileURLToPath(import.meta.url)), build = fs.mkdtempSync(path.join(os.tmpdir(), "fifi-again-"));
  const made = spawnSync("sh", [path.join(web, "../sim/again.sh"), build], { encoding: "utf8" });
  check("her side builds", made.status === 0 && !made.stderr, made.stderr);
  const u16 = v => Buffer.from([v & 255, v >> 8]), i16 = q => { const b = Buffer.alloc(2 * q.length); q.forEach((v, i) => b.writeInt16LE(v, 2 * i)); return b; };
  const ask = (d, at) => [u16(d.length), d, u16(at.length / 3), i16(at)];
  const her = spawnSync(path.join(build, "mapdef_again"), { input: Buffer.concat([...sent.flatMap((d, n) => ask(d, spots[n])),
    ...refusedByBoth.flatMap(([, m]) => ask(Buffer.from(M.pack(m)), []))]), maxBuffer: 1 << 24 });
  check("  and runs", her.status === 0, her.status, String(her.stderr));
  fs.rmSync(build, { recursive: true, force: true });
  const out = her.stdout; let p = 0;
  const answer = n => { const len = out.readUInt16LE(p); p += 2; const d = out.subarray(p, p += len), fits = len ? [...out.subarray(p, p += n)] : []; return { d, fits }; };
  const differ = [], fitsDiffer = []; let yes = 0;
  sent.forEach((d, n) => {
    const r = answer(1), mine = M.fits(maps[n], spots[n], sh);
    if (!r.d.equals(d)) differ.push(n);
    else if (r.fits[0] !== +mine) fitsDiffer.push([n, spots[n], mine]);
    yes += mine;
  });
  check("300 random maps: she reads each and writes the same bytes", differ.length === 0, "seed", seed, differ);
  check("  and the phone reads them back as they were", maps.every((m, n) => same(M.unpack(sent[n]), erase[n] ? { ...m, erase: erase[n] } : m)), "seed", seed);
  check("  among them the edges", maps.some(m => !m.rects.some(r => r.k === 1)) && maps.some(m => m.rects.length === 40 && m.lines.length === 24 && m.lines.reduce((s, l) => s + l.p.length, 0) === 600) &&
    maps.some(m => Buffer.byteLength(m.name) === 48 && [...m.name].length === 16) && maps.some(m => m.dock) && maps.some(m => !m.dock) && erase.some(e => e?.length === 500) && erase.some(e => e?.length === 0) && erase.includes(undefined));
  check("300 random start points: MapDef.fits = mapdef_fits", fitsDiffer.length === 0, "seed", seed, fitsDiffer.slice(0, 5));
  check(`  both answers happen (${yes} fit, ${300 - yes} don't)`, yes >= 60 && yes <= 240);
  // the words against walking out from her shell, 1 mm at a time, on every mm of its width
  const wrong = []; let told = 0, arrow = 0;
  for (let n = 0; n < 400; n++) {
    const one = () => { const x0 = 10 * int(-40, 20), y0 = 10 * int(-40, 20); return D(x0, y0, x0 + 10 * int(20, 50), y0 + 10 * int(20, 50)); }, desks = some(int(1, 4), one), d = pick(desks);
    const at = [int(d.x0, d.x1), int(d.y0, d.y1), pick([0, 900, -900, 1800])], t = on(desks, at); if (!M.fits({ ...open, rects: desks }, at, sh)) { n--; continue; }
    const [f, b, l, r] = { 0: [59, 80, 59, 59], 900: [59, 59, 80, 59], "-900": [59, 59, 59, 80], 1800: [80, 59, 59, 59] }[at[2]], desk = (x, y) => desks.some(q => x > q.x0 && x < q.x1 && y > q.y0 && y < q.y1);
    const walk = (from, dir, lo, hi, is) => {                                    // is(out, across). -> [mm to the first end, the same everywhere and nothing behind it]
      const ends = [], more = []; for (let a = lo + .5; a < hi; a++) { let v = 0; while (is(from + dir * (v + .5), a)) v++; ends.push(v); for (let w = v + .5; w < 1000; w += 5) if (is(from + dir * w, a)) more.push(w); }
      return [Math.min(...ends), Math.max(...ends) === Math.min(...ends) && !more.length]; };
    const xy = (o, a) => desk(a, o), yx = (o, a) => desk(o, a), [x, y] = at, L = walk(y + l, 1, x - f, x + b, xy), R = walk(y - r, -1, x - f, x + b, xy), F = walk(x - f, -1, y - r, y + l, yx), B = walk(x + b, 1, y - r, y + l, yx);
    if (L[0] === R[0] || F[0] === B[0]) { n--; continue; }                        // in the very middle either one is right
    const [s1, w1] = L[0] <= R[0] ? [L, "left edge"] : [R, "right edge"], [s2, w2] = F[0] <= B[0] ? [F, "front"] : [B, "back"], [, c1, e1, c2, e2] = t.match(/^A: (\d+) cm from the (.*?), (\d+) cm from the (.*?), facing/) ?? [];
    const good = s1[1] && s2[1] ? e1 === w1 && e2 === w2 && Math.abs(10 * c1 - s1[0]) <= 5 && Math.abs(10 * c2 - s2[0]) <= 5 : t === ARROW;      // 5 mm: either way
    if (!good) wrong.push([desks, at, t, [s1, w1, s2, w2]]); s1[1] && s2[1] ? told++ : arrow++;
  }
  check(`400 random groups of desks: the distances are right (${told}), or it's only the arrow (${arrow})`, !wrong.length && told > 100 && arrow > 40, "seed", seed, wrong.length, JSON.stringify(wrong[0]));
  const took = refusedByBoth.filter(([, m]) => { const r = answer(0); return r.d.length || !throws(() => M.unpack(M.pack(m).buffer)); }).map(q => q[0]);
  check("what's over a limit: both refuse it", took.length === 0 && p === out.length, took);
}

// ---- pack.sh, on a copy: a script that would break out of its element must not get onto her display ----
const web = path.dirname(fileURLToPath(import.meta.url)), copy = fs.mkdtempSync(path.join(os.tmpdir(), "fifi-pack-"));
const fresh = () => { for (const f of ["pack.sh", "page.html", "theme.js", "mapdef.js", "editor.js", "themes.js", "load.js"]) fs.copyFileSync(path.join(web, f), path.join(copy, f)); };
const run = () => spawnSync("sh", [path.join(copy, "pack.sh")], { encoding: "utf8" }), gz = path.join(copy, "page.html.gz");
fresh(); const fine = run();
check("pack.sh: the files as they are", fine.status === 0 && fs.existsSync(gz), fine.status, fine.stderr);
for (const [file, line] of [["editor.js", 'const c = "</script>";'], ["theme.js", "// </script>"], ["mapdef.js", "// </SCRIPT "], ["editor.js", 'const d = "<!--";'], ["load.js", "// </script>"]]) {
  fresh(); fs.appendFileSync(path.join(copy, file), line + "\n"); fs.writeFileSync(gz, "the old one");
  const r = run();
  check(`  ${line} in ${file}: stops and says so`, r.status === 1 && r.stderr.includes(file), r.status, r.stderr);
  check("    the old page.html.gz stays", fs.readFileSync(gz, "utf8") === "the old one");
  fs.rmSync(gz); check("    and without one, none is made", run().status === 1 && !fs.existsSync(gz));
}
fs.rmSync(copy, { recursive: true, force: true });
console.log(bad ? bad + " FAILED" : "ALL OK"); process.exit(bad ? 1 : 0);
