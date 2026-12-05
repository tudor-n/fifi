// Both Pico mounts (v3.1) on one plate. PETG, flat side down, no supports.
include <fifi_lib.scad>
translate([0, 0, -front_shelf_z]) { pico_mount(-1); translate([0, -25, 0]) pico_mount(1); }
