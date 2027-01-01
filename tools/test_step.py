"""One step from her own screen: her real program (firmware/) and the display's real head/main/step.c together.
   python3 tools/test_step.py [-v]      -v: where she ended up each time. REAL=1: her measured, uneven motors"""
import ctypes, itertools, subprocess, tempfile
B = tempfile.mkdtemp()
from sim_fifi import *
import sim_fifi
subprocess.run([FW + "/../head/sim/step/build.sh", B], check=True)
S = 8.0; REAL_ = bool(os.environ.get("REAL"))
FWD, BACK, LEFT, RIGHT = range(4); WHAT = ["none", "on", "done", "touched", "blocked", "lost"]
so_n = itertools.count(); broken = []
class Head:
    """Plays link.c: reads the shared memory every ~23 ms while driving, tells step.c, passes its sticks on one round later."""
    def __init__(s):
        so = "%s/step%d.so" % (B, next(so_n)); subprocess.run(["cp", B + "/step.so", so]); s.c = ctypes.CDLL(so); s.c.step_go.restype = s.c.step_held.restype = ctypes.c_bool      # own copy = fresh variables
        s.next = 0; s.beat = None; s.good_t = s.beat_t = s.fed = -1e9; s.cut = s.deaf = s.frozen = False; s.starting = 0
        s.ok = []; s.ended = []; s.max_gap = 0; s.was = 0
    def v(s, n, t=ctypes.c_int): return t.in_dll(s.c, n)
    def info(s): a = (ctypes.c_int * 3)(); s.c.t_info(a); return WHAT[a[0]], a[1], a[2]
    def clock(s): s.v("now_us", ctypes.c_int64).value = W.us
    def go(s, d, n): s.clock(); s.ok.append(s.c.step_go(d, n)); s.see(); return s.ok[-1]
    def stop(s): s.clock(); s.c.step_stop(); s.see()
    def see(s):
        w = s.info()
        if w[0] not in ("none", "on") and s.was == "on": s.ended.append((W.us / 1e6,) + w + (W.x, W.y, W.h))
        s.was = w[0]
    def each(s):
        if W.done < s.next: return
        try: s.round()
        except Exception as e: broken.append(repr(e)); raise
    def round(s):
        s.clock(); us = W.us; good = not s.cut
        s.next = W.done + 1000 * (23 if good and us - s.v("drv_at", ctypes.c_int64).value < 1e6 else 53)
        if good:
            s.good_t = us
            if M[2] != s.beat and not s.frozen: s.beat, s.beat_t, news = M[2], us, True
            else: news = False
            x, y, h = struct.unpack_from("<hhh", M, 10); v = M[19] - 256 if M[19] > 127 else M[19]
            s.b = [0, 1, M[3], M[9], s.starting, x, y, h, v * 4]
        else: news = False; s.b[1] = 0
        s.b[0] = int(us - s.good_t <= 1e6 and us - s.beat_t < (15e6 if s.b[2] == hl.ROUTE else 3e6))
        send = s.v("drv_fresh").value and good and us - s.v("drv_at", ctypes.c_int64).value < 150000; f = [s.v("drv_" + k).value for k in ("t", "s", "mode")]; s.v("drv_fresh").value = 0
        s.c.t_body(*s.b)
        if news or us - s.fed >= 50000: s.fed = us; s.c.t_feed(int(news))
        if send: frame(*f)
        s.see()
def run(script, secs=14, head=None, **k):      # script: [(s after S, what(head))]
    h = head or Head(); more = k.pop("each", None)
    def each(): h.each(); more and more(h)
    go([(S + t, lambda f=f: f(h)) for t, f in script], S + secs, each=each, **k)
    return h
def one(d, n, secs=14, more=(), **k): return run([(0, lambda h: h.go(d, n))] + list(more), secs, **k)
near = lambda a, b, by: abs(a - b) <= by
stands = lambda: abs(W.vl) < 1 and abs(W.vr) < 1
still_from = lambda t: max([q[0] for q in W.trail if abs(q[4]) > 2] + [0]) <= t
far = lambda a, b: math.hypot(a[1] - b[1], a[2] - b[2])
def clean(h): return h.v("ends").value == len(h.ended)      # every end: 255 once

# ---- how far ----
MM, DEG = (15, 8) if REAL_ else (10, 5)
for name, d, n in [("forward", FWD, a) for a in (100, 300, 500)] + [("back", BACK, a) for a in (100, 200)]:
    h = one(d, n); want = n if d == FWD else -n
    check("%s %d cm" % (name, n / 10), h.ok == [True] and h.info()[0] == "done" and near(W.x, want, MM) and near(W.y, 0, MM) and near(W.h, 0, 3) and stands() and clean(h) and clips() == ["fifi"], "x %.1f y %.1f h %.1f, %s, %.1f s" % (W.x, W.y, W.h, h.info(), h.ended[0][0] - S if h.ended else -1), clips())
for name, d, n in [(a, b, n) for n in (45, 90, 180) for a, b in (("left", LEFT), ("right", RIGHT))]:
    h = one(d, n); want = n if d == LEFT else -n
    check("%s %d degrees" % (name, n), h.ok == [True] and h.info()[0] == "done" and near(W.h, want, DEG) and math.hypot(W.x, W.y) < 10 and clean(h), "h %.1f, moved %.1f mm, %s, %.1f s" % (W.h, math.hypot(W.x, W.y), h.info(), h.ended[0][0] - S if h.ended else -1))
h = one(LEFT, 45); check("left = her own left: heading goes up", W.h > 30 and struct.unpack_from("<h", M, 14)[0] > 300, struct.unpack_from("<h", M, 14)[0])
# a start at any heading, also across 180: along her heading, not along x
h = run([(0, lambda h: h.go(LEFT, 135)), (5, lambda h: h.go(FWD, 300)), (11, lambda h: h.go(LEFT, 90)), (16, lambda h: h.go(BACK, 100))], 22)
a = math.radians(135); b = math.radians(225)
check("turned, forward, turned over 180, back", [e[1] for e in h.ended] == ["done"] * 4 and near(W.h, 225, 2 * DEG + 2) and math.hypot(W.x - 300 * math.cos(a) + 100 * math.cos(b), W.y - 300 * math.sin(a) + 100 * math.sin(b)) < (60 if REAL_ else 35), "x %.0f y %.0f h %.0f" % (W.x, W.y, W.h), [e[1:4] for e in h.ended])

# ---- refused ----
h = run([(0, lambda h: [h.go(*a) for a in ((FWD, 510), (FWD, 501), (BACK, 210), (LEFT, 181), (RIGHT, 181), (FWD, 0), (LEFT, 0), (BACK, -50), (4, 90), (-1, 90))])], 3)
check("too much, nothing, no such direction: refused, nothing sent", not any(h.ok) and len(h.ok) == 10 and h.v("drv_n").value == 0 and h.info()[0] == "none" and W.x == 0, h.ok)
def refused(what, before=lambda h: None, script=(), t=0, **k):
    h = run(list(script) + [(t, lambda h: (before(h), h.go(FWD, 100)))], t + 3, **k); x = at(S + t)
    check("%s: refused" % what, h.ok == [False] and h.v("drv_n").value == 0 and h.info()[0] == "none", h.ok, h.info())
refused("a trip on the map", lambda h: setattr(h.v("nav"), "value", 1))
refused("touch chip silent", lambda h: setattr(h.v("touch_ok"), "value", 0))
refused("a start on its way", lambda h: (setattr(h, "starting", 1), h.round()))
refused("offline", script=[(0, lambda h: setattr(h, "cut", True))], t=2)
refused("a route drives her", script=[(0, lambda h: route([(0, 0), (500, 0)]))], t=2)
refused("an emote", script=[(0, lambda h: tap())], t=1.7)
refused("a phone drives her", script=[(t - S, lambda h, f=f: f()) for t, f in sticks(S, S + 3, 60, 0)], t=2)
refused("battery low", script=[(0, lambda h: setattr(W, "volt", 6.3))], t=11)
h = one(FWD, 300, 10, [(1, lambda h: h.go(LEFT, 90))]); check("a step while one is on: refused, the first goes on", h.ok == [True, False] and near(W.x, 300, MM) and abs(W.h) < 3, h.ok, "x %.0f h %.1f" % (W.x, W.h))

# ---- what stops her ----
for d in (200, 265):
    h = one(FWD, 500, desk=(-500, -500, d, 500)); check("edge at %d mm, 50 cm asked" % d, not W.fell and h.info()[0] == "blocked" and h.info()[1] in (1, 2) and stands() and clean(h), h.info(), W.fell, "x %.0f" % W.x)
h = one(FWD, 500, 20, [(4, lambda h: h.go(FWD, 100)), (9, lambda h: h.go(LEFT, 90)), (14, lambda h: h.go(BACK, 100))], desk=(-500, -500, 265, 500)); e = h.ended
check("  then: forward and turning say the edge again, soon; back works", h.ok == [True] * 4 and [q[1] for q in e] == ["blocked"] * 3 + ["done"] and e[1][2] in (1, 2) and e[2][2] in (1, 2) and e[1][0] - S - 4 < 2.5 and e[2][0] - S - 9 < 2.5 and near(W.x, e[0][4] - 100, MM + 10), [(round(q[0] - S, 1),) + q[1:3] for q in e], "x %.0f" % W.x)
h = one(FWD, 500, 12, [(3.5, lambda h: h.go(BACK, 100))], desk=(-500, -500, 265, 500)); check("  back soon after the stop: goes", [q[1] for q in h.ended] == ["blocked", "done"] and not W.fell and W.x < h.ended[0][4] - 80, h.ok, [q[1:4] for q in h.ended], "x %.0f" % W.x)
h = one(FWD, 500, boxes=[(215, -60, 300, 60)]); check("a box 15 cm ahead", h.info()[:2] == ("blocked", 3) and W.hits == 0 and stands() and clean(h), h.info(), "x %.0f, bumped %d" % (W.x, W.hits))
h = one(FWD, 500, 12, [(3.6, lambda h: h.go(FWD, 100)), (7, lambda h: h.go(LEFT, 90))], boxes=[(215, -60, 300, 60)]); check("  again: blocked again, soon; turning away works", [q[1:3] for q in h.ended] == [("blocked", 3), ("blocked", 3), ("done", 0)] and h.ended[1][0] - S - 3.6 < 2.5 and near(W.h, 90, DEG + 3) and W.hits == 0, h.ok, [(round(q[0] - S, 1),) + q[1:4] for q in h.ended])
lo = [(250, 50, 330, 160)]; h = one(FWD, 500, boxes=lo, low=lo); check("a low thing at her left corner", h.info()[:2] == ("blocked", 13) and W.hits == 0, h.info())
h = one(FWD, 500, stuck=True); check("wheels blocked: ends by itself", h.info()[0] == "blocked" and h.info()[1] == 4 and stands() and h.ended[0][0] - S < 13, h.info(), "%.1f s" % (h.ended[0][0] - S if h.ended else -1))
h = one(LEFT, 90, stuck=True); check("  turning too", h.info()[:2] == ("blocked", 4), h.info())
def lift(h): W.held = True; W.roll = 25
h = one(FWD, 500, 10, [(1.5, lift)]); check("lifted (her corners may say it first)", h.info()[0] == "blocked" and h.info()[1] in (1, 2, 5) and clean(h), h.info())
h = one(FWD, 500, 6, [(-1, lift)]); check("  in a hand before she goes: says so, doesn't drive", h.info()[0] in ("blocked", "lost") and h.ended[0][0] - S < 1.5 and max(W.duty.values(), default=0) == 0, h.info(), "%.1f s" % (h.ended[0][0] - S if h.ended else -1))
h = one(FWD, 500, 10, [(1, lambda h: setattr(W, "volt", 6.0))]); check("battery sagging", h.info()[:2] == ("blocked", 6), h.info())
h = one(FWD, 500, 8, [(-1, lambda h: setattr(W, "blind", True))]); check("sensors dead: her own 0.4 s, then over", h.info()[:2] == ("blocked", 7) and abs(W.x) < 50 and clean(h), h.info(), "x %.0f" % W.x)
# the distance never gets there, and her own checks don't see why (an encoder disc fell off, say): the time is up
class Numb(Head):      # her x, y, heading stay what they were
    def round(s): keep = bytes(M[10:16]); M[10:16] = s.__dict__.setdefault("pose", keep) if W.us > S * 1e6 else keep; Head.round(s); M[10:16] = keep
for d, n, most in ((FWD, 100, 3 + 2 * 1.0), (LEFT, 45, 3 + 2 * .75)):
    h = one(d, n, 12, head=Numb()); t = h.ended[0][0] - S if h.ended else 99; check("the distance never changes: over by time", h.info()[0] == "blocked" and most - .1 < t < most + .7 and stands() and still_from(S + t + .5), h.info(), "%.1f s" % t)

# ---- a finger ----
for t in (.005, .05, .1, .15, .2, .25, .3, .4, .5, 1.5):
    for d, n in ((FWD, 300), (LEFT, 90)):
        h = one(d, n, t + 6, [(t, Head.stop)]); a, b = at(S + t), (0, W.x, W.y, W.h)
        ok = far(a, b) < 20 and abs(W.h - a[3]) < 15 and h.info()[0] == "touched" and still_from(S + t + .5) and stands() and clean(h)
        if not ok or t in (.005, .05, .5) and d == FWD: check("stopped after %.0f ms" % (1000 * t), ok, h.info(), "%.1f mm, %.1f deg more" % (far(a, b), W.h - a[3]))
h = one(FWD, 300, 8, [(1, lambda h: (h.stop(), cmd(hl.CMD_PAUSE)))]); check("a finger as on her: stop + PAUSE", h.info()[0] == "touched" and W.x < 110 and clips() == ["fifi", "fi_q"], h.info(), "x %.0f" % W.x, clips())
for n, d, t in [(n, d, t) for n, d in ((100, FWD), (45, LEFT)) for t in (1.9, 2.2, 2.5, 3.0)]:
    h = one(FWD, 300, t + 8, [(1, lambda h: (h.stop(), cmd(hl.CMD_PAUSE))), (t, lambda h: (setattr(h, "from_", (W.x, W.h)), h.go(d, n)))]); x, a = h.from_
    check("  %s again %.1f s after it: goes" % ("forward" if d == FWD else "left", t - 1), h.ok == [True, True] and h.info()[0] == "done" and near(W.x - x, n if d == FWD else 0, MM) and near(W.h - a, n if d == LEFT else 0, DEG), h.info(), "%.0f mm %.0f deg" % (W.x - x, W.h - a))
h = one(FWD, 300, 8, [(1, lambda h: cmd(hl.CMD_STOP))]); check("her body heard a stop the screen doesn't know of", h.info()[0] == "touched" and W.x < 110, h.info(), "x %.0f" % W.x)
h = run([(0, Head.stop)], 3); check("a stop with no step on: nothing is sent", h.v("drv_n").value == 0 and h.info()[0] == "none")
h = one(FWD, 100, 8, [(5, Head.stop)]); check("  after one that's done: stays done", h.info()[0] == "done" and clean(h), h.info())
# exactly while step_feed() runs: at each place where another task can get in between
for k in (1, 2, 21, 22, 41, 42, 61, 62):
    h = Head(); h.v("stop_at").value = 0
    h = one(FWD, 300, 8, [(.02, lambda h: setattr(h.v("stop_at"), "value", k))], head=h); e = h.ended[0] if h.ended else None
    check("a finger inside step_feed(), place %d: the stop wins" % k, e and e[1] == "touched" and h.v("drv_mode").value == 255 and clean(h) and abs(W.x - e[4]) < 20 and still_from(e[0] + .5), e and "after %.2f s, %.0f mm more" % (e[0] - S, W.x - e[4]))

# ---- nobody could stop her, or she's gone ----
def stops_in(t): return max([q[0] for q in W.trail if abs(q[4]) > 2 or abs(q[3] - W.h) > .5] + [0]) - S - t
for d, n in ((FWD, 500), (LEFT, 180)):
    h = one(d, n, 8, [(1.5, lambda h: setattr(h.v("touch_ok"), "value", 0))]); check("the touch chip goes silent", h.info()[0] == "lost" and h.info()[1] == 8 and stops_in(1.5) < .4 and stands() and clean(h), h.info(), "stands after %.2f s" % stops_in(1.5))
    h = one(d, n, 8, [(1.5, lambda h: setattr(h, "frozen", True))]); check("no heartbeat any more", h.info()[:2] == ("lost", 0) and stops_in(1.5) < .4 and stands() and clean(h), h.info(), "stands after %.2f s" % stops_in(1.5))
    # the wire itself: nothing of ours reaches her, her own 300 ms rule (FRAME_MS) + braking
    h = one(d, n, 8, [(1.5, lambda h: setattr(h, "cut", True))]); check("the wire is off", h.info()[:2] == ("lost", 0) and h.ended[0][0] - S - 1.5 < .4 and stops_in(1.5) < .5 and stands(), h.info(), "stands after %.2f s" % stops_in(1.5))
    h = one(d, n, 12, [(1.5, lambda h: setattr(h, "cut", True)), (1.7, lambda h: setattr(h, "cut", False))]); check("  off for 0.2 s only: goes on, gets there", h.info()[0] == "done" and (near(W.x, 500, MM) if d == FWD else near(W.h, 180, DEG)), h.info(), "x %.0f h %.0f" % (W.x, W.h))
    h = one(d, n, 12, [(1.5, lambda h: setattr(h, "cut", True)), (3, lambda h: setattr(h, "cut", False))]); check("  back after 1.5 s: the step stays over", h.info()[0] == "lost" and still_from(S + 2.1), h.info())
h = one(FWD, 300, 6, [(-.2, lambda h: setattr(h, "frozen", True))]); check("silent before she goes: over in ~1 s", h.ok == [True] and h.info()[0] == "lost" and h.ended[0][0] - S < 1.3 and still_from(S + h.ended[0][0] - S + .5), h.info(), "%.2f s" % (h.ended[0][0] - S if h.ended else -1))

# ---- the next one ----
def then(h):      # as soon as the first is done, wait, then the second
    if len(h.ended) == 1 and len(h.ok) == 1 and W.us / 1e6 >= h.ended[0][0] + wait: h.from_ = W.x, W.h; h.go(d2, n2)
for d2, n2 in ((FWD, 100), (LEFT, 90)):
    got = []
    for wait in (0, .1, .3, .5, .8, 1.0, 1.2, 1.3, 1.4, 1.45, 1.5, 1.55, 1.6, 1.8, 2.0, 2.2, 2.5):
        h = one(FWD, 100, 14, each=then); x, a = h.from_
        if not (h.ok == [True, True] and [q[1] for q in h.ended] == ["done"] * 2 and (near(W.x - x, n2, MM + 3) if d2 == FWD else near(W.h - a, n2, DEG))): got.append((wait, h.ok, h.info(), round(W.x - x), round(W.h - a)))
    check("another step 0 to 2.5 s after one that's done (%s): goes" % ("forward" if d2 == FWD else "left"), not got, got)

h = Head(); check("the arrows hold the sticks only while they're open", not h.c.step_held() and (h.c.step_hold(True), h.c.step_held())[1] and (h.c.step_hold(False), not h.c.step_held())[1])
check("nothing broke in the test itself", not broken, broken[:3])
sim_fifi.finish()
