"""The safety switch on the phone's Drive screen: her real program on a simulated fifi (30 Dec).
   python3 tools/test_guards.py
   Off = stick mode + 4: she drives whatever the sensors say. What must still stop her: the phone gone, a touch, blocked motors, the battery."""
from sim_fifi import *
import sim_fifi
S = 8.0; OFF = 4
top = lambda: max(q[1] for q in W.trail)
def turned(a, b): t = [q for q in W.trail if a < q[0] < b]; return sum(abs(q[3] - p[3]) for p, q in zip(t, t[1:]))
quiet = lambda: clips() == ["fifi"]              # only the hello at switch-on: no fi?!
small = (-500, -500, 300, 500)

# ---- off: nothing she sees stops her ----
go(sticks(S, S + 5, 100, 0, 1 + OFF), S + 7, desk=small); check("off: over the desk edge", W.x > 350 and quiet(), "x %.0f" % W.x, clips())
go(sticks(S, S + 5, 100, 0, 1 + OFF), S + 7, wall=250); check("off: doesn't stop for a wall", W.x > 350 and quiet(), "x %.0f" % W.x, clips())
lo = [(250, 50, 330, 160)]
go(sticks(S, S + 6, 60, 0, 1 + OFF), S + 8, boxes=lo, low=lo); check("off: pushes against a thing at her corner", W.hits > 0 and quiet(), W.hits, clips())
def stuck(): W.spin = True; W.pitch = 2.2
go(sticks(S, S + 6, 100, 0, 1 + OFF) + [(S + 1.5, stuck)], S + 8); check("off: stuck going straight, no wiggle, no stop", quiet() and turned(S, S + 7) < 8 and abs(at(S + 5.5)[4]) > 50, clips(), "turned %.0f" % turned(S, S + 7))
go([(S - 1, stuck)] + sticks(S, S + 5, 0, 100, 1 + OFF), S + 7); check("off: stuck turning, no stop", quiet() and W.pl > 100, clips(), "left wheel %.0f mm" % W.pl)
def lean(): global e0; W.roll = 25; e0 = M[7] >> 1
go(sticks(S, S + 5, 100, 0, 1 + OFF) + [(S + 1, lean)], S + 7); check("off: tilted while driving, goes on", W.x > 350 and quiet(), "x %.0f" % W.x, clips())
check("  but doesn't claim to know where she is", M[7] >> 1 != e0, e0, M[7] >> 1)
def blind(): W.blind = True
go(sticks(S, S + 5, 100, 0, 1 + OFF) + [(S + 1, blind)], S + 7); check("off: sensors die while driving, goes on", W.x > 350 and quiet(), "x %.0f" % W.x, clips())
go(sticks(S, S + 5, 100, 0, 1 + OFF), S + 8, blind=True); check("off: sensors dead from the start, drives", W.x > 250 and M[9] != remote.W_OTHER, "x %.0f" % W.x, clips(), M[9])
go(sticks(S, S + 3, 100, 0, 2 + OFF), S + 5); v = max(q[4] for q in W.trail); check("off: Normal is as fast as ever", 170 < v < 235, "%.0f mm/s" % v)
go(sticks(S, S + 5, 100, 0) + sticks(S + 5, S + 5.3, 0, 0) + sticks(S + 5.3, S + 8, 100, 0, 1 + OFF), S + 10, desk=small)
check("stopped at an edge, let go, switched off: goes forward", W.x > 350 and clips() == ["fifi", "fi_stut"], "x %.0f" % W.x, clips())

# ---- what still stops her ----
go(sticks(S, S + 2, 100, 0, 2 + OFF), S + 5); check("off: phone gone, she stops", W.x > 200 and W.x - at(S + 2)[1] < 110 and abs(W.vl) < 1, "within %.0f mm" % (W.x - at(S + 2)[1]))
go(sticks(S, S + 3, 100, 0, 1 + OFF) + [(S + 1.5, lambda: cmd(hl.CMD_PAUSE))], S + 6); check("off: touched, she stops", W.x < 150 and "fi_q" in clips(), "x %.0f" % W.x, clips())
go(sticks(S, S + 3, 100, 0, 1 + OFF) + [(S + 1.5, lambda: frame(0, 0, 255))] , S + 1.7); v = at(S + 1.65)[4]; check("off: Stop on the phone, slows", W.x > 80 and v < 100, "%.0f" % v)
go(sticks(S, S + 6, 100, 0, 1 + OFF), S + 8, stuck=True); check("off: motors blocked, she stops", M[9] == remote.W_STUCK and "fi_stut" in clips(), M[9], clips())
def low(): W.volt = 6.0
go(sticks(S, S + 6, 100, 0, 1 + OFF) + [(S + 1, low)], S + 8); check("off: battery sagging, she stops", W.x < 350 and "fii_sleepy" in clips(), "x %.0f" % W.x, clips())

# ---- on again ----
go(sticks(S, S + 1.5, 100, 0, 1 + OFF) + sticks(S + 1.5, S + 6, 100, 0), S + 8, desk=small); check("switched on while driving: stops at the edge", top() < 265 and "fi_stut" in clips(), "x %.0f" % top(), clips())
go(sticks(S, S + 3, 100, 0, 1 + OFF) + sticks(S + 3, S + 6, 100, 0), S + 8, desk=(-500, -500, 270, 500)); check("switched on with her nose over the edge: stops there", top() - at(S + 3)[1] < 40 and "fi_stut" in clips(), "%.0f mm on" % (top() - at(S + 3)[1]), clips())
go(sticks(S, S + 3, 100, 0, 1 + OFF) + sticks(S + 3, S + 6, 100, 0), S + 8, blind=True); check("switched on with dead sensors: stops, says why", M[9] == remote.W_SENSOR, M[9], clips())
go(sticks(S, S + 5, 100, 0), S + 7, blind=True); check("on: dead sensors, doesn't drive at all", abs(W.x) < 1 and M[9] == remote.W_SENSOR, "x %.0f" % W.x, M[9])
go(sticks(S, S + 2, 60, 0, 1 + OFF) + [(S + 5, lambda: route([(0, 0), (500, 0)]))], S + 16, desk=small); check("a route after driving with it off: guards are on", top() < 265 and "fi_stut" in clips(), "x %.0f" % top(), clips())
sim_fifi.finish()
