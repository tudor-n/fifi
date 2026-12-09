# fifi test 7 (9 Dec): STEP 0 data + the keyboard wall slide, run WITH USB IN so the PC watches live.
#   run:   mpremote run firmware/test_7_keyboard_run.py                  (drives! switch ON, catch hand ready)
#   hang:  mpremote exec "MODE='hang'" run firmware/test_7_keyboard_run.py   (motors never run)
#   fetch: mpremote fs cp :trace_run.csv /tmp/...   (or trace_hang.csv)
# RUN: forward only along the front strip, no turns (the USB cable can't follow a turn):
#   place her facing the desk's RIGHT end, her front-edge side 35 mm from the front edge (clear of the
#   mat's rounded corner), her back 61 mm from the desk's left end (centre at 120 mm).
#   A  420 mm/s straight up the mat edge (~250-290 mm), no stop at the step (momentum gets the wheels up),
#      stop on the mat at 360 mm
#   B  turn 10 deg right, diagonal ~141 mm to the approach line (wheel rim 1 mm off the wall, centre
#      69.5 mm from the front edge), turn back + the lean
#   D  crawl 100 mm/s leaning 1.5 deg into the wall (her LEFT) to 934 mm (wall end): wheel rim scrubs it
#   E  lean off, 150 mm/s to 1080 mm (front caster stays on the mat, which ends at 1140)
# Every IMU read (~100 Hz) + both wheel counts go to trace_run.csv (step 0 data: forward axis, climb
# signature). HANG: calibrates still 2 s, then records 20 s while you tip her over an edge BY HAND.
import fifi
import time
import gc
import math
from array import array

try:
    MODE
except NameError:
    MODE = "run"

X0 = 73              # mm from the desk's left end: her centre at the start (guide flush with the desk's left end -> back-stop face at 14 mm, + 59)
MAT = 250            # mat edge
WALL0, WALL1 = 514, 934
END = 1080
DASH_V, DASH_A = 420, 700   # 700: less wheel slip while accelerating (run 14 yawed 4 deg before the mat)
LEAN = 0.0           # deg into the wall. 2.5 made her climb the low wall at the switch-on overshoot (runs 20-22); clean runs 17-19 never touched it
# 9 Dec: the mat's front-left corner is ROUNDED - on a line near the front edge her left wheel climbed
# first (uneven jump, twist, lean). So she climbs further back and then moves over on a diagonal.
PLACE_SIDE = 35      # mm: her front-edge side from the desk's front edge at the start (owner: >= 30)
CLIMB_C = PLACE_SIDE + 59                  # her centre line while climbing (94)
WALL_FACE = 129      # mm from the front edge
RIGHT_BIAS = 0       # mm: runs 5-7 all landed further right (toward the drop) than planned: 5-8, >12, >12
# Lane: wheel touching the wall line = 70.5 (any further left hits the keyboard's slanted corner, runs 8-10);
# right wheel going over the drop ~ 55 (runs 6, 7, 12). Aim the MIDDLE; the lean after the corner takes her
# the last ~7 mm onto the wall.
APPROACH_C = 65.0 + RIGHT_BIAS   # 63 = right wheel on the edge (run 15), 69 = left wheel into the wall (run 16)
CLIMB_END = 360      # stop on the mat here (her front at 459, before the keyboard at 514); the
                     # shorter diagonal then ends at ~500, just before the wall
DIAG = 12            # deg (15 overshot to 22.8 on the soft mat; 12 so the step-over fits after the longer climb)
CORNER_CLEAR = 30    # mm past the wall start before leaning in
SLIDE_V = 100        # mm/s along the wall (runs 17-19 clean at 100; 160 rode up the wall, run 20)
END_V = 150          # mm/s after the wall
DIAG_MM = (CLIMB_C - APPROACH_C) / math.sin(math.radians(DIAG))   # ~141 mm, ends at ~499
DIAG_COS = math.cos(math.radians(DIAG))
assert CLIMB_END + DIAG_MM * DIAG_COS < WALL0 - 5, "diagonal would end past the wall start - lower CLIMB_END"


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
        self.lc = (f.encL.pos, f.encR.pos)

    def read(self):
        a, g = self.read0()
        i = self.i
        if i < self.n:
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
    return max(500, min(2000, (gc.mem_free() - 40000) // 36))


fifi.HEAD_K = 1.5    # 9 Dec run 14: 0.5 let a 4-7 deg heading error persist for 20 cm (= 1.9 mm of wheel
                     # correction at 4 deg) - the sideways offset grows meanwhile. Test a firmer hold.
f = fifi.Fifi()
tr = None
try:
    if MODE == "hang":
        f.start(cal_s=2.0)
        tr = Trace(f, buffer_size())
        f.log("HANG: recording 20 s - tip her over an edge by hand now (wheel over, body on the edge), "
              "then back, a few times. Motors stay OFF.")
        t0 = time.ticks_ms()
        while time.ticks_diff(time.ticks_ms(), t0) < 20000:
            rate, tilt = f.imu.update()
            if tr.i % 50 == 0:
                print("  t %4.1f s  tilt %.3f g  yaw rate %+6.1f" % (time.ticks_diff(time.ticks_ms(), t0) / 1000,
                                                                    tilt, rate))
            time.sleep_ms(10)
    else:
        f.start(cal_s=2.0)
        tr = Trace(f, buffer_size())
        f.log("KEYBOARD RUN: start at %d mm (side %d mm from the edge), climb at %d mm/s to %d, diagonal %.0f mm at %d deg "
              "to centre %.1f mm, wall slide to %d leaning %.1f deg, end %d mm"
              % (X0, PLACE_SIDE, DASH_V, CLIMB_END, DIAG_MM, DIAG, APPROACH_C, WALL1, LEAN, END))
        x = X0
        # 9 Dec run 1: stopping right after the climb left the wheels BELOW the step (caster up, wheels
        # spun). Momentum is what gets the wheels up, so: no stop - drive through the mat edge at full
        # speed in one move and only slow down before the wall (the wall slide resets her line anyway).
        tr.mark("A climb on the straight part of the mat edge")
        # Full speed THROUGH the whole climb, braking only after it (Dash: accelerate, hold 420, the reference
        # stops at CLIMB_END and the position loop brakes her onto it). With drive()'s trapezoid she was
        # already braking when the wheels met the step (~200 mm in), which made the climb weaker.
        mL, mR, emax = f._follow(Dash(CLIMB_END - x, DASH_V, DASH_A), "drive", f.target)
        f.log("climb (dash) %+d mm: wheels L %+.0f R %+.0f mm, heading %+.1f vs target %+.1f, max err %d counts"
              % (CLIMB_END - x, mL, mR, f.imu.heading, f.target, emax))
        x += (mL + mR) / 2
        f.pause(400)
        tr.mark("B diagonal to the approach line")
        # 9 Dec run 14: the climb leg itself drifted 18 mm towards the drop (heading -4..-7 deg, start
        # guide in place) and the fixed diagonal added 31 more -> hung. Use the tracked offset instead.
        here = CLIMB_C + tr.y
        need = here - APPROACH_C
        d = need / math.sin(math.radians(DIAG))
        room = (WALL0 - 5 - x) / DIAG_COS
        f.log("sideways: tracked %+.1f mm -> centre ~%.1f mm from the edge, needs %.1f mm -> diagonal %.0f mm (room %.0f)"
              % (tr.y, here, need, d, room))
        d = max(0.0, min(d, room))
        if d > 8:
            f.turn(-DIAG, 40, 150, tries=0)    # her right = towards the front edge; slow, ONE try: corrections on
                                               # the soft mat swing back and forth and scrub her sideways (run 21)
            f.pause(300)
            mL, mR = f.drive(d, 150, 300)
            x += (mL + mR) / 2 * DIAG_COS
            f.pause(300)
        else:
            f.turn(-DIAG, 40, 150, tries=0)    # keep the same turn pair so the next turn returns to 0
            f.pause(300)
        f.log("sideways after the diagonal: centre ~%.1f mm from the edge (aim %.1f)" % (CLIMB_C + tr.y, APPROACH_C))
        # 9 Dec runs 8-10: leaning in BEFORE the wall drove her into the keyboard's slanted left corner
        # (shape \ / at its ends, before the wall starts). So: dead straight past the corner, lean after.
        f.turn(DIAG, 40, 150, tries=0)         # back to the edge direction, no lean yet; what's left over is
                                               # corrected while ROLLING by the heading hold in the next straight
        f.pause(300)
        tr.mark("C straight past the keyboard corner")
        mL, mR = f.drive(WALL0 + CORNER_CLEAR - x, 100, 300)
        x += (mL + mR) / 2
        tr.mark("D wall slide")
        f.target += LEAN
        mL, mR = f.drive(WALL1 - x, SLIDE_V, 300)
        x += (mL + mR) / 2
        f.target -= LEAN
        f.pause(300)
        tr.mark("E on (heading hold straightens her)")
        mL, mR = f.drive(END - x, END_V, 300)
        x += (mL + mR) / 2
        tr.mark("done")
        f.log("DONE at %.0f mm (counted), heading %+.1f vs target %+.1f, I2C errors %d, flicker L %d R %d"
              % (x, f.imu.heading, f.target, f.imu.errors, f.encL.glitch, f.encR.glitch))
except fifi.SafetyStop as e:
    f.log("SAFETY STOP: %s" % e)
    for _ in range(3):                         # 3 slow blinks = stopped by a safety check
        f.led.value(1); time.sleep_ms(600); f.led.value(0); time.sleep_ms(400)
except Exception as e:
    f.log("ERROR: %r" % e)
    for _ in range(6):                         # 6 fast blinks = program error
        f.led.value(1); time.sleep_ms(150); f.led.value(0); time.sleep_ms(150)
finally:
    f.off()
    f.log("=== motors off ===")
    f.save_log()
    if tr is not None:
        tr.save("trace_hang.csv" if MODE == "hang" else "trace_run.csv")
