"""Test 12 - distance sensors (VL53L0X) on their own bus: SoftI2C SDA GP0 (pin 1), SCL GP1 (pin 2).
USB bench test, NO motors. (14 Dec: on the IMU bus, 3 sensor boards' pull-ups stopped the IMU answering.)

Needs vl53l0x.py on the Pico.  Run:  mpremote run test_12_tof.py
1. all XSHUT low -> the bus must show only the IMU (0x68)
2. wakes each sensor in turn, moves it to its own address (0x30, 0x31, 0x32), sets it up
3. prints live distances for SECONDS (hold a hand / a box in front of each one)
Sensors not wired yet just show as missing; the rest still runs.
"""
import time
from machine import I2C, SoftI2C, Pin
from vl53l0x import VL53L0X, DEFAULT_ADDR, OUT_OF_RANGE

SENSORS = [("front", 16, 0x30), ("left", 22, 0x31), ("right", 20, 0x32)]   # name, XSHUT GP, new address. AS BUILT 14 Dec: the GP20 (pin 26) sensor is in her RIGHT corner, GP22 (pin 29) in her LEFT
IMU = 0x68
SECONDS = 30

i2c = SoftI2C(sda=Pin(0), scl=Pin(1), freq=400000)        # ToF bus
imu_bus = I2C(0, sda=Pin(4), scl=Pin(5), freq=400000)  # IMU only
xshut = {name: Pin(gp, Pin.OUT, value=0) for name, gp, _ in SENSORS}   # low = off, and back to 0x29 on wake
time.sleep_ms(50)


def hexes(addrs):
    return " ".join("0x%02x" % a for a in addrs) or "(nothing)"


bus = i2c.scan()
print("1) all sensors off, ToF bus:", hexes(bus), "  IMU bus:", hexes(imu_bus.scan()))
if IMU in imu_bus.scan():
    print("   IMU OK (WHO_AM_I 0x%02x)" % imu_bus.readfrom_mem(IMU, 0x75, 1)[0])
else:
    print("   !! IMU (0x68) gone from GP4/5")
if IMU in bus:
    print("   !! IMU shows on the ToF bus: a hub SDA/SCL trunk still touches the IMU lines")
if DEFAULT_ADDR in bus:
    print("   !! something answers at 0x29 with every XSHUT low: an XSHUT wire is not on its Pico pin")

live = []
for name, gp, addr in SENSORS:
    xshut[name].value(1)
    time.sleep_ms(10)
    if DEFAULT_ADDR not in i2c.scan():
        print("2) %-5s (XSHUT GP%d): not answering. Its 4 hub leads or its XSHUT wire." % (name, gp))
        xshut[name].value(0)
        continue
    try:
        s = VL53L0X(i2c)
        s.set_address(addr)
        s.init()
        live.append((name, s))
        print("2) %-5s (XSHUT GP%d): OK at 0x%02x" % (name, gp, addr))
    except OSError as e:
        print("2) %-5s (XSHUT GP%d): set-up FAILED: %s" % (name, gp, e))
        xshut[name].value(0)
print("   bus now:", hexes(i2c.scan()))
if not live:
    raise SystemExit

print("3) live distances, %d s (mm; 'far' = nothing in range):" % SECONDS)
stats = {n: [] for n, _ in live}
t_end = time.ticks_add(time.ticks_ms(), SECONDS * 1000)
while time.ticks_diff(t_end, time.ticks_ms()) > 0:
    parts = []
    for n, s in live:
        try:
            mm = s.range_mm()
            if mm >= OUT_OF_RANGE:
                parts.append("%s   far" % n)
            else:
                stats[n].append(mm)
                parts.append("%s %5d" % (n, mm))
        except OSError:
            parts.append("%s   ERR" % n)
    print("   " + "  |  ".join(parts))
    time.sleep_ms(150)

print("summary:")
for n, v in stats.items():
    if v:
        print("   %-5s %3d readings, min %d  max %d  mean %d mm" % (n, len(v), min(v), max(v), sum(v) // len(v)))
    else:
        print("   %-5s no readings in range" % n)
print("   IMU still there:", IMU in imu_bus.scan())
