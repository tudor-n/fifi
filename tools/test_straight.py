"""Does she drive straight? Her real program on a simulated fifi with her measured, uneven motors (29 Dec: she weaved left / right).
   python3 tools/test_straight.py        (drag and how slowly the motors answer are guesses: compare numbers, don't expect them on the floor)"""
from sim_fifi import *
import sim_fifi
S = 8.0
def weave(t0, t1):                # deg/s: how much her turning jumps about (rms)
    q = [p for p in W.trail if t0 <= p[0] <= t1]; r = [(b[3] - a[3]) / (b[0] - a[0]) for a, b in zip(q, q[1:])]; m = sum(r) / len(r)
    return math.sqrt(sum((x - m) ** 2 for x in r) / len(r))
def logged(word):
    try: l = [x for x in open("pers_log.txt").read().split("\n") if x.startswith(word)][-1]; return float(l.split("weave ")[1].split()[0])
    except (IndexError, OSError): return None
def twice(script, secs, t0, t1, **k):
    r = []
    for seed in (0, 1): random.seed(seed); go(script(), secs, **k); r.append((weave(S, S + 1), weave(t0(), t1())))
    return [sum(x) / 2 for x in zip(*r)]
for tau in (.06, .10, .14):
    k = dict(real=dict(tau=tau))
    for mode, most in ((1, 3), (2, 4)):
        a, b = twice(lambda: sticks(S, S + 6, 100, 0, mode), S + 8, lambda: S + 1.2, lambda: S + 6, **k)
        check("sticks straight on, speed %d, motor lag %.2f" % (mode, tau), a < 4.5 and b < most and abs(W.h) < 3 and abs(W.y) < 15, "start %.1f, then %.1f deg/s, h %.1f y %.0f" % (a, b, W.h, W.y))
        a, b = twice(lambda: [(S, lambda: route([(0, 0), (1200, 0)], mode))], S + 25, lambda: next(q[0] for q in W.trail if q[1] > 100), lambda: next(q[0] for q in W.trail if q[1] > 1100), **k)
        check("A to B straight on, speed %d, motor lag %.2f" % (mode, tau), b < most + .5 and abs(W.x - 1200) < 15 and abs(W.y) < 15, "%.1f deg/s, end %.0f, %.0f" % (b, W.x, W.y))
k = dict(real=True)
go(sticks(S, S + 6, -100, 0, 2), S + 8, **k); check("backwards straight", weave(S + 1.2, S + 6) < 4 and abs(W.h) < 3 and W.x < -400, "%.1f deg/s, h %.1f x %.0f" % (weave(S + 1.2, S + 6), W.h, W.x))
go(sticks(S, S + 6, 100, 0, 2), S + 9, **k); w = weave(S, S + 6); l = logged("RC:"); check("the log says how much she weaved", l is not None and abs(l - w) < 2, l, "really %.1f" % w)
go([(S, lambda: route([(0, 0), (600, 0)], 2))], S + 15, **k); check("  after a route too", logged("drawn route done") is not None, logged("drawn route done"))
def tremble():                    # a thumb resting on the steering stick, just at the end of its dead zone
    random.seed(5); return [(S + i * .05, lambda s=int(round(6 + random.gauss(0, 1.5))): frame(100, s, 2)) for i in range(120)]
go(tremble(), S + 8, **k); check("thumb resting on the steering stick: hardly turns", abs(W.h) < 6, "h %.1f" % W.h)
go(sticks(S, S + 3, 100, 30, 2), S + 5, **k); check("  a real push still steers", -140 < W.h < -40, "h %.0f" % W.h)
for s, lo, hi in ((10, 12, 80), (100, 200, 380)):
    go(sticks(S, S + 3, 0, s, 2), S + 5, **k); check("turning on the spot, stick %d %%" % s, lo < -W.h < hi and abs(W.x) + abs(W.y) < 15, "h %.0f, moved %.0f %.0f" % (W.h, W.x, W.y))
go(sticks(S, S + 4, 0, 10, 1), S + 6, real=dict(start=.55)); check("  slow, wheels that stick to the floor: still turns", W.h < -10, "h %.0f" % W.h)
go(sticks(S, S + 6, 0, 10, 1), S + 8, real=True, stuck=True); check("  slow, wheels blocked: notices", M[9] == remote.W_STUCK, M[9])
def dist(pts): return max(min(math.hypot(q[1] - (a[0] + (b[0] - a[0]) * i / 20), q[2] - (a[1] + (b[1] - a[1]) * i / 20)) for a, b in zip(pts, pts[1:]) for i in range(21)) for q in W.trail)
for n, p in {"S": [(20 * i, 80 * math.sin(i / 3)) for i in range(26)], "square": [(0, 0), (250, 0), (250, 250), (0, 250), (0, 0)], "circle": [(150 * math.sin(i * math.pi / 15), 150 - 150 * math.cos(i * math.pi / 15)) for i in range(31)]}.items():
    go([(S, lambda: route(p, 2))], S + 40, real=dict(tau=.10)); e = math.hypot(W.x - p[-1][0], W.y - p[-1][1]); check("route %s: stays on it" % n, dist(p) < 22 and e < 10, "off by max %.0f mm, end %.0f mm" % (dist(p), e))
sim_fifi.finish()
