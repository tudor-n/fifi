// Print: PETG, as placed (belly side down), no supports. L + R arm of the front caster + 6 fitting shims.  python3 make_shell_3mf.py arms
include <caster_arm.scad>
$fn = 64;
translate([-28, -12.6 + 3, -ca_z0]) caster_arm(1);
translate([-28, 12.6 - 3, -ca_z0]) caster_arm(-1);
for (i = [0 : 5]) translate([34 + 8 * (i % 3), i < 3 ? 2 : -20, 0]) ca_shim();
