// fifi's DOCK v1 (31 Dec): only positioning, no charging. She starts from it and reverses back in; the funnel puts her straight.
// Hooks over the desk's LEFT edge with a lip (no clamps), held by double-sided tape underneath.
// Robot frame, docked: her centre = origin, x = forward (away from the desk's left edge), y = left, z = up from the desk.
// - Full-width back stop: the old guide's was half as wide, one corner touched first and she pivoted round it.
// - The walls touch only her base plate's edge (z 10-13) and stay below the left caps (z 13.2) and the charging port (z 14.5).
// - They hug her only BEHIND the wheels (tyres sit 0.5 mm inside the plate's edge and rubbed the old guide); from there they open up.
// Funnel shape from a simulation (friction, her own steering): +/-15 mm and +/-3 deg -> within ~1 mm / ~1 deg.
dk_a    = 59;        // half of her base plate
dk_c    = 0.6;       // play per side at the back
dk_xt   = -21;       // the funnel starts here (just behind the tyres when docked)
dk_xm   = 50;        // mouth; her corner sensors look at the desk ~60-80 mm ahead of her centre
dk_cap  = 20;        // how much wider the mouth is, per side
dk_e    = 14;        // back stop -> desk's left edge (as the old guide: her centre 73 mm in)
dk_yo   = 88;        // outer side faces: with her on the usual line (94 mm from the front edge) = 6 mm from the front edge
dk_h    = 12.4;
dk_ch   = 1.5;       // outer top edges, 45 deg
dk_ci   = 0.4;       // inner top edges
dk_lipt = 2.4;  dk_lipd = 10;                // lip: thickness, how far it hangs down
module dk_out2d() offset(12, $fn = 96) offset(-12) translate([-dk_a - dk_e, -dk_yo]) square([dk_e + dk_a + dk_xm, 2 * dk_yo]);
module dk_in2d() polygon([[-dk_a, -dk_a - dk_c], [dk_xt, -dk_a - dk_c], [dk_xm, -dk_a - dk_c - dk_cap], [dk_xm + 40, -dk_a - dk_c - dk_cap * 1.56],
                          [dk_xm + 40, dk_a + dk_c + dk_cap * 1.56], [dk_xm, dk_a + dk_c + dk_cap], [dk_xt, dk_a + dk_c], [-dk_a, dk_a + dk_c]]);
module dk_2d(i = 0) offset(3, $fn = 48) offset(-3) difference() { offset(delta = -i) dk_out2d(); offset(delta = i > 0 ? dk_ci : 0) dk_in2d(); }   // rounded arm ends
module dock() difference() {
    union() {
        intersection() {
            linear_extrude(dk_h) dk_2d();
            union() {   // outer edge broken
                linear_extrude(dk_h - dk_ch) square(400, center = true);
                hull() { translate([0, 0, dk_h - dk_ch]) linear_extrude(0.01) dk_out2d(); translate([0, 0, dk_h - 0.01]) linear_extrude(0.01) offset(delta = -dk_ch) dk_out2d(); }
            }
        }
        // lip over the desk's edge
        translate([0, dk_yo - 12, 0]) rotate([90, 0, 0]) linear_extrude(2 * dk_yo - 24) let(x = -dk_a - dk_e, zt = dk_h - dk_ch)
            polygon([[x + 2, zt], [x, zt], [x - dk_lipt, zt - dk_lipt], [x - dk_lipt, -dk_lipd + 1], [x - dk_lipt + 1, -dk_lipd], [x, -dk_lipd], [x, 0], [x + 2, 0]]);   // 45 deg at the top: prints upside down without supports
    }
    translate([0, 0, dk_h - dk_ci]) linear_extrude(1) offset(delta = dk_ci) dk_in2d();      // inner top edge set back (hides the first layer's squish). No hull() here: the shape is concave
    translate([-dk_a - dk_e, -200, 0]) rotate([0, 45, 0]) cube([1.4, 400, 1.4], center = false);      // room for a slightly rounded desk edge
    for (x = [-dk_a - dk_e - dk_lipt, -dk_a]) translate([x, 0, 0]) rotate(45) translate([-0.9, -0.9, 0.01]) cube([1.8, 1.8, 60]);   // her centre line, front and back
}
