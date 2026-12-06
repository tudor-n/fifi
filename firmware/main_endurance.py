# fifi ENDURANCE run - uploaded as main.py, runs on every BATTERY-ONLY power-up (USB in = nothing).
#   mpremote fs cp firmware/fifi.py :fifi.py
#   mpremote fs cp firmware/main_endurance.py :main.py
# LAPS x (30 cm square left x4 + the same square right x4) at near top speed. Each lap ~2.4 m and
# ends at the start. Stops early if the battery (at rest, between laps) drops below LAP_MIN_VBAT,
# or on any safety check. Per-lap summary in the log:  mpremote fs cat :fifi_log.txt
# Disable:  mpremote exec "import os; os.rename('main.py','main_endurance.py')"
from machine import Pin
import time

LAPS = 5
SIDE = 300           # mm (room: 50 cm each side of the start)
SPEED = 320          # mm/s: ~75 % duty at cruise, just under the 80 % cap (leaves room to correct)
ACC = 600            # mm/s^2
TURN_RATE = 200      # deg/s
TURN_ACC = 600       # deg/s^2
LAP_MIN_VBAT = 6.9   # Pico reading at rest (~7.2 V real, ~30 %): don't start another lap below

vbus = Pin(24, Pin.IN)
led = Pin(25, Pin.OUT, value=1)
time.sleep_ms(300)
led.value(0)
try:
    with open("boot_log.txt", "a") as fl:
        fl.write("boot endurance vbus=%d\n" % vbus.value())
except Exception:
    pass

if vbus.value():
    print("USB connected: bench mode, not driving")
else:
    import fifi
    f = fifi.Fifi()
    t_start = time.ticks_ms()
    dist = 0.0
    lap = 0
    try:
        time.sleep_ms(1000)
        f.start(cal_s=2.0)
        f.log("ENDURANCE: %d laps of square %d mm L+R, %d mm/s, turns %d deg/s"
              % (LAPS, SIDE, SPEED, TURN_RATE))
        for lap in range(1, LAPS + 1):
            v = f.vbat()
            if v < LAP_MIN_VBAT:
                f.log("battery %.2f V Pico at rest - stopping before lap %d" % (v, lap))
                break
            t_lap = time.ticks_ms()
            emax = 0
            for sign in (1, -1):
                for i in range(4):
                    mL, mR = f.drive(SIDE, SPEED, ACC)
                    dist += (mL + mR) / 2
                    f.pause(400)
                    f.turn(sign * 90, TURN_RATE, TURN_ACC)
                    f.pause(400)
            f.log("### LAP %d done in %.1f s: heading %+.1f deg vs target %+.1f, battery %.2f V Pico (rest before lap), "
                  "total %.1f m, I2C errors %d, flicker L %d R %d"
                  % (lap, time.ticks_diff(time.ticks_ms(), t_lap) / 1000, f.imu.heading, f.target, v,
                     dist / 1000, f.imu.errors, f.encL.glitch, f.encR.glitch))
        f.log("ENDURANCE DONE: %d laps, %.1f m in %.0f s, battery now %.2f V Pico, gyro bias %+.2f %+.2f %+.2f"
              % (lap, dist / 1000, time.ticks_diff(time.ticks_ms(), t_start) / 1000, f.vbat(),
                 f.imu.bias[0], f.imu.bias[1], f.imu.bias[2]))
    except fifi.SafetyStop as e:
        f.log("SAFETY STOP in lap %d: %s" % (lap, e))
        for _ in range(3):
            f.led.value(1); time.sleep_ms(600); f.led.value(0); time.sleep_ms(400)
    except Exception as e:
        f.log("ERROR in lap %d: %r" % (lap, e))
    finally:
        f.off()
        f.log("=== motors off ===")
        f.save_log()
