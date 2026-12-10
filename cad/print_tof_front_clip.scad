// v4.1 (10 Dec): front ToF clip, PETG, printed on its side. Push it onto the plate's front edge under the
// screen (jaws grip the 3 mm plate), a drop of superglue if it's loose. Board taped on the pad's front, chip forward.
include <fifi_lib.scad>
rotate([90, 0, 0]) translate([0, 12.5, 0]) tof_front_clip();
