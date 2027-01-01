// 30 Dec (owner): the chassis' old switch panel broke off, so cap A (side_caps.scad, unchanged) has nothing to snap into.
// This black PETG clip replaces that panel. Snap cap + clip together FIRST (on the table): the cap's plate and the clip's flange leave a
// 2.16 mm groove, and the shell's 2 mm wall slides down into it (its slot is open at the bottom). So the pair is held by the shell alone.
// It can't be put on the shell beforehand: a tab of the mid deck is in the way while the shell comes down.
// Prints with the flange's inner face down, no supports. Heights = whole layers of the fast PETG plate (0.2 + n x 0.24).
include <fifi_lib.scad>
cl_ov   = 2.5;                               // flange behind the shell, both sides + top
cl_t    = 0.2 + 9 * 0.24;                    // flange thickness
cl_gr   = 9 * 0.24;                          // groove for the shell's wall
cl_out  = 0.1;                               // cap A sits this much off the shell
cl_z0   = plate_top + 2.5;                   // bottom edge: room for what is left of the broken panel
cl_x    = [sw_x - sw_cut_x / 2 - 1.9, sw_x + sw_cut_x / 2 + 1.9];   // the shell's slot
cl_zt   = sw_z + sw_cut_z / 2 + 2.3;
cl_yo   = foot / 2 + cl_out;                 // front face, against the cap
cl_yi   = cl_yo - cl_gr - cl_t;              // flange's inner face
cl_seat = cl_yo - (foot / 2 - sw_py0);       // where the cap's bumps hook (as on the old panel)
module cap_clip() translate([0, cl_yi, 0]) rotate([90, 0, 0]) mirror([0, 0, 1]) difference() {   // from here: x, z of the robot, 3rd axis = outwards
    union() {
        hull() {   // flange, its top edge broken so that the shell's wall finds the groove
            translate([cl_x[0] - cl_ov, cl_z0]) cube([cl_x[1] - cl_x[0] + 2 * cl_ov, cl_zt + cl_ov - 1.2 - cl_z0, cl_t]);
            translate([cl_x[0] - cl_ov, cl_z0]) cube([cl_x[1] - cl_x[0] + 2 * cl_ov, cl_zt + cl_ov - cl_z0, cl_t - 1.2]);
        }
        for (x = [cl_x[0] - cl_ov, cl_x[1] + 0.3]) translate([x, plate_top + 0.2]) cube([cl_ov - 0.3, 5, cl_t]);   // 2 feet on the plate, beside the broken panel: the pair can't sag
        linear_extrude(cl_t + cl_gr) polygon([[cl_x[0] + 0.2, cl_z0], [cl_x[1] - 0.2, cl_z0], [cl_x[1] - 0.2, cl_zt - 1.7], [cl_x[1] - 1.7, cl_zt - 0.2], [cl_x[0] + 1.7, cl_zt - 0.2], [cl_x[0] + 0.2, cl_zt - 1.7]]);
    }
    translate([sw_x - sw_cut_x / 2, sw_z - sw_cut_z / 2, -1]) cube([sw_cut_x, sw_cut_z, 10]);      // same opening as the old panel
    hull() {   // behind the seat it opens up at ~45 deg
        translate([sw_x - sw_cut_x / 2, sw_z - 5.5, cl_seat - cl_yi]) cube([sw_cut_x, 11, 0.01]);
        translate([sw_x - sw_cut_x / 2 - 1.6, sw_z - 5.5, -0.01]) cube([sw_cut_x + 3.2, 11, 0.01]);
    }
}
