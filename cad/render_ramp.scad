// renders for the ramp (dark). Needs the world-frame STLs from make_ramp_renders.sh.
include <ramp.scad>
view = "iso";
dir = "/tmp/wst/";
module fifi_box(x) {   // stand-in for fifi: 118 x 118 body, wheels at its middle
    a = atan((zs(x + 1) - zs(x - 1)) / 2);
    translate([x, 0, zs(x)]) rotate([0, -a, 0]) {
        color([0.86, 0.86, 0.9, 0.5]) translate([-59, -59, 6]) cube([118, 118, 90]);
        color([0.15, 0.15, 0.15]) for (s = [-1, 1]) translate([0, s * 50, 21]) rotate([90, 0, 0]) cylinder(d = 42, h = 6, center = true);
    }
}
color([0.30, 0.62, 0.95]) import(str(dir, "A.stl"));
color([0.36, 0.78, 0.55]) import(str(dir, "B.stl"));
color([0.95, 0.66, 0.25]) import(str(dir, "C.stl"));
color([0.90, 0.38, 0.42]) import(str(dir, "K.stl"));
if (view == "iso" || view == "side") desks(1);
if (view == "iso") fifi_box(170);
if (view == "side") { fifi_box(150); fifi_box(440); }
