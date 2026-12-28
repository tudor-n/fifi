# fifi floor drive test with GYRO HEADING HOLD - runs WITHOUT the laptop. Uploaded as main.py.
# Runs on EVERY power-up (re-arms itself), but ONLY on battery: if the USB cable is plugged in
# (GP24 = VBUS sense) it does nothing, so the bench + laptop is safe.
# On power-up: LED blinks fast for 5 s - keep the robot STILL on the floor (gyro calibration;
# switch OFF to abort). Then the SEQUENCE below: forward / backward at full allowed power (80 %)
# holding the start heading, then a pivot on the left wheel, then a pivot on the right wheel.
# Result in drive_log.txt on the Pico:  mpremote fs cat :drive_log.txt
# Disable:  mpremote exec "import os; os.rename('main.py','drive_test.py')"
# Dry test (motors never woken, USB check skipped):  mpremote exec "DRY=True" run firmware/drive_test.py
from machine import Pin, PWM, ADC, I2C
import time

MAX_DUTY = 0.80      # 2S pack on 6 V motors: never above 80 %
SECONDS = 2.0
PAUSE = 0.8
RAMP = 0.4           # soft start/stop, s
# (mode, duty): fwd/back = straight with heading hold; pivotL = left wheel only fwd (turns right),
# pivotR = right wheel only fwd (turns left). 0.80 = full allowed power (~1.2-1.4 m per straight leg).
SEQUENCE = [("fwd", 0.60), ("back", 0.60)]   # short evening drive (6 Dec); 80 % sequence hit things
FREQ = 20000
MIN_VBAT = 6.6       # Pico ADC reads ~4 % low: 6.6 here ~ 6.9 V real
COUNTDOWN = 5        # s; gyro bias is averaged over the last CAL s of it
CAL = 2.0
MAX_CAL_RANGE = 4.0  # deg/s: gyro spread larger than this during calibration = robot moved -> abort
# Heading hold: correction (duty) = KP * heading_error_deg + KD * yaw_rate_dps
KP = 0.010
KD = 0.0015
MAX_CORR = 0.15
MAX_HEADING = 35.0   # deg: stop if it turns this far anyway (e.g. wrong sign) - runaway guard
# Tilt guard (filtered gravity vector change, must last TILT_HOLD)
MAX_TILT_G = 0.42
TILT_HOLD = 0.25
TILT_TAU = 0.15

# Direction map (bench test 28 Nov): LEFT fwd = GP17, back = GP18; RIGHT fwd = GP27, back = GP19.
L_FWD, L_BACK, R_FWD, R_BACK = 17, 18, 27, 19

try:
    DRY
except NameError:
    DRY = False

led = Pin(25, Pin.OUT, value=0)
eep = Pin(20, Pin.OUT, value=0)   # DRV EEP (sleep, low = asleep) on GP20 since 7 Dec - GP10 is shorted to GND
fault = Pin(10, Pin.IN, Pin.PULL_UP)   # GP21 since 7 Dec (GP11 shorted); ULT: low = fault
vbus = Pin(24, Pin.IN)                       # Pico VBUS sense: high = USB cable plugged in
pwm = {}
for gp in (17, 18, 19, 27):
    p = PWM(Pin(gp))
    p.freq(FREQ)
    p.duty_u16(0)
    pwm[gp] = p
log_lines = []


def log(s):
    print(s)
    log_lines.append(s)


def save_log():
    try:
        with open("drive_log.txt", "w") as f:
            f.write("\n".join(log_lines) + "\n")
    except Exception:
        pass


def vbat():
    adc = ADC(26)                            # divider 100k / 47k
    return sum(adc.read_u16() for _ in range(16)) / 16 * 3.3 / 65535 * 147 / 47


def stop():
    for p in pwm.values():
        p.duty_u16(0)


def motor(fwd_pin, back_pin, v):
    """v = signed duty, + = forward."""
    v = max(-MAX_DUTY, min(MAX_DUTY, v))
    if v >= 0:
        pwm[back_pin].duty_u16(0)
        pwm[fwd_pin].duty_u16(int(v * 65535))
    else:
        pwm[fwd_pin].duty_u16(0)
        pwm[back_pin].duty_u16(int(-v * 65535))


def s16(h, l):
    v = (h << 8) | l
    return v - 65536 if v > 32767 else v


IMU = 0x68
i2c = I2C(0, sda=Pin(28), scl=Pin(21), freq=400000)


_last = None
_fails = 0


def imu_read():
    """accel [g] (3), gyro [deg/s] (3). Motor noise can drop an I2C read: reuse the last good
    reading; give up only after 25 failures in a row (~0.1-0.3 s with no IMU)."""
    global _last, _fails
    try:
        d = i2c.readfrom_mem(IMU, 0x3B, 14)
        _fails = 0
    except OSError:
        _fails += 1
        st.i2c_errors = getattr(st, "i2c_errors", 0) + 1
        if _last is None or _fails >= 25:
            raise
        return _last
    _last = _imu_decode(d)
    return _last


def _imu_decode(d):
    a = [s16(d[i], d[i + 1]) / 16384 for i in (0, 2, 4)]
    g = [s16(d[i], d[i + 1]) / 65.5 for i in (8, 10, 12)]    # +/-500 deg/s range
    return a, g


class State:
    pass


st = State()


def control_loop(mode, duty, secs, st):
    """mode: fwd / back / pivotL / pivotR / pause. Updates st.heading (+ = left / CCW, deg)."""
    t0 = time.ticks_ms()
    tl = t0
    h_start = st.heading
    over_since = None
    hmax = 0.0
    cmax = 0.0
    while True:
        now = time.ticks_ms()
        t = time.ticks_diff(now, t0) / 1000
        if t >= secs:
            break
        dt = time.ticks_diff(now, tl) / 1000
        tl = now
        a, g = imu_read()
        # yaw rate = gyro projected on "up" (mounting-independent); + = counter-clockwise = LEFT turn
        rate = sum((g[i] - st.bias[i]) * st.up[i] for i in range(3))
        st.heading += rate * dt
        straight = mode in ("fwd", "back")
        if straight:
            hmax = max(hmax, abs(st.heading))
            if abs(st.heading) > MAX_HEADING:
                raise RuntimeError("HEADING runaway %.0f deg at %.2f s" % (st.heading, t))
        # tilt guard
        k_f = min(1.0, dt / TILT_TAU)
        for i in range(3):
            st.af[i] += k_f * (a[i] - st.af[i])
        dg = sum((st.af[i] - st.a0[i]) ** 2 for i in range(3)) ** 0.5
        if dg > MAX_TILT_G:
            if over_since is None:
                over_since = t
            elif t - over_since > TILT_HOLD:
                raise RuntimeError("TILT stop at %.2f s (filtered dg %.2f g)" % (t, dg))
        else:
            over_since = None
        if fault.value() == 0:
            raise RuntimeError("DRIVER FAULT (ULT low) at %.2f s" % t)
        ramp = max(0.0, min(1.0, t / RAMP, (secs - t) / RAMP))
        vl = vr = 0.0
        if straight:
            sign = 1 if mode == "fwd" else -1
            # heading > 0 = turned left -> need clockwise -> left wheel faster than right (signed)
            c = KP * st.heading + KD * rate
            c = max(-MAX_CORR, min(MAX_CORR, c)) * ramp
            cmax = max(cmax, abs(c))
            vl = sign * duty * ramp + c
            vr = sign * duty * ramp - c
            if sign > 0:                      # never reverse a wheel inside a leg
                vl, vr = max(0.0, vl), max(0.0, vr)
            else:
                vl, vr = min(0.0, vl), min(0.0, vr)
        elif mode == "pivotL":
            vl = duty * ramp
        elif mode == "pivotR":
            vr = duty * ramp
        if not DRY:
            motor(L_FWD, L_BACK, vl)
            motor(R_FWD, R_BACK, vr)
        time.sleep_ms(5)
    stop()
    return hmax, cmax, st.heading - h_start


bench = False
# Boot trace (6 Dec): one line per power-up, so "LED never blinked" can be told apart from
# "Pico never booted" (no line) / bench mode / battery low. Plus 0.3 s LED = "alive".
led.value(1)
try:
    with open("boot_log.txt", "a") as f:
        f.write("boot vbus=%d vbat=%.2f\n" % (vbus.value(), vbat()))
except Exception:
    pass
time.sleep_ms(300)
led.value(0)
time.sleep_ms(300)
try:
    log("=== fifi drive test, gyro heading hold%s ===" % (" (DRY: motors off)" if DRY else ""))
    if vbus.value() and not DRY:
        print("USB cable connected: bench mode, NOT driving (drive_log.txt kept from the last real run)")
        bench = True
        raise SystemExit
    v = vbat()
    log("battery %.2f V" % v)
    if v < MIN_VBAT and not DRY:
        for _ in range(3):                   # 3 slow blinks = battery low
            led.value(1); time.sleep_ms(600); led.value(0); time.sleep_ms(400)
        raise RuntimeError("battery low / switch OFF - not driving")
    i2c.writeto_mem(IMU, 0x6B, b"\x00")      # wake IMU
    time.sleep_ms(100)
    i2c.writeto_mem(IMU, 0x1B, b"\x08")      # gyro +/-500 deg/s (pivots can exceed 250)
    # countdown + gyro/accel calibration (robot must be still)
    n = 0
    asum = [0.0, 0.0, 0.0]
    gsum = [0.0, 0.0, 0.0]
    gmin = [1e9] * 3
    gmax = [-1e9] * 3
    t0 = time.ticks_ms()
    lt = t0
    while time.ticks_diff(time.ticks_ms(), t0) < COUNTDOWN * 1000:
        if time.ticks_diff(time.ticks_ms(), lt) >= 100:
            led.toggle()
            lt = time.ticks_ms()
        if time.ticks_diff(time.ticks_ms(), t0) >= (COUNTDOWN - CAL) * 1000:
            a, g = imu_read()
            for i in range(3):
                asum[i] += a[i]
                gsum[i] += g[i]
                gmin[i] = min(gmin[i], g[i])
                gmax[i] = max(gmax[i], g[i])
            n += 1
        time.sleep_ms(10)
    led.value(1)
    st.bias = [x / n for x in gsum]
    st.a0 = [x / n for x in asum]
    st.af = list(st.a0)
    norm = sum(x * x for x in st.a0) ** 0.5
    st.up = [x / norm for x in st.a0]
    st.heading = 0.0
    spread = max(gmax[i] - gmin[i] for i in range(3))
    log("calibrated (%d samples): gravity %+.2f %+.2f %+.2f g, gyro bias %+.2f %+.2f %+.2f deg/s, spread %.1f"
        % ((n,) + tuple(st.a0) + tuple(st.bias) + (spread,)))
    if spread > MAX_CAL_RANGE:
        raise RuntimeError("robot moved during calibration - not driving (keep it still for the 5 s)")
    if fault.value() == 0:
        raise RuntimeError("driver fault before start - not driving")
    if not DRY:
        eep.value(1)
        time.sleep_ms(5)
    for i, (mode, duty) in enumerate(SEQUENCE):
        if i:
            control_loop("pause", 0, PAUSE, st)
        log("%s %.1f s at %.0f %%" % (mode, SECONDS, duty * 100))
        hmax, cmax, turned = control_loop(mode, duty, SECONDS, st)
        if mode in ("fwd", "back"):
            log("  end heading %+.1f deg, max |heading| %.1f, max correction %.3f" % (st.heading, hmax, cmax))
        else:
            log("  turned %+.0f deg (+ = left/CCW), %.1f turns" % (turned, abs(turned) / 360))
    log("done; battery after %.2f V, I2C read errors %d" % (vbat(), getattr(st, "i2c_errors", 0)))
except SystemExit:
    pass
except Exception as e:
    log("STOPPED: %s" % e)
finally:
    stop()
    eep.value(0)
    led.value(0)
    log("=== motors off, driver asleep ===")
    if not bench:
        save_log()
