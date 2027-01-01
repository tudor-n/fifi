"""Out of the printed dock and back in (31 Dec): her real dock.py on a simulated fifi, with the walls of cad/dock.scad.
   python3 tools/test_dock.py [how many random trips]       REAL=1 in front: motors like hers
   World = the dock's frame: docked 0, 0, heading 0; the desk's right end at y 88, its back edge at x -73.
   The contact with the walls is simple: no friction, tyres that don't slip. dock.scad's own numbers came from a better one."""
from sim_fifi import *
import sim_fifi, main_dock_test
A, C, XT, XM, CAP, YO = 59, 0.6, -21, 50, 20, 88          # dock.scad: dk_a dk_c dk_xt dk_xm dk_cap dk_yo
TAN = CAP / (XM - XT); COS = math.cos(math.atan(TAN))

class Docked(type(W)):                                     # a wheel the dock holds doesn't turn backwards
    vl = property(lambda s: s.__dict__["vl"], lambda s, v: s.__dict__.__setitem__("vl", 0.0 if s.__dict__.get("stop_l") and v < 0 else v))
    vr = property(lambda s: s.__dict__["vr"], lambda s, v: s.__dict__.__setitem__("vr", 0.0 if s.__dict__.get("stop_r") and v < 0 else v))
v0 = W.__dict__.pop("vl"), W.__dict__.pop("vr"); W.__class__ = Docked; W.vl, W.vr = v0

def solve(x, y, h, dock):
    """Her pose after the walls have pushed her out of themselves."""
    dx, dy, da = dock; ca, sa = math.cos(math.radians(da)), math.sin(math.radians(da))
    for _ in range(12):
        c, q = math.cos(math.radians(h)), math.sin(math.radians(h)); worst = None
        def hit(depth, px, py, nx, ny):
            nonlocal worst
            if depth > 1e-4 and (worst is None or depth > worst[0]): worst = depth, px, py, nx, ny
        for f, l in ((A, A), (A, -A), (-A, A), (-A, -A)):           # her corners in the walls
            wx, wy = x + f * c - l * q, y + f * q + l * c
            u, v = (wx - dx) * ca + (wy - dy) * sa, -(wx - dx) * sa + (wy - dy) * ca
            s = 1 if v > 0 else -1; v = abs(v)
            if u > XM or v > YO + 5: continue
            n = lambda a, b: (a * ca - b * sa, a * sa + b * ca)
            if u < -A and v < A + C + 1: hit(-A - u, wx, wy, *n(1, 0))
            side = (v - A - C) if u < XT else (v - A - C - TAN * (u - XT)) * COS
            if side > 0:
                if XM - u < side: hit(XM - u, wx, wy, *n(1, 0))
                else: hit(side, wx, wy, *(n(0, -s) if u < XT else n(TAN * COS, -s * COS)))
        for s in (1, -1):                                            # the ends of the arms in her sides
            u, v = XM, s * (A + C + CAP); wx, wy = dx + u * ca - v * sa, dy + u * sa + v * ca
            f, l = (wx - x) * c + (wy - y) * q, -(wx - x) * q + (wy - y) * c
            if abs(f) < A and abs(l) < A:
                d, nf, nl = min((A - f, -1, 0), (A + f, 1, 0), (A - l, 0, -1), (A + l, 0, 1))
                hit(d, wx, wy, nf * c - nl * q, nf * q + nl * c)
        if not worst: break
        d, px, py, nx, ny = worst; t = (px - x) * ny - (py - y) * nx; k = d / (1 + t * t / 2320)
        x += k * nx; y += k * ny; h += math.degrees(k * t / 2320)
    return x, y, h
def walls():
    if W.shove and W.shove < W.us / 1e6 < W.shove + .4: W.h -= .06; W.rate = True; return          # something turns her 24 deg
    c, q = math.cos(math.radians(W.h)), math.sin(math.radians(W.h)); W.tail = min(W.tail, W.x)
    W.back0 = None if W.vl + W.vr > -4 else W.x if W.back0 is None else W.back0
    W.pitch = 8.0 if W.x - 41 * c < DESK[0] else 6.0 if W.back0 is not None and W.back0 - W.x < 14 else 0.0                 # rear caster off the desk: her tail lies on the edge. 6: the jolt of setting off backwards
    if W.dock is None or W.x > 190: W.stop_l = W.stop_r = False; W.rate = None; return
    x, y, h = solve(W.x, W.y, W.h, W.dock); W.rate = True
    if (x, y, h) != (W.x, W.y, W.h) and W.vl + W.vr < 0 and not (W.stop_l or W.stop_r): x -= W.scrub * (W.vl + W.vr) / 2000          # in the funnel the wheels slip: they count more than she gets
    W.x, W.y, W.h = x, y, h
    c, q, st = math.cos(math.radians(W.h)), math.sin(math.radians(W.h)), .3
    x, y, h = solve(W.x - st * c, W.y - st * q, W.h, W.dock)          # what if both wheels went back a bit?
    back = (W.x - x) * c + (W.y - y) * q; tw = math.radians(h - W.h) * 53.5
    W.stop_l, W.stop_r = back + tw < .3 * st, back - tw < .3 * st

def gyro(s, a, r, n, real=sim_fifi.I2C.readfrom_mem):       # near the dock: how she really turned since the last reading, the walls turn her too
    b = real(s, a, r, n)
    if n == 6: return b
    (t, h), W.read = W.read or (0, 0), (W.us, W.h)
    if W.rate is None or not 0 < W.us - t < 50000: return b
    return b[:-2] + struct.pack(">h", int(max(-480, min(480, (W.h - h) / (W.us - t) * 1e6)) * W.gyro * 65.5 + random.gauss(0, 20)))
sim_fifi.I2C.readfrom_mem = gyro

S = 4.0; DESK = (-73, -1308, 527, 88)
TAP = [(S, lambda: cmd(hl.CMD_TAP))]
personality.run = lambda *_: main_dock_test.run(False)
def trip(script=(), secs=90, dock=(0, 0, 0), at=(0, 0, 0), shove=0, scrub=0, **k):
    W.stop_l = W.stop_r = False; W.rate = W.read = W.back0 = None; W.tail = 0
    if os.path.exists("dock_log.txt"): os.remove("dock_log.txt")
    x, y, h = at
    go(TAP + list(script), secs, dock=dock, shove=shove, scrub=scrub, desk=DESK, each=walls, x=x, y=y, h=h, **k)
log = lambda: open("dock_log.txt").read()
line = lambda w: [l for l in log().split("\n") if w in l]
said_docked = lambda: M[3] == hl.DOCKED
def really(dock=(0, 0, 0)): return abs(W.x - dock[0]) < 2 and abs(W.y - dock[1]) < 1.5 and abs((W.h - dock[2] + 180) % 360 - 180) < 1.5

if __name__ == "__main__":
    trip(); check("out and back in", said_docked() and really() and not W.fell, "x %.1f y %.1f h %.1f, %.0f s" % (W.x, W.y, W.h, W.us / 1e6 - S), W.fell, line("edge:"), line("dock:"))
    trip(dock=None); check("dock gone: feels her tail drop, stops, comes forward", not said_docked() and W.tail > -50 and W.x > 0 and abs(W.vl) + abs(W.vr) < 1, "wheels at least %.0f mm from the back edge, ends at x %.0f" % (73 + W.tail, W.x), line("STOPPED"))
    def no_edge(): sim_fifi.VL.poll_mm, W.old = (lambda s, o=sim_fifi.VL.poll_mm: min(o(s) or 0, W.base.get(s.name, 8190)) or None), sim_fifi.VL.poll_mm
    keep = sim_fifi.VL.poll_mm; no_edge(); trip(); sim_fifi.VL.poll_mm = keep
    check("corners never see the edge: stops before it", not said_docked() and not W.fell, "caster at y %.0f of 88" % (max(q[2] for q in W.trail) + 41), line("STOPPED"))
    for t in (S + 9, S + 14, S + 20, S + 24, S + 28):
        def touch(): press(); W.pos = W.x, W.y
        trip([(t, touch)], t + 6); d = math.hypot(W.x - W.pos[0], W.y - W.pos[1])
        check("touched after %d s: stands still" % (t - S), d < 15 and not W.fell, "%.0f mm further" % d, clips())
    trip(); t = next(q[0] for q in W.trail if q[2] < -6); trip(shove=t)
    check("something turns her on the way: stops, or straightens up and docks", ("DOCK: something" in log() and M[3] == hl.STOPPED or said_docked() and really()) and not W.fell, line("STOPPED"))
    trip(); far = min(q[2] for q in W.trail); check("room she needs", True, "to %.0f mm from the right end, %.0f-%.0f mm from the back edge while turning" % (88 - far + 83, 73 + min(q[1] for q in W.trail if q[2] < -25) - 83, 73 + max(q[1] for q in W.trail) + 83))
    for d in (-25, -18, -12, 12, 18, 25):          # the dock isn't where the edge says: in anyway, or she says so
        trip(dock=(0, d, 0), at=(0, d, 0))
        check("dock %+d mm off its place" % d, not W.fell and said_docked() == really((0, d, 0)), "docked" if said_docked() else line("STOPPED"), "really %.0f %.0f %.0f" % (W.x, W.y - d, W.h))
    trip(dock=(0, 10, 0), at=(0, 10, 0), scrub=.4)
    check("wheels slip in the funnel, as in the first docking: goes on to the stop", said_docked() and really((0, 10, 0)) and not W.fell, line("dock:"))
    n = 0; low = 0
    for i in range(60):
        q = random.Random(i); trip(dock=None, slip=q.uniform(.97, 1.03), gyro=q.uniform(.995, 1.005), volt=q.uniform(7, 7.9)); low = min(low, W.tail); n += W.tail < -50 or W.x < 0 or said_docked()
    check("60 trips without a dock: wheels stay on the desk", n == 0, n, "nearest %.0f mm from the back edge" % (73 + low))
    N = int(sys.argv[1]) if len(sys.argv) > 1 else 40
    r = random.Random(7); fine = lied = fell = 0; again = 0; worst = [0, 0]; why = {}
    for i in range(N):
        dock = 0, r.uniform(-4, 4), r.uniform(-.7, .7)
        k = dict(scrub=r.uniform(0, .4), slip=r.uniform(.97, 1.03), gyro=r.uniform(.995, 1.005), soft=r.uniform(0, 6), volt=r.uniform(7.0, 7.9))
        trip(dock=dock, at=(0, dock[1] + r.uniform(-.5, .5), dock[2] + r.uniform(-.4, .4)), **k)
        ok = said_docked() and really(dock); fine += ok; fell += bool(W.fell); lied += said_docked() and not really(dock); again += "wheels stand" in log()
        if not ok and os.environ.get("SHOW"): out(i, dock, k, "really %.1f %.1f %.1f" % (W.x, W.y, W.h)); out(log())
        if not ok or W.fell:
            w = (line("STOPPED") or ["?"])[0][:70] + " %s" % W.fell; why[w] = why.get(w, 0) + 1
        if ok: worst = [max(worst[0], float(line("DOCKED")[0].split("edge ")[1].split()[0]), key=abs), max(worst[1], *(float(l.split("up to ")[1].split()[0]) for l in line("twisted up to")))]
    check("%d random trips: docked" % N, fine >= .97 * N, "%d, wheels stood %d, said docked but wasn't %d; edge up to %.1f mm off the count, twist up to %.1f deg" % (fine, again, lied, *worst), why)
    check("  never off the desk, never a wrong \"docked\"", not fell and not lied, fell, lied)
    finish()
