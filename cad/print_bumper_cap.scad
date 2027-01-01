// Redo of 30 Dec: front bumper + charging cap only (the bumper fell over, the cap did not clip). BLACK PETG: python3 make_shell_3mf.py redo
include <front_bumper.scad>
$fn = 64;
rotate([0, 0, 90]) rotate([0, 90, 0]) translate([-fb_xo, 0, -plate_z - 8]) front_bumper();
// (the charging cap of that day is replaced: print_charge_caps.scad)
