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
fence_l  = 90;     // fence length past the stop face
stop_l   = 60;     // stop length past the fence face
h        = 12;     // rib height (her base plate edge: 10-13 mm)
top_t    = 1.6;
rib_t    = 2.0;
lip_t    = 1.6;
lip_d    = 6;      // lips reach this far below the desk top
clr      = 0.4;    // lip inner face to the desk edge
corner_gap = 10;   // lips stop short of the desk's corner (rounded/chipped corners)

o = clr + lip_t;   // lip outer face from the desk edge

module guide() {
    // top plate: the strip along the long edge and the strip along the end edge
    translate([-o, -o, h - top_t]) cube([o + E + fence_l, o + G, top_t]);
    translate([-o, -o, h - top_t]) cube([o + E, o + G + stop_l, top_t]);
    // fence rib (face at y = G) and stop rib (face at x = E)
    translate([E - rib_t, G - rib_t, 0]) cube([fence_l + rib_t, rib_t, h]);
    translate([E - rib_t, G - rib_t, 0]) cube([rib_t, stop_l + rib_t, h]);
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
