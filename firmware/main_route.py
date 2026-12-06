# fifi floor route test - uploaded as main.py, runs on every BATTERY-ONLY power-up (USB in = nothing).
#   mpremote fs cp firmware/fifi.py :fifi.py
#   mpremote fs cp firmware/main_route.py :main.py
# Square "there and back": SIDE mm, turn LEFT 90 - x4 (back at the start, same heading), then the
# same square with RIGHT turns. Needs ~SIDE + 30 cm clear in both directions (left square goes
# forward-left, right square goes forward-right).
# Log:  mpremote fs cat :fifi_log.txt     Disable:  mpremote exec "import os; os.rename('main.py','main_route.py')"
from machine import Pin
import time

SIDE = 300           # mm (room: 50 cm each side of the start; body adds ~8 cm)
SPEED = 280          # mm/s on the straights  (run 1: 200, run 2: 280)
ACC = 400            # mm/s^2
TURN_RATE = 150      # deg/s
TURN_ACC = 400       # deg/s^2

vbus = Pin(24, Pin.IN)
led = Pin(25, Pin.OUT, value=1)
time.sleep_ms(300)                          # 0.3 s flash = alive
led.value(0)
try:
    with open("boot_log.txt", "a") as fl:
        fl.write("boot route vbus=%d\n" % vbus.value())
except Exception:
    pass

if vbus.value():
    print("USB connected: bench mode, not driving")
else:
    import fifi
    f = fifi.Fifi()
    t_start = time.ticks_ms()
    try:
        time.sleep_ms(1000)                 # hands off
        f.start(cal_s=2.0)
        f.log("route: square %d mm, %d mm/s, turns %d deg/s - left x4 then right x4" % (SIDE, SPEED, TURN_RATE))
        dist = 0
        for sq, sign in (("LEFT", 1), ("RIGHT", -1)):
            h_sq = f.imu.heading
            for i in range(4):
                mL, mR = f.drive(SIDE, SPEED, ACC)
                dist += (mL + mR) / 2
                f.pause(400)
                f.turn(sign * 90, TURN_RATE, TURN_ACC)
                f.pause(400)
            f.log("== %s square done: heading change %+.1f deg (ideal %+d)"
                  % (sq, f.imu.heading - h_sq, sign * 360))
        f.log("gyro bias now %+.2f %+.2f %+.2f deg/s (refined at every stop)" % tuple(f.imu.bias))
        f.log("DONE: %.2f m driven in %.1f s, net heading %+.1f deg (ideal 0), battery %.2f V Pico, I2C errors %d, flicker L %d R %d"
              % (dist / 1000, time.ticks_diff(time.ticks_ms(), t_start) / 1000, f.imu.heading, f.vbat(),
                 f.imu.errors, f.encL.glitch, f.encR.glitch))
    except fifi.SafetyStop as e:
        f.log("SAFETY STOP: %s" % e)
        for _ in range(3):                  # 3 slow blinks = stopped by a safety check
            f.led.value(1); time.sleep_ms(600); f.led.value(0); time.sleep_ms(400)
    except Exception as e:
        f.log("ERROR: %r" % e)
    finally:
        f.off()
        f.log("=== motors off ===")
        f.save_log()
