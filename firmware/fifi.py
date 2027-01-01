# fifi body firmware, phase 1: motors + encoders + IMU + battery + safety -> drive(mm) / turn(deg).
# Upload:  mpremote fs cp firmware/fifi.py :fifi.py
# Used by main.py (floor demo) and firmware/test_6_moves.py (bench, wheels in the air).
#
# How a move works: a trapezoid speed profile gives each wheel a reference POSITION over time;
# each wheel follows it with feed-forward + PI on the position error in encoder counts (position
# control averages out the uneven edge spacing of our 25 %-blocked discs). Straight drives add the
# gyro heading error back into the two wheel references; turns are profiled on the encoders and
# then corrected with the gyro. A safety check runs every 10 ms tick.
from machine import Pin, PWM, ADC, I2C
import time
import math

# ---- geometry (CONTEXT.md: wheels 42 mm over the O-rings, track 107 mm) ----
WHEEL_D = 42.0
TRACK = 107.0
CPR = 96                                  # counts per wheel turn: 24 slots x 4 edges
MM_PER_COUNT = math.pi * WHEEL_D / CPR    # ~1.37 mm

# ---- motors (direction map: bench test 28 Nov) ----
MAX_DUTY = 0.80                           # 2S pack on 6 V motors: never above 80 %
FREQ = 20000
L_FWD, L_BACK, R_FWD, R_BACK = 17, 18, 27, 19
DUTY_MIN = 0.18                           # below this the motors don't turn: output 0, keep direction

# ---- control, per wheel (duty units) ----
FF_STATIC = 0.20                          # to get moving (bench 6 Dec: both start at ~0.28-0.33)
FF_V = 0.0016                             # per mm/s (in the air ~0.45 -> ~210-250 mm/s)
KP = 0.025                                # per count of position error (~1.4 mm)
KI = 0.04                                 # per count*s
I_MAX = 0.25                              # clamp of KI * integral
HEAD_K = 0.5                              # straight drive: share of the gyro heading error fed back
DT_MS = 10
SETTLE_S = 0.6                            # max time to hold the end position before braking
SETTLE_COUNTS = 2
NUDGE = 0.33                              # duty used to close the last few counts at the end ...
NUDGE_STEP = 0.05                         # ... raised by this every NUDGE_EVERY s the wheel doesn't move
NUDGE_EVERY = 0.15                        #     (floor pivots need more than the bench)
NUDGE_MAX = 0.60
TURN_BOOST_ERR = 3.0                      # deg: a turn whose wheels didn't move and is this far off gets one harder go:
TURN_BOOST_NUDGE = 0.80                   # ... nudge up to this duty (MAX_DUTY) ...
TURN_BOOST_S = 1.2                        # ... for up to this long
SMALL_TURN_GAIN = 1.4                     # small turn corrections: ask this much more (gearbox slack)
ZUPT_K = 0.3                              # standing still: blend this much of the measured rate into the gyro bias
ZUPT_SKIP_MS = 120                        # ... after skipping this long (the body settles after braking)
TURN_TOL = 1.5                            # deg: turn corrected until within this of the target
TURN_SLIP = 1.06                          # floor: first tries landed ~88 of 90 at 200 deg/s (endurance 4, 7 Dec)
# ---- sprint (full-power straight, "drag race") ----
SPRINT_RAMP_S = 0.3                       # soft start to full duty (no wheelspin)
SPRINT_DEC = 6000                         # mm/s^2 assumed when braking (floor 7 Dec: real ~11 800, brake ~12 mm from 520 mm/s)
SPRINT_KP = 0.010                         # duty per deg of heading error (same as the 80 % drive test)
SPRINT_KD = 0.0015                        # duty per deg/s of yaw rate
SPRINT_MAX_TRIM = 0.15
SPRINT_MAX_S = 8.0                        # give up (stop) if it takes longer than this

# ---- safety ----
MIN_VBAT_REST = 6.6                       # Pico reading (reads ~6 % low): refuse to start below
MIN_VBAT_LOAD = 6.2                       # Pico reading while driving, sustained 1 s -> stop
MAX_TILT_G = 0.42
TILT_HOLD = 0.25
TILT_TAU = 0.15
# Sideways ROLL = hanging off an edge (9 Dec, staged hang on the mat at the front edge: right wheel over
# the edge -> steady 7.4 deg, up to 10.5; the change was all on the IMU's y axis = her left/right; the
# 0.42 g tilt check (~24 deg) never fired). Nose-up/down (mat step, braking) is on x and is not counted.
ROLL_AXIS = 1                             # IMU axis that is her left/right (y)
MAX_ROLL_G = 0.075                        # ~4.3 deg (climb peak 3.5; 9 Dec run 6 hung at 5.2 deg - 5.5 missed it)
ROLL_HOLD = 0.06                          # s; + the 0.15 s filter -> stop ~0.2 s after a wheel drops
SPIKE_G = 0.2                             # per-reading clamp for the roll/pitch filters (one-off jolts)
# STUCK AT A STEP (9 Dec keyboard run: front caster up on the mat, wheels below the step, wheels spun for
# 0.8 m while she sat there nose-up ~3.4 deg; nothing noticed). Nose-up/down shows on the IMU's x axis.
# Only checked while the profile moves at constant speed (accelerating/braking also shows on x); a normal
# crossing pitches her only for the ~4 cm between caster and wheels (~0.1 s at speed, ~0.4 s crawling).
PITCH_AXIS = 0
MAX_STUCK_PITCH_G = 0.050                 # ~2.9 deg NOSE-UP only (+): caster up on a step (run 1: +3.4).
                                          # 14 Dec: was 0.045 / 0.6 s - false stop on the back lane with a 600 ml
                                          # bottle on the deck (2.6 deg, owner: she'd have cleared it).
                                          # Nose-down dips on the mat by the keyboard (2-3.5 deg) gave a false
                                          # stop in run 23; wall climbs show as roll -> the roll stop.
STUCK_PITCH_S = 1.0
STALL_DUTY = 0.50                         # this much duty and no counts for STALL_S -> stop
STALL_S = 0.6
MAX_POS_ERR = 60                          # counts (~8 cm) behind/ahead of the reference -> stop
MAX_CAL_SPREAD = 4.0                      # deg/s gyro spread while calibrating = robot moved
DEBOUNCE_US = 1000
IMU_ADDR = 0x68
# ---- ToF guards (14 Dec): 3 x VL53L0X on their own bus (SoftI2C SDA GP0, SCL GP1) ----
# Hand calibration on a bare desk edge (wheel outer face to the edge): RIGHT corner flat ~35 until ~2-3 mm
# before the wheel reaches the edge, 124 flush, 407 5 mm over; LEFT corner flat ~52, 63 flush, 162 5 mm over.
# Two keyboard runs (incl. the mat climb) never went 25 above baseline. Opt-in: start(tof=True).
TOF_XSHUT = {"front": 22, "left": 16, "right": 20}   # AS BUILT, 28 Dec edge test: pin 29 = front, pin 21 = LEFT, pin 26 = RIGHT corner
TOF_ADDR = {"front": 0x30, "left": 0x31, "right": 0x32}
EDGE_RISE = {"left": 25, "right": 25}     # mm above the start-up baseline = the desk ends under that spot
EDGE_N = 2                                # consecutive readings (~40 ms)
THING_RISE = 12                           # mm nearer than the desk under a corner, THING_N readings in a row = something stands there
THING_N = 3
CORNER_NORMAL = {"left": (46, 62), "right": (29, 45)}     # on a flat desk: left 52-56, right 35-38 (63 left = her wheel at the edge)
FRONT_STOP = 60                           # mm: something right in front (forward drives only)
FRONT_N = 4
FRONT_MARKS = (11, 8, 10)     # the front sensor's own mark: good, or too close to measure. Any other = it saw nothing (31 Dec: false 3-15 cm)
GYRO_SCALE = 1.0                          # true rate / gyro rate; MPU-6500 sensitivity is +/-3 % from the
                                          # factory - measure with main_spin.py (4 turns each way)


class SafetyStop(Exception):
    pass


hook = None            # remote.Remote while the head is in charge: tick() in every step (touch = pause, phone = stop), turning()
SOFT_STOP = 1000       # mm/s^2, a touch while moving (bottle-safe)


class Tofs:
    """The three ToF sensors in continuous mode. poll() is one cheap register read per sensor, so it can run
    every 10 ms control tick. check() raises SafetyStop on an edge under a corner or an obstacle in front."""
    NAMES = ("front", "left", "right")
    things = False                         # check() also stops for a thing at a corner. Not on the keyboard route: that's right beside her

    def __init__(self):
        from machine import SoftI2C
        from vl53l0x import VL53L0X
        self.bus = SoftI2C(sda=Pin(0), scl=Pin(1), freq=400000)
        self.x = {n: Pin(TOF_XSHUT[n], Pin.OUT, value=0) for n in self.NAMES}   # all off -> back to 0x29
        time.sleep_ms(20)
        self.s = {}
        for n in self.NAMES:
            self.x[n].value(1)
            time.sleep_ms(10)
            s = VL53L0X(self.bus)
            s.set_address(TOF_ADDR[n])
            s.init()
            s.set_timing_budget_us(20000)
            s.start_continuous()
            self.s[n] = s
        self.mm = {n: None for n in self.NAMES}
        self.before = None                     # front: the reading before mm["front"]
        self.lows = {}                         # front, for the log: mark -> how often it came with less than 45 cm, the lowest
        self.base = {}
        self.hits = {n: 0 for n in self.NAMES}
        self.near = {"left": 0, "right": 0}
        self.noise = {}                        # lowest, highest reading while standing still at the start
        self.errors = 0
        self.armed = {"front": True, "left": True, "right": True}
        self.peak = {"left": 0, "right": 0}    # highest corner readings, lowest front reading while checked
        self.front_min = 9999

    def poll(self):
        """Read whatever is new; returns the names that got a fresh reading."""
        new = []
        for n in self.NAMES:
            try:
                v = self.s[n].poll_mm()
            except OSError:
                self.errors += 1
                continue
            if v is not None:
                if n == "front":
                    k = self.s[n].mark
                    if v < 450:
                        c = self.lows.get(k, (0, 999))
                        self.lows[k] = (c[0] + 1, min(c[1], v))
                    if k not in FRONT_MARKS:
                        v = 8190
                    self.before = self.mm[n]
                self.mm[n] = v
                new.append(n)
        return new

    def calibrate(self, ms=600):
        """Baselines while she stands flat on the desk (median of each sensor)."""
        vals = {n: [] for n in self.NAMES}
        t0 = time.ticks_ms()
        while time.ticks_diff(time.ticks_ms(), t0) < ms:
            for n in self.poll():
                vals[n].append(self.mm[n])
            time.sleep_ms(5)
        for n, v in vals.items():
            if not v:
                raise SafetyStop("ToF %s gives no readings" % n)
            v.sort()
            self.base[n] = v[len(v) // 2]
            self.noise[n] = (v[0], v[-1])
        for n in ("left", "right"):
            if self.base[n] > 90:
                raise SafetyStop("ToF %s corner reads %d mm at start - not on the desk?" % (n, self.base[n]))

    def odd(self):
        """Corner whose desk reading isn't what it should be (at an edge, or the sensor moved), else None."""
        for n in ("left", "right"):
            if not CORNER_NORMAL[n][0] <= self.base[n] <= CORNER_NORMAL[n][1]:
                return n
        return None

    def check(self, forward):
        for n in self.poll():
            v = self.mm[n]
            if n == "front":
                if forward and v >= 5:
                    self.front_min = min(self.front_min, v)
                bad = forward and 5 <= v < FRONT_STOP
                need = FRONT_N
            else:
                self.peak[n] = max(self.peak[n], v)
                bad = v > self.base[n] + EDGE_RISE[n]
                need = EDGE_N
                self.near[n] = self.near[n] + 1 if self.things and v < self.base[n] - THING_RISE else 0
                if self.near[n] >= THING_N:
                    self.near[n] = 0
                    raise SafetyStop("OBSTACLE at the %s corner: %d mm (desk read %d)" % (n, v, self.base[n]))
            self.hits[n] = self.hits[n] + 1 if (bad and self.armed[n]) else 0
            if self.hits[n] >= need:
                self.hits[n] = 0
                if n == "front":
                    raise SafetyStop("OBSTACLE in front: %d mm" % v)
                raise SafetyStop("EDGE under the %s corner: %d mm (desk read %d) - wheel at the edge" % (n, v, self.base[n]))

    def off(self):
        for s in self.s.values():
            try:
                s.stop_continuous()
            except OSError:
                pass


class Enc:
    """Every A/B edge counts (96/turn); direction comes from the motor command (our discs can't
    give quadrature). 1 ms per-channel debounce + max 2 edges in a row per channel, so a sensor
    flickering at a spoke edge while the wheel stands still can't drift the count."""

    def __init__(self, a, b):
        self.pos = 0
        self.dir = 1
        self.glitch = 0
        self.pins = (Pin(a, Pin.IN, Pin.PULL_UP), Pin(b, Pin.IN, Pin.PULL_UP))
        self.lv = [p.value() for p in self.pins]
        self.lt = [0, 0]
        self.last_ch = -1
        self.run = 0
        self.pins[0].irq(lambda p: self._e(0), Pin.IRQ_RISING | Pin.IRQ_FALLING)
        self.pins[1].irq(lambda p: self._e(1), Pin.IRQ_RISING | Pin.IRQ_FALLING)

    def _e(self, ch):
        v = self.pins[ch].value()
        if v == self.lv[ch]:
            return
        now = time.ticks_us()
        d = time.ticks_diff(now, self.lt[ch])
        # only 0 <= d < 1 ms is a bounce; d < 0 = last edge too long ago (ticks_us wraps every
        # ~18 min, ticks_diff only spans +/-9 min) - that was a bug: it rejected every edge
        if 0 <= d < DEBOUNCE_US:
            self.glitch += 1
            return
        self.lv[ch] = v
        self.lt[ch] = now
        if ch == self.last_ch:
            if self.run >= 2:
                self.glitch += 1
                return
            self.run += 1
        else:
            self.last_ch = ch
            self.run = 1
        self.pos += self.dir


class Trap:
    """Trapezoid (or triangle) profile over a signed distance; at(t) -> (position, speed)."""

    def __init__(self, dist, vmax, acc):
        self.sign = 1 if dist >= 0 else -1
        d = abs(dist)
        ta = vmax / acc
        if acc * ta * ta >= d:                # never reaches vmax
            ta = math.sqrt(d / acc)
            vmax = acc * ta
            tc = 0.0
        else:
            tc = (d - acc * ta * ta) / vmax
        self.ta, self.tc, self.v, self.a, self.d = ta, tc, vmax, acc, d
        self.T = 2 * ta + tc

    def at(self, t):
        ta, tc, v, a = self.ta, self.tc, self.v, self.a
        if t <= 0:
            s, vv = 0.0, 0.0
        elif t < ta:
            s, vv = 0.5 * a * t * t, a * t
        elif t < ta + tc:
            s, vv = 0.5 * a * ta * ta + v * (t - ta), v
        elif t < self.T:
            r = self.T - t
            s, vv = self.d - 0.5 * a * r * r, a * r
        else:
            s, vv = self.d, 0.0
        return self.sign * s, self.sign * vv


def _s16(h, l):
    v = (h << 8) | l
    return v - 65536 if v > 32767 else v


def _ff(v):
    """feed-forward duty for a wheel speed in mm/s"""
    if v == 0:
        return 0.0
    return (FF_STATIC if v > 0 else -FF_STATIC) + FF_V * v


MOTOR_PINS = (17, 18, 19, 27)  # IN1..IN4 = pins 22 24 25 32 since 28 Dec (traded with the amp, now GP6/7/8). updater.py watches their PWM registers too
IMU_SDA, IMU_SCL = 28, 21     # pins 34 / 27 since the Pico H (28 Dec): 6 / 7 (GP4/5) moved to the far row, the wires were too short


class Imu:
    def __init__(self):
        self.i2c = I2C(0, sda=Pin(IMU_SDA), scl=Pin(IMU_SCL), freq=400000)
        self.i2c.writeto_mem(IMU_ADDR, 0x6B, b"\x00")      # wake
        time.sleep_ms(100)
        self.i2c.writeto_mem(IMU_ADDR, 0x1B, b"\x08")      # gyro +/-500 deg/s
        # Digital low-pass: we sample at ~100 Hz, the chip's default gyro bandwidth is 250 Hz, so motor
        # vibration aliased into the readings (heading drift at speed, 7 Dec). DLPF_CFG 3 = 41 Hz
        # gyro; accel A_DLPF_CFG 3 = 41 Hz.
        self.i2c.writeto_mem(IMU_ADDR, 0x1A, b"\x03")      # CONFIG
        self.i2c.writeto_mem(IMU_ADDR, 0x1D, b"\x03")      # ACCEL_CONFIG2
        self.last = None
        self.raw = None
        self.same = 0
        self.fails = 0
        self.errors = 0
        self.heading = 0.0                                 # deg, + = left / CCW
        self.bias = [0.0, 0.0, 0.0]
        self.up = [0.0, 0.0, 1.0]
        self.a0 = [0.0, 0.0, 1.0]
        self.af = [0.0, 0.0, 1.0]
        self.roll = 0.0                                    # filtered sideways gravity change, g
        self.pitch = 0.0                                   # filtered nose-up/down gravity change, g
        self.t = time.ticks_ms()

    def read(self):
        """accel [g], gyro [deg/s]. Motor noise can drop an I2C read: reuse the last good one,
        give up after 25 failures in a row."""
        try:
            d = self.i2c.readfrom_mem(IMU_ADDR, 0x3B, 14)
            self.fails = 0
            # FROZEN data: a live MPU-6500 never returns 14 identical bytes twice in a row (noise). 9 Dec
            # battery run: from the mat climb on, the gyro read a constant (chip reset -> asleep?), the
            # heading froze, she curved 35 mm off on the diagonal and every tilt/roll check went blind.
            if d == self.raw:
                self.same += 1
                if self.same >= 5:
                    pm = self.i2c.readfrom_mem(IMU_ADDR, 0x6B, 1)[0]
                    raise SafetyStop("IMU frozen (same data %d reads, PWR_MGMT_1 0x%02x) - reset/loose wire?"
                                     % (self.same, pm))
            else:
                self.same = 0
            self.raw = d
        except OSError:
            self.fails += 1
            self.errors += 1
            if self.last is None or self.fails >= 25:
                raise SafetyStop("IMU not answering (I2C)")
            return self.last
        a = [_s16(d[i], d[i + 1]) / 16384 for i in (0, 2, 4)]
        g = [_s16(d[i], d[i + 1]) / 65.5 for i in (8, 10, 12)]
        self.last = (a, g)
        return self.last

    def calibrate(self, secs, led=None):
        """Robot must be still. Averages gyro bias + gravity direction; returns gyro spread."""
        n = 0
        asum = [0.0] * 3
        gsum = [0.0] * 3
        gmin = [1e9] * 3
        gmax = [-1e9] * 3
        t0 = time.ticks_ms()
        while time.ticks_diff(time.ticks_ms(), t0) < secs * 1000:
            a, g = self.read()
            for i in range(3):
                asum[i] += a[i]
                gsum[i] += g[i]
                gmin[i] = min(gmin[i], g[i])
                gmax[i] = max(gmax[i], g[i])
            n += 1
            if led is not None and n % 10 == 0:
                led.toggle()
            time.sleep_ms(10)
        self.bias = [x / n for x in gsum]
        self.a0 = [x / n for x in asum]
        self.af = list(self.a0)
        self.roll = self.pitch = 0.0
        norm = sum(x * x for x in self.a0) ** 0.5
        self.up = [x / norm for x in self.a0]
        self.t = time.ticks_ms()
        return max(gmax[i] - gmin[i] for i in range(3))

    def update(self):
        """Integrate heading; returns (yaw rate deg/s, tilt = filtered gravity change in g)."""
        now = time.ticks_ms()
        dt = time.ticks_diff(now, self.t) / 1000
        self.t = now
        a, g = self.read()
        rate = GYRO_SCALE * sum((g[i] - self.bias[i]) * self.up[i] for i in range(3))
        self.heading += rate * dt
        k = min(1.0, dt / TILT_TAU)
        for i in range(3):
            self.af[i] += k * (a[i] - self.af[i])
        tilt = sum((self.af[i] - self.a0[i]) ** 2 for i in range(3)) ** 0.5
        # roll / pitch: same filter, but each reading's change is clamped to +/-SPIKE_G first, so a single
        # bump can't fake a lean (9 Dec homing: one 20 ms 1.37 g sideways jolt off the mat's end -> filtered
        # "15 deg" -> false ROLL stop; the real lean never passed 1.5 deg). A real hang (5-7 deg = 0.09-0.13 g,
        # sustained) is below the clamp and passes at full speed.
        dr = max(-SPIKE_G, min(SPIKE_G, a[ROLL_AXIS] - self.a0[ROLL_AXIS]))
        dp = max(-SPIKE_G, min(SPIKE_G, a[PITCH_AXIS] - self.a0[PITCH_AXIS]))
        self.roll += k * (dr - self.roll)
        self.pitch += k * (dp - self.pitch)
        return rate, tilt


class Fifi:
    def __init__(self, bench=False, log=None):
        """bench=True: wheels in the air (no gyro corrections - the body doesn't move)."""
        self.bench = bench
        self.lines = []
        self._fresh_log = True
        self.out = log
        self.led = Pin(25, Pin.OUT, value=0)
        # DRV EEP (sleep) and ULT (fault) are NOT connected to the Pico (7 Dec): this module pulls EEP
        # up to ~6.7 V (battery side) - it killed GP10, and GP11/GP21 died next to it / on ULT.
        # The board's pull-up keeps the driver always awake; stopping = all motor inputs low / brake.
        # Fault detection is done in software instead (stall + position-error checks below).
        self.pwm = {}
        for gp in MOTOR_PINS:
            p = PWM(Pin(gp))
            p.freq(FREQ)
            p.duty_u16(0)
            self.pwm[gp] = p
        self.encL = Enc(12, 13)
        self.encR = Enc(14, 15)
        self.adc = ADC(26)
        self.imu = None
        self.tof = None                       # Tofs once start(tof=True)
        self.steer = None                     # straight drives: function -> extra heading target (deg)
        self.target = 0.0                     # absolute heading target (deg): straights hold it,
                                              # turns move it, so drift never accumulates

    # ---- basics ----
    LOG = "fifi_log.txt"

    def log(self, s):
        print(s)
        self.lines.append(s)
        if self._fresh_log:                   # first line of this run: start a new file
            self._fresh_log = False
            self.flush_log(mode="w")

    def flush_log(self, mode="a"):
        """Append buffered lines to the log file, line by line (no big join: the 7 Dec endurance
        run lost its whole log to a MemoryError at the end). Called at every pause and at the end."""
        if not self.lines:
            return
        try:
            with open(self.LOG, mode) as f:
                for line in self.lines:
                    f.write(line)
                    f.write("\n")
            self.lines = []
        except Exception as e:
            print("log write failed: %r" % e)

    def save_log(self, name=None):
        self.flush_log()

    def vbat(self):
        """Pico reading (real is ~1.062x: meter 7.69 V, 1 Jan)."""
        return sum(self.adc.read_u16() for _ in range(16)) / 16 * 3.3 / 65535 * 147 / 47

    def stop(self):
        for p in self.pwm.values():
            p.duty_u16(0)

    def brake(self, ms=150):
        for p in self.pwm.values():
            p.duty_u16(65535)                 # both inputs high = DRV8833 brake
        time.sleep_ms(ms)
        self.stop()

    def off(self):
        self.stop()
        self.led.value(0)
        if self.tof is not None:
            self.tof.off()

    def _motor(self, fwd, back, enc, u):
        """u = signed duty. Small |u| -> 0 without touching the counting direction."""
        if abs(u) < DUTY_MIN:
            self.pwm[fwd].duty_u16(0)
            self.pwm[back].duty_u16(0)
            return 0.0
        u = max(-MAX_DUTY, min(MAX_DUTY, u))
        enc.dir = 1 if u > 0 else -1
        if u > 0:
            self.pwm[back].duty_u16(0)
            self.pwm[fwd].duty_u16(int(u * 65535))
        else:
            self.pwm[fwd].duty_u16(0)
            self.pwm[back].duty_u16(int(-u * 65535))
        return u

    # ---- start-up ----
    def start(self, cal_s=2.0, tof=False):
        """tof=True: also set up the ToF guards (edge under a corner / obstacle in front -> SafetyStop)."""
        v = self.vbat()
        self.log("battery %.2f V (Pico) ~%.2f V real" % (v, v * 1.062))
        if v < MIN_VBAT_REST:
            raise SafetyStop("battery low (%.2f V Pico) - not driving" % v)
        self.imu = Imu()
        spread = self.imu.calibrate(cal_s, self.led)
        self.log("gyro calibrated: bias %+.2f %+.2f %+.2f deg/s, spread %.1f"
                 % (tuple(self.imu.bias) + (spread,)))
        if spread > MAX_CAL_SPREAD and not self.bench:
            raise SafetyStop("robot moved during calibration (spread %.1f deg/s)" % spread)
        if tof:
            self.tof = Tofs()
            self.tof.calibrate()
            self.log("ToF guards on: desk under the corners L %d R %d mm, front %d mm (edge = +%d/+%d, obstacle < %d)"
                     % (self.tof.base["left"], self.tof.base["right"], self.tof.base["front"],
                        EDGE_RISE["left"], EDGE_RISE["right"], FRONT_STOP))
        self.imu.heading = 0.0
        self.target = 0.0
        self.led.value(1)

    # ---- the control loop ----
    # 9 Dec: a SafetyStop (or any error) raised inside the control loop left the PWM at its last duty -
    # the motors kept driving through the 3 s of LED blinks until the test's final off(). Homing run:
    # ROLL stop off the mat's end at 320 mm/s, she drove on and nearly left the desk. Every motor loop
    # now goes through these wrappers: any exception -> brake, motors off, then re-raise.
    def _halt(self):
        try:
            self.brake(200)
        except BaseException:
            self.stop()

    def _follow(self, *a, **k):
        try:
            return self._follow_loop(*a, **k)
        except BaseException:
            self._halt()
            raise

    def sprint(self, *a, **k):
        try:
            return self._sprint_loop(*a, **k)
        except BaseException:
            self._halt()
            raise

    def _follow_loop(self, prof, kind, head_target=None, settle=SETTLE_COUNTS, until=None, radius=None,
                     nudge_max=NUDGE_MAX, settle_s=SETTLE_S):
        """prof.at(t) -> (s, v): kind 'drive' (both wheels s), 'turn' (left -s, right +s) or 'arc'
        (s along a circle of `radius` mm for her centre, + = curving left; head_target = heading at the start).
        Returns (moved_L_mm, moved_R_mm, max position error in counts)."""
        L0, R0 = self.encL.pos, self.encR.pos
        iL = iR = 0.0
        t0 = time.ticks_ms()
        tl = t0
        last_counts = (L0, R0)
        still_since = None
        tilt_since = None
        roll_since = None
        pitch_since = None
        vprev = 0.0
        low_since = None
        settle_t = None
        nudge = NUDGE
        nudge_t = None
        nudge_pos = None
        emax = 0
        n = 0
        tp = 0.0                              # time in the profile: stands still while she's touched (28 Dec)
        warp = 1.0
        v = 0.0
        while True:
            now = time.ticks_ms()
            t = time.ticks_diff(now, t0) / 1000
            dt = time.ticks_diff(now, tl) / 1000
            tl = now
            rate, tilt = self.imu.update()
            if hook is not None:
                go = hook.tick(self, v if kind != "turn" else 0, warp == 0)
                if go != warp:
                    r = dt * SOFT_STOP / max(60, abs(prof.at(tp)[1]))
                    warp = min(1.0, warp + r) if go else max(0.0, warp - r)
                if time.ticks_diff(time.ticks_ms(), now) > 100:   # she said "fi?": that time doesn't count
                    now = tl = self.imu.t = time.ticks_ms()
            tp += dt * warp
            s, v = prof.at(tp)
            v *= warp
            if kind == "drive":
                xL = xR = s
                vL = vR = v
                if head_target is not None and not self.bench:
                    # heading > target = turned left -> push left wheel ahead, right back
                    # self.steer (14 Dec, lane keeping): optional function -> deg added to the target heading
                    ht = head_target + (self.steer() if self.steer is not None else 0.0)
                    off = HEAD_K * (TRACK / 2) * math.radians(self.imu.heading - ht)
                    xL += off
                    xR -= off
            elif kind == "arc":
                kL = (radius - TRACK / 2) / radius
                kR = (radius + TRACK / 2) / radius
                xL, xR, vL, vR = s * kL, s * kR, v * kL, v * kR
                if head_target is not None and not self.bench:
                    # the heading the arc should have reached by now; same correction as a straight
                    off = HEAD_K * (TRACK / 2) * math.radians(self.imu.heading - (head_target + math.degrees(s / radius)))
                    xL += off
                    xR -= off
            else:
                xL, xR, vL, vR = -s, s, -v, v
            eL = xL / MM_PER_COUNT - (self.encL.pos - L0)
            eR = xR / MM_PER_COUNT - (self.encR.pos - R0)
            emax = max(emax, abs(eL), abs(eR))
            iL = max(-I_MAX / KI, min(I_MAX / KI, iL + eL * dt))
            iR = max(-I_MAX / KI, min(I_MAX / KI, iR + eR * dt))

            cL = _ff(vL) + KP * eL + KI * iL
            cR = _ff(vR) + KP * eR + KI * iR
            if warp == 0:
                cL = cR = iL = iR = 0.0
            elif tp >= prof.T:                # end: small errors give duties too low to move
                pos = (self.encL.pos, self.encR.pos)
                if nudge_t is None or pos != nudge_pos:
                    nudge_t, nudge_pos = t, pos
                elif t - nudge_t > NUDGE_EVERY and nudge < nudge_max:
                    nudge += NUDGE_STEP       # nothing moved: push harder
                    nudge_t = t
                if abs(eL) > settle and abs(cL) < nudge:
                    cL = nudge if eL > 0 else -nudge
                if abs(eR) > settle and abs(cR) < nudge:
                    cR = nudge if eR > 0 else -nudge
            uL = self._motor(L_FWD, L_BACK, self.encL, cL)
            uR = self._motor(R_FWD, R_BACK, self.encR, cR)

            # ---- safety ----
            if not self.bench:
                if self.tof is not None:
                    self.tof.check(forward=(kind == "drive" and v > 0))
                if tilt > MAX_TILT_G:
                    if tilt_since is None:
                        tilt_since = t
                    elif t - tilt_since > TILT_HOLD:
                        raise SafetyStop("TILT / lifted at %.2f s (%.2f g)" % (t, tilt))
                else:
                    tilt_since = None
                if abs(self.imu.roll) > MAX_ROLL_G:
                    if roll_since is None:
                        roll_since = t
                    elif t - roll_since > ROLL_HOLD:
                        raise SafetyStop("ROLL %.1f deg sideways at %.2f s - hanging off an edge?"
                                         % (math.degrees(math.asin(min(1.0, abs(self.imu.roll)))), t))
                else:
                    roll_since = None
                cruising = v != 0 and abs(v - vprev) < 1e-6
                if cruising and self.imu.pitch > MAX_STUCK_PITCH_G:
                    if pitch_since is None:
                        pitch_since = t
                    elif t - pitch_since > STUCK_PITCH_S:
                        raise SafetyStop("STUCK at a step? pitched %.1f deg for %.1f s while the wheels turn"
                                         % (math.degrees(math.asin(min(1.0, abs(self.imu.pitch)))), STUCK_PITCH_S))
                else:
                    pitch_since = None
            vprev = v
            if max(abs(eL), abs(eR)) > MAX_POS_ERR:
                raise SafetyStop("wheel can't follow (error L %d R %d counts) - blocked?" % (eL, eR))
            counts = (self.encL.pos, self.encR.pos)
            if max(abs(uL), abs(uR)) > STALL_DUTY and counts == last_counts:
                if still_since is None:
                    still_since = t
                elif t - still_since > STALL_S:
                    raise SafetyStop("STALL: %d %% duty, no counts for %.1f s" % (max(abs(uL), abs(uR)) * 100, STALL_S))
            else:
                still_since = None
            last_counts = counts
            n += 1
            if n % 20 == 0:
                vb = self.vbat()
                if vb < MIN_VBAT_LOAD:
                    if low_since is None:
                        low_since = t
                    elif t - low_since > 1.0:
                        raise SafetyStop("battery sagging (%.2f V Pico under load)" % vb)
                else:
                    low_since = None

            # ---- early end: the caller's sensor condition (e.g. "rear caster dropped off the mat") ----
            if until is not None and warp == 1 and until():
                break
            # ---- end: hold the final position briefly, then brake ----
            if tp >= prof.T and warp:
                if settle_t is None:
                    settle_t = t
                if (abs(eL) <= settle and abs(eR) <= settle) or t - settle_t > settle_s:
                    break
            time.sleep_ms(max(0, DT_MS - time.ticks_diff(time.ticks_ms(), now)))
        # brake 150 ms, then let it settle 150 ms - keep integrating the gyro every 10 ms the whole
        # time (before 7 Dec this was one update after 300 ms: rotation while braking was missed)
        for p in self.pwm.values():
            p.duty_u16(65535)                 # both inputs high = DRV8833 brake
        t_b = time.ticks_ms()
        while time.ticks_diff(time.ticks_ms(), t_b) < 300:
            if time.ticks_diff(time.ticks_ms(), t_b) >= 150:
                self.stop()
            self.imu.update()
            time.sleep_ms(10)
        self.stop()
        return ((self.encL.pos - L0) * MM_PER_COUNT, (self.encR.pos - R0) * MM_PER_COUNT, emax)

    def pause(self, ms=400):
        """Stand still for ms. The true rotation is zero now, so what the gyro reads is its current
        bias: blend it in (zero-rate update) - this removes the slow drift as the IMU warms up."""
        t0 = time.ticks_ms()
        n = 0
        gs = [0.0, 0.0, 0.0]
        while time.ticks_diff(time.ticks_ms(), t0) < ms:
            self.imu.update()                 # keep integrating (catches a real push)
            if hook is not None:
                hook.tick(self, 0, True)
            if time.ticks_diff(time.ticks_ms(), t0) >= ZUPT_SKIP_MS:
                g = self.imu.last[1]
                for i in range(3):
                    gs[i] += g[i]
                n += 1
            time.sleep_ms(10)
        while hook is not None and not hook.tick(self, 0, True):     # touched: wait for the next touch
            time.sleep_ms(10)
            self.imu.t = time.ticks_ms()
        if n >= 8:
            for i in range(3):
                self.imu.bias[i] += ZUPT_K * (gs[i] / n - self.imu.bias[i])
        self.flush_log()                      # robot is standing still: a good moment for flash writes

    def _brake_settle(self, ms_brake=150, ms_settle=150):
        """Brake, then let the body settle, integrating the gyro every 10 ms throughout."""
        for p in self.pwm.values():
            p.duty_u16(65535)
        t_b = time.ticks_ms()
        while time.ticks_diff(time.ticks_ms(), t_b) < ms_brake + ms_settle:
            if time.ticks_diff(time.ticks_ms(), t_b) >= ms_brake:
                self.stop()
            self.imu.update()
            time.sleep_ms(10)
        self.stop()

    def _sprint_loop(self, mm, duty=MAX_DUTY):
        """Full-power straight run: both wheels at `duty` (soft start), steering only by easing off the
        faster side (gyro heading hold on self.target). Brakes when speed^2/(2*SPRINT_DEC) says it will
        stop at mm, then a slow drive() closes the gap. Returns (top speed mm/s, time s, brake mm)."""
        L0, R0 = self.encL.pos, self.encR.pos
        t0 = time.ticks_ms()
        hist = []
        vtop = 0.0
        tilt_since = None
        still_since = None
        last = (L0, R0)
        while True:
            now = time.ticks_ms()
            t = time.ticks_diff(now, t0) / 1000
            rate, tilt = self.imu.update()
            dL = self.encL.pos - L0
            dR = self.encR.pos - R0
            s_mm = (dL + dR) / 2 * MM_PER_COUNT
            hist.append((t, s_mm))
            while len(hist) > 2 and hist[1][0] < t - 0.08:
                hist.pop(0)
            v = (s_mm - hist[0][1]) / (t - hist[0][0]) if t > hist[0][0] else 0.0
            vtop = max(vtop, v)
            if s_mm + v * v / (2 * SPRINT_DEC) >= mm:
                break
            base = duty * min(1.0, t / SPRINT_RAMP_S)
            c = SPRINT_KP * (self.imu.heading - self.target) + SPRINT_KD * rate
            c = max(-SPRINT_MAX_TRIM, min(SPRINT_MAX_TRIM, c))   # > 0: turned left -> right side slower
            uL = base + min(0.0, c)
            uR = base - max(0.0, c)
            self._motor(L_FWD, L_BACK, self.encL, uL)
            self._motor(R_FWD, R_BACK, self.encR, uR)
            # safety
            if tilt > MAX_TILT_G:
                if tilt_since is None:
                    tilt_since = t
                elif t - tilt_since > TILT_HOLD:
                    raise SafetyStop("TILT / lifted at %.2f s (%.2f g)" % (t, tilt))
            else:
                tilt_since = None
            cur = (self.encL.pos, self.encR.pos)
            if base > STALL_DUTY and cur == last:
                if still_since is None:
                    still_since = t
                elif t - still_since > STALL_S:
                    raise SafetyStop("STALL in sprint at %.2f s" % t)
            else:
                still_since = None
            last = cur
            if t > SPRINT_MAX_S:
                raise SafetyStop("sprint took over %.0f s - stopped" % SPRINT_MAX_S)
            time.sleep_ms(max(0, 10 - time.ticks_diff(time.ticks_ms(), now)))
        t_run = time.ticks_diff(time.ticks_ms(), t0) / 1000
        s_brake0 = s_mm
        v_brake = v
        self._brake_settle()
        s_end = (self.encL.pos - L0 + self.encR.pos - R0) / 2 * MM_PER_COUNT
        bd = s_end - s_brake0
        dec = v_brake * v_brake / (2 * bd) if bd > 1 else 0
        self.log("sprint %d mm at %d %%: top %.0f mm/s, braked at %.0f mm after %.2f s from %.0f mm/s, "
                 "brake distance %.0f mm (= %.0f mm/s^2), stopped at %.0f mm, heading err %+.1f deg"
                 % (mm, duty * 100, vtop, s_brake0, t_run, v_brake, bd, dec, s_end,
                    self.imu.heading - self.target))
        rest = mm - s_end
        if abs(rest) > 4:                     # 3 counts (was 10 mm: stopped 9 mm short twice, 7 Dec)
            self.pause(300)
            self.drive(rest, 150, 300)
        return vtop, t_run, bd

    # ---- moves ----
    def drive(self, mm, speed=150, acc=300, until=None, settle=SETTLE_COUNTS):
        """Straight line, + = forward. Holds the absolute heading target (not just where it is now).
        until: optional no-argument function, checked every control step; True -> brake and stop early.
        settle: counts the wheels must be within before braking; huge = brake as soon as the profile ends
        (no creeping back to the exact spot - e.g. after a burst, where she overshoots under braking)."""
        h0 = self.imu.heading
        mL, mR, emax = self._follow(Trap(mm, speed, acc), "drive", self.target, until=until, settle=settle)
        self.log("drive %+d mm: wheels L %+.0f R %+.0f mm, heading change %+.1f deg, max err %d counts"
                 % (mm, mL, mR, self.imu.heading - h0, emax))
        return mL, mR

    def arc(self, mm, radius, speed=150, acc=300):
        """Drive mm along a circle (radius of her centre's path, + = curving left / CCW, - = right).
        The heading target turns with it (mm / radius), so the gyro keeps the curve round."""
        h0 = self.imu.heading
        mL, mR, emax = self._follow(Trap(mm, speed, acc), "arc", self.target, radius=radius)
        self.target += math.degrees(mm / radius)
        self.log("arc %+d mm on r %d: wheels L %+.0f R %+.0f mm, heading change %+.1f deg (planned %+.1f), max err %d counts"
                 % (mm, radius, mL, mR, self.imu.heading - h0, math.degrees(mm / radius), emax))
        return mL, mR

    def turn(self, deg, rate=90, acc=180, tries=3):
        """Turn in place by deg (+ = left / CCW) relative to the heading TARGET, so drift left over
        from the last straight is removed too. Encoder-profiled, then corrected with the gyro."""
        if hook is not None and abs(self.target + deg - self.imu.heading) >= 8:
            hook.turning(self, self.target + deg - self.imu.heading)
        h0 = self.imu.heading
        self.target += deg
        want = self.target - h0
        tries_left = tries
        boosted = False
        k = 0
        while True:
            arc = (TRACK / 2) * math.radians(want) * (1.0 if self.bench else TURN_SLIP)
            h1 = self.imu.heading
            mL, mR, emax = self._follow(Trap(arc, math.radians(rate) * TRACK / 2,
                                             math.radians(acc) * TRACK / 2), "turn",
                                        settle=SETTLE_COUNTS if k == 0 else 1,
                                        nudge_max=TURN_BOOST_NUDGE if boosted else NUDGE_MAX,
                                        settle_s=TURN_BOOST_S if boosted else SETTLE_S)
            got = self.imu.heading - h1
            err = self.target - self.imu.heading
            self.log("turn %+.0f deg (try %d): asked %+.1f, gyro %+.1f, wheels L %+.0f R %+.0f mm, left %+.1f"
                     % (deg, k + 1, want, got, mL, mR, err))
            k += 1
            if self.bench or abs(err) < TURN_TOL:
                break
            wheels = (abs(mL) + abs(mR)) / 2
            if wheels < 0.3 * abs(arc):        # wheels hardly moved
                # 14 Dec, 600 ml bottle on the deck: 8-10 deg turns on the mat didn't move the wheels at all and
                # were 'accepted' as tiny corrections. A real miss gets one more go, pushing harder for longer.
                if abs(err) > TURN_BOOST_ERR and not boosted:
                    boosted = True
                    self.log("  wheels didn't move - once more, pushing harder")
                    want = err
                    time.sleep_ms(200)
                    continue
                self.log("  correction too small to move the wheels - accepted")
                break
            if abs(want) >= 20 and abs(got) < 0.3 * abs(want):
                # a real turn's wheels moved but the body didn't: lifted / stuck. (Not for small
                # corrections: reversing first eats gearbox slack, so they turn the body very little.)
                raise SafetyStop("turn: wheels moved but the gyro saw %.1f deg - lifted or stuck?" % got)
            if tries_left <= 0:
                break
            tries_left -= 1
            if abs(want) >= 20 and abs(got) > 1:
                ratio = want / got            # slip / coast seen on a real turn
            else:
                ratio = SMALL_TURN_GAIN       # small correction: allow for the gearbox slack
            want = err * max(0.8, min(1.6, ratio))
            time.sleep_ms(200)
        if hook is not None:
            hook.turning(self, 0)
        return self.imu.heading - h0
