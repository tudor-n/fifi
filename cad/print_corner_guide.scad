// fifi CORNER START GUIDES for desk 1 (9 Dec) - one per desk corner, each with TWO lips that hook over
// both edges of the corner, so it can only sit one way: no measuring, no room for error.
// Supersedes print_start_guide.scad (one lip, positioned along the edge by hand).
//
// She sits in the corner of the L: her flank against the fence (G mm from the long edge, parallel to
// it), her back against the stop (E mm from the end edge). Ribs are 12 mm tall: her base plate edge
// (10-13 mm up) touches them along its length, which squares her. Painter's tape over the top.
//
// Export all four (mirror images of each other):
//   for c in FL FR BL BR; do openscad -D 'CORNER="'$c'"' -o print_corner_guide_$c.stl print_corner_guide.scad; done
//   FL = front-left (she faces the desk's right end, fence = front edge on her right)   <- the keyboard run
//   FR = front-right (faces the left end)   BL = back-left (faces right)   BR = back-right (faces left)
// PRINT as exported: top plate on the bed, ribs and lips up, no supports. 0.28 mm, 2 walls, 15 %.
//
// Model frame (front-left corner): x along the long (front) edge from the end edge, y into the desk
// from the front edge, z up from the desk top. Desk = x >= 0, y >= 0.

CORNER = "FL";

G        = 35;     // fence face from the long edge  (her flank 35 mm in - the keyboard run's start)
E        = 14;     // stop face from the end edge    (her centre 14 + 59 = 73 mm from the end - as tuned)
fence_l  = 118;    // fence length past the stop face (her whole side)
stop_l   = 118;    // stop arm = a second fence (the guide is also used turned 90 deg)
h        = 12;     // rib height (her base plate edge: 10-13 mm)
top_t    = 1.6;
rib_t    = 2.0;
lip_t    = 1.6;
lip_d    = 6;      // lips reach this far below the desk top
clr      = 0.4;    // lip inner face to the desk edge
corner_gap = 10;   // lips stop short of the desk's corner (rounded/chipped corners)
// 9 Dec: her WHEEL (tyre) rubbed the fence while driving out -> a small yaw at the start that grew into
// tipping later. Each arm gets a notch where her wheel passes (her axle is 59 mm from her back), so only
// her base plate edge touches, before and after the wheel. The arm ends are chamfered (no catching).
wheel_at = 59;     // wheel centre from the inner corner along each arm
notch    = 56;     // notch length (wheel 42 + margin)
chamfer  = 4;

o = clr + lip_t;   // lip outer face from the desk edge

module guide() {
    // top plate: the strip along the long edge and the strip along the end edge
    translate([-o, -o, h - top_t]) cube([o + E + fence_l, o + G, top_t]);
    translate([-o, -o, h - top_t]) cube([o + E, o + G + stop_l, top_t]);
    // fence rib (face at y = G) and stop rib (face at x = E), each with a wheel notch
    difference() {
        translate([E - rib_t, G - rib_t, 0]) cube([fence_l + rib_t, rib_t, h]);
        translate([E + wheel_at - notch / 2, G - rib_t - 1, -1]) cube([notch, rib_t + 2, h + 2]);   // full height: the top plate (outside the fence face) still bridges it
        translate([E + fence_l, G, -1]) rotate([0, 0, 45]) cube([chamfer * 2, chamfer * 2, h + 2], center = true);
    }
    difference() {
        translate([E - rib_t, G - rib_t, 0]) cube([rib_t, stop_l + rib_t, h]);
        translate([E - rib_t - 1, G + wheel_at - notch / 2, -1]) cube([rib_t + 2, notch, h + 2]);
        translate([E, G + stop_l, -1]) rotate([0, 0, 45]) cube([chamfer * 2, chamfer * 2, h + 2], center = true);
    }
    // outer support ribs along the far ends of the plate
    translate([E + fence_l - rib_t, 0, 0]) cube([rib_t, G, h]);
    translate([0, G + stop_l - rib_t, 0]) cube([E, rib_t, h]);
    // lips over the long edge and over the end edge (not at the corner itself)
    translate([corner_gap, -o, -lip_d]) cube([E + fence_l - corner_gap, lip_t, h + lip_d]);
    translate([-o, corner_gap, -lip_d]) cube([lip_t, G + stop_l - corner_gap, h + lip_d]);
}

module placed() {
    mx = (CORNER == "FR" || CORNER == "BR") ? 1 : 0;
    my = (CORNER == "BL" || CORNER == "BR") ? 1 : 0;
    mirror([mx, 0, 0]) mirror([0, my, 0]) guide();
}

// export orientation: flipped so the top plate lies on the bed
rotate([180, 0, 0]) translate([0, 0, -h]) placed();
