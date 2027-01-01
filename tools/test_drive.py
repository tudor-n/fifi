"""Her main program on a simulated fifi (PC): phone sticks, drawn routes, taps, touch-to-stop, edges, walls, a lost phone.
   python3 tools/test_drive.py        (28 Dec; no hardware. Physics is rough: it proves the logic, not the tuning)"""
from sim_fifi import *
import sim_fifi
S = 8.0            # she's listening by then
go([], 10); check("boot: says fifi, idle", clips() == ["fifi"] and M[3] == hl.IDLE, clips(), M[3])
beats = M[2]; check("battery reported", abs(struct.unpack_from("<H", M, 5)[0] - 8071) < 30, struct.unpack_from("<H", M, 5)[0])
go(sticks(S, S + 3, 100, 0), S + 6)
top = max(q[4] for q in W.trail); check("sticks forward, crawl", 85 < top < 140 and 230 < W.x < 320 and abs(W.y) < 12 and abs(W.h) < 4, "top %.0f x %.0f y %.1f h %.1f" % (top, W.x, W.y, W.h))
check("driving is silent, back to idle", clips() == ["fifi"] and M[3] == hl.IDLE, clips())
check("pose for the phone", abs(struct.unpack_from("<h", M, 10)[0] - W.x) < 15, struct.unpack_from("<hhh", M, 10), "real %.0f %.0f %.0f" % (W.x, W.y, W.h))
go(sticks(S, S + 3, 100, 0, 2), S + 6); top = max(q[4] for q in W.trail); check("normal", 170 < top < 235, "%.0f mm/s, reaction %.0f ms" % (top, 1000 * (next(q[0] for q in W.trail if q[4] > 15) - S)))
for mm, mode in ((60, 1), (140, 2), (140, 2 + remote.FREE)):       # the speed slider: +8 per 20 mm/s
    go(sticks(S, S + 3, 100, 0, mode + (mm // 20 << 3)), S + 6); v = (at(S + 3)[1] - at(S + 2)[1]); check("slider, %d mm/s" % mm, abs(v - mm) < .12 * mm, "%.0f mm/s" % v)
go(sticks(S, S + 1.5, 0, 100, 1 + (3 << 3)), S + 4); check("  slow slider turns slowly too", -78 < W.h < -25, "h %.0f" % W.h)
go(sticks(S, S + 3, -100, 0, 2), S + 6); check("backwards is slow", -320 < W.x < -200, "%.0f" % W.x)
go(sticks(S, S + 1.5, 0, 100), S + 4); check("right stick turns right in place", -110 < W.h < -50 and abs(W.x) + abs(W.y) < 12, "h %.0f" % W.h)
go(sticks(S, S + 3, 60, -60, 2), S + 6); check("curve to the left", W.h > 60 and W.y > 40, "h %.0f x %.0f y %.0f" % (W.h, W.x, W.y))
go(sticks(S, S + 2, 100, 0, 2), S + 5); a, b = at(S + 2), W; check("phone gone at full speed", b.x - a[1] < 110 and abs(W.vl) < 1, "stops within %.0f mm" % (b.x - a[1]))
go(sticks(S, S + 2, 100, 0, 2) + [(S + 2 + i * .05, lambda: frame(0, 0, 2)) for i in range(20)], S + 5); check("stick let go", W.x - at(S + 2)[1] < 60, "stops within %.0f mm" % (W.x - at(S + 2)[1]))
go(sticks(S, S + 5, 100, 0, 2), S + 7, desk=(-500, -500, 300, 500)); mx = max(q[1] for q in W.trail)
check("desk edge ahead, normal speed", mx < 300 - 62 + 25 and "fi_stut" in clips() and M[9] in (1, 2), "corner went %.0f mm past the edge" % (mx + 62 - 300), clips(), M[9])
hold = at(S + 3.5)[1]; check("  stick still held: she stays", abs(W.x - hold) < 3)
go(sticks(S, S + 4, 100, 0, 2) + sticks(S + 4, S + 4.3, 0, 0) + sticks(S + 4.3, S + 5, 100, 0) + sticks(S + 5, S + 5.2, 0, 0) + sticks(S + 5.2, S + 8, -80, 0), S + 10, desk=(-500, -500, 300, 500))
check("  forward again refused, backwards works", max(q[1] for q in W.trail) < 265 and W.x < 150, "x %.0f, max %.0f" % (W.x, max(q[1] for q in W.trail)), clips())
go(sticks(S, S + 6, 100, 0, 2), S + 8, wall=400); check("wall ahead: slows and stops short", 45 < 400 - 60 - W.x < 90, "%.0f mm left" % (340 - W.x), "why", M[9], clips())
check("  says fi?! once, while the stick is still held", clips() == ["fifi", "fi_stut"], clips())
go(sticks(S, S + 5, 60, 0) + sticks(S + 5, S + 6, 0, 0) + sticks(S + 6, S + 8, 60, 0), S + 9, wall=250); check("  let go and push again: says it again, doesn't move closer", clips() == ["fifi", "fi_stut", "fi_stut"] and 250 - 60 - W.x > 45, clips(), "%.0f mm left" % (190 - W.x))
lo = [(250, 50, 330, 160)]; go(sticks(S, S + 6, 60, 0), S + 7, boxes=lo, low=lo); check("low thing at her left corner: stops, says it once", W.hits == 0 and M[9] == remote.W_LTHING and clips() == ["fifi", "fi_stut"], W.hits, M[9], clips(), "x %.0f" % W.x)
go(sticks(S, S + 5, 60, 0) + sticks(S + 5, S + 7, -60, 0), S + 8, wall=250); check("  backs away after it", W.x < 90 and clips() == ["fifi", "fi_stut"], "x %.0f" % W.x, clips())
go(sticks(S, S + 6, 100, 0, 1), S + 8, stuck=True); check("wheels blocked", "fi_stut" in clips() and M[9] == remote.W_STUCK, clips(), M[9])
go(sticks(S, S + 3, 100, 0) + [(S + 1.5, lambda: cmd(hl.CMD_PAUSE))], S + 6); check("touched while driving: stops, fi?, stays until the stick is let go", W.x < 150 and "fi_q" in clips(), "x %.0f" % W.x, clips())
def lift(): W.held = True; W.roll = 25
go(sticks(S, S + 4, 100, 0) + [(S + 1.5, lift)], S + 5); check("lifted while driving", max(W.duty.values()) == 0 or abs(W.vl) < 1, clips(), "why", M[9])
# drawn routes
def off(pts): return max(min(math.hypot(q[1] - (a[0] + (b[0] - a[0]) * k / 20), q[2] - (a[1] + (b[1] - a[1]) * k / 20)) for a, b in zip(pts, pts[1:]) for k in range(21)) for q in W.trail)
R = {"straight": [(0, 0), (300, 0)], "S": [(20 * i, 80 * math.sin(i / 3)) for i in range(26)], "square": [(0, 0), (250, 0), (250, 250), (0, 250), (0, 0)],
     "starts behind her": [(0, 0), (-200, 60), (-300, 200)], "circle": [(150 * math.sin(i * math.pi / 15), 150 - 150 * math.cos(i * math.pi / 15)) for i in range(31)]}
for n, p in R.items():
    for mode in (1, 2):
        go([(S, lambda: route(p, mode))], S + 40)
        e = math.hypot(W.x - p[-1][0], W.y - p[-1][1])
        check("route %-18s speed %d" % (n, mode), clips() == ["fifi", "fifi", "fifi_fi"] and off(p) < 45 and e < 25, "off by max %.0f mm, end %.0f mm, %.0f s" % (off(p), e, next(q[0] for q in reversed(W.faces) if q[2] == hl.DOCKED) - S), clips())
p = R["straight"]
go([(S, lambda: route(p)), (S + 2.5, lambda: cmd(hl.CMD_PAUSE)), (S + 7, press)], S + 15)
check("route touched: stops, fi?, touched again: arrives", clips() == ["fifi", "fifi", "fi_q", "fifi_fi"] and abs(at(S + 6.9)[1] - at(S + 4)[1]) < 1 and abs(W.x - 300) < 20, clips())
# two quick touches: the second one isn't "carry on" before she has asked "fi?" (31 Dec)
long = [(0, 0), (400, 0)]
def presses(what, *at):
    go([(S, lambda: route(long))] + [(S + t, press) for t in at], S + 14); check("%s: she stays" % what, W.x < 150 and clips().count("fi_q") == 1 and "fifi_fi" not in clips(), "x %.0f" % W.x, clips())
presses("touched twice, 0.05 and 0.6 s after sending her off", .05, .6)
presses("touched twice, 0.3 and 0.7 s", .3, .7)
presses("three quick touches", .1, .5, .8)
presses("three touches, the last two while she asks", .5, 1.25, 1.45)
go([(S, lambda: route(long, 2)), (S + 2, press), (S + 2.06, press)], S + 14); check("touched twice while she eases to a stop from full speed: stays", W.x < 330 and clips().count("fi_q") == 1 and "fifi_fi" not in clips(), "x %.0f" % W.x, clips())
def asking(do, after=.1):      # once she starts her "fi?"
    t = []
    def each():
        if not t and W.said and W.said[-1][1] == "fi_q": t.append(W.us)
        if t and len(t) == 1 and W.us > t[0] + after * 1e6: t.append(0); do()
    return each
go([(S, lambda: route(long)), (S + 2, press)], S + 8, each=asking(lambda: cmd(hl.CMD_STOP))); check("Stop while she asks \"fi?\": heard", M[9] == remote.W_PHONE and M[3] == hl.IDLE and W.x < 150, "why %d x %.0f" % (M[9], W.x), clips())
go([(S, lambda: route(long)), (S + 2, press)], S + 16, each=asking(press, 1)); check("touched, she asks, touched again: carries on", abs(W.x - 400) < 25 and clips()[-1] == "fifi_fi", "x %.0f" % W.x, clips())
go([(S, tap), (S + 1.7, press)], S + 20, each=asking(press, 1.5)); check("  an emote too: carries on, back in place", clips().count("fi_q") == 1 and math.hypot(W.x, W.y) < 15 and M[9] != remote.W_TOUCH, clips(), "x %.0f why %d" % (W.x, M[9]))
# the press says what it means (31 Dec): only arg 1, and only once she has asked "fi?", carries on
go([(S, lambda: route(long)), (S + 2, lambda: cmd(hl.CMD_PAUSE, 1))], S + 14); check("\"carry on\" while she's going: stops her", W.x < 150 and clips().count("fi_q") == 1 and "fifi_fi" not in clips(), "x %.0f" % W.x, clips())
go([(S, lambda: route(long, 2)), (S + 2, press), (S + 2.06, lambda: cmd(hl.CMD_PAUSE, 1))], S + 14); check("\"carry on\" before she has asked: stays", W.x < 330 and "fifi_fi" not in clips(), "x %.0f" % W.x, clips())
go([(S, lambda: route(long)), (S + 2, press)], S + 14, each=asking(lambda: cmd(hl.CMD_PAUSE, 0), 1)); check("\"stop\" while she waits (an old display): stays", W.x < 150 and "fifi_fi" not in clips(), "x %.0f" % W.x, clips())
for what, end, secs in (("Stop on the phone", [(7, lambda: frame(0, 0, 255))], 12), ("nobody for 60 s", [], 70), ("lifted, then answered", [(7, lift), (9, press)], 14)):
    was = []
    go([(S, lambda: route(long)), (S + 2, press), (S + 6, lambda: was.append(M[1] >> 7))] + [(S + t, f) for t, f in end], S + secs)
    check("waiting, then %s: said, then not any more" % what, was == [1] and not M[1] >> 7 and M[3] != hl.ROUTE, was, M[1], M[3])
# ... and a second press while a new way from the map waits behind her "fi?"
def late():
    t = []
    def each():
        if not t and W.said and W.said[-1][1] == "fi_q": t.append(W.us)
        if len(t) == 1 and W.us > t[0] + 5e4: t.append(0); route([(100, 0), (600, 10)], 1 | 128 | 64)
        if len(t) == 2 and W.us > t[0] + 2e5: t.append(0); press()
    return each
go([(S, lambda: route([(0, 0), (600, 0)], 1 | 128)), (S + 3, press)], S + 20, each=late()); check("touched again during \"fi?\", a new way waiting: stays", W.x < 200 and "fifi_fi" not in clips(), "x %.0f" % W.x, clips())
# a press she hasn't read yet, a new start behind it, and a press to stop that one
_b = fifi.Fifi.brake
for what, start in (("a drawn route", lambda: route([(0, 0), (400, 0)])), ("an emote", lambda: cmd(hl.CMD_TAP)), ("the keyboard route", lambda: cmd(hl.CMD_GO, 1))):
    t = []; got = []
    def brake(f, ms=150):
        if ms == 150 and W.us > S * 1e6 and not t: t.append(W.us)
        _b(f, ms)
    def each():
        d = (W.us - t[0]) / 1e6 if t else 0
        if not got and d > .03: got.append(0); press()
        if len(got) == 1 and d > .6: got.append(0); send(start, True)
        if len(got) == 2 and d > .9: got.append((W.x, W.y, W.h)); press()
        if len(got) > 2: x, y, h = got[2]; got.append((math.hypot(W.x - x, W.y - y), abs(W.h - h))) if W.done % 20000 == 0 else None
    fifi.Fifi.brake = brake
    go([(S, lambda: route([(0, 0), (200, 0)]))], S + 22, each=each)
    mm, deg = map(max, zip(*got[3:])) if got[3:] else (-1, -1)
    check("stopped late, then %s, touched: stays" % what, 0 <= mm < 30 and deg < 30, "moved %.0f mm, turned %.0f deg after it" % (mm, deg), clips())
fifi.Fifi.brake = _b
# a finger that says PAUSE or STOP knocks on her too: no emote for that
for n, c in (("PAUSE", hl.CMD_PAUSE), ("STOP", hl.CMD_STOP)):
    go([(S, tap), (S + .03, lambda: cmd(c))], S + 8); check("the knock of a finger that sent %s: no emote" % n, clips() == ["fifi"], clips())
go([(S, lambda: route(p)), (S + 2.5, lambda: frame(0, 0, 255))], S + 8); check("route, Stop on the phone", W.x < 200 and clips()[-1] == "fi_q" and M[9] == remote.W_PHONE, "x %.0f" % W.x, clips())
go([(S, lambda: route([(0, 0), (500, 0)]))], S + 12, boxes=lo, low=lo); check("route past a low thing at her corner: stops, backs off ~4 cm, not more", W.hits == 0 and M[9] == remote.W_LTHING and 25 < max(q[1] for q in W.trail) - W.x < 75, "back %.0f mm" % (max(q[1] for q in W.trail) - W.x), M[9], clips())
go([(S, lambda: route(p))], S + 10, wall=250); check("route into a wall: stops", W.x < 135 and clips()[-1] == "fi_stut" and M[9] == remote.W_FRONT, "x %.0f" % W.x)
go([(S, lambda: route(p))], S + 10, desk=(-500, -500, 200, 500)); check("route over the edge: stops", W.x < 155 and clips()[-1] == "fi_stut", "x %.0f" % W.x)
def broken(): route(p); M[47] ^= 1
go([(S, broken)], S + 5); check("damaged route: ignored", abs(W.x) < 1)
# a finger lands just as the sticks start: the head still takes her to be standing and says TOUCH, not PAUSE (31 Dec)
for n, c in (("TOUCH", hl.CMD_TOUCH), ("PAUSE", hl.CMD_PAUSE)):
    go(sticks(S, S + 3, 60, 0) + [(S + .1, lambda c=c: cmd(c))], S + 5); check("sticks, touched 0.1 s in (%s): stays, stick held or not" % n, abs(W.x) < 15 and M[3] != hl.DRIVE, "x %.0f state %d" % (W.x, M[3]))
go(sticks(S, S + 1, 60, 0) + [(S + .1, lambda: cmd(hl.CMD_TOUCH))] + sticks(S + 1.2, S + 1.5, 0, 0) + sticks(S + 1.5, S + 3, 60, 0), S + 5); check("  stick let go and pushed again: drives", W.x > 60, "x %.0f" % W.x)
# taps
names = {g[1] for g in personality.GESTURES}
go([(S, tap)], S + 12); check("one tap on her body: an emote, back in place", len(clips()) == 2 and clips()[1] in names and math.hypot(W.x, W.y) < 12 and abs(W.h) < 5, clips(), "x %.0f h %.1f" % (W.x, W.h))
go([(S, tap), (S + .25, tap)], S + 6); check("two taps on her body: no route, only fi?", clips() == ["fifi", "fi_q"] and abs(W.x) < 1, clips())
go([(S, tap), (S + .03, lambda: cmd(hl.CMD_TOUCH)), (S + .25, tap), (S + .28, lambda: cmd(hl.CMD_TOUCH))], S + 6); check("double tap on the screen: the knock does nothing", clips() == ["fifi"], clips())
go([(S, tap), (S + .03, lambda: cmd(hl.CMD_TOUCH)), (S + .5, lambda: cmd(hl.CMD_TAP))], S + 12); check("one tap on the screen: one emote", len(clips()) == 2 and clips()[1] in names, clips())
go([(S, tap)], S + 6, wall=100); check("tap with a wall right in front: fi?!, stays", clips() == ["fifi", "fi_stut"] and abs(W.x) < 1, clips())
for i in range(12):
    random.seed(i); go([(S, tap), (S + 14, tap), (S + 28, tap)] + sticks(S + 44, S + 45, 100, 0), S + 49)
    if not (len(clips()) == 4 and 60 < W.x < 125): check("emotes then driving, seed %d" % i, False, clips(), "x %.0f" % W.x); break
else: check("12 x three emotes, then the sticks", True)
# touched in an emote (31 Dec). "yay" every time: out of the guide, wiggle, back
ALL = personality.GESTURES; personality.GESTURES = [g for g in ALL if g[0] == "yay"]
def finger(): press() if M[3] in (hl.GESTURE, hl.ROUTE, hl.DRIVE) else cmd(hl.CMD_TOUCH)    # screens.c: by what it takes her to be doing
def block(gap, y0=-40, y1=40, low=False):      # something appears gap mm ahead of her nose (low: only her corners see it)
    b = (W.x + 65 + gap, y0, W.x + 145 + gap, y1); W.boxes.append(b); low and W.low.append(b)
def edge(): W.desk = (-5000, -5000, W.x + 50, 5000)
for what, thing in (("something at a front corner", lambda: block(5, 30, 120, True)), ("something in front", lambda: block(15)), ("the desk's edge", edge)):
    got = {}
    def each():
        if "p" not in got and W.x > 30: finger(); got["p"] = 1
        if "t" not in got and W.said and W.said[-1][1] == "fi_q": got["t"] = W.us + 5e5
        if "t" in got and "at" not in got and W.us > got["t"]: thing(); got["at"] = W.x, W.y; got["far"] = 0
        if "at" in got: got["far"] = max(got["far"], math.hypot(W.x - got["at"][0], W.y - got["at"][1]))
    halted_ = []; h_ = fifi.Fifi._halt; fifi.Fifi._halt = lambda f: (halted_.append(M[9]), h_(f))
    go([(S, tap)], S + 8, each=each); fifi.Fifi._halt = h_; check("waiting in an emote, then %s: doesn't move" % what, got.get("far", 99) < 3, "%.0f mm" % got.get("far", -1), clips(), "why", M[9], "guards fired", len(halted_))
_halt = fifi.Fifi._halt; halted = []
def halt(f): halted.append(W.us); _halt(f)
fifi.Fifi._halt = halt
def stopped(at=(), secs=10):     # an emote with something in front of it; at: (when(got) -> bool, then this) one after the other
    got = {"i": 0, "n": 0}; halted.clear(); random.seed(5)
    def each():
        if not got["n"] and W.x > 2: block(70); got["n"] = 1
        if got["i"] < len(at) and at[got["i"]][0](got): at[got["i"]][1](got); got["i"] += 1
    go([(S, tap)], S + secs, each=each)
    return got
def mark(got): got["t"], got["x"], got["lo"], got["hi"] = W.us, W.x, 1e9, -1e9
def watch(got):
    if "t" in got and W.us > got["t"] + 6e5: got["lo"], got["hi"] = min(got["lo"], W.x), max(got["hi"], W.x)
    return False
stopped(); first = halted[0]
check("an emote stopped by something in front, nobody touches: backs home", abs(W.x) < 8 and clips() == ["fifi", "fifi_yay", "fi_stut"] and M[3] == hl.STOPPED and M[9] == remote.W_FRONT and M[4] == remote.STARTLED, "x %.0f state %d why %d face %d" % (W.x, M[3], M[9], M[4]), clips())
for ms in (80, 40):
    seen = []
    def pressed_(got): finger(); got["t"] = W.us
    def span(got):
        if "t" in got and W.us > got["t"] + 6e5: seen.append(W.x)
        return False
    got = stopped([(lambda g: W.us >= first - ms * 1000, pressed_), (span, None)])
    check("touched %d ms before the front stop of an emote: stays" % ms, seen and max(seen) - min(seen) < 3 and W.x > 8, "moved %.0f mm, x %.0f" % (max(seen) - min(seen), W.x), clips())
backing = lambda g: halted and W.vl + W.vr < -30
def down(got): finger(); got["t"], got["x"] = W.us, W.x
got = stopped([(backing, down)])
check("touched while backing home: stops, fi?", got["x"] - W.x < 15 and W.x > 8 and "fi_q" in clips(), "%.0f mm on, x %.0f" % (got.get("x", 0) - W.x, W.x), clips())
got = stopped([(backing, down), (lambda g: "fi_q" in clips() and M[1] >> 7, lambda g: g.__setitem__("t", W.us + 5e5)), (lambda g: W.us > g["t"], lambda g: finger())], 14)
check("  touched again: home, stopped by what was in front", abs(W.x) < 8 and M[3] == hl.STOPPED and M[9] == remote.W_FRONT and M[4] == remote.STARTLED, "x %.0f state %d why %d face %d" % (W.x, M[3], M[9], M[4]), clips())
fifi.Fifi._halt = _halt
# a finger lands after a knock on her body, or the screen is behind: it says TOUCH, she may be off already
for after in (.1, .25):
    go([(S, tap), (S + after, lambda: cmd(hl.CMD_TOUCH))], S + 6); check("screen touched %.2f s after a knock on her body: she doesn't move" % after, max(abs(q[1]) for q in W.trail) < 3, clips())
got = {}
def each():
    if not got and W.x > 25: cmd(hl.CMD_TOUCH); got.update(x=W.x)
go([(S, tap)], S + 6, each=each); check("a TOUCH while an emote moves her: stops", W.x - got["x"] < 20 and W.x < 48 and "fi_q" in clips(), "x %.0f" % W.x, clips())
go([(S, lambda: route(long)), (S + 2, lambda: cmd(hl.CMD_TOUCH))], S + 14); check("a TOUCH while she drives a way: stops", W.x < 150 and clips().count("fi_q") == 1 and "fifi_fi" not in clips(), "x %.0f" % W.x, clips())
go([(S, lambda: route(long)), (S + 2, press)], S + 14, each=asking(lambda: cmd(hl.CMD_TOUCH), 1)); check("  while she waits: changes nothing", W.x < 150 and clips().count("fi_q") == 1 and "fifi_fi" not in clips(), "x %.0f" % W.x, clips())
personality.GESTURES = ALL
def low(): W.volt = 6.4
go([(S, low)], S + 20); check("battery low", clips()[-1] == "fii_sleepy" and clips().count("fii_sleepy") == 1 and M[3] == hl.LOWBATT, clips())
go([], 10, volt=6.3); check("switched on with an empty battery: stays awake and says so", clips() == ["fii_sleepy"] and M[3] == hl.LOWBATT and M[2] > 20, clips())
# the keyboard route: no mat, no keyboard here, only: starts from the button, can be touched / stopped, sensors + wheels work after it
# ... touched or stopped while she still says "hands off": she doesn't go (31 Dec)
def pressed(at, what): go([(S, lambda: cmd(hl.CMD_GO, 1)), (at, what)], at + 5, each=drove)
def drove():
    if any(abs(W.duty.get(a, 0) - W.duty.get(b, 0)) > .01 for a, b in ((17, 18), (27, 19))): motors.append(W.us)
motors = []; go([(S, lambda: cmd(hl.CMD_GO, 1))], S + 6)
said = W.said[1][0]; off = said + os.path.getsize(FW + "/voice/fifi.pcm") / 32000 + .1            # "hands off" starts here
pause, stop = lambda: cmd(hl.CMD_PAUSE), lambda: cmd(hl.CMD_STOP)
for n, t, what, why in (("touched 0.2 s in", off + .2, pause, remote.W_TOUCH), ("touched 1.4 s in", off + 1.4, pause, remote.W_TOUCH),
                        ("touched during the fifi", said + .3, pause, remote.W_TOUCH), ("Stop on the phone 0.5 s in", off + .5, stop, remote.W_PHONE)):
    if os.path.exists("fifi_log.txt"): os.remove("fifi_log.txt")
    motors = []; pressed(t, what)
    check("Keyboard route, %s: she doesn't go" % n, not motors and W.pl == W.pr == 0 and not os.path.exists("fifi_log.txt") and M[3] == hl.IDLE and M[9] == why and clips() == ["fifi", "fifi", "fi_q"],
          "motors %s, route log %s, state %d why %d" % ("on" if motors else "never", os.path.exists("fifi_log.txt"), M[3], M[9]), clips())
# ... and she still knows where she is: turned first, then drives on after it
epoch = []
go(sticks(S, S + 1.5, 0, 100) + [(S + 5, lambda: cmd(hl.CMD_GO, 1)), (S + 6.6, pause), (S + 9, lambda: epoch.append(M[7] >> 1))] + sticks(S + 10, S + 11.5, 60, 0), S + 14)
h = struct.unpack_from("<h", M, 14)[0] / 10
check("  turned before it: heading still right after", "fi_q" in clips() and W.h < -40 and abs(h - W.h) < 8 and abs(W.x) > 20 and M[7] >> 1 == epoch[0], "she says %.0f, is %.0f" % (h, W.h), clips())
go([(S, lambda: cmd(hl.CMD_GO, 1))] + [(S + 200, tap)], S + 215); done = open("fifi_log.txt").read()
check("Keyboard route button: runs, ends, says it", clips()[1] == "fifi" and "motors off" in done and clips()[2] in ("fifi_fi", "fi_stut"), clips(), [l for l in done.split("\n") if l.startswith(("DONE", "SAFETY", "ERROR"))])
check("  an emote works after it", len(clips()) == 4 and clips()[3] in names, clips())
go([(S, lambda: cmd(hl.CMD_GO, 1)), (S + 7, lambda: cmd(hl.CMD_PAUSE)), (S + 12, press), (S + 20, lambda: frame(0, 0, 255))], S + 30)
check("  touched, carried on, stopped by the phone", "fi_q" in clips() and abs(at(S + 11.9)[1] - at(S + 9)[1]) < 2 and at(S + 15)[1] != at(S + 11)[1] and M[9] == remote.W_PHONE, clips(), M[9])
sim_fifi.finish()
