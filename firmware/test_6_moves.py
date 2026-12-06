# fifi bring-up 6: the real move code (fifi.py) on the BENCH - WHEELS OFF THE TABLE, switch ON.
#   mpremote fs cp firmware/fifi.py :fifi.py
#   mpremote run firmware/test_6_moves.py
# Pen mark at the top of each tyre. One wheel turn = pi x 42 mm = 132 mm, so:
#   drive +264 mm -> both marks do exactly 2 turns, back at the top; drive -264 -> top again;
#   turn +90 / -90 -> each wheel ~84 mm the opposite way, then back: marks at the top again.
# bench=True: no gyro corrections (the body doesn't move in the air).
import fifi
import time

f = fifi.Fifi(bench=True)
try:
    f.start(cal_s=1.0)
    f.drive(264)
    time.sleep_ms(800)
    f.drive(-264)
    time.sleep_ms(800)
    f.turn(90)
    time.sleep_ms(800)
    f.turn(-90)
    f.log("net counts from start: L %+d  R %+d  (0 = marks back at the top; 1 count = 3.75 deg)"
          % (f.encL.pos, f.encR.pos))
    f.log("flicker filtered: L %d  R %d" % (f.encL.glitch, f.encR.glitch))
except fifi.SafetyStop as e:
    f.log("SAFETY STOP: %s" % e)
finally:
    f.off()
    print("=== motors off, driver asleep ===")
