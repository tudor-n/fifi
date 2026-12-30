"""Stuck check, look-around, corner sensors, back in the guide: her real program on a simulated fifi (29 Dec).
   python3 tools/test_sense.py        (the simulation can't show how her wheels really slip or how noisy the sensors are)"""
from sim_fifi import *
import sim_fifi
S = 8.0
def say_at(n): return next((t for t, c in W.said if c == n), 999)
def spin(pitch=0):
    def f(): W.spin = True; W.pitch = pitch
    return f
def turns(a, b): t = [q for q in W.trail if a < q[0] < b]; return sum(abs(q[3] - p[3]) for p, q in zip(t, t[1:]))       # deg turned, all together
off = lambda: math.hypot(struct.unpack_from("<h", M, 10)[0] - W.x, struct.unpack_from("<h", M, 12)[0] - W.y)              # where she thinks she is against where she is

# ---- stuck: the wheels turn, she doesn't ----
go([(S - 1, spin())] + sticks(S, S + 5, 0, 100), S + 7)
check("stuck, stick to the right: notices, stops", M[9] == remote.W_STUCK and say_at("fi_stut") - S < 1.5, "after %.1f s" % (say_at("fi_stut") - S), M[9])
spam = [e for i in range(10) for e in sticks(S + i * .4, S + (i + 1) * .4, 0, 100 if i % 2 else -100)]
go([(S - 1, spin())] + spam, S + 6)
check("stuck, left / right / left / right: notices", M[9] == remote.W_STUCK and say_at("fi_stut") - S < 2.5, "after %.1f s" % (say_at("fi_stut") - S), M[9])
for mode in (1, 2):
    go(sticks(S, S + 7, 100, 0, mode) + [(S + 1.5, spin(2.2))], S + 9)
    check("stuck going straight, nose up, speed %d: wiggles, stops" % mode, M[9] == remote.W_STUCK and say_at("fi_stut") - S < 4.5, "after %.1f s" % (say_at("fi_stut") - S - 1.5), M[9])
    check("  still knows where she is", off() < 60, "%.0f mm off" % off())
go(sticks(S, S + 7, 100, 0) + [(S + 1.5, spin())], S + 9, wall=450)
check("stuck going straight, level, something ahead that doesn't come closer", M[9] == remote.W_STUCK and say_at("fi_stut") - S < 5, "after %.1f s" % (say_at("fi_stut") - S - 1.5), M[9])
check("  still knows where she is", off() < 30, "%.0f mm off" % off())
go([(S, lambda: route([(0, 0), (600, 0)])), (S + 3, spin(2.2))], S + 15)
check("stuck on a route: stops", M[9] == remote.W_STUCK and "fi_stut" in clips(), M[9], clips())
go(sticks(S, S + 1.8, 100, 0) + sticks(S + 1.8, S + 2.5, 0, 0) + [(S + 2.4, spin())] + sticks(S + 2.5, S + 5, 0, 100), S + 7, wall=450)
check("drove 9 cm towards something, then stuck turning: keeps the 9 cm", M[9] == remote.W_STUCK and off() < 15, M[9], "%.0f mm off" % off())
# ... and no false alarms
def nose(): W.pitch = 2.2
go(sticks(S, S + 7, 100, 0) + [(S + 1, nose)], S + 9)
check("nose up but moving (a slope): one wiggle, drives on", "fi_stut" not in clips() and W.x > 450 and 8 < turns(S, S + 8) < 50 and abs(W.h) < 5, clips(), "x %.0f, turned %.0f deg, h %.1f" % (W.x, turns(S, S + 8), W.h))
def step(): W.pitch = 3.4; W.script.insert(0, (W.us / 1e6 + .45, lambda: setattr(W, "pitch", 0)))
go(sticks(S, S + 5, 100, 0) + [(S + 1, step)], S + 7)
check("over a small step (nose up for 45 mm): doesn't even wiggle", "fi_stut" not in clips() and turns(S, S + 6) < 15, "turned %.0f deg" % turns(S, S + 6))
go(sticks(S, S + 10, 100, 0, 2), S + 12, boxes=[(100, 76, 3000, 120)])
check("2 m along a wall: few wiggles, no stop", "fi_stut" not in clips() and W.x > 1500 and turns(S, S + 11) < 110, "x %.0f, turned %.0f deg" % (W.x, turns(S, S + 11)), clips())
def same(): W.wall = W.x + 265
go(sticks(S, S + 14, 100, 0), S + 16, each=same); n = turns(S, S + 15)
check("something drives ahead of her, always 20 cm: wiggles, less and less often, no stop", "fi_stut" not in clips() and W.x > 900 and 15 < n < 110, "x %.0f, turned %.0f deg" % (W.x, n), clips())
go(sticks(S, S + 4, 60, -60, 2) + sticks(S + 4, S + 8, -60, 100, 2) + sticks(S + 8, S + 10, 0, 40), S + 12)
check("curves, backwards, slow turns: no false alarm", "fi_stut" not in clips(), clips())
rnd = random.Random(9); false = []
for k in range(25):
    q = []; t = S
    while t < S + 25: d = rnd.uniform(.3, 3); q += sticks(t, t + d, rnd.choice((0, 0, 40, 70, 100, -60)), rnd.choice((0, 0, 0, 15, -30, 60, -100, 100)), rnd.choice((1, 2))); t += d
    go(q, S + 27, slip=rnd.uniform(.95, 1))
    if "fi_stut" in clips(): false.append((k, M[9], round(say_at("fi_stut") - S, 1)))
check("10 minutes of random stick driving: no false alarm", not false, false)
def deaf(): W.deaf = True
go(sticks(S, S + 6, 100, 0) + [(S + 1, deaf)], S + 8)
check("right encoder disc off its peg: stops", "fi_stut" in clips() and say_at("fi_stut") - S < 4, "after %.1f s" % (say_at("fi_stut") - S - 1), M[9])

# ---- routes with sharp corners: she cuts them, and must not circle there ----
rnd = random.Random(5); slow = []
for k in range(60):
    p = [(0, 0)]; a = rnd.uniform(-40, 40)
    for n in range(rnd.randint(2, 4)):
        d = rnd.choice((30, 60, 90, 200)); a += rnd.choice((0, 60, 100, 130, 160)) * rnd.choice((1, -1)); p.append((p[-1][0] + d * math.cos(math.radians(a)), p[-1][1] + d * math.sin(math.radians(a))))
    go([(S, lambda: route(p))], S + 45)
    if M[3] != hl.DOCKED: slow.append([(round(x), round(y)) for x, y in p])
check("60 routes with sharp corners: always arrives", not slow, len(slow), slow[:3])

# ---- the keyboard route ends in her corner guide: exactly where it began ----
pose = lambda: [v / k for v, k in zip(struct.unpack_from("<hhh", M, 10), (1, 1, 10))]
was = []
go([(S, lambda: was.append(M[7] >> 1)), (S + .1, lambda: cmd(hl.CMD_GO, 1))], S + 190, guide=-1)
check("route done, docked: knows she's back where she started", M[7] >> 1 == was[0] and max(map(abs, pose())) < 1, pose(), "epoch", was[0], M[7] >> 1, clips(), [l for l in open("fifi_log.txt").read().split("\n") if l.startswith("crawl")])
was = []
go([(S, lambda: was.append(M[7] >> 1)), (S + .1, lambda: cmd(hl.CMD_GO, 1))], S + 190)
check("  never felt the back stop: doesn't trust it", "fifi_fi" in clips() and M[7] >> 1 != was[0], clips())
was = []
go([(S, lambda: was.append(M[7] >> 1)), (S + .1, lambda: cmd(hl.CMD_GO, 1)), (S + 20, lambda: frame(0, 0, 255))], S + 30)
check("route stopped on the way: doesn't know where she is", M[7] >> 1 != was[0], pose())

# ---- corner readings ----
log = lambda: open("pers_log.txt").read()
go([], 10, base={"left": 75, "right": 38}); check("left corner reads 75 at switch-on: asks, says why", clips() == ["fi_q"] and M[9] == remote.W_LODD and M[3] == hl.IDLE, clips(), M[9])
go([], 10, base={"left": 53, "right": 60}); check("right corner reads 60", clips() == ["fi_q"] and M[9] == remote.W_RODD, clips(), M[9])
go([], 10, base={"left": 57, "right": 34}); check("normal readings: no fuss", clips() == ["fifi"] and M[9] == remote.W_NONE, clips(), M[9])
go(sticks(S, S + 2, 100, 0), S + 5, base={"left": 75, "right": 38}); check("  she still drives", W.x > 120 and M[9] == remote.W_NONE, "x %.0f" % W.x, M[9])
go(sticks(S, S + 3, 100, 0), S + 6); q = [l for l in log().split("\n") if l.startswith("corners")]; check("a drive logs how near to a false alarm the corners came", len(q) == 1 and 0 <= int(q[0].split("left ")[1].split()[0]) <= 6, q)
go([(S, lambda: route([(0, 0), (300, 0)]))], S + 12); check("  a route too", "\ncorners" in log())
# ---- emotes stop for a thing at a corner ----
curious = [g for g in personality.GESTURES if g[0] == "curious"]; keep = personality.GESTURES; personality.GESTURES = curious
bx = [(105, 40, 160, 100)]
go([(S, tap)], S + 14, boxes=bx, low=bx); check("emote, low thing at her left corner: stops, goes back", W.hits == 0 and clips()[2:] == ["fi_stut"] and M[9] == remote.W_LTHING and math.hypot(W.x, W.y) < 12, clips(), M[9], "x %.0f" % W.x)
go([(S, tap), (S + 14, tap)], S + 28, boxes=bx, low=bx); check("  the next one works the same", clips().count("fi_stut") == 2 and math.hypot(W.x, W.y) < 15, clips(), "x %.0f" % W.x)
personality.GESTURES = keep
import fifi
check("the keyboard route doesn't (the keyboard is right beside her)", fifi.Tofs.things is False)
# more tests go above
sim_fifi.finish()
