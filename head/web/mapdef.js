// A map as the phone has it, and its bytes: "D" one map (head/main/mapdef.c), "L" her saved lines, "R" one to save.
// Classic script for the page and the editor; the Node tests import it too. Sets globalThis.MapDef.
// map = {i, learn, rev, name, rects:[{k,x0,y0,x1,y1}], lines:[{k,p:[[x,y],..]}], starts:{A:[x,y,h],..}, dock:null|[x,y,h]}
// Her map's frame: mm, x = up on the drawing, y = left, h in 0.1 degrees, + = left, 0 = up. i = 255: a new map.
// kind k: rectangles 1 desk, 2 obstacle; lines 2 obstacle, 3 edge.
(() => {
  "use strict";
  const limits = { maps: 10, starts: 6, rects: 40, lines: 24, linePts: 60, points: 600, erase: 500, name: 16, nameBytes: 48, coord: 3000, bytes: 3200, air: 5300, saved: 12, savedPts: 255 };
  const LETTERS = "ABCDEF";
  const utf8 = s => new TextEncoder().encode(s);
  const sure = ok => { if (!ok) throw new Error("damaged map data"); };
  // little endian, one value after the other
  function writer() {
    const b = [];
    const u8 = v => b.push(v & 255), i16 = v => { v = Math.round(v); u8(v); u8(v >> 8); };
    const name = s => { const n = utf8(s); u8(n.length); b.push(...n); };
    return { u8, i16, name, done: () => Uint8Array.from(b) };
  }
  function reader(data) {
    const b = ArrayBuffer.isView(data) ? new Uint8Array(data.buffer, data.byteOffset, data.byteLength) : new Uint8Array(data);
    let at = 0;
    const u8 = () => { sure(at < b.length); return b[at++]; };
    const u16 = () => u8() | u8() << 8, i16 = () => u16() << 16 >> 16;
    const name = () => {
      const n = u8(); sure(n >= 1 && n <= limits.nameBytes && at + n <= b.length);
      const s = new TextDecoder("utf-8", { fatal: true, ignoreBOM: true }).decode(b.subarray(at, at += n));
      sure([...s].length <= limits.name && !/[\x00-\x1f"\\]/.test(s));
      return s;
    };
    return { u8, u16, i16, name, more: () => at < b.length };
  }
  const list = (n, f) => Array.from({ length: n }, f);

  function pack(map, erase) {          // erase: only from the phone to her, there always, also when empty
    const w = writer();
    w.u8(68); w.u8(1); w.u8(map.i ?? 255); w.u8(map.learn ? 1 : 0); w.i16(map.rev || 0); w.name(map.name);
    w.u8(map.rects.length); for (const r of map.rects) { w.u8(r.k); for (const v of [r.x0, r.y0, r.x1, r.y1]) w.i16(v); }
    w.u8(map.lines.length); for (const l of map.lines) { w.u8(l.k); w.u8(l.p.length); for (const [x, y] of l.p) { w.i16(x); w.i16(y); } }
    const starts = [...LETTERS].filter(c => map.starts[c]);
    w.u8(starts.length); for (const c of starts) { w.u8(LETTERS.indexOf(c)); for (const v of map.starts[c]) w.i16(v); }
    w.u8(map.dock ? 1 : 0); if (map.dock) for (const v of map.dock) w.i16(v);
    if (erase) { w.i16(erase.length); for (const [x, y] of erase) { w.i16(x); w.i16(y); } }
    return w.done();
  }

  // what came with erase points has them in map.erase
  function unpack(data) {
    const r = reader(data);
    const coord = () => { const v = r.i16(); sure(Math.abs(v) <= limits.coord); return v; };
    const spot = () => { const s = [coord(), coord(), r.i16()]; sure(Math.abs(s[2]) <= 1800); return s; };
    sure(r.u8() === 68); sure(r.u8() === 1);
    const i = r.u8(); sure(i < limits.maps || i === 255);
    const learn = r.u8(); sure(learn < 2);
    const map = { i, learn, rev: r.u16(), name: r.name(), rects: [], lines: [], starts: {}, dock: null };
    const nr = r.u8(); sure(nr <= limits.rects);
    map.rects = list(nr, () => {
      const q = { k: r.u8(), x0: coord(), y0: coord(), x1: coord(), y1: coord() };
      sure((q.k === 1 || q.k === 2) && q.x0 < q.x1 && q.y0 < q.y1);
      return q;
    });
    const nl = r.u8(); sure(nl <= limits.lines);
    let points = 0;
    map.lines = list(nl, () => {
      const k = r.u8(), n = r.u8(); points += n;
      sure((k === 2 || k === 3) && n >= 2 && n <= limits.linePts && points <= limits.points);
      return { k, p: list(n, () => [coord(), coord()]) };
    });
    for (let n = r.u8(); n > 0; n--) { const c = LETTERS[r.u8()]; sure(c && !map.starts[c]); map.starts[c] = spot(); }
    const dock = r.u8(); sure(dock < 2); if (dock) map.dock = spot();
    if (r.more()) { const n = r.u16(); sure(n <= limits.erase); map.erase = list(n, () => [r.i16(), r.i16()]); sure(!r.more()); }
    return map;
  }

  // ---- does she fit there: the same rule as mapdef_fits. sh = [front, back, side] of her shell from her middle ----
  function turn([x, y, h]) {
    const a = h * Math.PI / 1800, c = Math.cos(a), s = Math.sin(a);
    return (f, l) => [x + f * c - l * s, y + f * s + l * c];
  }
  const holds = (r, x, y) => x >= r.x0 - .01 && x <= r.x1 + .01 && y >= r.y0 - .01 && y <= r.y1 + .01;   // .01: turning her isn't exact
  function fits(map, at, [front, back, side]) {
    const to = turn(at), desks = map.rects.filter(r => r.k === 1), things = map.rects.filter(r => r.k === 2);
    const ok = (f, l) => { const [x, y] = to(f, l); return (!desks.length || desks.some(r => holds(r, x, y))) && !things.some(r => holds(r, x, y)); };
    const steps = (a, b) => [...list(Math.ceil((b - a) / 10), (_, i) => a + 10 * i), b];
    return steps(-back, front).every(f => steps(-side, side).every(l => ok(f, l)));      // all of her shell, 10 mm apart
  }

  // From one side of her shell outwards to where the desks end, joined ones as one: [mm, is that one straight edge over her
  // whole width]. No = a step or a notch in it, or another desk behind a gap. desks = [from, to, across from, across to]
  function reach(desks, from, a, b) {
    const cuts = [a, ...desks.flatMap(d => [d[2], d[3]]).filter(v => v > a && v < b), b].sort((p, q) => p - q), ends = []; let gap = false;
    cuts.slice(1).forEach((c, i) => {
      if (c - cuts[i] < .02) return;                                          // turning her isn't exact
      const mid = (c + cuts[i]) / 2, lane = desks.filter(d => d[2] < mid && d[3] > mid); let end = from;
      if (!lane.length) return;                                               // she'd hang over there: that's for fits()
      for (let d; (d = lane.find(d => d[0] <= end + .01 && d[1] > end + .01));) end = d[1];
      ends.push(end); gap ||= lane.some(d => d[0] > end + .01);
    });
    return [Math.min(...ends) - from, !gap && Math.max(...ends) - Math.min(...ends) < .01];
  }
  // how to put her on a start point, in cm from the nearer edges of the desk she's on
  function setDown(map, letter, [front, back, side]) {
    const at = map.starts[letter], desks = map.rects.filter(r => r.k === 1), arrow = `Put her on ${letter}, facing the way its arrow points`;
    if (!desks.some(r => holds(r, at[0], at[1]))) return arrow;
    const to = turn(at), q = [to(front, side), to(front, -side), to(-back, side), to(-back, -side)], xs = q.map(p => p[0]), ys = q.map(p => p[1]);
    const x0 = Math.min(...xs), x1 = Math.max(...xs), y0 = Math.min(...ys), y1 = Math.max(...ys);
    const near = (a, an, b, bn) => { const [[mm, straight], n] = a[0] <= b[0] ? [a, an] : [b, bn]; return straight && `${Math.round(mm / 10)} cm from ${n}`; };
    const across = near(reach(desks.map(r => [r.y0, r.y1, r.x0, r.x1]), y1, x0, x1), "the left edge", reach(desks.map(r => [-r.y1, -r.y0, r.x0, r.x1]), -y0, x0, x1), "the right edge");
    const along = near(reach(desks.map(r => [-r.x1, -r.x0, r.y0, r.y1]), -x0, y0, y1), "the front", reach(desks.map(r => [r.x0, r.x1, r.y0, r.y1]), x1, y0, y1), "the back");
    if (!across || !along) return arrow;
    const facing = { 0: "facing away from you", 900: "facing left", "-900": "facing right", 1800: "facing towards you", "-1800": "facing towards you" }[at[2]] || "turned the way its arrow points";
    return `${letter}: ${across}, ${along}, ${facing}`;
  }

  // [x0, y0, x1, y1] round the desks; without one round everything; null when there's nothing
  function box(map) {
    let p = map.rects.filter(r => r.k === 1).flatMap(r => [[r.x0, r.y0], [r.x1, r.y1]]);
    if (!p.length) p = [...map.rects.flatMap(r => [[r.x0, r.y0], [r.x1, r.y1]]), ...map.lines.flatMap(l => l.p), ...Object.values(map.starts), ...(map.dock ? [map.dock] : [])];
    if (!p.length) return null;
    const xs = p.map(q => q[0]), ys = p.map(q => q[1]);
    return [Math.min(...xs), Math.min(...ys), Math.max(...xs), Math.max(...ys)];
  }

  // her dock from above (cad/dock.scad), open where she comes out: the path only, in mm round the docked place, heading 0 = up
  function dockPath(g) {
    g.beginPath(); g.moveTo(-84, -50); g.lineTo(-68, 20); g.lineTo(-68, 68); g.lineTo(68, 68); g.lineTo(68, 20); g.lineTo(84, -50);
  }

  // ---- saved lines: points from where she stands ----
  function unpackLines(data) {
    const r = reader(data);
    sure(r.u8() === 76); sure(r.u8() === 1);
    const n = r.u8(); sure(n <= limits.saved);
    const lines = list(n, () => {
      const slot = r.u8(), name = r.name(), points = r.u8(); sure(slot < limits.saved && points >= 1);
      return { slot, name, points: list(points, () => [r.i16(), r.i16()]) };
    });
    sure(!r.more());
    return lines;
  }
  function packLine(slot, name, points) {
    const w = writer();
    w.u8(82); w.u8(1); w.u8(slot ?? 255); w.name(name);
    w.u8(points.length); for (const [x, y] of points) { w.i16(x); w.i16(y); }
    return w.done();
  }

  globalThis.MapDef = { limits, pack, unpack, fits, setDown, dockPath, box, unpackLines, packLine };
})();
