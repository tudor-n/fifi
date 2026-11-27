// Quick test (~30-40 min of printing): one motor saddle cut out of the chassis.
// Fit a motor and one printed wheel (body + disc), then lower the left sensor bracket over the disc,
// and check the sensor pockets and the disc clearance before printing the whole chassis.
include <fifi_lib.scad>
intersection() {
    chassis();
    translate([-15, 8, 0]) cube([41, 40, 60]);
}
