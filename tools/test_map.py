"""Map + A to B: her real program (firmware/) and the display's real map code (head/main/map.c) together on simulated desks.
   python3 tools/test_map.py [-v]      -v draws the maps"""
import ctypes, subprocess, tempfile
B = tempfile.mkdtemp()
from sim_fifi import *
import sim_fifi
subprocess.run([FW + "/../head/sim/map/build.sh", B], check=True, stderr=subprocess.DEVNULL)
NAV = ["none", "going", "there", "near", "no way", "gave up", "stopped", "short"]
BOXES = {"desk": 1, "thing": 2}; LINES = {"wall": 2, "edge": 3}
def mapdef(shapes, learn, starts={0: (0, 0, 0)}):      # "D": shapes = {"desk" / "thing": [(x0, y0, x1, y1)], "wall" / "edge": [[(x, y), ...]]}, starts = {letter: (x, y, h)}, 0 = A
    k = shapes or {}; r = [(BOXES[n], q) for n in BOXES for q in k.get(n, ())]; l = [(LINES[n], q) for n in LINES for q in k.get(n, ())]
    return b"D\1\0" + struct.pack("<BHB", learn, 0, 1) + b"T" + bytes([len(r)]) + b"".join(struct.pack("<Bhhhh", n, *q) for n, q in r) + bytes([len(l)]) + b"".join(bytes([n, len(q)]) + b"".join(struct.pack("<hh", *p) for p in q) for n, q in l) + bytes([len(starts)]) + b"".join(struct.pack("<Bhhh", c, *q) for c, q in starts.items()) + b"\0"
class Head:
    """Plays the display: reads the shared memory every 40 ms, passes on what map.c sends (0.3 s later: planning takes time)."""
    n = 0
    def __init__(s, load=None, shapes=None, learn=1, **k):
        Head.n += 1; so = "%s/map%d.so" % (B, Head.n); subprocess.run(["cp", B + "/map.so", so]); s.c = ctypes.CDLL(so); s.c.map_go.restype = s.c.map_init.restype = s.c.map_same.restype = s.c.map_worth_saving.restype = ctypes.c_bool      # own copy = fresh variables
        s.c.map_init(); s.fronts = s.last = 0; s.q = []; s.beat = None; s.t = 0; s.due = 0; s.sent = []; s.modes = []; s.edges = s.edge = 0; s.watch = None; s.fw = s.c
        assert s.load(shapes, learn, load, **k)
    def load(s, shapes=None, learn=1, cells=None, unread=False, **k): d = mapdef(shapes, learn, **k); return s.c.t_load(d, len(d), cells, -1 if unread else len(cells or b""))
    def shapes(s, shapes=None, learn=1, **k): d = mapdef(shapes, learn, **k); s.c.t_shapes(d, len(d))
    def put(s, x=0, y=0, h=0): return s.c.t_put(x, y, h)
    def erase(s, *pts): s.c.map_erase(b"".join(struct.pack("<hh", *p) for p in pts), len(pts))
    def info(s): a = (ctypes.c_int * 9)(); s.c.t_info(a); return dict(zip("x y h lost nav tries bx by ver".split(), a))
    def raw(s): b = ctypes.create_string_buffer(40000); n = s.c.map_pack(b); return b.raw[:n]
    def pack(s): p = s.raw(); n = math.prod(struct.unpack_from("<hh", p, 6)); return p[:10 + (n + 3) // 4] + p[10 + (n + 3) // 4 + (n + 7) // 8:]      # without the "only this trip" bits
    def cells(s): b = ctypes.create_string_buffer(40000); n = s.c.map_pack_cells(b); return b.raw[:n]
    def sees(s):      # {(x, y) of a cell's middle: (1 desk 2 thing 3 edge, only for this trip)}
        p = s.raw(); x0, y0, w, n = struct.unpack_from("<hhhh", p, 2); t = 10 + (w * n + 3) // 4
        return {((x0 + k % w) * 20 + 10, (y0 + k // w) * 20 + 10): (p[10 + k // 4] >> k % 4 * 2 & 3, p[t + k // 8] >> k % 8 & 1) for k in range(w * n) if p[10 + k // 4] >> k % 4 * 2 & 3}
    def step(s):
        s.t += 1; c = s.c
        ctypes.c_int64.in_dll(c, "now_us").value = W.us
        if s.t % 2 == 0 and M[2] != s.beat:
            s.beat = M[2]; now = M[3] == 5 and M[9] == remote.W_FRONT; s.fronts += now and not s.last; s.last = now; c.t_feed(M[3], M[9], M[7], *struct.unpack_from("<hhh", M, 10), M[29], M[30], M[31])
        if s.t % 5 == 0: c.map_tick()
        e = M[9] in (1, 2); s.edges += e and not s.edge; s.edge = e
        if s.watch: s.watch()
        o = ctypes.c_int.in_dll(c, "out_cmd")
        if o.value >= 0:
            if not s.due: s.due = s.t + 15
            elif s.t >= s.due:
                s.due = 0
                if o.value == hl.CMD_PATH:
                    n = ctypes.c_int.in_dll(c, "out_n").value; xy = (ctypes.c_int16 * 104).in_dll(c, "out_xy"); p = [(xy[2 * i], xy[2 * i + 1]) for i in range(n)]
                    s.q.append((o.value, p, ctypes.c_int.in_dll(c, "out_mode").value))
                else: s.q.append((o.value, None, 0))
                o.value = -1
        if s.q and (M[18] == M[8] or W.us - W.cmd_at > 2e6):         # as link.c: the next one when she's taken the last (or after 2 s)
            v, p, mode = s.q.pop(0)
            if v == hl.CMD_PATH: route(p, mode); s.sent.append(p); s.modes.append(mode & 15)
            else: cmd(v)
def show(h):
    p = h.pack(); x0, y0, w, n = struct.unpack_from("<hhhh", p, 2)
    for x in range(w - 1, -1, -1): out("   " + "".join(".o#^"[p[10 + (y * w + x) // 4] >> ((y * w + x) % 4 * 2) & 3] if (y * w + x) // 4 + 10 < len(p) else "?" for y in range(n - 1, -1, -1)))
def trip(what, bx, by, want, secs=150, mode=1, script=(), head=None, near=30, put=False, **k):
    h = head or Head(); res = {}
    def b(): assert not put or h.put(), "not put"; assert h.c.map_go(bx, by, mode), "map_go refused"
    def stop():
        if h.info()["nav"] != 1 and W.us > (S + 1) * 1e6 and not res: res["t"] = W.us / 1e6 - S; W.script[:] = [(W.us / 1e6 + 1.5, W.script[-1][1])]
    k["each"] = lambda: W.done // 1000 % 20 == 0 and (h.step(), stop())
    go([(S, b)] + [(S + t, f) for t, f in script], S + secs, **k)
    i = h.info(); err = math.hypot(W.x - bx, W.y - by)
    ok = NAV[i["nav"]] in want.split("/") and not W.fell and ("there" not in want or NAV[i["nav"]] != "there" or err < near)
    check("%-34s" % what, ok, NAV[i["nav"]], "%.0f mm from B, %d new ways, %.0f s, %d stops, bumped %d ms" % (err, i["tries"], res.get("t", -1), clips().count("fi_stut"), W.hits), W.fell or "", clips() if not ok else "")
    if "-v" in sys.argv or not ok: show(h)
    return h
S = 8.0
D = (-300, -500, 1300, 500)
trip("empty desk", 600, 200, "there", desk=D)
trip("B behind her", -150, 150, "there", desk=D)
trip("box right in between", 800, 0, "there", desk=D, boxes=[(350, -80, 450, 80)])
trip("two boxes, gap 30 cm", 800, 0, "there", desk=D, boxes=[(350, -490, 450, -150), (350, 150, 450, 490)])
trip("long wall, way round on one side", 800, 0, "there", desk=D, boxes=[(350, -490, 400, 200)])
trip("a pocket: in, and out again", 900, 0, "there/gave up", secs=240, near=70, desk=D, boxes=[(400, -200, 450, 200), (150, 200, 450, 250), (150, -250, 450, -200)])
trip("low thing at her left corner: corner sensor", 800, 0, "there", desk=D, boxes=[(350, 55, 450, 160)], low=[(350, 55, 450, 160)]); check("  noticed before she hit it, on the map", W.hits == 0 and "fi_stut" in clips(), W.hits, clips())
trip("low thing at her right corner", 800, 0, "there", desk=D, boxes=[(350, -160, 450, -55)], low=[(350, -160, 450, -55)]); check("  noticed before she hit it", W.hits == 0, W.hits)
trip("gap of 24 cm: goes through, no way round", 800, 0, "there", desk=D, boxes=[(350, -490, 450, -120), (350, 120, 450, 490)]); check("  without a long way round", sum(math.hypot(a[1] - b[1], a[2] - b[2]) for a, b in zip(W.trail, W.trail[1:])) < 1100)
trip("B on a box", 600, 0, "near", desk=D, boxes=[(550, -50, 650, 50)])
trip("B right in front of a box", 480, 0, "there/near", near=95, desk=D, boxes=[(560, -80, 640, 80)]); check("  not again and again", clips().count("fi_stut") <= 4, clips().count("fi_stut"))
trip("B past the edge", 700, 0, "no way/gave up", secs=300, desk=(-300, -300, 450, 300))
trip("walled off", 900, 0, "no way/gave up", secs=300, desk=D, boxes=[(400, -600, 450, 600)])

# a Stop while the way is being sent off: it must be the last word
for stop in (0, 1):
    h = Head(); c = h.c; ctypes.c_int64.in_dll(c, "now_us").value = 1000000
    c.t_feed(1, 0, 1, 0, 0, 0, 255, 37, 37); assert c.map_go(600, 200, 1)
    ctypes.c_int.in_dll(c, "stop_in_path").value = stop; c.map_tick(); last = ctypes.c_int.in_dll(c, "out_cmd").value
    p = h.pack(); w, n = struct.unpack_from("<hh", p, 6); kept = p[10 + (w * n + 3) // 4]      # the points of her way, in the saved map
    if not stop: check("a way sent off: kept", last == hl.CMD_PATH and kept >= 2 and NAV[h.info()["nav"]] == "going", last)
    else: check("Stop while it's sent off: Stop last, no way kept", last == hl.CMD_STOP and not kept and NAV[h.info()["nav"]] == "stopped", last, kept, NAV[h.info()["nav"]])
h = trip("close along an edge", 900, -380, "there", desk=D)
trip("touched, again = carries on", 600, 0, "there", desk=D, script=[(4, press), (9, press)])
trip("Stop on the phone", 900, 0, "stopped", desk=D, script=[(4, lambda: frame(0, 0, 255))])
def lift(): W.held = True; W.roll = 25
h = trip("lifted on the way", 900, 0, "stopped", desk=D, script=[(4, lift)]); check("  then she doesn't know where she is", h.info()["lost"] == 1 or M[7] >> 1 != 0, h.info())
trip("box put down while she drives", 900, 0, "there", desk=D, script=[(3, lambda: W.boxes.append((500, -60, 600, 60)))])
# a thing right at her nose when she gets to see it (31 Dec: Tudor's leg, five stops in the same place): the first stop puts it on the map.
# (Close up, a corner may still touch it while she turns away)
for gap in (12, 25, 45, 65):
    def leg(gap=gap): x, y, c, q = W.x, W.y, math.cos(math.radians(W.h)), math.sin(math.radians(W.h)); X, Y = x + (65 + gap + 40) * c, y + (65 + gap + 40) * q; W.boxes.append((X - 40, Y - 40, X + 40, Y + 40))
    h = trip("suddenly %d mm in front of her nose" % gap, 900, 0, "there", desk=D, script=[(4, leg)]); check("  doesn't drive at it a second time", h.fronts == 1, h.fronts, "front stops,", clips().count("fi_stut"), "stops")
# touched while she's stopping by herself (31 Dec): the screen sends PAUSE and leaves the trip to her. She must stay
mark = {}; _halt, _brake, _back = fifi.Fifi._halt, fifi.Fifi.brake, remote.Remote.back_off; backing = []
def halt(f): mark.setdefault("halt", W.us); _halt(f)
def brake(f, ms=150):
    if backing and ms == 150: mark.setdefault("back", W.us)
    _brake(f, ms)
def back_off(r, f):
    backing.append(1)
    try: _back(r, f)
    finally: backing.clear()
fifi.Fifi._halt, fifi.Fifi.brake, remote.Remote.back_off = halt, brake, back_off
def touched(what, at_, ms, boxes=(), low=(), leg=True):
    h = Head(); mark.clear(); got = {}
    def add(): x, y, c, q = W.x, W.y, math.cos(math.radians(W.h)), math.sin(math.radians(W.h)); X, Y = x + 130 * c, y + 130 * q; W.boxes.append((X - 40, Y - 40, X + 40, Y + 40))
    def each():
        if W.done // 1000 % 20 == 0: h.step()
        if at_ in mark and "press" not in got and W.us >= mark[at_] + ms * 1000: press(); got["press"] = W.us
        if "press" in got and "pos" not in got and W.us >= got["press"] + 600000: got["pos"] = W.x, W.y
    def look(): got["was"] = (math.hypot(W.x - got.get("pos", (1e9, 0))[0], W.y - got.get("pos", (0, 1e9))[1]), NAV[h.info()["nav"]], M[3], M[9], len(h.sent))
    def again(): got["go2"] = h.c.map_go(900, 0, 1)
    go([(S, lambda: h.c.map_go(900, 0, 1)), (S + 24, look), (S + 25, again)] + ([(S + 4, add)] if leg else []), S + 90, desk=D, boxes=list(boxes), low=list(low), each=each)
    d, nav, st, why, ways = got.get("was", (-1, "?", 0, 0, 0))
    check("touched %s: stays, trip over" % what, "press" in got and d < 3 and nav == "stopped" and st == hl.IDLE and why == remote.W_TOUCH and ways <= 2, "moved %.0f mm after, %s, state %d why %d, %d ways sent" % (d, nav, st, why, ways))
    check("  the next trip goes as ever", got.get("go2") and NAV[h.info()["nav"]] == "there" and math.hypot(W.x - 900, W.y) < 40, NAV[h.info()["nav"]], "%.0f mm from B" % math.hypot(W.x - 900, W.y))
for ms in (30, 150, 300, 380): touched("%d ms after she began to stop for something in front" % ms, "halt", ms)
touched("in the last brake of backing off", "back", 50, boxes=[(350, 55, 450, 160)], low=[(350, 55, 450, 160)], leg=False)
fifi.Fifi._halt, fifi.Fifi.brake, remote.Remote.back_off = _halt, _brake, _back
# touched just before she stops by herself at an edge: tick() takes it, and the edge stop comes while she eases down
_step = remote.Cruise.step; ev = []
def step(c, a, b):
    try: return _step(c, a, b)
    except BaseException as e: ev.append((W.us, str(e))); raise
remote.Cruise.step = step
def edge(pre):
    h = Head(); got = {}; ev.clear(); random.seed(3)
    def each():
        if W.done // 1000 % 20 == 0: h.step()
        if pre is not None and "p" not in got and W.us >= t0 - pre * 1000: press(); got["p"] = W.x
        if "p" in got: got["far"] = max(got.get("far", 0), W.x - got["p"])
    go([(S, lambda: h.c.map_go(700, 0, 1))], S + 30, desk=(-300, -300, 450, 300), each=each)
    return h, got
edge(None); t0 = ev[0][0]; check("the first stop on this desk is an edge", ev[0][1].startswith("EDGE"), ev[0][1])
for pre in (120, 80, 40, 20):
    h, got = edge(pre); nav = NAV[h.info()["nav"]]
    check("touched %d ms before the edge stop: trip over" % pre, got.get("far", 999) < 20 and nav == "stopped" and M[3] == hl.IDLE and M[9] == remote.W_TOUCH, "%.0f mm on, %s, state %d why %d" % (got.get("far", -1), nav, M[3], M[9]))
remote.Cruise.step = _step
# ... and a touch that was answered doesn't call off what comes later on the same trip
def in_front(): x, y, c, q = W.x, W.y, math.cos(math.radians(W.h)), math.sin(math.radians(W.h)); X, Y = x + 130 * c, y + 130 * q; W.boxes.append((X - 40, Y - 40, X + 40, Y + 40))
h = trip("touched, carried on, then something in front", 900, 0, "there", desk=D, script=[(4, press), (9, press), (12, in_front)]); check("  stopped for it, and went round", h.fronts >= 1, h.fronts, clips())
# looking around once something stopped her
def looked(): return max(sum(abs(q[3] - p[3]) for p, q in zip(W.trail, W.trail[1:]) if q[0] > S and math.hypot(q[1] - x, q[2] - y) < 15) for x, y in {(round(q[1], -1), round(q[2], -1)) for q in W.trail if q[0] > S})      # most deg turned on one spot
L = [(350, 50, 450, 160)]
trip("free way: goes without looking round", 800, 0, "there", desk=D); check("  ", looked() < 60, "%.0f deg" % looked())
h = trip("stopped at something, new place: looks round", 900, 200, "there", desk=D, boxes=L, low=L); check("  once around, on the spot", 330 < looked() < 700, "%.0f deg" % looked())
i = h.info(); go([(S, h.put), (S + .1, lambda: h.c.map_go(900, 200, 1))], S + 40, desk=D, boxes=L, low=L, each=lambda: W.done // 1000 % 20 == 0 and h.step()); check("  knows the place now: doesn't", NAV[h.info()["nav"]] == "there" and looked() < 150, NAV[h.info()["nav"]], "%.0f deg" % looked())
E = (-300, -80, 1300, 500); h = trip("looks round next to an edge", 900, 200, "there", desk=E, boxes=L, low=L); p = h.pack(); x0, y0, w, n = struct.unpack_from("<hhhh", p, 2)
check("  turns the other way at the edge, has it on the map", looked() > 200 and any(p[10 + k // 4] >> (k % 4 * 2) & 3 == 3 and abs((y0 + k // w) * 20 + 10 + 80) < 25 for k in range(w * n)), "%.0f deg" % looked())
trip("touched while looking round", 900, 200, "there", desk=D, boxes=L, low=L, script=[(9.5, press), (14, press)]); check("  stands still until touched again", abs(at(S + 13.8)[3] - at(S + 11)[3]) < 1 and looked() > 330, "%.0f deg" % looked())
# an emote stopped by something in front backs home as GESTURE (31 Dec): then STOPPED again, still the same stop: nothing new on the map
h = Head(); feed = lambda st, x, front: h.c.t_feed(st, remote.W_FRONT, 1, x, 0, 0, front, 0, 0)
feed(hl.IDLE, 0, 255); feed(hl.STOPPED, 50, 8); p = h.pack(); feed(hl.GESTURE, 30, 10); feed(hl.STOPPED, 0, 14)
check("emote stopped, backed home: one mark on the map", h.pack() == p)
feed(hl.IDLE, 0, 255); feed(hl.STOPPED, 0, 14); check("  the next stop in front is marked again", h.pack() != p)
# a second trip on the same map: she knows it now, no more stops
h = Head(); box = [(350, -300, 450, 80)]
trip("map run 1", 800, 0, "there", desk=D, boxes=box, head=h); p = h.pack()
h2 = Head(load=h.cells()); check("map saved + loaded: asks where she is", h2.info()["lost"] == 1 and len(p) < 12000, len(p), "bytes")
def there(): h2.put()
go([(S, there)], S + .5, each=lambda: W.done // 1000 % 20 == 0 and h2.step()); check("  put on A", h2.info()["lost"] == 0, h2.info())
def again(): h2.put(); assert h2.c.map_go(800, 0, 2)
i0 = h2.info(); go([(S, again)], S + 40, desk=D, boxes=box, each=lambda: W.done // 1000 % 20 == 0 and h2.step()); i = h2.info()
check("  run 2: round it without a stop", NAV[i["nav"]] == "there" and "fi_stut" not in clips() and i["tries"] <= 1 and not W.hits, NAV[i["nav"]], i["tries"], clips())
# mapping while driven by hand
h = Head(); go(sticks(S, S + 5, 100, 0) + sticks(S + 5, S + 5.5, 0, 0) + sticks(S + 5.5, S + 8, -100, 0), S + 10, desk=(-500, -500, 300, 500), each=lambda: W.done // 1000 % 20 == 0 and h.step())
p = h.pack(); x0, y0, w, n = struct.unpack_from("<hhhh", p, 2); edges = [((x0 + k % w) * 20 + 10, (y0 + k // w) * 20 + 10) for k in range(w * n) if p[10 + k // 4] >> (k % 4 * 2) & 3 == 3]
check("driven by hand: the edge is on the map, in the right place", edges and all(290 <= x <= 335 for x, y in edges), edges)
random.seed(int(os.environ.get("SEED", 11))); tot = {}
for k in range(25):
    bs = [(x, y, x + random.randint(40, 200), y + random.randint(40, 200)) for x, y in [(random.randint(200, 1000), random.randint(-450, 300)) for _ in range(random.randint(1, 5))]]
    b = random.randint(300, 1150), random.randint(-380, 380); h = Head()
    go([(S, lambda: h.c.map_go(b[0], b[1], 1))], S + 200, desk=D, boxes=bs, each=lambda: W.done // 1000 % 20 == 0 and h.step() or (W.us > (S + 1) * 1e6 and h.info()["nav"] != 1 and W.script and W.script.__setitem__(slice(None), [(W.us / 1e6, W.script[-1][1])]) if W.done // 1000 % 100 == 0 else None))
    r = NAV[h.info()["nav"]]; tot[r] = tot.get(r, 0) + 1
    if W.fell or r in ("going", "stopped") or (r == "there" and math.hypot(W.x - b[0], W.y - b[1]) > (40 if h.info()["tries"] < 3 else 70)): check("random desk %d" % k, False, r, "%.0f mm from B, bumped %d ms" % (math.hypot(W.x - b[0], W.y - b[1]), W.hits), W.fell, b, bs, clips()); show(h)
check("25 random desks: never falls, never hangs", True, tot)
# ---- layers: what's drawn, what she learned, what she finds on this trip ----
def near_box(b, x, y): return math.hypot(x - max(b[0], min(x, b[2])), y - max(b[1], min(y, b[3])))
# (planned to the cell; with her real motors she's 2-3 mm off, so the checks leave that much)
def inside(d, t0=S): return min(min(x - d[0], d[2] - x, y - d[1], d[3] - y) for t, x, y, *_ in W.trail if t > t0)       # mm her middle kept from its edges
def round_(b): return min(near_box(b, x, y) for t, x, y, *_ in W.trail if t > S)
h = trip("desk drawn, auto learn off, normal speed", 900, -300, "there", desk=D, mode=2, head=Head(shapes={"desk": [D]}, learn=0), put=True); check("  known ground: the first way at speed 2", h.modes[0] == 2, h.modes)
h = trip("  no desk drawn", 900, -300, "there", desk=D, mode=2); check("  not known: crawls", h.modes[0] == 1, h.modes)
Q = (350, -80, 450, 80)
h = trip("drawn obstacle that isn't there", 800, 0, "there", desk=D, head=Head(shapes={"desk": [D], "thing": [Q]}, learn=0), put=True); check("  round it, 8 cm off, no stop", round_(Q) >= 75 and "fi_stut" not in clips(), "%.0f mm" % round_(Q), clips())
h = trip("drawn edge, a line on a floor", 800, 0, "there", desk=D, head=Head(shapes={"edge": [[(400, -200), (400, 200)]]}), put=True); check("  12 cm off", round_((400, -200, 400, 200)) >= 115, "%.0f mm" % round_((400, -200, 400, 200)))
for learn in (0, 1):
    h = Head(shapes={"desk": [D]}, learn=learn); was = h.cells()
    trip("box, not drawn, auto learn %s" % "off on".split()[learn], 800, 0, "there", desk=D, boxes=L, low=L, head=h, put=True); first = clips().count("fi_stut")
    check("  stopped for it; %s" % ("learned" if learn else "forgotten afterwards"), first and (h.cells() != was) == learn and h.c.map_worth_saving() == learn, first, len(h.cells()), "bytes")
    trip("  the same trip again", 800, 0, "there", desk=D, boxes=L, low=L, head=h, put=True); check("  %s" % ("no stop" if learn else "stops for it again"), ("fi_stut" in clips()) != learn, clips())
h = Head(shapes={"desk": [D]}, learn=0); L2 = [(350, 50, 450, 160), (700, -60, 800, 60)]; known = {}
def watch():
    i = h.info(); t = [q for q, v in h.sees().items() if v[0] == 2]
    for k, b in enumerate(L2):
        if any(near_box(b, *q) < 25 for q in t): known.setdefault(k, i["tries"])
    if 1 in known and "both" not in known: known["both"] = any(near_box(L2[0], *q) < 25 for q in t), i["nav"]
h.watch = watch; trip("two boxes one behind the other, auto learn off", 1050, 0, "there", desk=D, boxes=L2, low=L2, head=h, put=True)
check("  the first is still known at the second, nothing at the end", known.get("both") == (True, 1) and known[0] < known[1] and not h.sees(), known, len(h.sees()))
for learn in (0, 1):
    h = Head(shapes={"desk": [D]}, learn=learn); got = {}; bx = [(400, -60, 500, 60)]
    def things(): return sum(v[0] == 2 for v in h.sees().values())
    def each():
        if W.done // 1000 % 20: return
        h.step()
        if M[3] == hl.DRIVE: got["end"] = W.us; got["seen"] = things()
        if W.us > got.get("end", 9e18) + 2e6: got.setdefault("after", things())
    go([(S - .5, h.put)] + sticks(S, S + 3, 100, 0) + sticks(S + 3, S + 3.5, 0, 0), S + 12, desk=D, boxes=bx, each=each)
    check("sticks, a box, auto learn %s: %s 2 s after the drive" % (("off", "gone") if not learn else ("on", "still there")), got.get("seen") and "after" in got and bool(got["after"]) == learn, got)
# the desk ends sooner than drawn
long = (-300, -500, 1500, 500)
for learn, mode in ((0, 1), (1, 1), (0, 2), (1, 2)):
    h = trip("desk drawn 200 mm too long, learn %d, mode %d: straight at its end" % (learn, mode), 1350, 0, "no way/near/short", near=999, secs=300, desk=D, mode=mode, head=Head(shapes={"desk": [long]}, learn=learn), put=True)
    check("  one or two edge stops, no more", 1 <= h.edges <= 2, h.edges)      # both corners see the edge at once: then B is too close to it, and that's the end after the first
    h = Head(shapes={"desk": [long]}, learn=learn); trip("desk drawn 200 mm too long: a trip in the middle", 500, 200, "there", desk=D, mode=mode, head=h, put=True); was = h.cells(); h.c.map_saved(); h.edges = 0
    trip("  learn %d, mode %d: to its far end" % (learn, mode), 1350, 200, "short", secs=300, desk=D, mode=mode, head=h, put=True); i = h.info()
    check("  two edge stops, lost, nothing learned from it", h.edges == 2 and i["lost"] and not h.c.t_same_ok() and not h.c.map_same() and h.cells() == was and not h.c.map_worth_saving() and h.pack()[1:-1] == b"\2" + was[2:-1], h.edges, i)
    check("  goes nowhere before she's put on a start point", not h.c.map_go(500, 0, 1) and h.info()["nav"] == 7 and h.put() and h.c.map_go(500, 0, 1))
E = Head(shapes={"desk": [long]}); got = {}
def each():
    if W.done // 1000 % 20 == 0:
        E.step()
        if E.edges == 2 and "p" not in got: got["p"] = W.us; W.script.insert(0, (W.us / 1e6 + .3, press))
go([(S, E.put), (S, lambda: E.c.map_go(1350, 200, 1))], S + 90, desk=D, each=each); i = E.info()
check("touched while she backs off from the second edge: the same", "p" in got and i["nav"] == 7 and i["lost"] and not W.fell and not E.pack()[6], i, M[9])
def fed(*stops):      # (why, mm her left / right corner is inside the drawn edge at x = 1000), 0 = why is 0 in between
    h = Head(shapes={"desk": [(-300, -500, 1000, 500)]}); f = lambda st, why, x: h.c.t_feed(st, why, 1, x, 0, 0, 255, 0, 0)
    ctypes.c_int64.in_dll(h.c, "now_us").value = 1000000; f(hl.IDLE, 0, 0); assert h.put() and h.c.map_go(900, 0, 1)
    for x in range(0, 900, 100): f(hl.ROUTE, 0, x)
    for s in stops: f(hl.ROUTE, *((0, 800) if s == 0 else (s[0], 1000 - s[1] - 70)))
    f(hl.STOPPED, 1, 850); return h.info()
for what, want, stops in (("60 mm inside, twice", 1, ((1, 60), 0, (1, 60))), ("20 mm inside, twice", 0, ((1, 20), 0, (1, 20))), ("60 mm, then 20", 0, ((1, 60), 0, (2, 20))), ("left, then right", 1, ((1, 60), 0, (2, 60))), ("one stop, said twice", 0, ((1, 60), (1, 60)))):
    i = fed(*stops); check("edges by hand: %-22s %s" % (what, "the desk ends sooner" if want else "carries on"), (i["nav"], i["lost"]) == ((7, 1) if want else (1, 0)), i)
def past_edge(shapes, mode=1, x=400, back=100, b=(900, 0)):      # an edge right across at x + 70, only seen under her two corners: how far to the side does she go to get past it?
    h = Head(shapes=shapes); f = lambda st, x, rise: h.c.t_feed(st, 0, 1, x, 0, 0, 255, rise, rise); ctypes.c_int64.in_dll(h.c, "now_us").value = 1000000
    f(hl.IDLE, 0, 0); assert h.put()
    for q, rise in [(q, 0) for q in range(0, x, 50)] + [(x, 199)] * 2: f(hl.DRIVE, q, rise)
    f(hl.IDLE, x - back, 0); assert h.c.map_go(*b, mode); h.c.map_tick(); q = (ctypes.c_int16 * 104).in_dll(h.c, "out_xy"); h.speed = ctypes.c_int.in_dll(h.c, "out_mode").value & 15; return max(abs(q[2 * k + 1]) for k in range(ctypes.c_int.in_dll(h.c, "out_n").value)), h.speed
(a, _), (b, fast) = past_edge(None), past_edge({"desk": [(-1500, -1500, 1500, 1500)]}, 2); check("an edge on drawn ground goes on in a straight line, as on any other", a > 400 and b > 400, a, b)
check("  round it on drawn ground: speed 2", fast == 2, fast)
q = past_edge({"desk": [(-300, -400, 1500, 400)]}, 2); check("  no way round: across where it probably goes on, but crawling", q[1] == 1, q)
q = past_edge({"desk": [(-1500, -1500, 1500, 1500)]}, 2, 200, 40, (735, 228)); check("  a straight piece close along it, from right beside it: crawling", q[1] == 1, q)
s_ = (-300, -500, 1100, 500); h = trip("desk drawn 200 mm too short", 1050, 0, "near", near=99, desk=D, head=Head(shapes={"desk": [s_]}), put=True); check("  12 cm inside what's drawn", inside(s_) >= 115, "%.0f mm" % inside(s_))
# slanted lines, so close that she's let out from between everything but the line itself: never through it
def cross(a, b, c, d): o = lambda p, q, r: (q[0] - p[0]) * (r[1] - p[1]) - (q[1] - p[1]) * (r[0] - p[0]); return o(a, b, c) * o(a, b, d) < 0 and o(c, d, a) * o(c, d, b) < 0
random.seed(int(os.environ.get("SEED", 11)))
for kind in ("wall", "edge"):
    for desk in (None, (-1500, -1500, 1500, 1500)):
        h = Head(); c = h.c; I = lambda n: ctypes.c_int.in_dll(c, n); ways = 0; through = []; ctypes.c_int64.in_dll(c, "now_us").value = 1000000; c.t_feed(hl.IDLE, 0, 1, 0, 0, 0, 255, 0, 0)
        for k in range(150):
            a, far, b = random.uniform(-math.pi, math.pi), random.uniform(60, 120), random.uniform(250, 600); u, v = math.cos(a), math.sin(a); e = [random.uniform(-450, -60), random.uniform(60, 450)]
            l = [(round(far * u - s * v), round(far * v + s * u)) for s in e]; B_ = round(b * u), round(b * v)
            c.map_stop(); I("out_cmd").value = -1; assert h.load(dict({kind: [l]}, **({"desk": [desk]} if desk else {}))) and h.put() and c.map_go(*B_, 1); c.map_tick()
            if I("out_cmd").value != hl.CMD_PATH: continue
            p = (ctypes.c_int16 * 104).in_dll(c, "out_xy"); p = [(p[2 * j], p[2 * j + 1]) for j in range(I("out_n").value)]; ways += 1
            if any(cross(q, r, *l) for q, r in zip(p, p[1:])): through.append((round(far), l, p))
        check("slanted %s 6-12 cm away%s: round it" % (kind, ", on a desk" if desk else ""), ways > 50 and not through, ways, "ways,", len(through), "through it", through[:1])
# start in the corner of the desk
C = (-60, -70, 1540, 930); h = Head(shapes={"desk": [C]}, learn=0); got = {}
def back(): got["out"] = NAV[h.info()["nav"]], math.hypot(W.x - 600, W.y - 400), min(W.x + 60, W.y + 70); got["ok"] = h.c.map_go(0, 0, 1)
go([(S, h.put), (S, lambda: h.c.map_go(600, 400, 1)), (S + 60, back)], S + 120, desk=C, each=lambda: W.done // 1000 % 20 == 0 and h.step())
check("starts in the corner: gets out", got["out"][0] == "there" and got["out"][1] < 30 and not W.fell, got, W.fell or "")
check("  sent back there: as close as she can get", got["ok"] and NAV[h.info()["nav"]] == "near" and inside(C, S + 60) >= 115 and math.hypot(W.x, W.y) < 130, NAV[h.info()["nav"]], "%.0f mm from the edge, %.0f from B" % (inside(C, S + 60), math.hypot(W.x, W.y)))
# neither layer overwrites the other
h = Head(shapes={"thing": [(200, -50, 300, 50)]}); go([(S - .5, h.put)] + sticks(S, S + 5, 100, 0), S + 8, desk=D, each=lambda: W.done // 1000 % 20 == 0 and h.step()); check("sticks over a drawn obstacle's place: desk seen there", W.x > 350 and h.sees().get((250, 10), (0,))[0] == 1, "%.0f" % W.x)
trip("  still goes round it", 700, 0, "there", desk=D, head=h, put=True); check("  8 cm off", round_((200, -50, 300, 50)) >= 75, "%.0f mm" % round_((200, -50, 300, 50)))
h.erase(*[(x, y) for x in range(150, 360, 20) for y in range(-100, 110, 20)]); check("the eraser: learned cells go, there and nowhere else", not any(150 < x < 350 and abs(y) < 100 for x, y in h.sees()) and h.sees() and h.c.map_worth_saving() and h.cells()[2:-1] == h.pack()[2:-1], len(h.sees()))
trip("  the shape stays", 700, 0, "there", desk=D, head=h, put=True); check("  8 cm off", round_((200, -50, 300, 50)) >= 75, "%.0f mm" % round_((200, -50, 300, 50)))
was = h.cells(); h.shapes({"desk": [D]}, 0); i = h.info(); check("shapes changed: her place stays", not i["lost"] and abs(i["x"] - W.x) < 30 and h.cells() == was, i)
trip("auto learn switched off", 700, 300, "there", desk=D, head=h, put=True); check("  what was learned before stays, nothing new", h.cells() == was and len(was) > 50 and h.pack()[2:-1] == was[2:-1], len(was), "bytes")
h2 = Head(load=was); check("learned cells: saved, loaded, the same", h2.cells() == was and h2.info()["lost"] == 1)
h2 = Head(load=was[:len(was) // 2]); check("  half of them: none", not h2.sees() and not h2.pack()[6])
# another map
idle = lambda h, x=0, ep=0, st=hl.IDLE: h.c.t_feed(st, 0, 1 | ep << 1, x, 0, 0, 255, 0, 0)
h = Head(); ctypes.c_int64.in_dll(h.c, "now_us").value = 1000000; idle(h); check("switch-on, empty map: she's at 0, 0, 0", not h.info()["lost"])
assert h.c.map_go(600, 0, 1); check("another map during a trip: refused", not h.load({"thing": [Q]}) and not h.put() and not h.c.map_same() and h.info()["nav"] == 1 and not h.info()["lost"])
h.c.map_stop(); check("  after it: lost, no trip, not even 'she hasn't moved'", h.load() and h.info()["lost"] == 1 and h.info()["nav"] == 0 and not h.c.map_go(600, 0, 1) and not h.c.map_same())
idle(h, 0, 1); check("  lifted: an empty map isn't enough any more", h.info()["lost"] == 1); check("  put somewhere: goes", h.put(100, 50, 900) and [h.info()[k] for k in "xyh"] == [100, 50, 900] and h.c.map_go(600, 0, 1))
h.c.map_stop(); idle(h); check("lifted, not moved: the place from before", h.info()["lost"] == 1 and h.c.t_same_ok() and h.c.map_same() and [h.info()[k] for k in "xyh"] == [100, 50, 900], h.info())
idle(h, 0, 1); idle(h, 0, 1, hl.DRIVE); idle(h, 100, 1); check("  driven with the sticks since: not known", h.info()["lost"] == 1 and not h.c.map_same())
h = Head(); f = lambda *a: h.c.t_feed(*a, 0, 0, 0, 255, 0, 0)      # as she really starts: her number (flags) comes a little after the first heartbeats
f(hl.BOOT, 0, 0); f(hl.IDLE, 0, 0); f(hl.IDLE, 0, 1 | 9 << 1); f(hl.IDLE, 0, 1 | 9 << 1); check("switch-on, her number comes later: still at 0, 0, 0", not h.info()["lost"]); f(hl.IDLE, 0, 1 | 10 << 1); check("  lifted after that: lost, also if she never drove", h.info()["lost"] == 1)
def tilted(*after):      # driving, at x = 160 she's lifted or tips over; then (state, x, heading)
    h = Head(); f = lambda st, x, a=0, ep=0: h.c.t_feed(st, 0, 1 | ep << 1, x, 0, a, 255, 0, 0); f(hl.IDLE, 0)
    for x in (0, 80, 160): f(hl.DRIVE, x)
    f(hl.DRIVE, 160, 0, 1)
    for a in after: f(*a)
    return h.info()["lost"], h.c.t_same_ok(), int(h.c.map_same()), h.info()["x"]
q = tilted(*[(hl.DRIVE, x, 0, 1) for x in range(240, 900, 80)], (hl.IDLE, 880, 0, 1)); check("safety off, tips over and drives on: the place from before is gone", q[:3] == (1, 0, 0), q)
q = tilted(*[(hl.DRIVE, 160, a, 1) for a in range(0, 901, 100)], (hl.IDLE, 160, 900, 1)); check("  turns on the spot: too", q[:3] == (1, 0, 0), q)
q = tilted((hl.DRIVE, 165, 0, 1), (hl.STOPPED, 165, 0, 1)); check("  lifted, one more heartbeat: known", q == (1, 1, 1, 160), q)
q = tilted((hl.STOPPED, 160, 0, 1), (hl.BOOT, 0, 0, 0), (hl.IDLE, 0, 0, 2), (hl.IDLE, 0, 0, 2)); check("  ... and switched off and on: known", q == (1, 1, 1, 160), q)
h = Head(shapes={"desk": [D]}); idle(h); check("switch-on with a drawn map: asks", h.info()["lost"] == 1 and not h.c.map_go(600, 0, 1))
# an empty map begins where she stands only if its one start point is A at 0, 0, 0. Anything else: she asks, never "0, 0, 0" by herself
late = lambda h: [h.c.t_feed(st, 0, fl, 0, 0, 0, 255, 0, 0) for st, fl in ((hl.BOOT, 0), (hl.IDLE, 0), (hl.IDLE, 1 | 9 << 1), (hl.IDLE, 1 | 9 << 1))]
for what, st, asks in (("A somewhere else", {0: (0, 500, 0)}, 1), ("A at 0, 0, 0 and B", {0: (0, 0, 0), 1: (0, 500, 0)}, 1), ("no start point", {}, 1), ("only B, at 0, 0, 0", {1: (0, 0, 0)}, 1),
                       ("A at 0, 0, 0, turned", {0: (0, 0, 900)}, 1), ("only A, at 0, 0, 0", {0: (0, 0, 0)}, 0)):
    got = []
    for on_ in (idle, late):
        h = Head(starts=st, learn=0); on_(h); i = h.info(); got.append((i["lost"], h.c.t_same_ok(), int(h.c.map_same()), int(h.c.map_go(300, 0, 1)), i["x"], i["y"], i["h"]))
    check("switch-on, empty map, %s: %s" % (what, "asks" if asks else "she's there"), all(g == ((1, 0, 0, 0, 0, 0, 0) if asks else (0, 1, 1, 1, 0, 0, 0)) for g in got), got)
h = Head(starts={0: (0, 500, 0)}); idle(h); check("  put on A at 0, 500: there, and she goes", h.put(0, 500, 0) and h.info()["y"] == 500 and not h.info()["lost"] and h.c.map_go(300, 0, 1), h.info())
h = Head(); h.shapes(starts={0: (0, 500, 0)}); idle(h); check("  A moved on the phone before her body answers: asks", h.info()["lost"] == 1)
h = Head(starts={0: (0, 500, 0)}); h.shapes(); idle(h); check("  moved to 0, 0, 0: she's there", h.info()["lost"] == 0)
h = Head(unread=True); idle(h); check("  what she learned there can't be read: asks", h.info()["lost"] == 1 and not h.c.map_same())
class Bare(Head): load = lambda s, *a, **k: True      # map_load() had no memory
h = Bare(); idle(h); a = h.info()["lost"]; h = Bare(); h.shapes(); late(h); check("  the map couldn't be loaded: asks, also when it's saved from the phone after that", a == 1 and h.info()["lost"] == 1 and not h.c.map_same(), a, h.info())
# ... just while she works out a way on the old one: at every UNLOCK of map_tick() another task stops her, changes the map and sends her off again
new = mapdef({"thing": [Q]}, 1); ok = []
for k in range(1, 6):
    h = Head(shapes={"desk": [D]}); c = h.c; I = lambda n: ctypes.c_int.in_dll(c, n); ctypes.c_int64.in_dll(c, "now_us").value = 1000000; idle(h); assert h.put() and c.map_go(900, 0, 1)
    ctypes.memmove((ctypes.c_uint8 * 256).in_dll(c, "other"), new, len(new)); I("other_n").value = len(new); (ctypes.c_int * 2).in_dll(c, "other_b")[:] = 700, 0; I("at_unlock").value = k; c.map_tick()
    if I("at_unlock").value: break
    i = h.info(); clean = I("other_ok").value and I("out_cmd").value != hl.CMD_PATH and not h.pack()[-1] and i["nav"] == 1 and i["bx"] == 700; I("out_cmd").value = -1; c.map_tick()
    p = [tuple((ctypes.c_int16 * 104).in_dll(c, "out_xy")[2 * j:2 * j + 2]) for j in range(I("out_n").value)]
    ok.append(clean and I("out_cmd").value == hl.CMD_PATH and p[-1] == (700, 0) and min(near_box(Q, a[0] + (b[0] - a[0]) * u / 50, a[1] + (b[1] - a[1]) * u / 50) for a, b in zip(p, p[1:]) for u in range(51)) >= 78)
h = Head(shapes={"desk": [D]}); c = h.c; ctypes.c_int64.in_dll(c, "now_us").value = 1000000; idle(h); assert h.put() and c.map_go(900, 0, 1)
ctypes.memmove((ctypes.c_uint8 * 256).in_dll(c, "other"), new, len(new)); I("other_n").value = len(new); I("at_unlock").value = I("only_shapes").value = 1; c.map_tick(); first = I("out_cmd").value; I("out_cmd").value = -1
for k in range(8): ctypes.c_int64.in_dll(c, "now_us").value += 100000; idle(h, 0, 0, hl.ROUTE); c.map_tick()
check("a new shape while she plans: a way round it straight after", first == hl.CMD_PATH and I("out_cmd").value == hl.CMD_PATH and h.pack()[-1 - 4 * I("out_n").value] == I("out_n").value > 2, I("out_n").value)
check("another map while she plans: never the old way, then one across the new map", len(ok) >= 2 and all(ok), ok)
# only for this trip
for learn in (0, 1):
    h = Head(shapes={"desk": [D]}, learn=learn); got = {}
    def watch():
        t = [v[1] for v in h.sees().values() if v[0] == 2]
        if h.info()["nav"] == 1 and t: got["bits"] = got.get("bits", set()) | set(t)
    h.watch = watch; trip("the phone's map, auto learn %s" % "off on".split()[learn], 800, 0, "there", desk=D, boxes=[Q], head=h, put=True)
    check("  a new box is %s, none after the trip" % ("there to stay" if learn else "marked 'only this trip'"), got.get("bits") == {1 - learn} and not any(v[1] for v in h.sees().values()) and bool(h.sees()) == learn, got)
random.seed(int(os.environ.get("SEED", 11))); tot = {}
for k in range(25):
    bs = [(x, y, x + random.randint(40, 200), y + random.randint(40, 200)) for x, y in [(random.randint(200, 1000), random.randint(-450, 300)) for _ in range(random.randint(1, 5))]]
    b = random.randint(300, 1150), random.randint(-380, 380); drawn = tuple(q + random.randint(-50, 50) for q in D); h = Head(shapes={"desk": [drawn]}, learn=0)
    go([(S, h.put), (S, lambda: h.c.map_go(b[0], b[1], 1 + k % 2))], S + 200, desk=D, boxes=bs, each=lambda: W.done // 1000 % 20 == 0 and h.step() or (W.us > (S + 1) * 1e6 and h.info()["nav"] != 1 and W.script and W.script.__setitem__(slice(None), [(W.us / 1e6, W.script[-1][1])]) if W.done // 1000 % 100 == 0 else None))
    r = NAV[h.info()["nav"]]; tot[r] = tot.get(r, 0) + 1
    if W.fell or r in ("none", "going", "stopped"): check("random drawn desk %d" % k, False, r, W.fell, b, drawn, bs, clips()); show(h)
check("25 random desks, drawn up to 5 cm off: never falls, never hangs", True, tot)
sim_fifi.finish()
