# Out of the printed dock and back in (31 Dec). The dock: cad/dock.scad, taped at the desk's back-right corner, she comes out facing the front.
# All numbers in the dock's own frame, mm and deg: docked = 0, 0, heading 0. x = out of the dock, y = her left = towards the desk's right end.
# There is NO sensor at the back. So before she reverses in, her front corners look for the desk's right end: that says where she is sideways.
# In the dock she just pushes back a fixed bit more: the funnel and the back stop square her up.
# park() = from the map: she has driven to about OUT, -NEAR by herself, and may be some cm and deg off by then (WIDE, ASKEW).
# p = Place: where she is, seen from the dock. remote.Remote is fifi.hook meanwhile, so a touch or the phone's Stop works in every move.
import math
import time
import fifi
from fifi import SafetyStop

EDGE_Y = 88              # the desk's right end: the dock's side is level with it
EDGE_AT = 64             # her centre to the edge when her corners first see it. CAD: 70; first 3 runs, by the count: 66, 60, 58. Tune from the log: "edge: ..."
OUT, SIDE = 280, 40      # the test: out of the dock, then along the desk. First run: 200, 150 hit the owner's monitor. 60 came near something 29 cm from the right end, and the mat
BUMP = 8                 # deg off her line while driving straight: she's against something (the monitor turned her 25, she pushed on)
FAR = 38                 # mm before the edge should show: from here at a creep
CREEP = 40               # mm/s
LATE = 10                # mm past where it should show and nothing seen: stop. Her front caster is 41 ahead: still 13 mm of desk under it
SECOND = 10              # mm she creeps on after one corner has seen it, for the other one
CROOKED = 5              # deg between what the two corners say and the gyro
WRONG = 20               # mm between the edge and the wheel counts: something else is going on
SURE_MS = 45             # a corner must still see it this much later (a reading every ~22 ms)
MOUTH = 115              # x: from here on the funnel may touch her
CRAWL = 50               # mm/s (30 didn't break her free, 10 Dec)
PAST = 55                # mm: at x 0 she's in the dock by her count; from there a plain push this much further, whatever the wheels do (owner, 31 Dec):
                         # they slip in the funnel (16 mm on the first docking), and against the back stop they may slip or stand
STAND = 40               # steps (~0.45 s) without a count on both wheels, or a stall, nearer than IN to the stop: she's against it
IN = 40                  # mm
LEAN = 0.5               # deg per mm she's off the dock's line, reversing up to the funnel (LEAN_MAX deg at most)
LEAN_MAX = 3
TIP, TIP_X = 0.06, -15   # g, 3.4 deg nose up behind the stop: her rear caster dropped off the desk, no dock there. Her wheels still have ~40 mm of desk then.
                         # Only back there: setting off backwards jolts as much (31 Dec: false alarm 10 cm before the dock)
# From the map. Her place on it drifts, and only sideways the edge puts it right: so she pushes back DEEP mm more too
NEAR = 60                # mm to the side of the dock's line: 148 from the desk's end, the map keeps her middle 120 away from edges
WIDE = 60                # mm off she may be sideways ...
DEEP = 90                # ... and nearer to or further from the dock: 4 deg wrong for a metre is 7 cm
ASKEW = 9                # deg off she may be
TRUST = 0.8              # after a long way the corners know her heading better than the gyro: this share of what they say
ONE = 5                  # deg: only one corner saw the edge, so she's at least about this crooked. Straighten up, look again
JAM = 8                  # deg: ends up turned like this = caught on an arm of the dock, not in it. Once more then. (Good runs: 1)


class Place:
    """Her own x, y, h (rem) seen from the dock. x, y, h = the docked place in her own numbers, which go on undisturbed."""
    def __init__(self, rem, x=0.0, y=0.0, h=0.0):
        self.rem, self.x0, self.y0, self.h0 = rem, x, y, h
        self.c, self.s = math.cos(math.radians(h)), math.sin(math.radians(h))
        self.dy = self.dh = 0.0                  # what the edge has put right

    def odo(self, f):
        self.rem.odo(f)

    @property
    def x(self):
        return (self.rem.x - self.x0) * self.c + (self.rem.y - self.y0) * self.s

    @property
    def y(self):
        return (self.rem.y - self.y0) * self.c - (self.rem.x - self.x0) * self.s + self.dy

    @property
    def h(self):
        return _wrap(self.rem.h - self.h0 + self.dh)

    def docked(self, f):
        """The dock holds her: that's where she is."""
        self.rem.home(f, self.x0, self.y0, self.h0)
        self.rem.docked = self.x0, self.y0


def _wrap(a):
    while a > 180:
        a -= 360
    while a <= -180:
        a += 360
    return a


def _guard(f, on):
    for n in ("left", "right"):
        f.tof.armed[n] = on
        f.tof.hits[n] = 0


def _go(f, p, mm, v, acc):
    """Straight on, but not against something that turns her."""
    bump = lambda: abs(f.imu.heading - f.target) > BUMP
    f.drive(mm, v, acc, until=bump)
    p.odo(f)
    if bump():
        raise SafetyStop("DOCK: something turned her %+.0f deg" % (f.imu.heading - f.target))


def _to(f, p, h, rate=60):
    """Turn on the spot to heading h. fifi.turn() sometimes ends a few deg off (too small to move the wheels): up to 2 more goes."""
    d = _wrap(h - f.target - (p.h - f.imu.heading))
    f.turn(360 + d if d < -179 else d, rate, 180, tries=3)          # half round: over her left, as tried on her
    f.pause(300)
    for _ in range(2):
        if abs(f.target - f.imu.heading) <= 2:
            break
        f.turn(0, 40, 150, tries=2)
        f.pause(300)
    p.odo(f)


def out(f, p):
    """From the dock to a spot where she has room, facing the desk's right end."""
    _go(f, p, OUT, 120, 300)
    f.pause(300)
    _to(f, p, -90)
    _go(f, p, SIDE, 120, 300)
    f.pause(300)
    _to(f, p, 90)


def edge(f, p, wide=0, askew=CROOKED, again=False):
    """Facing the right end (heading 90): up to it, her y from it, back to the dock's line. Ends facing out of the dock.
    wide: mm her y may be off more than usual."""
    due = EDGE_Y - EDGE_AT                       # her y when it shows
    p.odo(f)
    if due - FAR - wide - p.y > 5:
        _go(f, p, due - FAR - wide - p.y, 100, 300)       # guards on: an edge here is a wrong one
        f.pause(200)
    p.odo(f)
    seen, first = {}, {}

    def both():
        now = time.ticks_ms()
        for n in ("left", "right"):
            if n in seen:
                continue
            if f.tof.mm[n] - f.tof.base[n] <= fifi.EDGE_RISE[n]:
                first.pop(n, None)
            elif n not in first:
                first[n] = now, p.y
            elif time.ticks_diff(now, first[n][0]) >= SURE_MS:
                seen[n] = first[n][1]
        return len(seen) == 2 or len(seen) == 1 and p.y - list(seen.values())[0] >= SECOND

    _guard(f, False)                             # the stop is both() and the distance
    f.drive(due + LATE + wide - p.y, CREEP, 150, until=both, settle=100000)
    p.odo(f)
    both_saw = len(seen) == 2
    who = list(seen)[0] if seen else None
    if len(seen) == 1:                           # the other one is a bit later (31 Dec: 1 run in 5): the gyro says she's straight
        seen["left"] = seen["right"] = list(seen.values())[0]
    if not seen:
        raise SafetyStop("DOCK: can't find the desk's end, at y %d" % p.y)
    l, r = seen["left"], seen["right"]
    off = due - (l + r) / 2                      # the desk's end is the truth
    skew = math.degrees((l - r) / 124) - (p.h - 90)
    f.log("edge: left corner at y %.1f, right %.1f (counted; due %d) -> y %+.1f mm, corners say %+.1f deg against the gyro" % (l, r, due, off, skew))
    if abs(off) > WRONG + wide:
        raise SafetyStop("DOCK: can't be the desk's end, %+d mm from the count" % off)
    if again and not both_saw and abs(off) <= WRONG + wide:
        d = (-ONE if "left" == who else ONE) - (p.h - 90)
        f.log("edge: only the %s corner saw it. %+.1f deg, and once more" % (who, d))
        p.dy += off
        p.dh += d
        f.pause(200)
        _go(f, p, -50, 60, 200)
        _guard(f, True)
        _to(f, p, 90)
        return edge(f, p, 15, askew)
    if both_saw and abs(skew) > askew:
        raise SafetyStop("DOCK: can't use the edge, %+.1f deg crooked" % skew)
    p.dy += off
    if wide and both_saw:
        p.dh += TRUST * skew
    f.pause(200)
    _go(f, p, -p.y, 60, 200)
    f.pause(200)
    _to(f, p, 0)                                 # her left corner looks over the edge on the way: guards still off, wheels + casters stay on the desk
    f.tof.check(False)
    _guard(f, True)
    return off, skew


def back_in(f, p, deep=0):
    """On the dock's line, facing out: reverse to the dock, then push. Only a touch, Stop or her tail dropping ends it early.
    False = she stands in it crooked."""
    p.odo(f)
    f.log("dock: from x %.0f y %+.1f heading %+.1f" % (p.x, p.y, p.h))
    if abs(p.y) > 10:
        raise SafetyStop("DOCK: not in line with it, y %+.0f mm" % p.y)
    f.steer = lambda: max(-LEAN_MAX, min(LEAN_MAX, LEAN * p.y))      # backwards, pointing left takes her right: onto the line
    try:
        _go(f, p, MOUTH + deep - p.x, 70, 200)          # holds the heading: takes out the last few deg too
    finally:
        f.steer = None
    how = _push(f, p, deep)
    f.pause(300)
    p.odo(f)
    if how == "tipped":
        f.drive(60, 60, 200)
        raise SafetyStop("DOCK: no dock behind her")
    if abs(p.h) > JAM:
        return False
    p.docked(f)
    return True


def _push(f, p, deep):
    """The same strong reverse all the way (31 Dec: with the duty capped at 0.5 one wheel stuck and she never got in)."""
    s = [f.encL.pos, f.encR.pos, 0, 0, 0.0, 0.0, "pushed"]           # last counts, steps without one, steps tipped, biggest twist, nose up, how it ended
    l0, r0 = s[0], s[1]

    def done():
        l, r = f.encL.pos, f.encR.pos
        s[2] = s[2] + 1 if l == s[0] and r == s[1] and p.x < IN + deep else 0
        s[0], s[1] = l, r
        s[4] = max(s[4], abs(p.h))
        if p.x < TIP_X + deep:
            s[5] = max(s[5], f.imu.pitch)
            s[3] = s[3] + 1 if f.imu.pitch > TIP else 0
        if s[3] >= 3:
            s[6] = "tipped"
        elif s[2] >= STAND:
            s[6] = "wheels stand"
        return s[3] >= 3 or s[2] >= STAND or p.x <= -PAST - deep

    try:
        f.drive(-PAST - deep - 30 - p.x, CRAWL, 300, until=done, settle=100000)     # done() ends it, the wheels lag behind what's asked
    except SafetyStop as e:
        p.odo(f)
        f.log("dock: %s at x %+.1f" % (e, p.x))
        if p.x > IN + deep or not (str(e).startswith("STALL") or str(e).startswith("wheel can't")):
            raise
        s[6] = "wheels stand"
    p.odo(f)
    f.log("dock: %s, x %+.1f by the count, wheels L %d R %d counts, twisted up to %.1f deg, now %+.1f, nose up to %.3f g" % (s[6], p.x, l0 - f.encL.pos, r0 - f.encR.pos, s[4], p.h, s[5]))
    if s[6] == "pushed" and p.x > IN:
        raise SafetyStop("DOCK: didn't get into it, x %d" % p.x)
    return s[6]


def park(f, rem, pts):
    """From the map: she stands near OUT, -NEAR. pts = two points in her own x, y: OUT in front of the docked place, and that place."""
    (ax, ay), (x, y) = pts
    p = Place(rem, x, y, math.degrees(math.atan2(ay - y, ax - x)))
    head_k, rise = fifi.HEAD_K, fifi.EDGE_RISE
    fifi.HEAD_K, fifi.EDGE_RISE = 1.5, {"left": 25, "right": 25}
    fifi.hook = rem
    try:
        i = f.imu
        i.t = time.ticks_ms()
        i.roll = i.pitch = 0.0
        i.af = list(i.a0)
        f.target = i.heading
        f.tof.armed["front"] = f.tof.things = True
        f.tof.hits["front"] = f.tof.near["left"] = f.tof.near["right"] = 0
        _guard(f, True)
        p.odo(f)
        f.log("dock: starts at x %.0f y %.0f heading %.0f" % (p.x, p.y, p.h))
        dx, dy = OUT - p.x, -NEAR - p.y
        d = math.sqrt(dx * dx + dy * dy)
        if d > 200:
            raise SafetyStop("DOCK: too far from it")
        if d > 20:
            _to(f, p, math.degrees(math.atan2(dy, dx)))
            _go(f, p, d, 100, 300)
            f.pause(200)
        _to(f, p, 90)
        e = edge(f, p, WIDE, ASKEW, True)
        if not back_in(f, p, DEEP):
            f.log("dock: caught on an arm, once more")
            f.drive(OUT - p.x, 80, 200)
            f.pause(300)
            _to(f, p, -90)
            _go(f, p, NEAR, 100, 300)
            _to(f, p, 90)
            e = edge(f, p, WIDE, ASKEW, True)
            if not back_in(f, p, DEEP):
                raise SafetyStop("DOCK: caught on an arm twice")
        f.log("DOCKED, edge %+.1f mm from the count, %+.1f deg" % e)
    finally:
        f._halt()
        _guard(f, True)
        fifi.hook = None
        fifi.HEAD_K, fifi.EDGE_RISE = head_k, rise


def test(f, rem):
    """Starts docked. Out, turn, the edge, back in."""
    p = Place(rem)
    out(f, p)
    e = edge(f, p)
    if not back_in(f, p):
        raise SafetyStop("DOCK: caught on an arm")
    f.log("DOCKED, edge %+.1f mm from the count" % e[0])
