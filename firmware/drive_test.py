# fifi floor drive test - runs WITHOUT the laptop. Uploaded to the Pico as main.py.
# On power-up: LED blinks fast for 5 s (put it down / switch OFF to abort), then
# forward 1.5 s, pause, backward 1.5 s, stop. ONE-SHOT: it renames itself (main.py ->
# drive_test.py) right before driving, so the next power-up does nothing.
# Re-arm from the laptop:  mpremote fs mv :drive_test.py :main.py
# Result is written to drive_log.txt on the Pico:  mpremote fs cat :drive_log.txt
# Dry test (motors never woken):  mpremote exec "DRY=True" run firmware/drive_test.py
from machine import Pin, PWM, ADC, I2C
import time, os

MAX_DUTY = 0.80      # 2S pack on 6 V motors: never above 80 %
DUTY = 0.45          # same gentle speed as the bench test (~20-30 cm in 1.5 s)
SECONDS = 1.5
RAMP = 0.25          # soft start/stop, s
FREQ = 20000
MIN_VBAT = 6.6       # Pico ADC reads ~4 % low: 6.6 here ~ 6.9 V real
MAX_TILT_G = 0.42    # stop if the (filtered) gravity vector moves > ~25 deg from the start pose...
TILT_HOLD = 0.25     # ...for longer than this (s): start jolts / vibration don't count
TILT_TAU = 0.15      # low-pass time constant for the accel, s
COUNTDOWN = 5

# Direction map (bench test 28 Nov): LEFT fwd = GP6, back = GP7; RIGHT fwd = GP9, back = GP8.
FWD = ((6, 7), (9, 8))
BACK = ((7, 6), (8, 9))

try:
    DRY
except NameError:
    DRY = False

led = Pin(25, Pin.OUT, value=0)
eep = Pin(10, Pin.OUT, value=0)              # DRV8833 sleep: low = asleep
fault = Pin(11, Pin.IN, Pin.PULL_UP)         # ULT: low = fault
pwm = {}
for gp in (6, 7, 8, 9):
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


# IMU (optional): tilt guard
i2c = imu = None
try:
    i2c = I2C(0, sda=Pin(4), scl=Pin(5), freq=100000)
    if 0x68 in i2c.scan():
        imu = 0x68
        i2c.writeto_mem(imu, 0x6B, b"\x00")  # wake
        time.sleep_ms(100)
except Exception:
    imu = None


def accel():
    d = i2c.readfrom_mem(imu, 0x3B, 6)
    out = []
    for i in (0, 2, 4):
        v = (d[i] << 8) | d[i + 1]
        out.append((v - 65536 if v > 32767 else v) / 16384)
    return out


def set_dir(pairs, duty):
    duty = min(duty, MAX_DUTY)
    for a, b in pairs:
        pwm[b].duty_u16(0)
        pwm[a].duty_u16(int(duty * 65535))


def drive(pairs, name, g0):
    log("%s %.1f s at %.0f %%" % (name, SECONDS, DUTY * 100))
    t0 = time.ticks_ms()
    tl = t0
    gf = list(g0) if g0 is not None else None
    over_since = None
    peak_raw = peak_f = 0.0
    try:
        while True:
            now = time.ticks_ms()
            t = time.ticks_diff(now, t0) / 1000
            if t >= SECONDS:
                break
            k = min(1.0, t / RAMP, (SECONDS - t) / RAMP)
            if not DRY:
                set_dir(pairs, DUTY * max(0.0, k))
            if fault.value() == 0:
                raise RuntimeError("DRIVER FAULT (ULT low) at %.2f s" % t)
            if g0 is not None:
                g = accel()
                a = min(1.0, time.ticks_diff(now, tl) / 1000 / TILT_TAU)
                tl = now
                for i in range(3):
                    gf[i] += a * (g[i] - gf[i])
                draw = sum((g[i] - g0[i]) ** 2 for i in range(3)) ** 0.5
                dg = sum((gf[i] - g0[i]) ** 2 for i in range(3)) ** 0.5
                peak_raw = max(peak_raw, draw)
                peak_f = max(peak_f, dg)
                if dg > MAX_TILT_G:
                    if over_since is None:
                        over_since = t
                    elif t - over_since > TILT_HOLD:
                        raise RuntimeError("TILT stop at %.2f s (filtered dg %.2f g)" % (t, dg))
                else:
                    over_since = None
            time.sleep_ms(10)
    finally:
        stop()
        if g0 is not None:
            log("  %s: peak accel change raw %.2f g, filtered %.2f g" % (name, peak_raw, peak_f))


try:
    log("=== fifi drive test%s ===" % (" (DRY: motors off)" if DRY else ""))
    for i in range(COUNTDOWN * 10):          # fast blink = about to drive
        led.toggle()
        time.sleep_ms(100)
    led.value(1)
    v = vbat()
    log("battery %.2f V" % v)
    if v < MIN_VBAT and not DRY:
        raise RuntimeError("battery low / switch OFF - not driving")
    if fault.value() == 0:
        raise RuntimeError("driver fault before start - not driving")
    g0 = None
    if imu is not None:
        g0 = accel()
        log("IMU ok, start pose %+.2f %+.2f %+.2f g" % tuple(g0))
    else:
        log("IMU not found - driving without tilt guard")
    if not DRY:
        try:
            os.rename("main.py", "drive_test.py")    # one-shot: disarm before moving
            log("disarmed (main.py -> drive_test.py)")
        except OSError:
            pass                                     # run via mpremote, not as main.py
        eep.value(1)
        time.sleep_ms(5)
    drive(FWD, "forward", g0)
    time.sleep_ms(700)
    drive(BACK, "backward", g0)
    log("done; battery after %.2f V" % vbat())
except Exception as e:
    log("STOPPED: %s" % e)
finally:
    stop()
    eep.value(0)
    led.value(0)
    log("=== motors off, driver asleep ===")
    save_log()
