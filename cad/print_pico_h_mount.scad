// Pico H mount: bracket (bar on the bed, small support under the foot only) + foot (upside down, peg up). PETG.
include <pico_h_mount.scad>
s = 0;   // 0 both, 1 bracket, -1 foot
if (s >= 0) translate([-47, -20, -(front_shelf_z - 2.5)]) pico_h_bracket();
if (s <= 0) for (i = [0, 1]) translate([-ph_hole_foot[0] + 18, -ph_hole_foot[1] - 5 + i * 14, 0])   // 2 feet: one is a spare
    translate([0, 0, ph_z]) mirror([0, 0, 1]) pico_h_foot();
