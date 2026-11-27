include <fifi_lib.scad>
// left wheel group only, wheel tread cut away to show the disc in the sensors
color("orange") intersection() { chassis(); translate([-30, 10, 0]) cube([60, 50, 60]); }
color("gold") sensor_bracket();
color("darkorange") strap();
n20_motor();
tcst_placed_left = true;
color([0.15,0.15,0.15]) { at_sensor(phiA, disc_c) tcst_local_body(); at_sensor(phiB, disc_c) tcst_local_body(); }
color([0.3,0.3,0.3]) difference() { wheel_placed(1); translate([0, tread_y0 - 0.5, 0]) cube([60, 20, 60]); }
