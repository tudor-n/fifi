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
        s.next = 0; s.beat = None; s.good_t = s.beat_t = s.fed = -1e9; s.cut = s.deaf = s.frozen = False; s.starting = 0; s.held_up = s.bad_reads = s.bad_writes = s.lose_stop = 0; s.every = 0      # held_up: no rounds until then [us]. The next n reads / stick writes fail. lose_stop: n reads from the first one with a 255 waiting. every: each n-th read
        s.rounds = 0; s.ok = []; s.ended = []; s.max_gap = 0; s.was = 0
    def v(s, n, t=ctypes.c_int): return t.in_dll(s.c, n)
    def info(s): a = (ctypes.c_int * 3)(); s.c.t_info(a); return WHAT[a[0]], a[1], a[2]
    def clock(s): s.v("now_us", ctypes.c_int64).value = W.us
    def go(s, d, n): s.clock(); s.ok.append(s.c.step_go(d, n, s.c.step_stops())); s.see(); return s.ok[-1]
    def stop(s): s.clock(); s.c.step_stop(); s.see()
    def see(s):
        w = s.info()
        if w[0] not in ("none", "on") and s.was == "on": s.ended.append((W.us / 1e6,) + w + (W.x, W.y, W.h))
        s.was = w[0]
    def each(s):
        if W.done < s.next or W.us < s.held_up: return
        try: s.round()
        except Exception as e: broken.append(repr(e)); raise
    def round(s):
        s.clock(); us = W.us; s.rounds += 1
        if s.lose_stop and s.v("drv_fresh").value and s.v("drv_mode").value == 255: s.bad_reads, s.lose_stop = s.lose_stop, 0
        good = not s.cut and not s.bad_reads and not (s.every and s.rounds % s.every == 0); s.bad_reads -= s.bad_reads > 0
        s.next = W.done + 1000 * (23 if good and us - s.v("drv_at", ctypes.c_int64).value < 1e6 else 53)
        if good:
            s.good_t = us
            if M[2] != s.beat and not s.frozen: s.beat, s.beat_t, news = M[2], us, True
            else: news = False
            x, y, h = struct.unpack_from("<hhh", M, 10); v = M[19] - 256 if M[19] > 127 else M[19]
            s.b = [0, 1, M[3], M[9], s.starting, x, y, h, v * 4]
        else: news = False; s.b[1] = 0
        s.b[0] = int(us - s.good_t <= 1e6 and us - s.beat_t < (15e6 if s.b[2] == hl.ROUTE else 3e6))
        f = [s.v("drv_" + k).value for k in ("t", "s", "mode")]; stop = f[2] == 255
        send = s.v("drv_fresh").value and good and (stop or us - s.v("drv_at", ctypes.c_int64).value < 150000)
        if not stop: s.v("drv_fresh").value = 0
        s.c.t_body(*s.b)
        if news or us - s.fed >= 50000: s.fed = us; s.c.t_feed(int(news))
        if send and s.bad_writes: s.bad_writes -= 1
        elif send:
            frame(*f)
            if stop and s.v("drv_mode").value == 255: s.v("drv_fresh").value = 0      # it waits until it's written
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
refused("an update comes in", lambda h: setattr(h.v("updating"), "value", 1))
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
for d, n in ((FWD, 100), (FWD, 500), (BACK, 100), (BACK, 200), (LEFT, 45), (RIGHT, 180)):
    h = one(d, n, 12, head=Numb()); t = h.ended[0][0] - S if h.ended else 99; gone = abs(W.x) if d < LEFT else abs(W.h)
    check("her place never changes (%s %d): over 1.5 s after she set off" % (("forward", "back", "left", "right")[d], n), h.info()[:2] == ("blocked", 4) and 1.5 < t < 2.2 and gone < (180 if d < LEFT else 110) and stands() and still_from(S + t + .5) and clean(h), h.info(), "%.1f s, really %.0f" % (t, gone))
class Astray(Head):      # it changes, but she gets no nearer
    def round(s):
        keep = bytes(M[10:16])
        if W.us > S * 1e6: struct.pack_into("<hhh", M, 10, 0, 5 * (W.us // 500000 % 2), 0)
        Head.round(s); M[10:16] = keep
for d, n, most in ((FWD, 100, 3 + 2 * 1.0), (LEFT, 45, 3 + 2 * .75)):
    h = one(d, n, 12, head=Astray()); t = h.ended[0][0] - S if h.ended else 99; check("her place changes, never nearer: the time is up", h.info()[:2] == ("blocked", 4) and most - .1 < t < most + .2 and stands(), h.info(), "%.1f s" % t)
# the Pico's own stuck check (nose up: she stops and wiggles) takes a while and must not end the step
def turned(h, t=0): q = [abs(q[3] - at(S + t)[3]) for q in W.trail if q[0] > S + t]; return max(q)      # deg, the most she was ever off her heading at the start
CORNERS = [(f, l) for f in (80, -59) for l in (59, -59)]      # her shell, from the middle between her wheels
def swept(t=0):      # mm: how far a corner of her shell got from where it was at the start
    p = lambda q, c: (q[1] + c[0] * math.cos(math.radians(q[3])) - c[1] * math.sin(math.radians(q[3])), q[2] + c[0] * math.sin(math.radians(q[3])) + c[1] * math.cos(math.radians(q[3])))
    a = at(S + t); return max(math.dist(p(q, c), p(a, c)) for q in W.trail if q[0] >= S + t for c in CORNERS)
for pit in (2.0, 2.5, 3.0):      # from 1 s on: what her nose does at switch-on is level to her
    for d, n in ((FWD, 500), (FWD, 300)):
        h = one(d, n, 20, [(1, lambda h: setattr(W, "pitch", pit))]); check("nose up %.1f deg, %d cm, she wiggles, all fine: goes on to the end" % (pit, n / 10), h.info()[0] == "done" and near(W.x, n, 25) and 5 < turned(h) < 25, h.info(), "x %.0f, %.1f s, at most %.1f deg off" % (W.x, h.ended[0][0] - S if h.ended else -1, turned(h)))
# one wheel blocked. Going back she'd turn round and round, and nothing of hers looks for an edge then. Forward her own steering keeps her
# within ~20 deg, she swings there with all her stops on until the time is up
def one_wheel(w, d, n, first=0):
    t = 5 if first else 0; each = lambda h: W.us > (S + t - .2) * 1e6 and setattr(W, w, 0.0)
    return run(([(0, lambda h: h.go(LEFT if first > 0 else RIGHT, abs(first)))] if first else []) + [(t, lambda h: h.go(d, n))], t + 12, each=each), t
for side, w in (("left", "vl"), ("right", "vr")):
    for d, n in ((FWD, 300), (BACK, 200)):
        for first in (0, 179, -179):      # from her switch-on heading, and across 180 / -180, where her own number jumps
            h, t = one_wheel(w, d, n, first); e = h.ended[-1]
            check("only the %s wheel blocked, %s%s: %s" % (side, ("forward", "back")[d], ", from %d deg" % first if first else "", "over at ~15 deg" if d == BACK else "over by time"), len(h.ended) == 1 + bool(first) and e[1:3] == ("blocked", 4) and (15 <= turned(h, t) < 30 and e[0] - S - t < 2 if d == BACK else turned(h, t) < 30) and stands() and still_from(e[0] + .5) and clean(h), h.info(), "%.1f s, %.0f deg off, a corner of her got %.0f mm away" % (e[0] - S - t, turned(h, t), swept(t)))
    h = one(LEFT, 90, 16, each=lambda h: W.us > (S - 1) * 1e6 and setattr(W, w, 0.0)); check("only the %s wheel blocked, turning: ends by itself" % side, h.info()[0] in ("blocked", "done") and stands() and clean(h) and h.ended[0][0] - S < 7, h.info(), "%.1f s, x %.0f y %.0f h %.0f" % (h.ended[0][0] - S if h.ended else -1, W.x, W.y, W.h))
# good steps back stay far from those 15 deg: wheels that slip on the mat (she gets 90 % of what they count), one that sticks at first
for n in (100, 200):
    h = one(BACK, n, slip=.9); check("back %d cm, wheels slip: no early end" % (n / 10), h.info()[0] == "done" and near(W.x, -.9 * n, MM) and turned(h) < 5, h.info(), "x %.0f, at most %.1f deg off" % (W.x, turned(h)))
    for side, w in (("left", "vl"), ("right", "vr")):
        for late in (.1, .2):
            t = []      # when the other wheel set off
            def each(h):
                if not t and max(abs(W.vl), abs(W.vr)) > 5 and W.us > S * 1e6: t.append(W.us)
                if W.us > S * 1e6 and (not t or W.us < t[0] + late * 1e6): setattr(W, w, 0.0)
            h = one(BACK, n, each=each); check("back %d cm, %s wheel starts %.1f s late: no early end" % (n / 10, side, late), t and h.info()[0] == "done" and near(W.x, -n, MM) and turned(h) < 12, h.info(), "x %.0f, at most %.1f deg off" % (W.x, turned(h)))
# good straight steps along that jump
for first in (179, -179):
    for d, n in ((FWD, 300), (BACK, 200)):
        h = run([(0, lambda h: h.go(LEFT if first > 0 else RIGHT, abs(first))), (5, lambda h: h.go(d, n))], 12); a = at(S + 5); check("%s from %d deg: there" % (("forward", "back")[d], first), [e[1] for e in h.ended] == ["done"] * 2 and near(far(a, (0, W.x, W.y)), n, MM) and turned(h, 5) < 5, h.info(), "at most %.1f deg off" % turned(h, 5))

# "something in front" for a single heartbeat (she says so for 10 ms as she sets off), read again and again: two heartbeats count, not two reads
class Ghost(Head):
    def round(s):
        on = S + 1 < W.us / 1e6 < S + 1 + s.long; was = M[9]
        if on: M[9] = 3
        Head.round(s); s.frozen = on and s.freeze
        if on: M[9] = was
for long, freeze, want in ((.14, True, "done"), (.2, False, "blocked")):
    h = Ghost(); h.long, h.freeze = long, freeze; h = one(FWD, 300, 10, head=h); check("something in front, %s: %s" % ("one heartbeat, read 3 times" if freeze else "heartbeat after heartbeat", "goes on" if freeze else "over"), h.info()[0] == want, h.info())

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
# nothing at all happens in the link task for a while (an update's answer holds its lock): her own 300 ms rule stopped her, and that's it
for d, n in ((FWD, 500), (BACK, 200), (LEFT, 180)):
    for t0, name in ((.9, "in the middle"), (.16, "just as she sets off"), (.3, "just after")):
        for gap in (.4, .6, 1.0, 1.4):
            h = one(d, n, 10, [(t0, lambda h: setattr(h, "held_up", W.us + gap * 1e6))]); a = at(S + t0 + .6); ok = h.info()[:2] == ("lost", 0) and far(a, (0, W.x, W.y)) < 3 and abs(W.h - a[3]) < 3 and stands() and clean(h)
            if not ok or d == FWD and name == "in the middle": check("link task held up for %.1f s, %s (%s): over, she stays" % (gap, name, ("forward", "back", "left")[d]), ok, h.info(), "%.0f mm %.0f deg after it" % (far(a, (0, W.x, W.y)), W.h - a[3]))
# reads stay good but no heartbeat for 0.34 s, and no feed falls between 0.3 and then (by hand, without her program)
for gap, want in ((290, "on"), (340, "lost")):
    h = Head(); c = h.c; h.b = [1, 1, hl.IDLE, 0, 0, 0, 0, 0, 0]
    def feed(ms, st, x, news): h.v("now_us", ctypes.c_int64).value = ms * 1000; h.b[2], h.b[5] = st, x; c.t_body(*h.b); c.t_feed(news)
    feed(950, hl.IDLE, 0, 1); c.step_go(FWD, 300, c.step_stops())
    for i in range(20): feed(1000 + 50 * i, hl.DRIVE if i > 4 else hl.IDLE, max(0, i - 5) * 5, 1)
    feed(1950 + 280, hl.DRIVE, 75, 0); feed(1950 + gap, hl.DRIVE, 80, 1); check("a heartbeat after %.2f s without one: %s" % (gap / 1000, "goes on" if want == "on" else "over"), h.info()[0] == want, h.info())
# a stop with nothing on counts for a start that was waiting then
h = Head(); c = h.c; h.b = [1, 1, hl.IDLE, 0, 0, 0, 0, 0, 0]; c.t_body(*h.b); seen = c.step_stops(); c.step_stop(); a = c.step_go(FWD, 100, seen); w = h.info()[0]; b = c.step_go(FWD, 100, c.step_stops()); check("stopped while it waited: no start; asked anew: she goes", not a and w == "none" and b and h.info()[0] == "on", a, w, b)
# single rounds fail
for n_ in (3, 5):
    for d, n in ((FWD, 300), (LEFT, 90)):
        h = Head(); h.every = n_; h = one(d, n, 12, head=h); check("every %d. read is bad: gets there" % n_, h.info()[0] == "done" and (near(W.x, n, MM) if d == FWD else near(W.h, n, DEG)) and clean(h), h.info(), "x %.1f h %.1f" % (W.x, W.h))
for what, lose in (("read", lambda h: setattr(h, "lose_stop", 1)), ("write", lambda h: setattr(h, "bad_writes", 1))):
    for t in (.2, .3, .4, .5, 1.0):
        h = one(FWD, 300, t + 7, [(t, lambda h: (h.stop(), lose(h)))]); a = at(S + t); ok = h.info()[0] == "touched" and W.x - a[1] < 20 and still_from(S + t + .5)
        if not ok or t == 1.0: check("a finger at %.1f s, that round's %s fails: the stop still arrives" % (t, what), ok, h.info(), "%.0f mm more" % (W.x - a[1]))
    h = Head(); lose(h) if what == "read" else None; h = one(FWD, 300, 8, head=h); check("there, that round's %s fails" % what, h.info()[0] == "done" and near(W.x, 300, MM), h.info(), "x %.1f" % W.x)
got = []
for gap in (1.5, 1.6, 1.7, 1.9):      # the second step starts while the Pico doesn't listen yet; the finger comes before she has moved
    for t in (.2, .35, .5):
        def each(h):
            if len(h.ended) == 1 and len(h.ok) == 1 and W.us / 1e6 >= h.ended[0][0] + gap: h.g = W.us / 1e6; h.go(FWD, 300)
            if len(h.ok) == 2 and not hasattr(h, "p") and W.us / 1e6 >= h.g + t: h.p = W.us / 1e6, W.x; h.stop(); h.lose_stop = 2
        h = one(FWD, 100, 10, each=each)
        if W.x - h.p[1] > 30 or not still_from(h.p[0] + .5): got.append((gap, t, "%.0f mm" % (W.x - h.p[1])))
check("the next step stopped early, two reads fail: she doesn't start up later", not got, got)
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

# while she still says "fi?!" about the edge she hears nothing, and no heartbeat comes: the step waits for her
for wait in (0, .1, .2, .3, .4, .5, .6, 1.0, 1.5, 2.0):
    def each(h):
        if len(h.ended) == 1 and len(h.ok) == 1 and W.us / 1e6 >= h.ended[0][0] + wait: h.go(BACK, 100)
    h = one(FWD, 500, 12, each=each, desk=(-500, -500, 265, 500)); e = [q[1:3] for q in h.ended]
    check("back %.1f s after an edge stop: %s" % (wait, "goes"), h.ok == [True, True] and e[0][0] == "blocked" and e[1] == ("done", 0) and near(W.x, h.ended[0][4] - 100, MM + 10) and not W.fell and clean(h), e, "x %.0f" % W.x)

h = Head(); check("the arrows hold the sticks only while they're open", not h.c.step_held() and (h.c.step_hold(True), h.c.step_held())[1] and (h.c.step_hold(False), not h.c.step_held())[1])
check("nothing broke in the test itself", not broken, broken[:3])
sim_fifi.finish()
