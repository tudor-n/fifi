# fifi DRAG RACE - uploaded as main.py, runs on every BATTERY-ONLY power-up (USB in = nothing).
#   mpremote fs cp firmware/fifi.py :fifi.py
#   mpremote fs cp firmware/main_drag.py :main.py
# Full 80 % power for DIST mm (gyro keeps it straight), brake, correct to DIST, turn 180,
# the same back, turn 180 -> ends at the start facing the same way.
# Needs DIST + ~30 cm clear runway (braking + her length) and ~25 cm width for the turns.
# Log:  mpremote fs cat :fifi_log.txt
from machine import Pin
import time

DIST = 1500          # mm
TURN_RATE = 150      # deg/s
TURN_ACC = 400

vbus = Pin(24, Pin.IN)
led = Pin(25, Pin.OUT, value=1)
time.sleep_ms(300)
led.value(0)

if vbus.value():
    print("USB connected: bench mode, not driving")
else:
    import fifi
    f = fifi.Fifi()
    try:
        time.sleep_ms(1000)
        f.start(cal_s=2.0)
        f.log("DRAG RACE: %d mm at %d %%, turn 180, back, turn 180" % (DIST, fifi.MAX_DUTY * 100))
        for leg in (1, 2):
            f.sprint(DIST)
            f.pause(400)
            f.turn(180, TURN_RATE, TURN_ACC)
            f.pause(400)
        f.log("DRAG DONE: heading %+.1f vs target %+.1f, battery %.2f V Pico, I2C errors %d"
              % (f.imu.heading, f.target, f.vbat(), f.imu.errors))
    except fifi.SafetyStop as e:
        f.log("SAFETY STOP: %s" % e)
        for _ in range(3):
            f.led.value(1); time.sleep_ms(600); f.led.value(0); time.sleep_ms(400)
    except Exception as e:
        f.log("ERROR: %r" % e)
    finally:
        f.off()
        f.log("=== motors off ===")
        f.save_log()
