# fifi bring-up 2: each motor, both directions, gently.
# WHEELS OFF THE TABLE. Battery switch ON (the script refuses to run the motors on USB power alone).
# Ctrl+C (or Thonny's Stop) stops everything at any time; the motors always end off and the driver asleep.
from machine import Pin, PWM, ADC
import time

MAX_DUTY = 0.80      # 2S pack on 6 V motors: never above 80 %
TEST_DUTY = 0.45     # gentle test speed
SECONDS = 1.5
FREQ = 20000         # 20 kHz: no whine

eep = Pin(20, Pin.OUT, value=0)   # DRV EEP (sleep, low = asleep) on GP20 since 7 Dec - GP10 is shorted to GND
fault = Pin(10, Pin.IN, Pin.PULL_UP)   # GP21 since 7 Dec (GP11 shorted); ULT: low = fault
pwm = {}
for gp in (17, 18, 19, 27):                      # IN1, IN2 = LEFT motor; IN3, IN4 = RIGHT motor
    p = PWM(Pin(gp))
    p.freq(FREQ)
    p.duty_u16(0)
    pwm[gp] = p


def vbat():
    adc = ADC(26)
    return sum(adc.read_u16() for _ in range(16)) / 16 * 3.3 / 65535 * 147 / 47


def stop():
    for p in pwm.values():
        p.duty_u16(0)


def run(a, b, duty, secs):
    duty = min(duty, MAX_DUTY)
    pwm[b].duty_u16(0)
    pwm[a].duty_u16(int(duty * 65535))
    t0 = time.ticks_ms()
    while time.ticks_diff(time.ticks_ms(), t0) < secs * 1000:
        if fault.value() == 0:
            stop()
            raise RuntimeError("DRIVER FAULT (ULT went low): switch off and tell Claude")
        time.sleep_ms(20)
    stop()


try:
    print("\n=== fifi bring-up 2: motors ===")
    v = vbat()
    print("battery %.2f V" % v)
    if v < 6.6:
        raise SystemExit("Battery reads low: switch ON (charge if under 6.8 V). Motors NOT run.")
    input("Wheels OFF the table? Press Enter to start...")
    eep.value(1)                             # wake the driver
    time.sleep_ms(5)
    steps = [("LEFT motor, direction 1", 17, 18), ("LEFT motor, direction 2", 18, 17),
             ("RIGHT motor, direction 1", 19, 27), ("RIGHT motor, direction 2", 27, 19)]
    for name, a, b in steps:
        input("Next: %s for %.1f s  (Enter)" % (name, SECONDS))
        run(a, b, TEST_DUTY, SECONDS)
        time.sleep(0.4)
    print("For each of the 4 steps, tell Claude: which wheel turned, and did it roll the robot")
    print("FORWARD (towards the display) or BACKWARD. Wrong wheel or direction is fixed in software.")
finally:
    stop()
    eep.value(0)
    print("=== motors off, driver asleep ===")
