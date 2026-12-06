# fifi floor demo - uploaded as main.py, runs on every BATTERY-ONLY power-up (USB in = does nothing).
#   mpremote fs cp firmware/fifi.py :fifi.py
#   mpremote fs cp firmware/main_demo.py :main.py
# Needs ~40 cm clear in front. LED blinks 2 s (gyro calibration - keep it STILL), then:
#   forward 30 cm, turn 180, forward 30 cm, turn 180  -> ends where it started, facing the same way.
# Check with a tape: each leg 30 cm. Log:  mpremote fs cat :fifi_log.txt
# Disable:  mpremote exec "import os; os.rename('main.py','main_demo.py')"
from machine import Pin
import time

vbus = Pin(24, Pin.IN)
led = Pin(25, Pin.OUT, value=1)
time.sleep_ms(300)                          # 0.3 s flash = alive
led.value(0)
try:
    with open("boot_log.txt", "a") as fl:
        fl.write("boot vbus=%d\n" % vbus.value())
except Exception:
    pass

if vbus.value():
    print("USB connected: bench mode, not driving (run firmware/test_6_moves.py for the bench test)")
else:
    import fifi
    f = fifi.Fifi()
    try:
        time.sleep_ms(1000)                 # hands off
        f.start(cal_s=2.0)
        for i in range(2):
            f.drive(300)
            time.sleep_ms(400)
            f.turn(180)
            time.sleep_ms(400)
        f.log("done: heading %+.1f deg (should be ~0 or 360), battery %.2f V Pico, I2C errors %d"
              % (f.imu.heading, f.vbat(), f.imu.errors))
    except fifi.SafetyStop as e:
        f.log("SAFETY STOP: %s" % e)
        for _ in range(3):                  # 3 slow blinks = stopped by a safety check
            f.led.value(1); time.sleep_ms(600); f.led.value(0); time.sleep_ms(400)
    except Exception as e:
        f.log("ERROR: %r" % e)
    finally:
        f.off()
        f.log("=== motors off, driver asleep ===")
        f.save_log()
