# fifi bring-up 2 (non-interactive): run ONE motor step, for use with mpremote.
# WHEELS OFF THE TABLE. Battery switch ON (refuses below 6.6 V, i.e. on USB power alone).
#   mpremote exec "STEP='L1'" run firmware/test_2_motor_step.py
# STEP: L1 / L2 = LEFT motor (GP17/GP18) direction 1 / 2;  R1 / R2 = RIGHT motor (GP19/GP27) direction 1 / 2.
# Ctrl+C stops at any time; the motors always end off and the driver asleep.
from machine import Pin, PWM, ADC
import time

MAX_DUTY = 0.80      # 2S pack on 6 V motors: never above 80 %
TEST_DUTY = 0.45     # gentle test speed
SECONDS = 1.5        # never longer than 1.5 s
FREQ = 20000         # 20 kHz: no whine
STEPS = {"L1": (17, 18), "L2": (18, 17), "R1": (19, 27), "R2": (27, 19)}

try:
    STEP                                     # set by mpremote exec before run
except NameError:
    STEP = None

eep = Pin(20, Pin.OUT, value=0)   # DRV EEP (sleep, low = asleep) on GP20 since 7 Dec - GP10 is shorted to GND
fault = Pin(10, Pin.IN, Pin.PULL_UP)   # GP21 since 7 Dec (GP11 shorted); ULT: low = fault
pwm = {}
for gp in (17, 18, 19, 27):                      # IN1, IN2 = LEFT motor; IN3, IN4 = RIGHT motor
    p = PWM(Pin(gp))
    p.freq(FREQ)
    p.duty_u16(0)
    pwm[gp] = p


def vbat():
    adc = ADC(26)                            # divider 100k / 47k
    return sum(adc.read_u16() for _ in range(16)) / 16 * 3.3 / 65535 * 147 / 47


def stop():
    for p in pwm.values():
        p.duty_u16(0)


def run(a, b, duty, secs):
    duty = min(duty, MAX_DUTY)
    secs = min(secs, 1.5)
    pwm[b].duty_u16(0)
    pwm[a].duty_u16(int(duty * 65535))
    t0 = time.ticks_ms()
    while time.ticks_diff(time.ticks_ms(), t0) < secs * 1000:
        if fault.value() == 0:
            stop()
            raise RuntimeError("DRIVER FAULT (ULT went low): switch off")
        time.sleep_ms(20)
    stop()


try:
    print("\n=== fifi motor step %s ===" % STEP)
    if STEP not in STEPS:
        raise SystemExit("STEP must be one of L1 L2 R1 R2. Motors NOT run.")
    v = vbat()
    print("battery %.2f V" % v)
    if v < 6.6:
        raise SystemExit("Battery reads low (switch ON? charge if under 6.8 V). Motors NOT run.")
    eep.value(1)                             # wake the driver
    time.sleep_ms(5)
    if fault.value() == 0:
        raise SystemExit("Driver fault right after wake-up. Motors NOT run.")
    a, b = STEPS[STEP]
    print("running GP%d high (PWM %.0f %%), GP%d low, %.1f s" % (a, TEST_DUTY * 100, b, SECONDS))
    run(a, b, TEST_DUTY, SECONDS)
    print("step done; battery after %.2f V" % vbat())
finally:
    stop()
    eep.value(0)
    print("=== motors off, driver asleep ===")
