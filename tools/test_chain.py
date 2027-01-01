"""The whole way on the PC: a phone's messages and a step of her own screen -> the display's real net.c (h_ws), step.c, map.c and link.c ->
   her real program (firmware/). Who may move her, and what stops her.
   python3 tools/test_chain.py      Played here: the wire, the touch chip, and the Drive screen's calls (screen_drive.c: head/sim/sim_drive.c has the real one)"""
import ctypes, itertools, json, subprocess, tempfile
B = tempfile.mkdtemp()
from sim_fifi import *
import sim_fifi
subprocess.run([FW + "/../head/sim/chain/build.sh", B], check=True)
S = 8.0; FWD, BACK, LEFT, RIGHT = range(4); WHAT = ["none", "on", "done", "touched", "blocked", "lost"]; NAV = ["none", "going", "there", "near", "no way", "gave up", "stopped", "short"]
so_n = itertools.count(); MEM = (ctypes.c_uint8 * 256).from_buffer(M)
class Her:
    """Her display. Every ms of the simulation runs its tasks up to now."""
    def __init__(s):
        so = "%s/chain%d.so" % (B, next(so_n)); subprocess.run(["cp", B + "/chain.so", so]); s.c = c = ctypes.CDLL(so)      # own copy = fresh variables
        c.step_go.restype = c.step_held.restype = c.t_init.restype = c.t_ws.restype = c.map_go.restype = c.link_path.restype = c.t_put.restype = ctypes.c_bool; c.t_run.argtypes = [ctypes.c_int64]
        assert c.t_init(MEM); s.out = ctypes.create_string_buffer(900); s.ended = []; s.was = None; s.next = {}; s.push = {}; s.ok = []
    def v(s, n): return ctypes.c_int.in_dll(s.c, n)
    def info(s): a = (ctypes.c_int * 5)(); s.c.t_info(a); return WHAT[a[0]], a[1], a[2]
    def nav(s): a = (ctypes.c_int * 5)(); s.c.t_info(a); return NAV[a[3]]
    def each(s):
        s.c.t_run(W.us); w = s.info()
        if w[0] not in ("none", "on") and s.was == "on": s.ended.append((W.us / 1e6 - S,) + w + (W.x, W.y, W.h))
        s.was = w[0]
        for p, m in s.push.items():      # a stick that's held: every 50 ms, as web/page.html
            if W.us >= s.next.get(p, 0): s.next[p] = W.us + 50000; s.say(m, p)
    def say(s, m, phone=5): assert s.c.t_ws(phone, m.encode(), s.out); s.last = json.loads(s.out.value); return s.last      # -> her state
    def open(s, on=True): s.c.t_open() if on else s.c.step_hold(False)      # as drive_open() / drive_closed()
    def tap(s): s.seen = s.c.step_stops()      # the last tap before go()
    def go(s, d, n): s.ok.append(s.c.step_go(d, n, getattr(s, "seen", s.c.step_stops()))); s.__dict__.pop("seen", None)
    def finger(s): s.c.step_stop(); s.c.link_pause(ctypes.c_int64(0))      # as drive_touch() while a step is on
def run(script, secs, each=None, **k):      # script: [(s after S, what(her))]
    h = Her()
    def e(): h.each(); each and each(h)
    go([(S + t, lambda f=f: f(h)) for t, f in [(-.6, lambda h: h.c.t_put())] + script], S + secs, each=e, **k); return h
t_ = lambda: W.us / 1e6 - S
def way(t0=0, t1=99): q = [q for q in W.trail if S + t0 <= q[0] <= S + t1]; return round(sum(math.hypot(b[1] - a[1], b[2] - a[2]) + abs(b[3] - a[3]) for a, b in zip(q, q[1:])), 3)      # mm + degrees, every bit of it
still_from = lambda t: all(abs(q[4]) < 2 for q in W.trail if q[0] > S + t)
ORDERS = ["d,100,0,1", "d,100,0,2", "d,-60,0,2", "d,0,100,1", "d,100,0,5", "d,100,0,%d" % (2 + 8 * 25), "r,1,0,0,300,0", "r,2,0,0,300,0", "g,1,300,0", "g,2,300,100", "h,1", "h,2"]      # every way a phone can move her
name = {"d": "stick", "r": "line", "g": "go there", "h": "into the dock"}

# ---- who has the sticks ----
for m in ORDERS:
    push = m[0] == "d"
    do = lambda h: h.push.__setitem__(5, m) if push else setattr(h, "a", h.say(m))
    h = run([(0, do)], 4); moved = way(); check("arrows closed, %s (%s): she goes" % (name[m[0]], m), moved > 50 and h.last.get("scr") in (None, 0) and not h.last["no"], "%.0f" % moved)
    h = run([(-.2, Her.open), (0, do)], 4); check("  arrows open: 0 mm", way() == 0 and h.last.get("scr") == 1 and (push or h.a["no"] == 1) and h.nav() == "none", "%.1f" % way(), h.last if way() else "")
h = run([(0, Her.open), (1, lambda h: setattr(h, "a", h.say("p"))), (2, lambda h: h.open(False)), (2.1, lambda h: setattr(h, "b", h.say("p"))), (3, lambda h: setattr(h, "r", h.say("r,1,0,0,300,0")))], 6); check("closed again: a phone may drive her", h.a.get("scr") == 1 and h.b.get("scr") == 0 and not h.r["no"] and way(3) > 50)

# ---- a phone pushes all the time while steps are driven ----
for what, m in (("crawl", "d,100,0,1"), ("fast", "d,100,40,%d" % (2 + 8 * 25)), ("safety off", "d,100,0,5")):
    h = run([(-.5, Her.open), (0, lambda h: h.push.__setitem__(5, m)), (.3, lambda h: h.push.__setitem__(6, m)), (1, lambda h: h.go(FWD, 100)), (6, lambda h: h.go(LEFT, 90)), (11, lambda h: h.go(BACK, 100))], 16); e = h.ended
    check("two phones push (%s), her own steps go as ever" % what, h.ok == [True] * 3 and [q[1] for q in e] == ["done"] * 3 and abs(e[0][4] - 100) < 10 and abs(e[1][6] - 90) < 5, [(round(q[0], 1),) + q[1:4] for q in e])
    got = [round(way(a + .5, b), 2) for a, b in ((-.5, 1), (e[0][0], 6), (e[1][0], 11), (e[2][0], 16))] if len(e) == 3 else [99]; check("  and 0 mm in between", got == [0] * 4, got)
# the finger after a step: her body still listens to sticks for 1.5 s, so the screen only takes it for a tap. A stick in there set her off under it
most = 0
for after in (.45, .7, 1.0, 1.4):
    for late in (0, .007, .014, .02):
        def each(h):
            if h.ended and not hasattr(h, "p") and t_() >= h.ended[0][0] + after: h.p = t_(); h.push[5] = "d,100,0,2"
        h = run([(-.5, Her.open), (0, lambda h: h.go(FWD, 100))], 7, each=each); most = max(most, way(h.p))
check("a stick 0 to 20 ms before a finger lands, 0.45 to 1.4 s after a step: 0 mm under it", most == 0, "%.1f mm" % most)

# ---- her screen takes the sticks while a phone drives ----
for what, m in (("crawl", "d,100,0,1"), ("200 mm/s", "d,100,0,2"), ("500 mm/s, safety off", "d,100,0,%d" % (6 + 8 * 25))):
    h = run([(0, lambda h: h.push.__setitem__(5, m)), (2, Her.open)], 6); far = way(2); check("she's driven (%s) as the arrows open: stops at once" % what, 0 < far < (40 if "500" not in what else 130) and still_from(2.6), "%.0f mm more" % far)
h = run([(-.5, Her.open), (0, lambda h: h.push.__setitem__(5, "d,100,0,1")), (2, lambda h: h.open(False)), (5, lambda h: h.push.__setitem__(5, "d,0,0,1")), (5.3, lambda h: h.push.__setitem__(5, "d,100,0,1"))], 7)
check("the arrows close while a phone still pushes: she stays until that stick was let go", way(0, 5.3) == 0 and way(5.3) > 50, "%.0f, then %.0f" % (way(0, 5.3), way(5.3)))
h = run([(-.5, Her.open), (0, lambda h: h.push.__setitem__(5, "d,100,0,1")), (2, lambda h: (h.push.clear(), h.open(False))), (4, lambda h: h.push.__setitem__(6, "d,100,0,1"))], 6); check("  another phone may", way(0, 4) == 0 and way(4) > 50)

# ---- a phone's Stop ----
for t in (.02, .1, .3, 1.5):
    h = run([(-.5, Her.open), (0, lambda h: h.go(FWD, 300)), (t, lambda h: (setattr(h, "x", W.x), h.say("s")))], t + 5); check("a phone's Stop %.2f s into a step: over, she stands" % t, h.info()[0] == "touched" and W.x - h.x < 20 and still_from(t + .6) and h.last["scr"] == 1, h.info(), "%.0f mm more" % (W.x - h.x))
h = run([(-.5, Her.open), (0, lambda h: h.go(FWD, 300)), (1, lambda h: h.say("s")), (3.5, lambda h: h.go(FWD, 100))], 9); check("  and the next step goes", [q[1] for q in h.ended] == ["touched", "done"], h.ended)

for t in (.9, .5, .05, 0):
    h = run([(-1.5, Her.open), (-1, Her.tap), (-t, lambda h: h.say("s")), (0, lambda h: h.go(FWD, 300)), (4, Her.tap), (5, lambda h: h.go(FWD, 100))], 10)
    check("a phone's Stop %.2f s before a step starts, after the last tap: 0 mm" % t, h.ok[0] is False and way(-1, 5) < .1, h.ok, "%.0f mm" % way(-1, 5)); check("  tapped again: she goes", h.ok[1] and [q[1] for q in h.ended] == ["done"] and way(5) > 90, h.ended)

# ---- a phone's order that was already past the check as the arrows opened ----
for m in ORDERS:
    for n in (1, 2):
        def order(h): h.v("opens_in").value = n; h.a = h.say(m)
        h = run([(0, order), (4, lambda h: h.go(FWD, 100))], 9); check("%s (%s), the arrows open %s: she stays" % (name[m[0]], m, "before it's carried out" if n == 1 else "right after"), h.a["scr"] == 1 and way(0, 4) < .1 and h.nav() in ("none", "stopped"), "%.0f mm" % way(0, 4), h.nav())
        if m in ("d,100,0,2", "r,1,0,0,300,0"): check("  her own step goes after it", [q[1] for q in h.ended] == ["done"], h.ended)

# ---- the steps, over the real link ----
for what, d, n in (("10 cm", FWD, 100), ("50 cm", FWD, 500), ("20 cm back", BACK, 200), ("90 degrees to her left", LEFT, 90), ("180 to her right", RIGHT, 180)):
    h = run([(-.5, Her.open), (0, lambda h: h.go(d, n))], 9); real = W.x if d < LEFT else W.h; want = n if d in (FWD, LEFT) else -n
    check(what, h.info()[0] == "done" and abs(real - want) < (10 if d < LEFT else 5) and still_from(h.ended[0][0] + .5), h.info(), "%.1f" % real)
h = run([(-.5, Her.open), (0, lambda h: h.go(FWD, 500)), (1.5, lambda h: (setattr(h, "x", W.x), h.finger()))], 6); check("a finger: over", h.info()[0] == "touched" and W.x - h.x < 20 and still_from(2), "%.0f mm more" % (W.x - h.x))
h = run([(-.5, Her.open), (0, lambda h: h.go(FWD, 500)), (1.5, lambda h: h.open(False) or h.c.step_stop())], 6); check("the screen closes: over", h.info()[0] == "touched" and still_from(2))
h = run([(-.5, Her.open), (0, lambda h: h.go(FWD, 500))], 9, desk=(-500, -500, 265, 500)); check("an edge: over, she says which", h.info()[0] == "blocked" and h.info()[1] in (1, 2) and not W.fell and way(h.ended[0][0] + .5) < .1, h.info())
h = run([(-.5, Her.open), (0, lambda h: h.go(FWD, 500)), (1.5, lambda h: setattr(h.v("touch_ok"), "value", 0))], 6); check("the touch chip goes silent: over", h.info()[:2] == ("lost", 8) and still_from(2), h.info())
h = run([(-.5, Her.open), (0, lambda h: h.go(FWD, 500)), (1.5, lambda h: setattr(h.v("cut"), "value", 1))], 6); check("the wire is off: over in 0.4 s, also without one heartbeat", h.info()[0] == "lost" and h.ended[0][0] < 1.95 and still_from(2.1), h.ended)
h = run([(-.5, Her.open), (0, lambda h: h.go(FWD, 500)), (1.5, lambda h: setattr(h.v("cut"), "value", 1)), (3, lambda h: setattr(h.v("cut"), "value", 0))], 7); check("  back after 1.5 s: she stays", h.info()[0] == "lost" and way(2.3) == 0, way(2.3))

# ---- an old stop never ends what comes after it ----
got = []
for n in range(0, 14):
    h = run([(0, lambda h: (setattr(h.v("no_sticks"), "value", n), h.say("s"))), (.12, lambda h: setattr(h, "a", h.say("r,1,0,0,200,0")))], 9)
    if h.a["no"] or abs(W.x - 200) > 25: got.append((n, "%.0f mm" % W.x))
check("Stop, then a line 0.12 s later, while 0 to 13 stick messages get lost: she drives all of it", not got, got)
sim_fifi.finish()
