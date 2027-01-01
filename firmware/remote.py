# fifi driven from the phone / her screen (28 Dec). The head passes on: stick frames (RC), a drawn route, the buttons.
#   Shared memory (head/main/link.h has the same list):
#   out: 3 state  4 face to show (face_t number, 255 = head decides)  5-6 mV  9 why she stopped (WHY_*)
#        7 flags: bit 0 distance sensors run, bits 1-7 change when she can't know where she is any more (lifted, restarted)
#        10-15 x, y [mm], heading [0.1 deg] since switch-on, signed 16 bit  19 speed [4 mm/s], signed
#        29 front distance [cm, 255 = nothing]  30 / 31 left / right corner: mm above the desk reading (0-199), 200 + n = n mm
#        nearer than the desk: something stands there
#   in:  24-28 stick frame: seq, throttle, steering (-100..100, + = forward / right), mode (1 crawl, 2 normal, 255 STOP;
#               +4 = safety off, see FREE; +8 * n = the speed slider: n * 20 mm/s instead), check
#        254-255 volume: percent (0-100), +128 = "say it"; 255 = byte 254 ^ 0x5A
#        40-253 route: n, mode, crc32, n x (x forward, y left) in mm, signed 16 bit. mode 1 crawl, 2 normal,
#               +128 = planned by the head on its map: points are in her own x, y (bytes 10-13), a new one may come while she drives
#               +64 = the same trip goes on: no "fifi"
#               +32 = look around first: once round on the spot, so the head's map has more on it before it picks a way
#               +16 = then into the dock (dock.py): the last two points aren't driven to. They say where it is: 28 cm in front of the
#               docked place, and that place
# Safety is all here on the Pico: no new frame for FRAME_MS = she stops; edge under a corner, something in front, lifted,
# stuck = she stops, whatever the phone says (unless its safety switch is off: FREE). There is NO sensor at the back: reversing is slow, and only the ROLL stop helps.
import time
import math
import struct
import os
import binascii
import fifi
import sounds
import head_link as hl
from fifi import SafetyStop

IDLE, HAPPY, DRIVING, TURN_L, TURN_R, EDGE, LIFT, ARRIVED, LOVE, STARTLED, LOW, BOOP_L, BOOP_R, ASLEEP = range(14)
AUTO = 255
W_NONE, W_LEFT, W_RIGHT, W_FRONT, W_STUCK, W_LIFTED, W_BATTERY, W_SENSOR, W_TOUCH, W_PHONE, W_DONE, W_OTHER, W_HELP, W_LTHING, W_RTHING, W_LODD, W_RODD, W_DOCK = range(18)

FRAME_MS = 300                 # no new stick frame for this long = stop (the phone sends one every 50 ms)
SPEED = {1: 100, 2: 200}       # mm/s: crawl, normal
TOP = 500                      # mm/s, the slider. Floor, 7 Dec: 520 is all she has at 80 % duty; the rest is for steering
FAST = 250                     # mm/s: from here one clear corner reading is an edge. Her front caster is 29 mm behind where they look,
                               # a second reading costs 11 mm at 500 and the full brake takes 12
TURN = {1: 60, 2: 110}         # deg/s
FREE = 4                       # in the mode of a stick frame: safety off (30 Dec), the sensors don't stop her. Sticks only, and every frame
                               # says it again. Still stops her: phone gone, touched, wheels that don't turn, battery
REVERSE_MAX = 100              # mm/s, no sensors at the back
ACC, DEC = 400, 800            # mm/s^2 (the design: soft stop <= 1 m/s^2)
TURN_ACC = 400                 # deg/s^2
SIDE = 22000                   # mm/s * deg/s: turning harder than this while driving (0.04 g sideways) looks like tipping over (MAX_ROLL_G)
SOFT = 4                       # 1/s: faster than 200 she brakes with this * speed, or 500 -> 0 would take 16 cm
FRONT_KEEP = 70                # mm: she slows down towards something in front and stops this far from it
THING_RISE, THING_N = fifi.THING_RISE, fifi.THING_N
CLEAR_RISE = 15                # mm over the desk reading: the edge is behind her again
CLEAR_EDGE = 40                # mm over the desk reading: no noise (that is +-9), at FAST one reading is enough. Floor 30 Dec: a low step read 45-60 over
LEAD_MAX = 12                  # counts: how far the wanted position may run ahead of the wheels
STEER_KP = 0.015               # duty per deg of heading error (sprint: 0.010)
STEER_KD = 0.002               # duty per deg/s she turns faster or slower than wanted (sprint: 0.0015)
STEER_KI = 0.03                # duty per deg*s: her left motor is ~20 % faster; also gets a wheel going that sticks
STEER_I_MAX = 0.25
LOOK_AHEAD = 45                # mm, drawn routes
NAV, GOES_ON, LOOK, DOCK = 128, 64, 32, 16
LOOK_W = 80                    # deg/s, looking around: a front reading every ~2 deg
BACK_OFF = 70                  # mm further back once the edge is out of sight
# STUCK (29 Dec): the wheels turn, she doesn't. Turning, the gyro shows it. Straight on nothing does, so when it looks like it
# (nose up for longer than a step takes, or what's in front doesn't come closer) she stops and wiggles: that the gyro sees.
SPIN_DEG, SPIN_SHARE = 14, 0.3 # deg the wheels turned her lately (fades out in ~1 s), and she really did less than this share
NOSE_UP = 0.030                # g, ~1.7 deg (stuck on the mat 28 Dec: 2.0-2.3; caster to wheels = 41 mm, a step is over by then)
NOSE_MM = 80                   # mm driven like that
AHEAD_MAX, AHEAD_MM = 450, 100 # mm: something this near must come closer by a third of what she drives
WIGGLE, WIGGLE_W = 10, 40      # deg by the wheels, deg/s
WIGGLE_AGAIN = 500             # mm before she may doubt again, twice as far each time
PAUSE_MAX = 60000              # ms: touched and never touched again = the trip ends


def why(e):
    s = str(e)
    for k, w in (("EDGE: can't", W_HELP), ("EDGE under the left", W_LEFT), ("EDGE under the right", W_RIGHT), ("OBSTACLE at the left", W_LTHING), ("OBSTACLE at the right", W_RTHING), ("OBSTACLE", W_FRONT), ("STALL", W_STUCK),
                 ("wheel can't", W_STUCK), ("STUCK", W_STUCK), ("turn: wheels", W_LIFTED), ("TILT", W_LIFTED), ("ROLL", W_LIFTED),
                 ("battery", W_BATTERY), ("DOCK", W_DOCK), ("ToF", W_SENSOR), ("IMU", W_SENSOR), ("TOUCH", W_TOUCH), ("PHONE", W_PHONE)):
        if s.startswith(k):
            return w
    return W_OTHER


def _i8(v):
    return v - 256 if v > 127 else v


def _wrap(a):
    while a > 180:
        a -= 360
    while a < -180:
        a += 360
    return a


class Cruise:
    """Both wheels at a speed that may change any time (fifi.drive() needs the whole distance up front).
    How far she gets: both wheels together follow a wanted position that runs ahead (feed-forward + PI on the counts).
    Which way she points: straight from the gyro, as in fifi.sprint(). Until 29 Dec each wheel chased a position of its own;
    one count of one wheel is 0.7 deg, so she weaved left / right (tools/test_straight.py)."""

    def __init__(self, rem, f):
        self.rem, self.f = rem, f
        self.full = False                        # the motors give all they have
        self.free = self.gone = False            # safety off; tilted like that: she can't know where she is any more
        self.v = self.w = 0.0                    # now wanted, after the acceleration limit
        self.s = self.i = 0.0                    # wanted position of both wheels together, counts from L0 / R0; its integral
        self.ih = 0.0                            # integral of the heading error, duty
        self.slow = self.sway = self.sway_t = 0.0        # how much she weaves: turning rate over the last second, what goes back and forth around it
        self.L0 = self.lL = f.encL.pos
        self.R0 = self.lR = f.encR.pos
        f.imu.t = self.t = time.ticks_ms()
        f.imu.roll = f.imu.pitch = 0.0
        f.imu.af = list(f.imu.a0)
        self.head = f.imu.heading                # wanted heading
        self.front = self.front_raw = 9999
        self.undo = False                        # going back the way she came: may turn although a corner sees the edge
        self.edge = rem.edge                     # corner that saw the edge: only reversing until it's clear again
        self.back = 0.0
        self.hits = {"left": 0, "right": 0}
        self.near = {"left": 0, "right": 0}      # readings in a row with something at that corner
        self.low = {"left": [0] * THING_N, "right": [0] * THING_N}     # the last readings under the desk, for the log:
        self.close = {"left": 0, "right": 0}     # ... how near they came to a false "there's something" (THING_RISE)
        self.seen = {"front": self.t, "left": self.t, "right": self.t}
        self.tilt_t = self.roll_t = self.stall_t = self.low_t = None
        self.braked = self.n = 0
        self.dist = 0.0
        self.run = rem.run
        self.spun = self.turned = 0.0            # deg lately: by the wheels, by the gyro the same way
        self.piece = (self.t, self.L0, self.R0, self.head)
        self.nose = self.ahead = self.wig = None # where it started to look like she's stuck; the wiggle
        self.sure, self.again = 0.0, WIGGLE_AGAIN        # not stuck: no doubts before self.sure mm

    def still(self):
        return self.v == 0 and self.w == 0

    def _sensors(self, now):
        tof = self.f.tof
        if self.free:
            self.edge = self.rem.edge = None
        if tof is None:                          # only driven like that with the safety off
            if not self.free and not self.still():
                raise SafetyStop("ToF sensors not working")
            return
        for n in tof.poll():
            d = tof.mm[n]
            self.seen[n] = now
            if n == "front":
                if d < 5:
                    continue
                self.front = max(d, self.front_raw)       # two readings must agree that something is there
                self.front_raw = d
                continue
            rise = d - tof.base[n]
            self.hits[n] = self.hits[n] + 1 if rise > 25 else 0
            self.near[n] = self.near[n] + 1 if rise < -THING_RISE else 0
            q = self.low[n]
            q[0], q[1], q[2] = q[1], q[2], -rise
            if min(q) <= THING_RISE and not self.free:
                self.close[n] = max(self.close[n], min(q))
            if self.edge is None and not self.free and not self.undo and (self.hits[n] >= 2 or rise > CLEAR_EDGE and self.v > FAST) and (self.v > 0 or self.w):
                self.edge = self.rem.edge = n
                self.back = 0.0
                raise SafetyStop("EDGE under the %s corner: %d mm (desk read %d)" % (n, d, tof.base[n]))
        if self.edge is not None:
            l, r = tof.mm["left"], tof.mm["right"]
            if l < tof.base["left"] + CLEAR_RISE and r < tof.base["right"] + CLEAR_RISE:
                self.edge = self.rem.edge = None
            elif self.back > 120 and l < 90 and r < 90 and not self.undo:   # not an edge: another surface. Measure from here
                tof.base["left"], tof.base["right"] = l, r
                self.edge = self.rem.edge = None
        if not self.still() and not self.free:
            for n, t in self.seen.items():
                if time.ticks_diff(now, t) > 400:
                    raise SafetyStop("ToF %s stopped answering" % n)

    def log_corners(self):
        """Real numbers to set THING_RISE by: with nothing there, how far under the desk did THING_N readings in a row go?"""
        if self.f.tof is None:
            return
        self.f.log("corners: nearest without a thing left %d right %d mm (limit %d), standing still %s" % (
            self.close["left"], self.close["right"], THING_RISE, self.f.tof.noise))
        self.f.log("front: under 45 cm by the sensor's mark (times, lowest; only 11, 8, 10 count) %s" % self.f.tof.lows)

    def thing(self):
        """Corner with something standing at it, or None."""
        return "left" if self.near["left"] >= THING_N else "right" if self.near["right"] >= THING_N else None

    def _spinning(self, now, l, r, h):
        """The wheels turn her on paper, the gyro says no."""
        t, l0, r0, h0 = self.piece
        if time.ticks_diff(now, t) < 200:
            return
        self.piece = (now, l, r, h)
        w = math.degrees(((r - r0) - (l - l0)) * fifi.MM_PER_COUNT / fifi.TRACK)
        self.spun = 0.8 * self.spun + abs(w)
        self.turned = 0.8 * self.turned + (h - h0 if w > 0 else h0 - h)       # the other way round counts against it (28 Dec: encoder disc off)
        if self.spun > SPIN_DEG and self.turned < SPIN_SHARE * self.spun:
            self._stuck()

    def _stuck(self):
        at, a = None, self.ahead
        if self.wig:
            at = self.wig[4]
        elif self.v > 0:                         # caught before she got to wiggling. Turning on the spot: nothing to take back
            at = self.nose or (a if a and a[3] - self.front < 0.3 * (self.run - a[0]) else None)
        if at:
            self.rem.slipped(at[1], at[2])       # what she counted since it began wasn't way
        raise SafetyStop("STUCK: the wheels turn, she doesn't")

    def _doubt(self, h):
        """Driving on: does it look like she isn't getting anywhere? Then where that started, else None."""
        p = self.f.imu.pitch
        if p < NOSE_UP * 0.6:
            self.nose = None
        elif p > NOSE_UP and self.nose is None:
            self.nose = (self.run, self.rem.x, self.rem.y, self.front, h)
        a = self.ahead
        if self.front > AHEAD_MAX:
            self.ahead = None
        elif a is None or abs(h - a[4]) > 8 or (self.run - a[0] > AHEAD_MM and a[3] - self.front > AHEAD_MM * 0.3):
            self.ahead = (self.run, self.rem.x, self.rem.y, self.front, h)
        if self.dist < self.sure:
            return None
        if self.nose and self.run - self.nose[0] > NOSE_MM:
            return self.nose
        if self.ahead and self.run - self.ahead[0] > AHEAD_MM:
            return self.ahead
        return None

    def _wiggle(self, now, asked, vt, wt, l, r, h):
        """Stop, a bit to the left by the wheels, back again. Returns what the wheels should do."""
        if not asked:                            # let go / touched: she just stops
            self.wig = None
            return 0, 0
        w = self.wig
        if w[0] == 0:
            if not self.still() or self.braked < 10:
                return 0, 0
            self.wig = w = (1, now, r - l, h, w[4])
        if w[0] == 1:
            by_wheels = math.degrees((r - l - w[2]) * fifi.MM_PER_COUNT / fifi.TRACK)
            if by_wheels < WIGGLE and time.ticks_diff(now, w[1]) < 1500 and not self.thing():
                return 0, WIGGLE_W
            if h - w[3] < 0.4 * WIGGLE and not self.thing():      # her corner came to something: then she did turn
                self._stuck()
            self.wig = w = (2, now, 0, w[3], w[4])
        if time.ticks_diff(now, w[1]) < 1500:
            if h - w[3] > 1:
                return 0, -WIGGLE_W
            if self.thing():                     # her corner is still coming away from it
                return 0, 0
        self.wig = self.nose = self.ahead = None     # she moves: all fine
        self.head = w[3]                         # exactly the way she was going
        self.sure = self.dist + self.again
        self.again *= 2
        return vt, wt

    def step(self, vt, wt):
        """One 10 ms step towards vt [mm/s] and wt [deg/s, + = left]. Raises SafetyStop (motors: caller brakes)."""
        f = self.f
        now = time.ticks_ms()
        dt = min(0.05, time.ticks_diff(now, self.t) / 1000)
        self.t = now
        rate, tilt = f.imu.update()
        # where she is
        l, r = f.encL.pos, f.encR.pos
        moved = l != self.lL or r != self.lR
        self.lL, self.lR = l, r
        h = f.imu.heading
        self.rem.odo(f)
        ds = self.rem.run - self.run
        self.run = self.rem.run
        self.dist += abs(ds)
        if self.edge is not None:
            self.back -= ds
        self._sensors(now)
        if self.free:
            self.piece = (now, l, r, h)
            self.spun = self.turned = 0.0
            self.nose = self.ahead = self.wig = None
        else:
            self._spinning(now, l, r, h)
        # what is allowed
        if self.edge is not None and not self.undo:
            vt, wt = min(0, vt), 0
        asked = vt or wt
        if vt > 0 and not self.free:
            room = self.front - FRONT_KEEP
            vt = min(vt, math.sqrt(1000 * room)) if room > 0 else 0
            if vt < 25 or self.thing():
                vt = 0
        if self.wig is None and vt > 0 and self.v == vt and not self.undo and not self.free:       # steady: speeding up looks like nose up too
            at = self._doubt(h)
            if at:
                self.wig = (0, now, 0, h, at)
        if self.wig is not None:
            vt, wt = self._wiggle(now, asked, vt, wt, l, r, h)
        vt = max(vt, -REVERSE_MAX)
        a = (max(DEC, SOFT * abs(self.v)) if abs(vt) < abs(self.v) or vt * self.v < 0 else ACC) * dt
        self.v = min(vt, self.v + a) if vt > self.v else max(vt, self.v - a)
        if self.v:
            most = SIDE / abs(self.v)
            wt = max(-most, min(most, wt))
        a = TURN_ACC * dt
        self.w = min(wt, self.w + a) if wt > self.w else max(wt, self.w - a)
        # wheels
        if self.still():
            if self.braked < 20:
                self.braked += 1
                for p in f.pwm.values():
                    p.duty_u16(65535)
            else:
                f.stop()
            self.L0, self.R0 = l, r
            self.s = self.i = self.ih = self.slow = 0.0
            self.head = h
            self.stall_t = None
            return
        self.braked = 0
        self.head = max(h - 10, min(h + 10, self.head + self.w * dt))
        turn = math.radians(self.w) * fifi.TRACK / 2
        vL, vR = self.v - turn, self.v + turn
        pos = (l - self.L0 + r - self.R0) / 2
        self.s = max(pos - LEAD_MAX, min(pos + LEAD_MAX, self.s + self.v * dt / fifi.MM_PER_COUNT))
        e = self.s - pos
        lim = fifi.I_MAX / fifi.KI
        if not self.full or e < 0:
            self.i = max(-lim, min(lim, self.i + e * dt))
        go = fifi.KP * e + fifi.KI * self.i
        e = self.head - h
        self.ih = max(-STEER_I_MAX, min(STEER_I_MAX, self.ih + STEER_KI * e * dt))
        steer = STEER_KP * e + STEER_KD * (self.w - rate) + self.ih
        uL = self._wheel(vL, go - steer)
        uR = self._wheel(vR, go + steer)
        over = max(uL, uR) - fifi.MAX_DUTY       # all she has: ease both, or there's nothing left to steer with
        self.full = over > 0
        if self.full and self.v > 0:
            uL, uR = max(0.0, uL - over), max(0.0, uR - over)
        if self.v:
            self.slow += (rate - self.slow) * dt
            self.sway += (rate - self.slow) ** 2 * dt
            self.sway_t += dt
        uL = f._motor(fifi.L_FWD, fifi.L_BACK, f.encL, uL)
        uR = f._motor(fifi.R_FWD, fifi.R_BACK, f.encR, uR)
        self._safety(now, tilt, max(abs(uL), abs(uR)), moved)

    def _wheel(self, v, fix):
        if abs(v) < 5:
            return 0.0
        u = fifi._ff(v) + fix
        return max(0.0, u) if v > 0 else min(0.0, u)     # never against her direction: the wheel sensors can't see which way

    def weave(self):
        """deg/s she turned back and forth while driving. 29 Dec, simulated: 7 before steering by the gyro, 3 with it."""
        return math.sqrt(self.sway / self.sway_t) if self.sway_t else 0.0

    def _safety(self, now, tilt, duty, moved):
        f = self.f
        for bad, name, hold, msg in ((tilt > fifi.MAX_TILT_G, "tilt_t", 250, "TILT / lifted"),
                                     (abs(f.imu.roll) > fifi.MAX_ROLL_G, "roll_t", 60, "ROLL: hanging off an edge?"),
                                     (duty > fifi.STALL_DUTY and not moved, "stall_t", 600, "STALL: the wheels don't turn")):
            t = getattr(self, name)
            if not bad:
                setattr(self, name, None)
            elif t is None:
                setattr(self, name, now)
            elif time.ticks_diff(now, t) > hold:
                if not self.free or name == "stall_t":
                    raise SafetyStop(msg)
                if name == "tilt_t" and not self.gone:
                    self.gone = True
                    self.rem.lost()
        self.n += 1
        if self.n % 20 == 0:
            if f.vbat() > fifi.MIN_VBAT_LOAD:
                self.low_t = None
            elif self.low_t is None:
                self.low_t = now
            elif time.ticks_diff(now, self.low_t) > 1000:
                raise SafetyStop("battery sagging")


class Remote:
    def __init__(self, say):
        self.link = hl.HeadLink()
        self.m = self.link.mem
        self.say = say                           # say(clip name)
        self.fseq = self.m[24]
        self.x = self.y = self.h = 0.0
        self.run = 0.0                           # mm driven, backwards counts down. Whoever calls odo(), nothing gets lost
        self.of = None                           # the wheel sensors odo() counted last
        self.oL = self.oR = 0
        self.oh = 0.0
        self.crumbs = []                         # the last ~70 cm: x, y, heading. The only way back she knows is clear
        self.docked = None                       # where the dock holds her, in her own x, y
        self.dock = None                         # this trip ends in the dock: the two points, see +16
        self.epoch = os.urandom(1)[0] & 127
        self.newpath = None
        self.go = True                           # False = touched while moving: she waits for another touch
        self.go_t = self.beat_t = self.batt_t = self.touched = time.ticks_ms()
        self.asked = False
        self.called_off = False                  # touched between two ways of a trip: the head's next one (GOES_ON) doesn't move her
        self.edge = None                         # stays between two drives: she's still standing at that edge
        self.lows = 0
        self.speed = 0
        self.vol = 100                           # percent, what sounds has now
        self.saying, self.hear = 0, None         # the "say it" bit; when it went on
        self.set(hl.BOOT)

    # ---- what the head sees ----
    def set(self, state, face=AUTO, why=None):
        self.state = state
        self.asked = False                       # a new state: whatever she was waiting for is over
        self.waiting(False)
        m = self.m
        if why is not None:
            m[9] = why
        m[4] = face
        m[3] = state
        m[2] = (m[2] + 1) & 255

    def face(self, n):
        self.m[4] = n

    def odo(self, f):
        """Where she is now, from the wheels + gyro."""
        l, r, h = f.encL.pos, f.encR.pos, f.imu.heading
        if self.of is not f.encL:                # other sensor objects (the keyboard route makes its own)
            self.of, self.oL, self.oR, self.oh = f.encL, l, r, h
        ds = ((l - self.oL) + (r - self.oR)) / 2 * fifi.MM_PER_COUNT
        dh = h - self.oh
        self.oL, self.oR, self.oh = l, r, h
        a = math.radians(self.h + dh / 2)
        self.run += ds
        self.x += ds * math.cos(a)
        self.y += ds * math.sin(a)
        self.h = _wrap(self.h + dh)
        c = self.crumbs
        if not c or abs(self.x - c[-1][0]) + abs(self.y - c[-1][1]) > 10 or abs(_wrap(self.h - c[-1][2])) > 8:
            c.append((self.x, self.y, self.h))
            if len(c) > 90:
                c.pop(0)

    def slipped(self, x, y):
        """She was stuck: since x, y the wheels only spun."""
        d = math.sqrt((self.x - x) ** 2 + (self.y - y) ** 2)
        self.x, self.y = x, y
        c = self.crumbs
        while c and d > 0 and math.sqrt((c[-1][0] - x) ** 2 + (c[-1][1] - y) ** 2) > 5:
            d -= 10                              # a crumb every 10 mm
            c.pop()

    def home(self, f, x, y, h):
        """Something that doesn't move holds her there (the corner guide): that's where she is."""
        self.odo(f)
        self.x, self.y, self.h = x, y, h
        self.edge = None
        self.crumbs = []

    def lost(self):
        """She was lifted or pushed: x, y, heading don't fit the room any more."""
        self.epoch = (self.epoch + 1) & 127
        self.edge = self.docked = None
        self.crumbs = []

    def in_dock(self):
        """She was driven into the dock and still stands in it: no room to turn."""
        d = self.docked
        return d is not None and abs(self.x - d[0]) + abs(self.y - d[1]) < 60

    def beat(self, f=None, v=0, force=False):
        now = time.ticks_ms()
        if not force and time.ticks_diff(now, self.beat_t) < 50:
            return
        self.beat_t = now
        self.volume()
        m = self.m
        c = lambda q: max(-32000, min(32000, int(q)))
        struct.pack_into("<hhh", m, 10, c(self.x), c(self.y), c(self.h * 10))
        m[19] = max(-127, min(127, int(v / 4))) & 255
        t = f.tof if f is not None else None
        if t is not None and t.base:
            d = t.mm["front"]
            if d is not None and t.before is not None:
                d = max(d, t.before)             # here too two readings must agree, or a single bad one gets on the map
            m[29] = 255 if d is None or d >= 2500 else d // 10
            for i, n in ((30, "left"), (31, "right")):
                q = (t.mm[n] or t.base[n]) - t.base[n]
                m[i] = min(199, q) if q >= 0 else 200 + min(55, -q)
        m[7] = (1 if t is not None else 0) | self.epoch << 1
        m[2] = (m[2] + 1) & 255

    def volts(self, f):
        """Battery to the head every 3 s; True = just went low."""
        now = time.ticks_ms()
        if time.ticks_diff(now, self.batt_t) < 3000:
            return False
        self.batt_t = now
        v = f.vbat()
        struct.pack_into("<H", self.m, 5, int(v * 1048))
        self.lows = self.lows + 1 if v < fifi.MIN_VBAT_REST else 0
        return self.lows == 3

    # ---- what the head wants ----
    def volume(self):
        """The display's volume bytes. False = not there or half written. Not a command: never queued before a Stop or a touch."""
        b = self.m[254]
        if b ^ self.m[255] != 0x5A:
            return False
        if b & 127 != self.vol:
            self.vol = b & 127
            sounds.set_level(self.vol)
        if b & 128 and not self.saying:
            self.hear = time.ticks_ms()
        self.saying = b & 128
        return True

    def wait_volume(self, ms=1500):
        """Before the first sound: give her display, just switched on too, time to say how loud."""
        t = time.ticks_ms()
        while not self.volume() and time.ticks_diff(time.ticks_ms(), t) < ms:
            time.sleep_ms(20)

    def frame(self):
        """New stick frame -> (throttle, steering, mode), else None."""
        m = self.m
        if m[24] == self.fseq:
            return None
        b = bytes(m[24:29])
        if b[0] ^ b[1] ^ b[2] ^ b[3] ^ 0x5A != b[4]:
            return None                          # half written: next time
        self.fseq = b[0]
        return _i8(b[1]), _i8(b[2]), b[3]

    def route(self):
        """The drawn route in the shared memory -> (points, mode), None = damaged."""
        m = self.m
        n = m[40]
        if not 2 <= n <= 52 or binascii.crc32(m[46:46 + 4 * n], binascii.crc32(m[40:42])) != struct.unpack_from("<I", m, 42)[0]:
            return None
        p = struct.unpack_from("<%dh" % (2 * n), m, 46)
        return [(p[2 * i], p[2 * i + 1]) for i in range(n)], m[41]

    def poll(self, f):
        """While she listens: ("rc",) / ("tap",) / ("go", n) / ("path", points, mode) / ("low",) / ("hear",) or None."""
        self.beat(f)
        if self.hear is not None:
            age = time.ticks_diff(time.ticks_ms(), self.hear)
            self.hear = None
            if age < 1000:                       # older: asked while she was busy, too late now
                return ("hear",)
        if self.volts(f):
            return ("low",)
        fr = self.frame()
        if fr and fr[2] & 3 in SPEED and (fr[0] or fr[1]):
            self.first = fr
            return ("rc",)
        c = self.link.command()
        if c is None:
            return None
        if c[0] == hl.CMD_TOUCH:
            self.touched = time.ticks_ms()
        elif c[0] in (hl.CMD_PAUSE, hl.CMD_STOP):     # a finger knocks on her too: no tap of that
            self.touched = time.ticks_ms()
            if c[0] == hl.CMD_PAUSE:             # touched while she was stopping by herself: nothing to pause, the trip is off
                self.called_off = True
        elif c[0] == hl.CMD_TAP:
            return ("tap",)
        elif c[0] == hl.CMD_GO:
            return ("go", c[1])
        elif c[0] == hl.CMD_PATH:
            r = self.route()
            if r:
                if not r[1] & GOES_ON:           # a trip's first way never has it: a new trip
                    self.called_off = False
                return ("path",) + r
        return None

    # ---- hook for fifi.py: called in every step of drive() / turn() / pause() ----
    def tick(self, f, v=0, stopped=False):
        """1 = go on, 0 = touched: ease to a stop and wait. SafetyStop = the phone's Stop, or nobody touched her again."""
        self.odo(f)
        self.beat(f, v)
        now = time.ticks_ms()
        fr = self.frame()
        if fr and fr[2] == 255:
            raise SafetyStop("PHONE: stop")
        c = self.link.command()
        if c and c[0] in (hl.CMD_PAUSE, hl.CMD_TOUCH):   # the press says which: a finger never guesses from what she happens to do
            # TOUCH: the head still took her to be standing (just off, or lag). Its argument is 0: it stops, never carries on
            if self.go:
                self.go, self.go_t, self.asked, self.called_off = False, now, False, True
            elif c[1] == 1 and self.asked:       # carry on: seen waiting, after her "fi?"
                self.go, self.go_t, self.asked, self.called_off = True, now, False, False
                self.waiting(False)
                self.face(self.was)
        elif c and c[0] == hl.CMD_STOP:
            raise SafetyStop("PHONE: stop")
        elif c and c[0] == hl.CMD_PATH:
            self.newpath = self.route()
        if self.go:
            return 1
        if not self.asked:
            if self.m[4] != IDLE:
                self.was = self.m[4]
                self.face(IDLE)                  # she looks at you
            if stopped:
                f.stop()
                self.say("fi_q")
                self.asked = True
                self.waiting(True)               # only now: a touch while she was still asking is no answer
        if time.ticks_diff(now, self.go_t) > PAUSE_MAX:
            raise SafetyStop("TOUCH: stopped by hand")
        return 0

    def turning(self, f, deg):
        """Eyes first, wheels 150 ms later. Her left is the right side of her screen."""
        if deg:
            self.was_t = self.m[4]
            self.face(TURN_R if deg > 0 else TURN_L)
            t = time.ticks_ms()
            while time.ticks_diff(time.ticks_ms(), t) < 150:
                f.imu.update()
                time.sleep_ms(10)
        elif self.m[4] in (TURN_L, TURN_R):
            self.face(self.was_t)

    def waiting(self, on):
        """Heartbeat byte 1, bit 7: she has asked "fi?" and waits. The head reads it as a finger lands."""
        self.m[1] = 129 if on else 1             # bits 0-6: the version, 1

    def begin(self):
        self.go, self.asked, self.was = True, False, AUTO
        self.waiting(False)
        self.newpath = None

    # ---- RC ----
    def rc(self, f):
        """Drives with the sticks until nobody steers any more. Returns why she stopped (W_*)."""
        thr, st, mode = self.first
        self.set(hl.DRIVE, AUTO, W_NONE)
        c = Cruise(self, f)
        last = quiet = time.ticks_ms()
        neutral = False                          # after a stop both sticks must be let go first
        told = False                             # said "fi?!" about what's in front: once, until it's gone or the stick is let go
        end = W_NONE
        steps = work = worst = 0                 # how long a step takes: must stay under ~20 ms
        while True:
            t0 = time.ticks_ms()
            fr = self.frame()
            if fr:
                thr, st, mode = fr
                last = t0
                if mode == 255:
                    neutral = True
                elif not thr and not st:
                    neutral = False
            q = self.link.command()
            if q and q[0] in (hl.CMD_PAUSE, hl.CMD_TOUCH, hl.CMD_STOP):          # touched (TOUCH: the head doesn't know yet that she drives)
                neutral = True
                self.m[9] = W_TOUCH
                if not c.still():
                    self.halt(c, "fi_q", IDLE)
            if mode & 3 not in SPEED or time.ticks_diff(t0, last) > FRAME_MS:
                thr = st = 0
            if mode != 255 and c.free != bool(mode & FREE):      # phone gone or Stop: as it was until she stands
                c.free = not c.free
                f.log("RC: safety %s" % ("OFF" if c.free else "on"))
            vt, wt = (0, 0) if neutral else self.sticks(thr, st, mode)
            try:
                c.step(vt, wt)
            except SafetyStop as e:
                f._halt()
                end = why(e)
                f.log("RC stop: %s" % e)
                self.set(hl.DRIVE, STARTLED, end)
                self.beat(f, 0, True)            # the head puts it on its map
                self.say("fii_sleepy" if end == W_BATTERY else "fi_stut")
                if end not in (W_LEFT, W_RIGHT):
                    break
                neutral = True                   # an edge: she stays in control, only backwards works
                c.v = c.w = 0.0
                f.imu.t = time.ticks_ms()
                last = quiet = time.ticks_ms()
                continue
            if thr or st:
                quiet = t0                       # still held (also when it's not allowed): keep listening here
                if (vt or wt) and c.edge is None and not told and self.m[4] != AUTO:
                    self.face(AUTO)
            side = None if c.free else c.thing()
            if vt <= 0 or (c.front > FRONT_KEEP + 60 and not side):
                told = False
            if vt > 0 and c.v == 0 and c.edge is None and c.wig is None and not c.free:
                self.m[9] = W_LTHING if side == "left" else W_RTHING if side else W_FRONT
                if not told and c.still() and c.braked >= 20 and (side or c.front < FRONT_KEEP + 10):
                    told = True
                    self.face(STARTLED)
                    self.beat(f, 0, True)
                    self.say("fi_stut")
                    c.t = f.imu.t = t0 = last = quiet = time.ticks_ms()       # don't count the time she talked
                    for n in c.seen:
                        c.seen[n] = c.t
            elif c.v and c.edge is None:
                self.m[9] = W_NONE
            self.beat(f, c.v)
            if c.still() and time.ticks_diff(t0, quiet) > 1500:
                end = W_NONE
                break
            dt = time.ticks_diff(time.ticks_ms(), t0)
            steps += 1
            work += dt
            worst = max(worst, dt)
            time.sleep_ms(max(0, 10 - dt))
        f.stop()
        c.log_corners()
        f.log("RC: %d mm, %d steps, %.1f ms each (worst %d), weave %.1f deg/s" % (c.dist, steps, work / max(1, steps), worst, c.weave()))
        return end

    def sticks(self, thr, st, mode):
        n, mode = mode >> 3, mode & 3
        if mode not in SPEED:
            return 0, 0
        v = min(TOP, 20 * n) if n else SPEED[mode]          # n: the slider
        out = []
        # driving, steering starts from nothing (a thumb resting on the stick made her twitch); on the spot slower than 12 the wheels stick
        for s, lo, hi in ((thr, 35, v), (st, 0 if abs(thr) > 6 else 12, min(TURN[2], 10 + v / 2))):         # turning: 60 deg/s at crawl, 110 from normal on
            a = min(100, abs(s))
            q = lo + (hi - lo) * (a - 6) / 94 if a > 6 else 0
            out.append(q if s > 0 else -q)
        return out[0], -out[1]                   # stick right = turns right = heading goes down

    def halt(self, c, clip, face):
        """Soft stop, then a sound."""
        self.face(face)
        while not c.still():
            c.step(0, 0)
            time.sleep_ms(8)
        for _ in range(25):                      # let the brake hold
            c.step(0, 0)
            time.sleep_ms(8)
        self.c_t = c.t
        self.say(clip)
        c.t = c.f.imu.t = time.ticks_ms()
        for n in c.seen:
            c.seen[n] = c.t

    # ---- back the way she came ----
    def back_off(self, f):
        """Away from an edge or from what she's stuck on: exactly the way she came (the only ground behind her she knows)."""
        way = self.crumbs
        self.crumbs = []
        c = Cruise(self, f)
        c.undo = True
        far = BACK_OFF if c.edge else 40         # from a thing or stuck: just enough to turn
        from_edge = c.edge is not None
        back = 0.0                               # mm since the edge is out of sight
        t = time.ticks_ms()
        self.go = True
        while way and time.ticks_diff(time.ticks_ms(), t) < 8000:
            t0 = time.ticks_ms()
            if not self.tick(f, c.v, c.still()):
                raise SafetyStop("TOUCH: stopped by hand")
            q = way[-1]
            dx, dy, a = q[0] - self.x, q[1] - self.y, math.radians(self.h)
            behind = -(dx * math.cos(a) + dy * math.sin(a))
            dh = _wrap(q[2] - self.h)
            if behind < 3 and abs(dh) < 7:
                way.pop()
                continue
            if behind > 3:
                side = dy * math.cos(a) - dx * math.sin(a)      # the old track is this much to her left: lean over to it
                vt, wt = -60, max(-30, min(30, 3 * (dh - max(-15, min(15, side)))))
            else:
                vt, wt = 0, max(18, min(50, 3 * abs(dh))) * (1 if dh > 0 else -1)
            d = c.dist
            c.step(vt, wt)
            if not from_edge and max(c.hits.values()) >= 2:       # going back brought an edge under a corner: not one mm more
                n, d = "left" if c.hits["left"] >= 2 else "right", c.dist
                self.beat(f, c.v, True)                      # for the map
                while not c.still():
                    c.step(0, 0)
                    time.sleep_ms(8)
                t = time.ticks_ms()
                while c.dist - d < min(20, back) + 5 and c.hits[n] and c.front > FRONT_KEEP - 25 and time.ticks_diff(time.ticks_ms(), t) < 1500:
                    c.step(40, 0)                            # a little forward again: there it was still desk
                    time.sleep_ms(8)
                f.log("going back: edge under the %s corner, a bit forward again" % n)
                break
            if c.edge is None:
                back += c.dist - d
                if back > far:
                    break
            time.sleep_ms(max(0, 10 - time.ticks_diff(time.ticks_ms(), t0)))
        while not c.still():
            c.step(0, 0)
            time.sleep_ms(8)
        f.brake(150)
        self.crumbs = way
        f.log("backed off %d mm (%d wanted) to %d,%d, edge %s" % (c.dist, far, self.x, self.y, c.edge or "clear"))

    # ---- once around, looking ----
    def look(self, f):
        """Turns once round on the spot; the head draws its map from what the sensors see. An edge or a thing at a corner: round the
        other way instead, and if that's closed too, she stops looking. Turning in place her wheels stay where they are."""
        for way in (1, -1, 0):
            c = Cruise(self, f)
            c.undo = True                        # the edge stop is here, not in step()
            h = f.imu.heading
            self.face(TURN_R if way > 0 else TURN_L)
            t = t0 = time.ticks_ms()
            shut = False
            while abs(f.imu.heading - h) < (355 if way else 15) and time.ticks_diff(time.ticks_ms(), t) < 15000:
                t0 = time.ticks_ms()
                go = self.tick(f, 0, c.still())
                if time.ticks_diff(time.ticks_ms(), t0) > 100:      # she just asked "fi?"
                    c.t = f.imu.t = t0 = time.ticks_ms()
                    for n in c.seen:
                        c.seen[n] = t0
                if not go:
                    t = t0
                if way and (max(c.hits.values()) >= 2 or c.thing()):
                    shut = True
                    break
                c.step(0, LOOK_W * (way or 0.5) if go else 0)       # last: a little back, off what stopped her
                time.sleep_ms(max(0, 10 - time.ticks_diff(time.ticks_ms(), t0)))
            t = time.ticks_ms()
            while not c.still() or time.ticks_diff(time.ticks_ms(), t) < 150:       # long enough for the head to read what's at her corner
                self.beat(f)
                c.step(0, 0)
                time.sleep_ms(8)
            if not shut:
                break

    # ---- a route: drawn on the phone, or planned by the head ----
    def _legs(self, pts, mode):
        self.dock = pts[-2:] if mode & DOCK and len(pts) > 3 else None
        if self.dock:
            pts = pts[:-2]
        p = [pts[0]]
        for q in pts[1:]:
            if abs(q[0] - p[-1][0]) + abs(q[1] - p[-1][1]) >= 3:
                p.append(q)
        return SPEED.get(mode & 15, 100), p, [math.sqrt((b[0] - a[0]) ** 2 + (b[1] - a[1]) ** 2) for a, b in zip(p, p[1:])]

    def path(self, f, pts, mode):
        """Follows points [mm, x forward, y left, from where she stands; mode + NAV: her own x, y]. SafetyStop when something's wrong."""
        if self.edge is not None:                # still at the edge from before
            self.back_off(f)
            if self.edge is not None:
                raise SafetyStop("EDGE: can't back off, %s corner" % self.edge)
        if mode & NAV:
            x0 = y0 = h0 = 0
        else:
            x0, y0, h0 = self.x, self.y, self.h
        co, si = math.cos(math.radians(h0)), math.sin(math.radians(h0))
        vmax, p, seg = self._legs(pts, mode)
        if not seg:
            return
        self.begin()
        if mode & LOOK:
            self.look(f)
            t = time.ticks_ms()
            self.newpath = None                  # one from halfway round is old already
            while self.newpath is None and time.ticks_diff(time.ticks_ms(), t) < 700:     # the head may know a better way now
                self.tick(f, 0, True)
                f.imu.update()
                time.sleep_ms(10)
        c = Cruise(self, f)
        # wanted against real: pushing something, she'd count wheel slip as way
        want_v = want_w = 0.0
        win, at = time.ticks_ms(), (self.x, self.y, self.h)
        i, pivot, wait = 0, True, None
        try:
            while True:
                t0 = time.ticks_ms()
                go = self.tick(f, c.v, c.still())
                if time.ticks_diff(time.ticks_ms(), t0) > 100:      # she just asked "fi?": don't count that time
                    c.t = f.imu.t = t0 = time.ticks_ms()
                    for n in c.seen:
                        c.seen[n] = t0
                if self.newpath and mode & NAV:             # the head found a better way: straight on with that one
                    vmax, p, seg = self._legs(*self.newpath)
                    self.newpath = None
                    i = 0
                    if not seg:
                        raise SafetyStop("PHONE: empty route")
                now = (self.x, self.y, self.h)
                want_v += abs(c.v) * 0.01
                want_w += abs(c.w) * 0.01
                if not go or c.wig:              # touched, or finding out by herself whether she's stuck
                    win, at, want_v, want_w = t0, now, 0.0, 0.0
                if time.ticks_diff(t0, win) > 1200:
                    did, turned = math.sqrt((now[0] - at[0]) ** 2 + (now[1] - at[1]) ** 2), abs(_wrap(now[2] - at[2]))
                    if (want_v > 40 and did < 0.35 * want_v) or (want_v < 5 and want_w > 20 and turned < 0.3 * want_w):
                        raise SafetyStop("STUCK: wanted %d mm %d deg, did %d mm %d deg" % (want_v, want_w, did, turned))
                    want_v = want_w = 0.0
                    win, at = t0, now
                dx, dy = self.x - x0, self.y - y0
                x, y, h = dx * co + dy * si, dy * co - dx * si, _wrap(self.h - h0)
                while True:                      # how far along: she never goes back to an earlier piece
                    a, b = p[i], p[i + 1]
                    u = ((x - a[0]) * (b[0] - a[0]) + (y - a[1]) * (b[1] - a[1])) / seg[i]
                    if u < seg[i] - 1 or i == len(seg) - 1:
                        break
                    i += 1
                u = max(0, u)
                left = seg[i] - u + sum(seg[i + 1:])
                if left < 4:
                    break
                j, w = i, u + LOOK_AHEAD
                while w > seg[j] and j < len(seg) - 1:
                    w -= seg[j]
                    j += 1
                a, b = p[j], p[j + 1]            # beyond the end it goes on straight: no swerving at the last mm
                tx = a[0] + (b[0] - a[0]) * w / seg[j]
                ty = a[1] + (b[1] - a[1]) * w / seg[j]
                if j > i and math.sqrt((tx - x) ** 2 + (ty - y) ** 2) < LOOK_AHEAD / 2:      # she cut the corner and is there already: the next
                    i += 1                                       # piece, or she turns round and round here (29 Dec, simulated)
                    continue
                off = _wrap(math.degrees(math.atan2(ty - y, tx - x)) - h)
                if abs(off) > 55:
                    pivot = True
                if pivot and abs(off) < 6:
                    pivot, wait = False, None
                    self.face(DRIVING)
                if not go:
                    vt = wt = 0
                elif pivot:
                    vt = 0
                    if wait is None and c.still():
                        wait = t0
                        self.face(TURN_R if off > 0 else TURN_L)
                    wt = 0
                    if wait is not None and time.ticks_diff(t0, wait) > 150:
                        wt = max(18, min(TURN[1], 2.5 * abs(off))) * (1 if off > 0 else -1)
                else:
                    vt = min(vmax * max(0.4, 1 - abs(off) / 70), 35 + 1.6 * left)
                    wt = math.degrees(2 * vt * math.sin(math.radians(off)) / LOOK_AHEAD)
                    wt = max(-TURN[2], min(TURN[2], wt))
                    if c.front < FRONT_KEEP + 10:
                        raise SafetyStop("OBSTACLE in front: %d mm" % c.front)
                if c.thing() and go and not c.still() and not c.wig:
                    n = c.thing()
                    raise SafetyStop("OBSTACLE at the %s corner: %d mm (desk read %d)" % (n, f.tof.mm[n], f.tof.base[n]))
                c.step(vt, wt)
                time.sleep_ms(max(0, 10 - time.ticks_diff(time.ticks_ms(), t0)))
            while not c.still():
                c.step(0, 0)
                time.sleep_ms(8)
            f.brake(150)
        except BaseException:
            f._halt()
            c.log_corners()
            raise
        c.log_corners()
        f.log("drawn route done: %d mm, ended %.0f mm from the end point, weave %.1f deg/s" % (
            sum(seg), math.sqrt((x - p[-1][0]) ** 2 + (y - p[-1][1]) ** 2), c.weave()))
