// Outer shell (28 Dec, cover only): print 1, top on the bed (as placed here), PLA. Ready A1 project with smooth-finish settings:
// print_outer_shell_smooth_A1.3mf (made by make_shell_3mf.py). Supports: only under the screen window's far edge (75 mm bridge).
include <fifi_lib.scad>
rotate([0, 0, -90]) translate([0, 0, top_z]) rotate([180, 0, 0]) outer_shell();   // her back towards the plate's back: the seam goes there
