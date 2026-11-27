// Quick test (~30-40 min of printing): one motor saddle cut out of the chassis.
// Bolt the left sensor bracket to it, fit a motor, two sensors and one printed wheel,
// and check the sensor pockets and the disc clearance before printing the whole chassis.
include <fifi_lib.scad>
intersection() {
    chassis();
    translate([-15, 12, 0]) cube([41, 36, 60]);
}
