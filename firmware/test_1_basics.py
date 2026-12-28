# fifi bring-up 1: Pico LED, battery voltage, driver fault pin, IMU.
# SAFE: never drives the motors (keeps the driver asleep, all inputs low).
# Run in Thonny with the Pico connected over USB. Battery switch ON for a real battery reading.
from machine import Pin, ADC, I2C
import time

led = Pin(25, Pin.OUT)
eep = Pin(20, Pin.OUT, value=0)   # DRV EEP (sleep, low = asleep) on GP20 since 7 Dec - GP10 is shorted to GND
for gp in (17, 18, 19, 27):                      # IN1..IN4 low
    Pin(gp, Pin.OUT, value=0)
fault = Pin(10, Pin.IN, Pin.PULL_UP)   # nothing connected any more (EEP/ULT cut 28 Dec)   # GP21 since 7 Dec (GP11 shorted); DRV8833 ULT (fault), low = fault


def vbat():
    adc = ADC(26)                            # divider 100k / 47k
    raw = sum(adc.read_u16() for _ in range(16)) / 16
    return raw * 3.3 / 65535 * 147 / 47


def s16(h, l):
    v = (h << 8) | l
    return v - 65536 if v > 32767 else v


print("\n=== fifi bring-up 1 ===")
for _ in range(6):                           # LED blinks = the script is running
    led.toggle()
    time.sleep(0.15)
led.value(1)

v = vbat()
print("battery: %.2f V   (switch ON: expect ~7-8.4 V. Switch OFF / USB only: a low number that means nothing)" % v)
print("driver fault pin GP11:", "FAULT (low)" if fault.value() == 0 else "ok (high)")

i2c = I2C(0, sda=Pin(28), scl=Pin(21), freq=100000)
found = i2c.scan()
print("I2C devices found:", [hex(a) for a in found])
names = {0x70: "MPU-6500", 0x71: "MPU-9250", 0x73: "MPU-9255", 0x68: "MPU-6050"}
addr = 0x68 if 0x68 in found else (0x69 if 0x69 in found else None)
if addr is None:
    print("IMU NOT FOUND. Check: wire 10 (IMU SDA, C5 R1) on Pico pin 6, wire 11 (IMU SCL, C4 R1) on pin 7,")
    print("and the 3.3 V rail reads ~3.3 V. Then tell Claude what the scan printed.")
else:
    who = i2c.readfrom_mem(addr, 0x75, 1)[0]
    print("IMU at %s, WHO_AM_I = %s (%s)" % (hex(addr), hex(who), names.get(who, "unknown")))
    i2c.writeto_mem(addr, 0x6B, b"\x00")     # wake up
    time.sleep(0.1)
    for _ in range(15):
        d = i2c.readfrom_mem(addr, 0x3B, 14)
        ax, ay, az = (s16(d[0], d[1]) / 16384, s16(d[2], d[3]) / 16384, s16(d[4], d[5]) / 16384)
        gx, gy, gz = (s16(d[8], d[9]) / 131, s16(d[10], d[11]) / 131, s16(d[12], d[13]) / 131)
        print("acc [g] %+.2f %+.2f %+.2f    gyro [deg/s] %+6.1f %+6.1f %+6.1f" % (ax, ay, az, gx, gy, gz))
        time.sleep(0.3)
    print("Still and flat: one acc axis ~ +/-1.00 g, the other two ~0, gyro near 0. Tilt the robot: the numbers move.")
print("=== done ===")
