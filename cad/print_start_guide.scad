// fifi START GUIDE (9 Dec) - puts her exactly 35 mm from the desk's front edge and square to it,
// so every run starts the same (blind landings scattered +/-10 mm with hand placement).
//
// An upside-down channel: a top plate at 12 mm, a fence rib along her side (face 35 mm from the
// edge), a back-stop rib behind her, and a lip that hooks over the desk's front edge - push the lip
// against the edge and the fence is 35 mm in and parallel, no measuring. Slide it along the edge to
// set where she starts (her back = the back-stop face); hold it with painter's tape over the top.
// She touches the ribs with her base plate's edge (10-13 mm up), which squares her.
//
// PRINT: as exported (top plate on the bed, ribs and lip pointing up) - no supports. ~0.28 mm layers,
// 2 walls, 15 % infill is plenty. PLA or PETG.
//
// Desk frame for the model: x along the front edge (her driving direction), y into the desk from the
// front edge, z up from the desk top.

gap      = 35;     // fence face from the desk's front edge (her side 35 mm in)
h        = 12;     // rib height: her base plate edge sits at 10-13 mm
top_t    = 1.6;    // top plate
rib_t    = 2.0;
lip_t    = 1.6;
lip_d    = 6;      // lip below the desk top (hooks the front edge)
fence_l  = 90;     // fence length along her side
back_l   = 55;     // back-stop length into the desk (she is 118 deep there)
tab      = 14;     // top plate behind the back stop (tape lands here)
clr      = 0.4;    // lip inner face to the desk edge

module guide() {
    // top plate: over the strip between the edge and the fence, plus the back-stop arm
    translate([-tab, -clr - lip_t, h - top_t]) cube([tab + fence_l, gap + clr + lip_t, top_t]);
    translate([-tab, 0, h - top_t]) cube([tab, gap + back_l, top_t]);
    // fence rib: face at y = gap
    translate([-rib_t, gap - rib_t, 0]) cube([fence_l + rib_t, rib_t, h]);
    // back-stop rib: face at x = 0, from the fence into the desk
    translate([-rib_t, gap - rib_t, 0]) cube([rib_t, back_l + rib_t, h]);
    // a second rib under the arm's far edge for stiffness
    translate([-tab, 0, 0]) cube([rib_t, gap + back_l, h]);
    // lip over the desk's front edge
    translate([-tab, -clr - lip_t, -lip_d]) cube([tab + fence_l, lip_t, h + lip_d]);
}

// export orientation: flipped so the top plate lies on the bed
rotate([180, 0, 0]) translate([0, 0, -h]) guide();
