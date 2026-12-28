// colour renders for display_holder_steps.png:  openscad -D step=1..3
include <../display_holder.scad>
step = 1;
module L() color("#2f8fe8") holder(1);
module R() color("#ff8c1a") holder(-1);
module D() color("#2b3036") display_board();
module F() color("#39b36b") clamp_frame();
module scr(p, a) color("#e6e6e6") translate(p) rotate(a) { cylinder(d = 5.6, h = 2.4, $fn = 24); translate([0, 0, -10]) cylinder(d = 3, h = 10.1, $fn = 20); }
module fscr(b = 0) for (p = cf_pts) scr([cf_boss_x0 - 6 - b, p[0], p[1]], [0, -90, 0]);
module tscr(b = 0) for (s = [1, -1]) for (z = h_scr) scr([h_scr_x, s * (49.9 + b), z], [s * -90, 0, 0]);
if (step == 1) { D(); translate([0, 34, 0]) L(); translate([0, -34, 0]) R(); translate([-45, 0, 0]) F(); fscr(68); }
if (step == 2) { color("#b9bec4") chassis(); translate([50, 0, 14]) { D(); L(); R(); F(); fscr(); } }
if (step == 3) { color("#b9bec4") chassis(); D(); L(); R(); F(); fscr(); tscr(16); }
