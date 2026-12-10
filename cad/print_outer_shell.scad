// v4 (8 Dec): print 1, top on the bed (as placed here), matte PLA. Supports: only under the display window's
// top edge if your slicer asks (a 72 mm bridge). The chin pads and the 4 frame bosses print without support.
include <fifi_lib.scad>
translate([0, 0, top_z]) rotate([180, 0, 0]) outer_shell();
