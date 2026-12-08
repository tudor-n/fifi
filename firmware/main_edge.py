# fifi DESK-EDGE stress run - uploaded as main.py, runs on every BATTERY-ONLY power-up (USB in = nothing).
#   mpremote fs cp firmware/main_edge.py :main.py
# Runs INSET mm in from the left and right edges, FRONT_INSET mm in from the front edge (tight: keyboard):
#   start back-left corner facing the FRONT -> 41.6 cm to the front-left, LEFT 90 (her left) -> 115.6 cm along the
#   front edge (over the mat), LEFT 90 -> 41.6 cm to the back-right, turn 180, the same way back,
#   turn 180 at the end -> back at the start, facing the front again.
# PLACE HER (desk left/right = as you stand at the front): her side nearest the desk's left edge
# (= HER right side) (INSET - 59) mm from it, her back (INSET - 59) mm from the back edge, square to
# the edges. With INSET 120 that is 6.1 cm and 6.1 cm.
# Log:  mpremote fs cat :fifi_log.txt     Disable:  mpremote exec "import os; os.rename('main.py','main_edge.py')"
from machine import Pin
import time

DESK_DEPTH = 600     # mm, left/right edges (back to front)
DESK_WIDTH = 1396    # mm, front edge
INSET = 120          # mm, path centre line from the left / right / back edges: half-width 59 + ~6 cm
FRONT_INSET = 64     # mm, front leg: a keyboard leaves ~1 cm beside her at 51 cm -> 5 mm each side
SPEED = 280          # mm/s on the straights (run 1: 280, run 2: 320)
ACC = 400            # mm/s^2
FRONT_SPEED = 420    # mm/s on the long front legs: momentum to hop the mat edge (stuck at 280, 8 Dec)
FRONT_ACC = 900      # mm/s^2: at full speed ~100 mm in, before the mat edge (~130 mm in, both ways)
TURN_RATE = 150      # deg/s
TURN_ACC = 400       # deg/s^2

SIDE = DESK_DEPTH - INSET - FRONT_INSET   # 416
FRONT = DESK_WIDTH - 2 * INSET     # 1156
# (what, mm or deg): out, turn round, back, turn round
# She starts facing the FRONT (towards you), so the desk's right-hand side is on HER LEFT: the
# first corners are LEFT turns (+). 8 Dec run 1 had them as right turns -> headed for the left edge.
ROUTE = [("drive", SIDE), ("turn", 90), ("drive", FRONT), ("turn", 90), ("drive", SIDE),
         ("turn", 180),
         ("drive", SIDE), ("turn", -90), ("drive", FRONT), ("turn", -90), ("drive", SIDE),
         ("turn", 180)]

vbus = Pin(24, Pin.IN)
led = Pin(25, Pin.OUT, value=1)
time.sleep_ms(300)                          # 0.3 s flash = alive
led.value(0)
try:
    with open("boot_log.txt", "a") as fl:
        fl.write("boot edge vbus=%d\n" % vbus.value())
except Exception:
    pass

if vbus.value():
    print("USB connected: bench mode, not driving")
else:
    import fifi
    f = fifi.Fifi()
    t_start = time.ticks_ms()
    step = 0
    try:
        time.sleep_ms(1000)                 # hands off
        f.start(cal_s=2.0)
        f.log("EDGE run: inset %d mm (front %d), legs %d / %d / %d mm, %d mm/s (front %d), turns %d deg/s"
              % (INSET, FRONT_INSET, SIDE, FRONT, SIDE, SPEED, FRONT_SPEED, TURN_RATE))
        dist = 0
        for step, (what, x) in enumerate(ROUTE, 1):
            if what == "drive":
                fast = x == FRONT
                mL, mR = f.drive(x, FRONT_SPEED if fast else SPEED, FRONT_ACC if fast else ACC)
                dist += (mL + mR) / 2
            else:
                f.turn(x, TURN_RATE, TURN_ACC)
            f.pause(400)
        f.log("EDGE DONE: %.2f m in %.1f s, heading %+.1f vs target %+.1f, battery %.2f V Pico, "
              "I2C errors %d, flicker L %d R %d"
              % (dist / 1000, time.ticks_diff(time.ticks_ms(), t_start) / 1000, f.imu.heading, f.target,
                 f.vbat(), f.imu.errors, f.encL.glitch, f.encR.glitch))
    except fifi.SafetyStop as e:
        f.log("SAFETY STOP at step %d: %s" % (step, e))
        for _ in range(3):                  # 3 slow blinks = stopped by a safety check
            f.led.value(1); time.sleep_ms(600); f.led.value(0); time.sleep_ms(400)
    except Exception as e:
        f.log("ERROR at step %d: %r" % (step, e))
    finally:
        f.off()
        f.log("=== motors off ===")
        f.save_log()
