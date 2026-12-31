"""The slider above 200 mm/s: her real program on a simulated fifi with her measured motors (30 Dec).
   python3 tools/test_fast.py        (floor, 7 Dec: 520 mm/s at 80 % duty, full brake from there 12 mm; the simulated brake takes 8, so 4 mm are kept spare)"""
from sim_fifi import *
import sim_fifi
S = 8.0
mode = lambda mm, plus=0: 2 + plus + (mm // 20 << 3)
top = lambda: max(q[1] for q in W.trail)
speed = lambda a, b: (at(b)[1] - at(a)[1]) / (b - a)
R = dict(real=True)
for mm, least in ((300, 285), (400, 380), (500, 440)):
    go(sticks(S, S + 5, 100, 0, mode(mm)), S + 7, **R); v = speed(S + 3, S + 4.5); check("%d mm/s: gets there, straight" % mm, least < v < mm * 1.06 and max(abs(q[3]) for q in W.trail) < 4 and clips() == ["fifi"], "%.0f mm/s, off by max %.1f deg" % (v, max(abs(q[3]) for q in W.trail)), clips())
go(sticks(S, S + 5, 100, 0, mode(500)), S + 7, real=dict(KL=700, KR=560)); v = speed(S + 3, S + 4.5); check("empty battery, can't reach 500: still straight, no wiggle", v > 300 and max(abs(q[3]) for q in W.trail) < 5 and clips() == ["fifi"], "%.0f mm/s, off by max %.1f deg" % (v, max(abs(q[3]) for q in W.trail)), clips())
for mm, drop in ((300, 850), (400, 850), (500, 850), (300, 55), (500, 55)):
    worst = -999; over = []
    for k in range(12):                          # where she is when a reading comes differs
        random.seed(k); edge = 1200 + 3 * k; go(sticks(S, S + 7, 100, 0, mode(mm)), S + 8, desk=(-500, -500, edge, 500), drop=drop, **R); worst = max(worst, top() + 41 - edge); over.append("fi_stut" in clips())
    check("%d mm/s towards an edge %d mm deep: front caster stays on" % (mm, drop), worst < -4 and all(over), "%.0f mm to spare" % -worst)
    go(sticks(S, S + 7, 100, 0, mode(mm)), S + 9, wall=1500, **R); left = 1500 - 60 - top(); check("  towards a wall: stops short", 45 < left < 90, "%.0f mm left" % left)
go(sticks(S, S + 4, 100, 0, mode(500)) + sticks(S + 4, S + 6, 0, 0, mode(500)), S + 7, **R); d = W.x - at(S + 4)[1]; check("stick let go at 500: stops soon", d < 130, "%.0f mm" % d)
go(sticks(S, S + 4, 100, 0, mode(500)), S + 7, **R); d = W.x - at(S + 4)[1]; check("phone gone at 500", d < 290, "%.0f mm" % d)
go(sticks(S, S + 5, 100, 100, mode(500)), S + 7, **R)
side = [math.radians(abs(b[3] - a[3]) / (b[0] - a[0])) * b[4] / 9810 for a, b in zip(W.trail, W.trail[5:])]; check("full steering at 500: turns, not so hard that it looks like tipping", W.h < -100 and max(side) < .055 and clips() == ["fifi"], "h %.0f, %.3f g sideways (roll stop at %.3f)" % (W.h, max(side), fifi.MAX_ROLL_G))
go(sticks(S, S + 2, 0, 100, mode(500)), S + 4, **R); check("on the spot: as fast as Normal, not faster", 150 < -W.h < 260, "h %.0f" % W.h)
go(sticks(S, S + 4, -100, 0, mode(500)), S + 6, **R); check("backwards stays slow", -430 < W.x < -300, "x %.0f" % W.x)
go(sticks(S, S + 5, 100, 0, mode(500, 4)), S + 7, desk=(-500, -500, 600, 500), **R); check("safety off at 500: over the edge", W.x > 1500, "x %.0f" % W.x)
def spike(): W.blip = True
go(sticks(S, S + 5, 100, 0, 2) + [(S + 2, spike)], S + 7, **R); check("one wild reading at Normal: drives on", "fi_stut" not in clips(), clips())
sim_fifi.finish()
