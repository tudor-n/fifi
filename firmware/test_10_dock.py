# fifi test 10 (9 Dec): the FULL keyboard route + HOMING back into the start corner (dock mock-up).
# Same as test 9 up to the end of the wall on the way back, then:
#   - on the mat, past the keyboard's left slant (~494): at x 390 turn 90 right, sidestep onto the 94 mm
#     line (the guide's line, clear of the mat's rounded corner), turn 90 right again -> facing the right end
#   - creep back to the mat's end, burst the wheels + front caster off, brake, re-square on the bare desk
#   - reverse slowly into the corner guide until the back stop holds her (x 73)
#   (the first version U-turned on the bare desk at x 200 - no room, a wheel caught the mat's edge)
# Was: fifi test 9 (9 Dec): the FULL keyboard route - out (left -> right), turn 180, back (right -> left), no
# guide placement in between. Joins test_7 (out) and test_8 (back), both proven on their own.
#   battery:  mpremote fs cp firmware/test_10_dock.py :test_10_dock.py
#             mpremote fs cp firmware/main_dock.py :main.py
# START: the FL corner guide on the FRONT-LEFT corner as for test 7 (facing the right end).
# x = mm from the desk's LEFT end. Her sideways position is tracked over the whole route:
#   centre from the front edge = 94 + tr.y   (tr.y + = towards the back of the desk, in desk terms)
#   OUT : climb to 340, diagonal to the 65 mm lane, straight past the corner, wall 514 -> 934 at 100 mm/s,
#         then on OFF the mat (it ends at ~1140) to x 1302 - bare desk, where turns are accurate
#   TURN: 180 deg in place at x 1302 (wheels stay > 40 mm from the right end)
#   BACK: test 8's run from there: climb the mat's right end (her climb line = wherever the out-run left
#         her, ~65 mm), stop at x 1055, diagonal onto the 65 mm lane, past the corner, wall 934 -> 514,
#         end at x 306 on the mat.
import fifi
import time
import gc
import math
from array import array

MODE = "run"                # "run": full route + homing; "dock": climb onto the mat, then the homing end only
X0 = 73
# 14 Dec run 3: parallel on the 65 lane she was still -2.7 deg at the edge, the right corner read 53-63 (desk 37) and
# +25 stopped her; peak 393 on the diagonal = her wheel really came within ~4 mm (the blind estimate said 65).
# The lane IS that close, so on the route the guard only stops when the wheel is AT the edge (hand test: right
# 124 flush, left 63 flush / 162 5 mm over). Steering away from the edge with it = next step.
fifi.EDGE_RISE = {"left": 40, "right": 70}
FRONT_GUARD = True           # 17 Dec (owner: "so she doesn't just drive into walls"): front obstacle stop ON, except on
                             # the mat climbs/descents (front_mat drives) - every logged route run's front minimum was
                             # 5-8 mm there (nose dips at the mat). Stops the run (SAFETY STOP: OBSTACLE).
TOF = True                   # 14 Dec: ToF EDGE guards on (corners only; front off until it's tested - the laptop /
                             # keyboard could sit < 6 cm ahead at the homing sidestep). Stop = wheel at the edge.
GUIDE_FENCE = 35             # mm, the corner guide's fence offset from the front edge (v2 print = 35)
START_C = GUIDE_FENCE + 59   # her centre line at the start (wheel outer face 58.5 + 0.5)
HOME_C = START_C + 5         # the line she comes home on. 10 Dec, 5 dock runs: on the guide's own line her
                             # flank is 0.5 mm off the fence; her sideways estimate is +/-3 mm, so at 91-93 the
                             # square rear-right corner met the fence's END head-on (pivots of 29-32 deg). 5 mm
                             # out she passes it; she docks ~4 mm off the fence (the back stop squares her).
LANE = 65.0
DASH_V, DASH_A = 420, 700
# Leave the climb alone: braking at 700 starts just BEFORE the wheels meet the mat, and that is what climbs. Full speed through
# it or stopping later left the front caster up and the wheels below the step (9 Dec, runs 27-28).
DIAG_OUT = 10                # proven on the out-run
DIAG_BACK = 16               # 14 Dec route run: 12 asked, 8.1 got, room only 131 mm (the keyboard's right end) ->
                             # 17 of the 27 mm needed, landed ~79, hit the keyboard's right slanted corner -> roll
                             # stop. Steeper so a short turn still fits the room.
DIAG_BACK_OLD = 12               # 88 -> 65 mm in the room before the keyboard
BACK_DIAG_TRIM = 10          # mm: 11 Dec, owner: on the way back the diagonal towards the edge drives less (5, then 10: wheel still on the edge)
LANE_BACK = 66.5             # back-run aim: middle of 63 (wheel on the edge) .. 70.5 (wheel on the wall).
                             # 9 Dec homing: aimed 65, landed 63.5 / 63.2 -> tipped once. (Out stays 65:
                             # 66 caught the keyboard's left slanted corner going out.)
CORNER_CLEAR = 30
LANE_MISS = 6                # mm towards the keyboard past the lane aim -> back up and try again
EDGE_SHY = 4                 # 28 Dec: aimed at 65 she landed at ~58-61 three times (short diagonals roll ~10-14 mm too far):
                             # after a landing on the edge, aim the next one this much further in
TURN_MISS = 7                # deg still off after the turn back + its slow fix -> back up and try again
                             # (14 Dec: a 10.8 deg turn back on the mat near the edge didn't move the wheels at all)
EDGE_NEAR = 25               # parallel again and the drop-side corner reads this much over the desk = wheel ~at the edge
STEP_TRIES = 3               # step-over attempts before giving up
RETREAT_MAX = 70             # mm backed up to try the step-over again ...
RETREAT_ANG = 12             # ... at this angle, tail AWAY from the problem (owner 14 Dec: backing up straight kept
                             # her wheel at the edge - thermos run hung). 70 mm at 12 deg = ~15 mm sideways.
# Lane keeping along the keyboard wall (14 Dec: 3 runs stopped mid-wall by the edge guard - the blind sideways
# estimate puts her a few mm closer to the edge than it thinks). The heading target leans KY deg per mm of
# lane error (max MAX_STEER). Whenever the drop-side corner starts to see the edge while she's ~parallel, the
# estimate is ANCHORED there (hand test: right corner rises ~2-3 mm before the wheel reaches the edge -> centre
# ~61.5; the left one only at the wheel line -> ~58.5).
KY = 0.5                     # 14 Dec bottle run: 0.3 (1 deg for the usual 3.5 mm) didn't get her off the edge in
MAX_STEER = 3.5              # 400 mm - the right corner read +13..+33 the whole wall
EDGE_PUSH = 0.06             # deg per mm the drop corner reads above ANCHOR_RISE: lean away harder the more it sees
ANCHOR_RISE = 12
ANCHOR_CLEAR = 6             # the anchor re-arms once the reading is back within this of the desk
# 14 Dec run 127: the LEFT corner anchored right after a missed turn back (3 deg off, reading +18): estimate
# 70.5 -> 58.5, the keeper then steered her ~12 mm towards the keyboard for the whole wall and she docked 3-5 cm
# off the fence. Anchoring now: RIGHT corner only (the left one sees the edge only at the wheel line - re-aim it
# first), only when she's really parallel, only after a few readings in a row, and never a jump > ANCHOR_MAX.
ANCHOR_SIDES = ("right",)
ANCHOR_PARALLEL = 1.5        # deg off the lane heading at most
ANCHOR_N = 3                 # fresh readings in a row above ANCHOR_RISE
ANCHOR_MAX = 6.0             # mm the estimate may move in one anchor
ANCHOR_C = {"right": 61.5, "left": 58.5}
WALL_TRIES = 2               # edge stops along the wall: back up a little (angled), keep going
WALL_RETREAT, WALL_RETREAT_ANG = 40, 8
SLIDE_V = 100
# out
CLIMB_END_OUT = 340
CLIMB_AIM = 1.5              # deg to her left on the BACK climb (+ = left = towards the front edge there):
                             # she drifts right 10-13 mm climbing; with it 90 / 93.6 instead of 97-100.
                             # NOT on the out climb: in the guide her right wheel is 0.5 mm from the fence -
                             # aiming left swung her into it, the wheel spun, she pivoted 92 deg (9 Dec).
WALL_L, WALL_R = 514, 934    # keyboard wall
TURN_X = 1302
OFF_V = 320                  # mm/s leaving the mat (150 got stuck at its end)
EXIT_DIAG_X = 995            # start the exit-line diagonal here (past the keyboard's right slanted corner)
EXIT_DIAG = 15
EXIT_C = 88                  # leave the mat / come back on this line: 29 mm side margin (straight part)
RETURN_C = 88
BACKUP_X = 1335              # back up here after the U-turn: ~154 mm run-up to the mat (was 121)
# back (x decreasing)
CLIMB_END_BACK = 1075       # nose at ~1016: 6 cm clear of the keyboard's right end (95.4 cm, owner 9 Dec)
END_BACK = 306
HOME_TURN_X = 390           # turn point ON the mat: wheels (reach 58.5) stay > 45 mm from the keyboard's left slant
                            # (~494) and > 75 mm from the mat's left end (~255) - room for the counted-x error
# Off the mat backwards, owner's 2-stage plan (9 Dec: the one-go 320 mm/s reverse to x 180 put her rear at 121 -
# into the guide's arm ends (132) -> -1 g bang, 18 deg twist, docked 50 deg off):
#   1. creep back until the wheels are just short of the mat's end (rear caster already down)
#   2. burst: wheels AND front caster off, stop with her rear still clear of the guide's arm ends
#   3. brake, re-square the heading on the bare desk, slow reverse into the guide
# 10 Dec dock-only: feeling the rear-caster drop with the IMU didn't work - the start-of-reverse jolt (+0.07 g)
# tripped it after 11 mm, and the real drop shows only as single-sample spikes. Reversing at 70 mm/s she
# STALLED ~0.4 s with the wheels at x ~249 (= the mat's end) and again with the front caster on it -> the
# burst is needed. Positions are counted (fine in dock-only; on the full route x can be cm off).
MAT_L = 250                 # mat's left end (x) on the 94 mm line (wheel stall at ~249, 10 Dec)
FEEL_V = 40                 # mm/s creep
CREEP_TO_X = MAT_L + 60      # 14 Dec (owner): the slow creep went too far again with the deck + payload - wheels off
                             # the mat at crawl speed, front caster still on it, wheels in the air -> 7 mm less
CREEP_TO_X_OLD = MAT_L + 53      # 11 Dec owner: creep 5 mm less (was +48; rear caster (41 behind) just down off the mat's end - owner 10 Dec: she paused)
                            # there (caster stall, counted ~288) = the right spot; 262 was a 2nd, extra creep
                            # (+36 was 'a couple mm' too far, owner 10 Dec -> +39)
                            # (+39: still 4 mm too far - wheels too far back, owner 10 Dec -> +43)
                            # (+43: front caster kept catching; owner: wheels more to the right -> +48, a longer
                            #  run-up before the wheels drop)
FENCE_END = 132             # x where the guide's fence arm ends: 132 (v2 / g38 prints), 109 (the _short prints)
# The burst must stop with the front caster off the mat (centre < MAT_L - 41 = 209) and her rear clear of the
# fence's end (centre > FENCE_END + 59). 10 Dec, 5 runs on the 132 guide: the window is only 191..209 and her
# real x scatters ~1 cm (climb slip) -> the front caster stayed on the mat 3 times. Aim for the middle.
# was: BURST_STOP_X = (MAT_L - 41 + FENCE_END + 59) // 2  (200 on the 132 guide) - but on HOME_C (5 mm off the
# fence line) her rear passes beside the fence's end, so it no longer limits the burst. Runs 2 + 4 (10 Dec) stopped
# at 204-206 counted with the front caster still on the mat -> go further: front caster ~17 mm past the mat's end.
BURST_STOP_X = 155          # 14 Dec (owner): with the deck + sensors + payload she stalled on the mat's end - wheels
                            # and front caster both - and had to be pushed off -> 13 mm further (caster ~38 mm past
                            # the mat's end; her rear still passes beside the fence's end on HOME_C) + more speed.
BURST_STOP_X_OLD = 168      # COUNTED x. 10 Dec: the crawl's contact with the back stop (real 73) read 57 counted ->
                            # here her count is ~16 mm SHORT of reality (wheel slip on the climb counts distance
                            # she didn't cover). 192 counted = ~208 real = front caster on the mat's edge -> it
                            # kept catching. 168 counted = ~184 real: front caster ~25 mm past the mat's end;
                            # her rear passes beside the fence's end on HOME_C. (The creep was tuned by eye, so
                            # it already includes the offset.)
BURST_OVERSHOOT = 10        # she slides on under braking: 9-16 mm counted on 10 Dec
BURST_AIM_X = BURST_STOP_X + BURST_OVERSHOOT
# was: BURST_AIM_X = 209    # profile end; braking right at the end (no settling) she overshoots only ~6 mm
                            # (10 Dec: asked 56, went 62 -> x 223, front caster still on the mat; the 27 mm
                            # overshoot was the settle-and-correct) -> stops ~203: front caster (41 ahead) off
                            # the mat, rear (59 behind) clear of the guide's arm ends (132)
BURST_V, BURST_A = 360, 1500   # 14 Dec: was 300 (stalled with the deck + payload).
BURST_V_OLD = 300              # ~190 mm/s as the wheels and then the front caster go over (70 stalled)
# 9 Dec run 2: the U-turn on the bare desk (x 200) put a wheel on the mat's edge -> STUCK stop. The gap
# between the guide (132) and the mat (~255) is ~123 mm, a pivot needs ~117: no room. Now both 90s are
# done on the mat at HOME_TURN_X (face the back, sidestep to the guide line, face the right end) and she
# REVERSES off the mat and into the guide.
DOCK_PUSH = 6               # (unused since 10 Dec: crawl + contact stop instead)
CRAWL_V, CRAWL_A = 50, 300  # mm/s, mm/s^2 for the last ~20 mm into the stop (a count every ~27 ms)
                            # (30 / 100 didn't break her free from standstill within 0.4 s, 10 Dec)
CONTACT_STEPS = 25          # control steps (~10 ms) with no count on a wheel = it's against the stop
START_STEPS = 60            # ~0.6 s (profile ~25 mm ahead) and a wheel still hasn't turned 2 counts = touching
# 11 Dec route run: the 70 mm/s reverse already put her right-rear corner on the guide; in the crawl that wheel
# SLIPPED (62 mm counted) while the left crept 15 mm, so neither wheel ever 'stalled' - she pivoted 11 deg on
# the corner and ended ~1 cm off the fence. Wheel counts lie when a wheel slips; the gyro doesn't: a straight
# reverse that twists, or wheels that drift apart, means a corner is on the guide -> stop.
TWIST_REV = 3.0             # deg: heading change that ends the 70 mm/s reverse (natural wobble there ~1-2 deg)
TWIST_CRAWL = 2.0           # deg: same for the crawl
SPLIT_COUNTS = 6            # counts (~8 mm): left and right travel differing this much in the crawl = one side held
                            # (from rest the first count comes at ~0.17 s; the false 'contact' was at 0.25 s)


class Dash:
    """Accelerate to v, hold v to the end: no slowing before the mat. The reference then simply stops at
    dist and the position loop brakes her onto it (~2 cm overshoot, pulled back)."""
    def __init__(self, dist, v, acc):
        self.ta = v / acc
        self.sa = 0.5 * acc * self.ta * self.ta
        self.v, self.a, self.d = v, acc, dist
        self.T = self.ta + (dist - self.sa) / v

    def at(self, t):
        if t <= 0:
            return 0.0, 0.0
        if t < self.ta:
            return 0.5 * self.a * t * t, self.a * t
        if t < self.T:
            return self.sa + self.v * (t - self.ta), self.v
        return self.d, 0.0


class Trace:
    """Wraps imu.read: every sample -> t ms, accel (g*4096), gyro (deg/s*50), wheel counts."""
    def __init__(self, f, n):
        self.f = f
        self.n = n
        self.i = 0
        # bytearray initialiser = raw memory in MicroPython (bytes would be iterated element by element).
        # On a battery boot (main.py imports this file) the heap is fragmented: 9 Dec a 36 kB block
        # failed -> try smaller buffers until they fit (fewer samples = the trace ends earlier, run goes on).
        while True:
            try:
                gc.collect()
                self.t = array("i", bytearray(4 * n))
                gc.collect()
                self.c = array("i", bytearray(8 * n))
                gc.collect()
                self.s = array("h", bytearray(12 * n))
                gc.collect()
                break
            except MemoryError:
                self.t = self.c = self.s = None
                if n <= 200:
                    raise
                n = n * 2 // 3
        self.n = n
        self.marks = []
        self.t0 = time.ticks_ms()
        self.read0 = f.imu.read
        f.imu.read = self.read
        # sideways tracking: + = towards the keyboard, from heading (0 = along the desk edge, set by the
        # start guide) x distance driven. Turns in place add ~0 (the wheels cancel).
        self.y = 0.0
        self.xd = 0.0                      # 14 Dec: desk x travelled the same way (heading ~180 on the way back -> -)
        self.lc = (f.encL.pos, f.encR.pos)

    def read(self):
        a, g = self.read0()
        i = self.i
        self.k = getattr(self, "k", 0) + 1
        if i < self.n and self.k % 4 == 0:   # every 4th read (~25 Hz): the route + homing is ~70 s
            self.t[i] = time.ticks_diff(time.ticks_ms(), self.t0)
            self.c[2 * i] = self.f.encL.pos
            self.c[2 * i + 1] = self.f.encR.pos
            for k in range(3):
                self.s[6 * i + k] = max(-32768, min(32767, int(a[k] * 4096)))
                self.s[6 * i + 3 + k] = max(-32768, min(32767, int(g[k] * 50)))
            self.i = i + 1
        cL, cR = self.f.encL.pos, self.f.encR.pos
        ds = ((cL - self.lc[0]) + (cR - self.lc[1])) * 0.5 * fifi.MM_PER_COUNT
        self.lc = (cL, cR)
        self.y += ds * math.sin(math.radians(self.f.imu.heading))
        self.xd += ds * math.cos(math.radians(self.f.imu.heading))
        return a, g

    def mark(self, label):
        self.marks.append((self.i, label))
        self.f.log("@%d %s" % (self.i, label))

    def save(self, name):
        with open(name, "w") as fo:
            fo.write("# marks: %s\n" % ";".join("%d=%s" % m for m in self.marks))
            fo.write("t_ms,ax,ay,az,gx,gy,gz,encL,encR\n")
            for i in range(self.i):
                s = self.s
                fo.write("%d,%d,%d,%d,%d,%d,%d,%d,%d\n" % (
                    self.t[i], s[6 * i], s[6 * i + 1], s[6 * i + 2], s[6 * i + 3], s[6 * i + 4], s[6 * i + 5],
                    self.c[2 * i], self.c[2 * i + 1]))
        print("saved %d samples to %s" % (self.i, name))


def buffer_size():
    gc.collect()
    return max(500, min(2000, (gc.mem_free() - 60000) // 36))   # 60 kB left for the run + saving


fifi.HEAD_K = 1.5


def centre():
    return START_C + tr.y


class Retry(Exception):
    """Something went wrong but nothing is hanging: back up and try the step-over again.
    Make it with retry(msg, away): away = which side the problem is on, "edge" or "keyboard".
    (MicroPython: no Exception.__init__ to call from a subclass - 14 Dec crash - so the field is set after.)"""
    pass


def front_mat(mm, v, a):
    """A forward drive over the mat's edge (climb on / drive off): front guard off for it - the mat itself
    reads as an obstacle. Logs what the front saw meanwhile."""
    if f.tof is None:
        return f.drive(mm, v, a)
    f.tof.armed["front"] = False
    m0, f.tof.front_min = f.tof.front_min, 9999
    try:
        return f.drive(mm, v, a)
    finally:
        f.log("  (front guard off over the mat's edge: closest %d mm)" % f.tof.front_min)
        f.tof.front_min = min(m0, 9999)
        f.tof.armed["front"] = FRONT_GUARD


def retry(msg, away="edge"):
    e = Retry(msg)
    e.away = away
    return e


def step_over(going_right, x, wall_x, ang, lane=LANE, trim=0, shy=0):
    """Diagonal onto the lane, length from the tracked position. going_right: the front edge is on her
    right (out-run); otherwise on her left (back-run). Returns the new x. shy = aim this many mm further from the edge."""
    here = centre()
    need = here - lane                     # > 0: move towards the front edge
    if need > 0:
        need = max(0, need - shy)
    cos_a = math.cos(math.radians(ang))
    room = (abs(wall_x - x) - 5) / cos_a
    d = min(abs(need) / math.sin(math.radians(ang)), room)
    f.log("sideways: centre ~%.1f mm from the edge, needs %+.1f -> diagonal %.0f mm (room %.0f)"
          % (here, need, d, room))
    guard_off = False
    if d - (trim if need > 0 else 0) > 8:
        toward_edge = -1 if going_right else 1        # out: front edge = her right (-); back: her left (+)
        side = toward_edge if need > 0 else -toward_edge
        # 14 Dec, 2 runs: the edge guard stopped her on this diagonal. Angled ~9 deg at the edge, the corner
        # spot (out at the nose, ~70 mm ahead of the wheels) leads the wheel by ~11 mm, so it sees the edge
        # while the wheel is still ~12 mm in (centre ~71) - short of the lane. While she's angled at the
        # edge the drop-side guard is off (the ROLL stop still runs); back on once she's parallel again.
        drop = "right" if going_right else "left"
        guard_off = f.tof is not None and side == toward_edge
        if guard_off:
            f.tof.armed[drop] = False
        h0 = f.target                      # the straight heading to come back to
        h1, p1 = f.imu.heading, (f.encL.pos, f.encR.pos)
        f.turn(side * ang, 40, 150, tries=0)
        f.pause(300)
        # 28 Dec: stuck on the mat's edge (caster up, wheels spinning) she carried on and "drove" the diagonal
        moved = min(abs(f.encL.pos - p1[0]), abs(f.encR.pos - p1[1])) * fifi.MM_PER_COUNT
        if abs(side * ang + h0 - h1) > 5 and moved > 3 and abs(f.imu.heading - h1) < 1:
            raise fifi.SafetyStop("STUCK: wheels turned %.0f mm, she didn't - not up on the mat?" % moved)
        # 9 Dec homing: the turn overshot 16 for 12 and the planned 130 mm diagonal (sized for 12) put her at
        # 61 mm - wheel over the edge. Hold the angle she actually got and size the diagonal for it.
        got = f.imu.heading - h0
        if abs(got) >= 0.5 * ang and got * side > 0:
            f.target = h0 + got
            a = math.radians(abs(got))
            left = max(0, abs(centre() - lane) - (shy if need > 0 else 0))
            room = (abs(wall_x - x) - 5) / math.cos(a)
            d = min(left / math.sin(a), room)
            f.log("  turned %+.1f (asked %+d): diagonal re-sized to %.0f mm" % (got, side * ang, d))
        else:
            a = math.radians(ang)
        if need > 0 and trim:
            d -= trim
            f.log("  diagonal trimmed by %d mm -> %.0f mm" % (trim, d))
        if d > 3:
            mL, mR = f.drive(d, 150, 300)
            dx = (mL + mR) / 2 * math.cos(a)
            x = x + dx if going_right else x - dx
            f.pause(300)
        f.turn(h0 - f.target, 40, 150, tries=0)    # back to the straight heading
        f.pause(300)
        # 9 Dec homing run 2: the turn back overshot 21 for 12 (soft mat) -> 8 deg into the keyboard's corner
        # before the heading hold could pull her out. Big misses only: one slow fix (small ones scrub her).
        err = f.target - f.imu.heading
        if abs(err) > 4:
            f.log("  turn-back missed by %+.1f deg - one slow fix" % err)
            f.turn(0, 30, 120, tries=0)
            f.pause(300)
            err = f.target - f.imu.heading
            if abs(err) > TURN_MISS:
                raise retry("turn back failed, still %+.1f deg off" % err)
    if guard_off:
        f.tof.check(False)                 # fresh readings, now parallel
        f.log("  %s corner parallel again: %s mm (desk %d) - guard back on" % (drop, f.tof.mm[drop], f.tof.base[drop]))
        if f.tof.mm[drop] is not None and f.tof.mm[drop] > f.tof.base[drop] + EDGE_NEAR:
            # the corner sees the edge with her parallel: the wheel is right at it, whatever the estimate says.
            # Re-anchor the sideways estimate there (wheel outer face 58.5 from her centre + ~1 mm).
            was = centre()
            tr.y = 60.0 - START_C
            raise retry("%s corner sees the edge while parallel (%d mm): centre re-set %.1f -> 60.0"
                        % (drop, f.tof.mm[drop], was))
        f.tof.armed[drop] = True
    f.log("sideways after the diagonal: centre ~%.1f mm (aim %.1f)" % (centre(), lane))
    # 14 Dec: landed 12 mm towards the keyboard and drove on into its slanted corner. Off the lane by this much
    # towards the keyboard = stop here, before the corner, instead of climbing it.
    if centre() - lane > LANE_MISS:
        raise retry("lane missed: centre ~%.1f mm, aim %.1f - would hit the keyboard's corner" % (centre(), lane),
                    "keyboard")
    return x


def step_over_retry(going_right, x, wall_x, ang, lane=LANE, trim=0):
    """step_over with recovery (owner, 14 Dec): if it lands off the lane, can't turn back, or the edge guard
    trips, back up along her heading (sideways progress is kept), square up and try again - up to STEP_TRIES.
    A hang (ROLL / TILT), stall or I2C trouble still ends the run."""
    x_start, xd0 = x, tr.xd
    shy = 0
    for attempt in range(1, STEP_TRIES + 1):
        try:
            return step_over(going_right, x, wall_x, ang, lane, trim, shy)
        except (Retry, fifi.SafetyStop) as e:
            if isinstance(e, fifi.SafetyStop) and not str(e).startswith("EDGE"):
                raise
            if attempt == STEP_TRIES:
                raise fifi.SafetyStop("step-over gave up after %d tries: %s" % (attempt, e))
            # where is she? the trace keeps her x implicitly; use the counted x from the wheels since x_start
            tr.mark("RETRY %d" % attempt)
            f.log("RETRY %d: %s" % (attempt, e))
            if "sees the edge" in str(e) or str(e).startswith("EDGE"):
                shy = EDGE_SHY
            retreat(going_right, getattr(e, "away", "edge"), RETREAT_MAX, RETREAT_ANG)
            x = x_start + (tr.xd - xd0)        # desk x from the tracked heading + wheels (diagonal + back-up)
            f.log("  now at x ~%.0f, centre ~%.1f mm - trying again" % (x, centre()))
    return x


def retreat(going_right, away, back, ang):
    """Back up `back` mm with her TAIL angled `ang` deg away from the problem (nose towards it), so reversing
    moves her off it sideways, then square up to the lane heading; guards back on. A pivot moves each wheel
    along its own track, so turning the nose towards the edge doesn't push the drop-side wheel over.
    away: "edge" (problem = the drop) or "keyboard". Sideways moves are kept in the tracked estimate."""
    if f.tof is not None:
        f.tof.armed["left"] = f.tof.armed["right"] = False      # a corner may still be over the edge
    toward_edge = -1 if going_right else 1                       # heading sign that points her nose at the edge
    # keyboard side: straight back (swinging her nose at the keyboard's slanted corner could catch it; the
    # next diagonal does the sideways part - that worked in the 14 Dec thermos run)
    a = ang * toward_edge if away == "edge" else 0
    h = f.target                            # the lane heading
    f.turn(a, 30, 120, tries=1)             # nose towards the problem (target h + a)
    f.pause(250)
    mL, mR = f.drive(-back, 80, 200)        # tail first, away from it
    f.pause(250)
    f.turn(h - f.target, 30, 120, tries=2)  # square up to the lane heading
    f.pause(300)
    # 28 Dec: she couldn't turn back, tried again still pointing at the drop, and hung her right side over it
    err = f.target - f.imu.heading
    if abs(err) > 4:                        # that run: 6.8. Good retries: under 1.5
        raise fifi.SafetyStop("can't square up, still %+.1f deg off - not trying again next to the drop" % err)
    if f.tof is not None:
        f.tof.check(False)
        f.tof.armed["left"] = f.tof.armed["right"] = True
    f.log("  backed up %.0f mm at %+.0f deg (away from the %s), squared up: centre ~%.1f"
          % (abs(mL + mR) / 2, a, away, centre()))


def lane_keeper(lane, going_right):
    """f.steer function for the wall drives: lean towards the lane, lean away harder the more the drop-side
    corner sees of the edge, and (right corner only) anchor the estimate on the edge once per contact."""
    s = 1 if going_right else -1           # + heading = her left = away from the edge going out, towards it back
    drop = "right" if going_right else "left"
    st = {"latched": False, "n": 0, "last": None}
    def steer():
        push = 0.0
        if f.tof is not None:
            v = f.tof.mm[drop]
            if v is not None:
                rise = v - f.tof.base[drop]
                fresh = v is not st["last"]
                st["last"] = v
                if rise > ANCHOR_RISE:
                    push = EDGE_PUSH * (rise - ANCHOR_RISE)
                    if fresh:
                        st["n"] += 1
                    if (drop in ANCHOR_SIDES and not st["latched"] and st["n"] >= ANCHOR_N
                            and abs(f.imu.heading - f.target) < ANCHOR_PARALLEL and centre() > ANCHOR_C[drop]):
                        st["latched"] = True
                        jump = centre() - ANCHOR_C[drop]
                        if jump <= ANCHOR_MAX:
                            f.lines.append("  anchor: %s corner at the edge (%d mm) -> centre %.1f -> %.1f"
                                           % (drop, v, centre(), ANCHOR_C[drop]))
                            tr.y = ANCHOR_C[drop] - START_C
                        else:
                            f.lines.append("  anchor skipped: would move the estimate %.1f mm (%d mm)" % (jump, v))
                elif rise < ANCHOR_CLEAR:
                    st["latched"] = False
                    st["n"] = 0
        off = KY * (lane - centre()) + push      # + = away from the edge (in lane terms)
        return s * max(-MAX_STEER, min(MAX_STEER, off))
    return steer


def along(x, x_end, v, going_right, lane):
    """Drive along the keyboard wall from x to x_end (desk x) with lane keeping. An edge stop here = back up
    a little, angled away from the edge (anchored there first), and carry on - up to WALL_TRIES."""
    xd0, x0 = tr.xd, x
    drop = "right" if going_right else "left"
    f.steer = lane_keeper(lane, going_right)
    try:
        for attempt in range(WALL_TRIES + 1):
            left_mm = abs(x_end - x)
            if left_mm < 5:
                break
            try:
                f.drive(left_mm, v, 300)
                x = x0 + (tr.xd - xd0)
                break
            except fifi.SafetyStop as e:
                edge = str(e).startswith("EDGE")
                if not (edge or str(e).startswith("STUCK")) or attempt == WALL_TRIES:
                    raise
                x = x0 + (tr.xd - xd0)
                tr.mark("WALL RETRY %d" % (attempt + 1))
                f.log("WALL RETRY %d at x ~%.0f: %s" % (attempt + 1, x, e))
                f.steer = None
                if edge:
                    tr.y = ANCHOR_C[drop] - 2 - START_C    # the wheel is at the edge
                    retreat(going_right, "edge", WALL_RETREAT, WALL_RETREAT_ANG)
                else:                                      # nose up on something (14 Dec): straight back, go again
                    retreat(going_right, "step", WALL_RETREAT, 0)
                f.steer = lane_keeper(lane, going_right)
                x = x0 + (tr.xd - xd0)
    finally:
        f.steer = None
    return x


def dock(x):
    """The homing end: creep back to the mat's end, burst off it, brake, re-square, reverse into
    the guide. She must be on the mat on the guide line, facing the right end. Returns the counted x."""
    tr.mark("HOME creep to the mat's end")
    f.pause(300)
    if x > CREEP_TO_X + 3:
        mL, mR = f.drive(-(x - CREEP_TO_X), FEEL_V, 150)
        x += (mL + mR) / 2
        f.pause(300)
    tr.mark("HOME burst off the mat")
    mL, mR = f.drive(-(x - BURST_AIM_X), BURST_V, BURST_A, settle=100000)   # brake at the end, no creeping back
    x += (mL + mR) / 2
    f.log("off the mat: counted x %.0f (profile end %d, ~%d expected)" % (x, BURST_AIM_X, BURST_STOP_X))
    f.pause(600)
    err = f.target - f.imu.heading
    if abs(err) > 1.5:
        tr.mark("HOME re-square")
        f.log("re-square on the desk: heading off by %+.1f" % -err)
        f.turn(0, 40, 150, tries=2)
        f.pause(300)
    f.log("before docking: x %.0f, centre ~%.1f mm (home line %d)" % (x, centre(), HOME_C))
    tr.mark("HOME reverse into the guide")
    # 10 Dec: pushing 6 mm past the stop face, a 1-2 deg skew put one rear corner on the stop first and the
    # other wheel pivoted her 40 deg around it. Now: back in to 20 mm short of the stop, then crawl until
    # either wheel stalls (contact) and stop there.
    rev_hit = [None]
    if x > X0 + 25:
        h_r = f.imu.heading
        def twisted():
            if abs(f.imu.heading - h_r) > TWIST_REV:
                rev_hit[0] = "twist %+.1f deg" % (f.imu.heading - h_r)
                return True
            return False
        mL, mR = f.drive(-(x - (X0 + 20)), 70, 200, until=twisted)
        x += (mL + mR) / 2
        if rev_hit[0]:   # a corner is probably on the guide already; the crawl confirms it (stops within ~2 deg more)
            f.log("reverse stopped early by %s (L %+.0f R %+.0f mm)" % (rev_hit[0], mL, mR))
        f.pause(200)
    tr.mark("HOME crawl to the stop")
    # 10 Dec: the first version saw "no counts" in the first 0.25 s from standstill and called it contact
    # before she moved (ended 1-2 mm short). Now a wheel stall only counts once both wheels have turned
    # 2+ counts; if neither gets going within START_STEPS she really is already against the stop.
    L0c, R0c = f.encL.pos, f.encR.pos
    ws = [L0c, R0c, 0, 0, 0]              # last positions, steps since L / R moved, steps in total
    hit = [None]
    h_c = f.imu.heading
    def touching():
        l, r = f.encL.pos, f.encR.pos
        if abs(f.imu.heading - h_c) > TWIST_CRAWL:
            hit[0] = "twist %+.1f deg (one corner on the stop)" % (f.imu.heading - h_c)
            return True
        if abs((l - L0c) - (r - R0c)) >= SPLIT_COUNTS:
            hit[0] = "wheels split L %d R %d counts (one side held)" % (l - L0c, r - R0c)
            return True
        ws[2] = 0 if l != ws[0] else ws[2] + 1
        ws[3] = 0 if r != ws[1] else ws[3] + 1
        ws[0], ws[1] = l, r
        ws[4] += 1
        if abs(l - L0c) < 2 or abs(r - R0c) < 2:          # not both rolling yet
            if ws[4] >= START_STEPS:     # one corner already on the stop: don't let the other wheel pivot her
                hit[0] = "already touching (wheel didn't start: L %d R %d counts)" % (l - L0c, r - R0c)
                return True
            return False
        if ws[2] >= CONTACT_STEPS or ws[3] >= CONTACT_STEPS:
            hit[0] = "contact (%s wheel stalled)" % ("left" if ws[2] >= CONTACT_STEPS else "right")
            return True
        return False
    mL, mR = f.drive(-(x - X0 + 15), CRAWL_V, CRAWL_A, until=touching, settle=100000)
    x += (mL + mR) / 2
    f.log("crawl: L %+.0f R %+.0f mm, stopped by %s" % (mL, mR, hit[0] or "distance (no contact felt)"))
    f.pause(300)
    f.log("DOCKED? counted x %.0f (stop at %d), centre ~%.1f mm, heading %+.1f vs target %+.1f"
          % (x, X0, centre(), f.imu.heading, f.target))
    return x

f = fifi.Fifi()
tr = None
try:
    f.start(cal_s=2.0, tof=TOF)
    if f.tof is not None:
        f.tof.armed["front"] = FRONT_GUARD
    tr = Trace(f, buffer_size())
    if MODE == "dock":
        f.log("DOCK-ONLY: climb, onto the %d mm line at x %d, then home into the guide" % (HOME_C, HOME_TURN_X))
    else:
        f.log("KEYBOARD ROUND + HOME: out to x %d, turn 180, back, home into the guide" % TURN_X)
    x = X0
    if MODE == "dock":
        # dock-only test (10 Dec): from the guide straight onto the mat, onto the guide line, then dock.
        # The full route's way back is the weak stretch (~7 mm lane, blind); this tests the docking alone.
        tr.mark("DOCK-ONLY climb")
        mL, mR = front_mat(CLIMB_END_OUT - x, DASH_V, DASH_A)   # the proven climb
        x += (mL + mR) / 2
        f.pause(400)
        mL, mR = f.drive(HOME_TURN_X - x, 100, 300)
        x += (mL + mR) / 2
        f.pause(300)
        tr.mark("DOCK-ONLY onto the guide line")
        f.turn(90, 60, 180, tries=2)       # facing the back of the desk
        f.pause(400)
        step = HOME_C - centre()
        f.log("onto the home line: centre ~%.1f -> %.1f mm: drive %+.0f mm" % (centre(), HOME_C, step))
        if abs(step) > 3:
            f.drive(step, 100, 300)
            f.pause(400)
        f.turn(-90, 60, 180, tries=2)      # facing the right end again
        f.pause(400)
    else:
        # ---------------- OUT ----------------
        tr.mark("OUT climb")
        # owner 9 Dec: pushed tight into the corner guide she always fails the same way - stuck on the mat
        # edge, too close to the drop. Logs agree: the climb drifts her 4-10 mm towards the edge (centre 94 ->
        # 84-90 at the step-over; the two failures were the 84s). An aimed climb pushed her into the guide's
        # fence (see CLIMB_AIM) -> the fix is a wider guide fence (START_C follows GUIDE_FENCE).
        mL, mR = front_mat(CLIMB_END_OUT - x, DASH_V, DASH_A)
        x += (mL + mR) / 2
        f.pause(400)
        tr.mark("OUT step-over")
        x = step_over_retry(True, x, WALL_L, DIAG_OUT)
        tr.mark("OUT past the corner + wall")
        x = along(x, WALL_L + CORNER_CLEAR, 100, True, LANE)
        x = along(x, WALL_R, SLIDE_V, True, LANE)
        f.pause(300)
        # 9 Dec round runs 6-8: leaving the mat on the 65 mm lane, her right (drop-side) wheel came off the
        # mat's ROUNDED right corner first -> yaw towards the drop (-4 to -5 deg), once hanging (run 7). So past
        # the keyboard's right slanted corner, step back onto the straight-part line before leaving the mat.
        tr.mark("OUT to the exit line")
        x = along(x, EXIT_DIAG_X, 100, True, LANE)   # 14 Dec: the bottle run's edge stop was here, unguided
        f.pause(300)
        need = EXIT_C - centre()               # > 0: away from the front edge = her LEFT (+) going out
        d = abs(need) / math.sin(math.radians(EXIT_DIAG))
        f.log("exit line: centre ~%.1f -> %.1f mm, diagonal %.0f mm" % (centre(), EXIT_C, d))
        if d > 8:
            side = 1 if need > 0 else -1
            f.turn(side * EXIT_DIAG, 40, 150, tries=0)
            f.pause(300)
            mL, mR = f.drive(d, 150, 300)
            x += (mL + mR) / 2 * math.cos(math.radians(EXIT_DIAG))
            f.pause(300)
            f.turn(-side * EXIT_DIAG, 40, 150, tries=0)
            f.pause(300)
        tr.mark("OUT off the mat to the turn point")
        # 9 Dec round runs 2 + 4: at 150 mm/s she got stuck getting OFF the mat's right end (nose-up 3-4 deg
        # for 0.6 s -> stuck stop; the mat's end edge probably curls up a little). Momentum, as for the climb.
        mL, mR = front_mat(TURN_X - x, OFF_V, DASH_A)
        x += (mL + mR) / 2
        f.pause(400)
        f.log("OUT done at x %.0f, centre ~%.1f mm" % (x, centre()))
        # ---------------- TURN ----------------
        # 9 Dec round runs 6 + 8: after a plain 180 she started back ~63 mm from the edge, too close for the
        # mat's rounded right corner - the climb went uneven (-6 to -12 deg) and she stuck. So the U-turn is two
        # 90s on the bare desk with a measured sidestep between them: she starts back on the RETURN_C line.
        tr.mark("TURN 90 + sidestep + 90")
        f.turn(90, 90, 180)                    # facing the back of the desk
        f.pause(400)
        step = RETURN_C - centre()             # + = further from the front edge = forward now
        f.log("U-turn sidestep: centre ~%.1f -> %.1f mm: drive %+.0f mm" % (centre(), RETURN_C, step))
        if abs(step) > 3:
            f.drive(step, 120, 300)
            f.pause(400)
        f.turn(90, 90, 180)                    # facing the left end
        f.pause(500)
        f.log("after the U-turn: centre ~%.1f mm" % centre())
        # 9 Dec: the run-up from the turn point (121 mm to the mat) wasn't enough to clear the climb - back up
        # towards the right end first. At x 1335 her rear caster is ~20 mm from the end (wheels ~60 mm).
        tr.mark("BACK up for a run-up")
        mL, mR = f.drive(-(BACKUP_X - x), 80, 200)
        x -= (mL + mR) / 2
        f.pause(400)
        # ---------------- BACK ----------------
        tr.mark("BACK climb")
        # both climbs drift her to her RIGHT (out 4-10 mm, back 10-13 mm: 87.5 -> 97-100, so the step-over ran
        # out of room and landed at 70 = touching the wall). Aim left here too (= towards the front edge now).
        f.target += CLIMB_AIM
        mL, mR = front_mat(x - CLIMB_END_BACK, DASH_V, DASH_A)
        f.target -= CLIMB_AIM
        x -= (mL + mR) / 2
        f.pause(400)
        tr.mark("BACK step-over")
        x = step_over_retry(False, x, WALL_R, DIAG_BACK, LANE_BACK, BACK_DIAG_TRIM)
        tr.mark("BACK past the corner + wall")
        x = along(x, min(x - 10, WALL_R - CORNER_CLEAR), 100, False, LANE_BACK)
        x = along(x, WALL_L, SLIDE_V, False, LANE_BACK)
        f.pause(300)
        # ---------------- HOME ----------------
        tr.mark("HOME to the sidestep point")
        mL, mR = f.drive(x - HOME_TURN_X, 100, 300)
        x -= (mL + mR) / 2
        f.pause(300)
        tr.mark("HOME sidestep to the guide line")
        f.turn(-90, 60, 180, tries=2)          # facing the back of the desk
        f.pause(400)
        step = HOME_C - centre()               # + = away from the front edge = forward now
        f.log("home sidestep: centre ~%.1f -> %.1f mm: drive %+.0f mm" % (centre(), HOME_C, step))
        if abs(step) > 3:
            f.drive(step, 100, 300)
            f.pause(400)
        f.turn(-90, 60, 180, tries=2)          # same way again -> facing the right end, as at the start
        f.pause(400)
    x = dock(x)
    tr.mark("done")
    if f.tof is not None:
        f.log("ToF: corner peaks L %d R %d mm (desk L %d R %d), front min %d, I2C errors %d"
              % (f.tof.peak["left"], f.tof.peak["right"], f.tof.base["left"], f.tof.base["right"],
                 f.tof.front_min, f.tof.errors))
    f.log("DONE at x %.0f (counted), centre ~%.1f mm, heading %+.1f vs target %+.1f, I2C errors %d"
          % (x, centre(), f.imu.heading, f.target, f.imu.errors))
except fifi.SafetyStop as e:
    f.log("SAFETY STOP: %s" % e)
    if f.tof is not None:
        f.log("ToF: corner peaks L %d R %d mm (desk L %d R %d), last L %s R %s"
              % (f.tof.peak["left"], f.tof.peak["right"], f.tof.base.get("left", 0), f.tof.base.get("right", 0),
                 f.tof.mm["left"], f.tof.mm["right"]))
    for _ in range(3):
        f.led.value(1); time.sleep_ms(600); f.led.value(0); time.sleep_ms(400)
except Exception as e:
    f.log("ERROR: %r" % e)
    for _ in range(6):
        f.led.value(1); time.sleep_ms(150); f.led.value(0); time.sleep_ms(150)
finally:
    f.off()
    f.log("=== motors off ===")
    f.save_log()
    if tr is not None:
        # 9 Dec: one save left an empty trace (out of RAM while formatting, most likely) - collect first and
        # write down why if it still fails
        gc.collect()
        try:
            tr.save("trace_run.csv")
        except Exception as e:
            try:
                with open("fifi_log.txt", "a") as fl:
                    fl.write("trace save failed: %r (free %d)\n" % (e, gc.mem_free()))
            except Exception:
                pass
