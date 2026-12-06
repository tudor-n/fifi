# fifi GYRO SCALE test - uploaded as main.py, runs on every BATTERY-ONLY power-up (USB in = nothing).
#   mpremote fs cp firmware/main_spin.py :main.py
# Spins in place 4 full turns LEFT (1440 deg by the gyro), stops 8 s (LED ON = look now: how far is
# she from the start orientation, and which way?), then 4 full turns RIGHT back, stops (LED ON).
# A gyro that over-reads by 3 % leaves her ~42 deg SHORT after the 4 turns.
# Needs only her own footprint + a few cm.  Log:  mpremote fs cat :fifi_log.txt
from machine import Pin
import time

TURNS = 4
RATE = 120           # deg/s
LOOK_S = 8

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
        f.start(cal_s=3.0)
        f.log("SPIN test: %d turns each way at %d deg/s, gyro scale %.4f" % (TURNS, RATE, fifi.GYRO_SCALE))
        for sign, name in ((1, "LEFT"), (-1, "RIGHT")):
            f.led.value(0)
            got = f.turn(sign * 360 * TURNS, RATE, 300)
            f.led.value(1)                    # LED ON = stopped, look at her orientation now
            f.log("== after %s spin: gyro says %+.1f deg (asked %+d), heading %+.1f vs target %+.1f"
                  % (name, got, sign * 360 * TURNS, f.imu.heading, f.target))
            f.pause(LOOK_S * 1000)
        f.log("SPIN DONE, gyro bias %+.2f %+.2f %+.2f" % tuple(f.imu.bias))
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
