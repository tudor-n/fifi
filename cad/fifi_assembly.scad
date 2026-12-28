// fifi - full layout. Toggle the flags to show or hide groups.
include <display_holder.scad>

show_chassis = true;
show_wheels  = true;
show_straps  = true;
show_parts   = true;   // phase 1 bought parts (nominal shapes)
show_tubs    = true;   // wheel tubs
show_deck    = true;   // mid deck (roof over phase 1, carries phase 2)
show_phase2  = true;   // phase 2 bought parts + under-plate cliff sensors
show_bottle  = true;
show_outer   = true;   // one-piece outer shell
outer_alpha  = 1;      // 1 = opaque, e.g. 0.3 = see-through
cut          = false;  // cut the model in half at y = 0 to see the layers

module scene() {
    if (show_chassis) {
        color("orange") chassis();
        color("gold") { sensor_bracket(); mirror([0, 1, 0]) sensor_bracket(); }
        color("khaki") battery_shelf();   // (as built: no Pico mounts, the Pico is screwed to the front-right post)
    }
    if (show_straps)  color("darkorange") for (sy = [-1, 1]) mirror([0, sy < 0 ? 1 : 0, 0]) strap();
    if (show_wheels)  color([0.2, 0.2, 0.2]) { wheel_placed(1); wheel_placed(-1); }
    if (show_parts)   vitamins();
    if (show_tubs)    color("slategray") { wheel_tub(); mirror([0, 1, 0]) wheel_tub(); }
    if (show_deck)    color("lightsteelblue") { mid_deck(); deck_spacers(); }
    if (show_phase2)  { color([0.85, 0.3, 0.55]) { tof_holders(); tof_front_clip(); } color("gold") pico_end_bracket(); }
    if (show_phase2)  { phase2_vitamins(); color("white") button_cap(); color([0.3, 0.3, 0.32]) holders_ab(); }
    if (show_bottle)  bottle();
    if (show_outer)   color([0.93, 0.92, 0.88, outer_alpha]) outer_shell();
}
if (cut) intersection() { scene(); translate([-100, -200, -10]) cube([200, 200, 400]); } else scene();
