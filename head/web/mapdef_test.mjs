// mapdef.js against the reference bytes of the contract and its limits:  node web/mapdef_test.mjs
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
check("  the first desk that holds the point", two === say, two);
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

// ---- pack.sh, on a copy: a script that would break out of its element must not get onto her display ----
const web = path.dirname(fileURLToPath(import.meta.url)), copy = fs.mkdtempSync(path.join(os.tmpdir(), "fifi-pack-"));
const fresh = () => { for (const f of ["pack.sh", "page.html", "mapdef.js", "editor.js"]) fs.copyFileSync(path.join(web, f), path.join(copy, f)); };
const run = () => spawnSync("sh", [path.join(copy, "pack.sh")], { encoding: "utf8" }), gz = path.join(copy, "page.html.gz");
fresh(); const fine = run();
check("pack.sh: the files as they are", fine.status === 0 && fs.existsSync(gz), fine.status, fine.stderr);
for (const [file, line] of [["editor.js", 'const c = "</script>";'], ["mapdef.js", "// </SCRIPT "], ["editor.js", 'const d = "<!--";']]) {
  fresh(); fs.appendFileSync(path.join(copy, file), line + "\n"); fs.writeFileSync(gz, "the old one");
  const r = run();
  check(`  ${line} in ${file}: stops and says so`, r.status === 1 && r.stderr.includes(file), r.status, r.stderr);
  check("    the old page.html.gz stays", fs.readFileSync(gz, "utf8") === "the old one");
  fs.rmSync(gz); check("    and without one, none is made", run().status === 1 && !fs.existsSync(gz));
}
fs.rmSync(copy, { recursive: true, force: true });
console.log(bad ? bad + " FAILED" : "ALL OK"); process.exit(bad ? 1 : 0);
