# fifi motor test (28 Dec), WHEELS UP. Runs only after "start" over WiFi, never at a normal switch-on.
from machine import Pin, PWM, reset_cause, PWRON_RESET
import time
G = (17, 18, 19, 27)                       # IN1..IN4
P = []
LOG = "motor.txt"
def say(*a):
    with open(LOG, "a") as f: f.write(" ".join(str(x) for x in a) + "\n")
def off():
    for p in P: p.duty_u16(0)
for g in G:
    p = PWM(Pin(g)); p.freq(20000); p.duty_u16(0); P.append(p)
if reset_cause() == PWRON_RESET:
    print("normal switch-on: motor test not started")
else:
    open(LOG, "w").close()
    led = Pin(25, Pin.OUT, value=0)
    E = [Pin(g, Pin.IN, Pin.PULL_UP) for g in (12, 13, 14, 15)]
    try:
        for _ in range(6): led.toggle(); time.sleep_ms(500)          # 3 s warning
        for name, k, want in (("LEFT forward", 0, 0), ("LEFT back", 1, 0), ("RIGHT forward", 3, 1), ("RIGHT back", 2, 1)):
            c = [0] * 4; o = [e.value() for e in E]; tl = [0] * 4
            led.value(1); P[k].duty_u16(int(0.40 * 65535)); t0 = time.ticks_ms(); quiet = False
            while time.ticks_diff(time.ticks_ms(), t0) < 1200:
                t = time.ticks_ms()
                if time.ticks_diff(t, t0) > 1000: P[k].duty_u16(0)
                for i in range(4):
                    v = E[i].value()
                    if v != o[i] and time.ticks_diff(t, tl[i]) > 1: o[i] = v; tl[i] = t; c[i] += 1
                if not quiet and time.ticks_diff(t, t0) > 500 and c[2 * want] + c[2 * want + 1] < 2: quiet = True; break
            off(); led.value(0)
            say(name, "left", c[0], c[1], "right", c[2], c[3], "NOT TURNING (stopped after 0.5 s)" if quiet else "")
            time.sleep_ms(1500)
        say("DONE")
    except Exception as e: off(); say("STOPPED", repr(e))
    finally: off()
