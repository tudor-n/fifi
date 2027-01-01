# fifi health check (no motors): battery, IMU, encoder sensors. Run after a fall / before a session.
#   mpremote run firmware/check_health.py
# She must sit flat and STILL on the table, switch ON (for a real battery reading), USB in.
# 1. battery  2. IMU answers + gyro bias/noise + gravity (1 g, mount tilt)  3. 10 s still: heading drift
# 4. encoder sensors: idle levels + edges counted while you turn each wheel by hand (SPIN_S seconds).
from machine import Pin, ADC
import time
import fifi

try:
    SPIN_S
except NameError:
    SPIN_S = 0          # >0: count encoder edges for that long while the wheels are turned by hand

v = sum(ADC(26).read_u16() for _ in range(16)) / 16 * 3.3 / 65535 * 147 / 47
print("1. battery: %.2f V Pico = ~%.2f V real (%.2f V/cell)%s"
      % (v, v * 1.062, v * 1.062 / 2, "   <-- switch OFF? (back-feed reading)" if v < 6.0 else ""))

imu = fifi.Imu()
who = imu.i2c.readfrom_mem(fifi.IMU_ADDR, 0x75, 1)[0]
print("2. IMU WHO_AM_I 0x%02x (%s)" % (who, "MPU-6500 ok" if who == 0x70 else "UNEXPECTED"))
spread = imu.calibrate(5.0)
a = imu.a0
g = (a[0] ** 2 + a[1] ** 2 + a[2] ** 2) ** 0.5
tilt = fifi.math.degrees(fifi.math.acos(max(-1.0, min(1.0, a[2] / g))))
print("   gyro bias %+.2f %+.2f %+.2f deg/s (7 Dec: +0.52 +1.13 -0.16), spread %.2f (limit %.1f, 7 Dec 1.3)"
      % (imu.bias[0], imu.bias[1], imu.bias[2], spread, fifi.MAX_CAL_SPREAD))
print("   gravity %+.3f %+.3f %+.3f g, |g| = %.3f (should be ~1.00), board %.1f deg off level"
      % (a[0], a[1], a[2], g, tilt))

print("3. holding still 10 s ...")
t0 = time.ticks_ms()
rmax = tmax = 0.0
while time.ticks_diff(time.ticks_ms(), t0) < 10000:
    rate, tl = imu.update()
    rmax = max(rmax, abs(rate))
    tmax = max(tmax, tl)
    time.sleep_ms(10)
print("   heading drift %+.2f deg in 10 s (good < 0.5), max rate %.2f deg/s, max tilt signal %.3f g, I2C errors %d"
      % (imu.heading, rmax, tmax, imu.errors))

encL = fifi.Enc(12, 13)
encR = fifi.Enc(14, 15)
print("4. encoder sensors idle (1 = blocked): L A%d B%d   R A%d B%d"
      % (Pin(12).value(), Pin(13).value(), Pin(14).value(), Pin(15).value()))
if SPIN_S:
    print("   turn EACH wheel one full turn forward by hand now (%d s) - expect ~96 per turn" % SPIN_S)
    t0 = time.ticks_ms()
    while time.ticks_diff(time.ticks_ms(), t0) < SPIN_S * 1000:
        time.sleep_ms(1000)
        print("   L %4d   R %4d" % (encL.pos, encR.pos))
    print("   final L %d (%.2f turns)  R %d (%.2f turns), flicker rejected L %d R %d"
          % (encL.pos, encL.pos / 96, encR.pos, encR.pos / 96, encL.glitch, encR.glitch))
print("done")
