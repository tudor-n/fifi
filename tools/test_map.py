"""Map + A to B: her real program (firmware/) and the display's real map code (head/main/map.c) together on simulated desks.
   python3 tools/test_map.py [-v]      -v draws the maps"""
import ctypes, subprocess, tempfile
B = tempfile.mkdtemp()
from sim_fifi import *
import sim_fifi
subprocess.run([FW + "/../head/sim/map/build.sh", B], check=True, stderr=subprocess.DEVNULL)
NAV = ["none", "going", "there", "near", "no way", "gave up", "stopped"]
class Head:
    """Plays the display: reads the shared memory every 40 ms, passes on what map.c sends (0.3 s later: planning takes time)."""
    n = 0
    def __init__(s, load=None):
        Head.n += 1; so = "%s/map%d.so" % (B, Head.n); subprocess.run(["cp", B + "/map.so", so]); s.c = ctypes.CDLL(so); s.c.map_go.restype = s.c.map_init.restype = s.c.map_unpack.restype = ctypes.c_bool      # own copy = fresh variables
        s.c.map_init(); s.fronts = s.last = 0; s.q = []; s.beat = None; s.t = 0; s.due = 0; s.sent = []; s.fw = s.c
        if load: assert s.c.map_unpack(load, len(load))
    def info(s): a = (ctypes.c_int * 9)(); s.c.t_info(a); return dict(zip("x y h lost nav tries bx by ver".split(), a))
    def pack(s): b = ctypes.create_string_buffer(40000); n = s.c.map_pack(b); return b.raw[:n]
    def step(s):
        s.t += 1; c = s.c
        ctypes.c_int64.in_dll(c, "now_us").value = W.us
        if s.t % 2 == 0 and M[2] != s.beat:
            s.beat = M[2]; now = M[3] == 5 and M[9] == remote.W_FRONT; s.fronts += now and not s.last; s.last = now; c.t_feed(M[3], M[9], M[7], *struct.unpack_from("<hhh", M, 10), M[29], M[30], M[31])
        if s.t % 5 == 0: c.map_tick()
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
            if v == hl.CMD_PATH: route(p, mode); s.sent.append(p)
            else: cmd(v)
def show(h):
    p = h.pack(); x0, y0, w, n = struct.unpack_from("<hhhh", p, 2)
    for x in range(w - 1, -1, -1): out("   " + "".join(".o#^"[p[10 + (y * w + x) // 4] >> ((y * w + x) % 4 * 2) & 3] if (y * w + x) // 4 + 10 < len(p) else "?" for y in range(n - 1, -1, -1)))
def trip(what, bx, by, want, secs=150, mode=1, script=(), head=None, near=30, **k):
    h = head or Head(); res = {}
    def b(): assert h.c.map_go(bx, by, mode), "map_go refused"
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
i = h.info(); go([(S, lambda: h.c.map_place(1)), (S + .1, lambda: h.c.map_go(900, 200, 1))], S + 40, desk=D, boxes=L, low=L, each=lambda: W.done // 1000 % 20 == 0 and h.step()); check("  knows the place now: doesn't", NAV[h.info()["nav"]] == "there" and looked() < 150, NAV[h.info()["nav"]], "%.0f deg" % looked())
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
h2 = Head(load=p); check("map saved + loaded: asks where she is", h2.info()["lost"] == 1 and len(p) < 12000, len(p), "bytes")
def there(): h2.c.map_place(1)
go([(S, there)], S + .5, each=lambda: W.done // 1000 % 20 == 0 and h2.step()); check("  put on A", h2.info()["lost"] == 0, h2.info())
def again(): h2.c.map_place(1); assert h2.c.map_go(800, 0, 2)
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
sim_fifi.finish()
