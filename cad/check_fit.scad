// Interference check: renders the overlap of part pair `pair`. Empty = no collision.
include <display_holder.scad>   // (includes fifi_lib)
pair = 0;
springs = false;   // the shell's display springs touch the glass on purpose
module A(i) {
  if (i==0) chassis();
  if (i==1) { wheel_placed(1); wheel_placed(-1); }
  if (i==2) { n20_motor(); mirror([0,1,0]) n20_motor(); }
  if (i==3) tcst_placed();
  if (i==4) { w420_caster(); mirror([1,0,0]) w420_caster(); }
  if (i==5) battery();
  if (i==6) pico_board();
  if (i==7) power_board();
  if (i==8) imu_board();
  if (i==9) bms_board();
  if (i==10) rocker_switch();
  if (i==11) for (sy=[-1,1]) mirror([0, sy<0?1:0, 0]) strap();
  if (i==12) { orings_placed(1); orings_placed(-1); }
  if (i==13) { sensor_bracket(); mirror([0,1,0]) sensor_bracket(); }
  if (i==14) battery_shelf();
  if (i==15) { mid_deck(); deck_spacers(); }
  if (i==17) { wheel_tub(); mirror([0,1,0]) wheel_tub(); }
  if (i==18) outer_shell();
  if (i==19) { phase2_vitamins(); button_cap(); }
  if (i==16) charger_board();
  if (i==20) holders_ab();   // 28 Dec: as built (was clamp_frame)
  if (i==21) { tof_holders(); tof_front_clip(); pico_end_bracket(); }
  if (i==22) tof_masks();
}
P = [[0,1],[0,2],[0,3],[0,4],[0,5],[0,6],[0,7],[0,8],[0,9],[0,10],[0,11],[0,12],[1,2],[1,3],[1,11],[2,3],[2,11],[3,12],[5,11],[5,10],[7,6],[7,2],[8,2],[9,4],[9,5],[10,4],[3,7],[3,6],[13,0],[13,1],[13,2],[13,3],[13,7],[13,11],[13,12],[13,14],[14,0],[14,4],[14,5],[14,6],[14,7],[14,10],[14,11],[14,2],[15,0],[15,1],[15,2],[15,3],[15,4],[15,5],[15,6],[15,7],[15,8],[15,9],[15,10],[15,11],[15,12],[15,13],[15,14],[15,16],[16,0],[16,4],[16,5],[16,14],[16,9],[16,13],[17,0],[17,1],[17,12],[17,13],[17,3],[17,14],[17,10],[17,2],[15,17],[15,1],[15,12],[18,0],[18,1],[18,12],[18,17],[18,15],[18,14],[18,5],[18,16],[18,6],[18,10],[18,4],[18,13],[18,19],[18,7],[18,3],[19,15],[19,0],[19,14],[19,6],[19,7],[19,5],[19,17],[19,11],[20,0],[20,15],[20,18],[20,19],[20,6],[20,13],[20,17],[20,4],[19,4],[19,13],[19,16],[19,10],[15,19],[18,19],[21,0],[21,1],[21,4],[21,6],[21,7],[21,13],[21,15],[21,17],[21,18],[21,19],[21,20],[21,16],[21,12],[21,11],[22,0],[22,1],[22,4],[22,6],[22,15],[22,18],[22,19],[22,20],[22,21],[22,17]];
intersection() { A(P[pair][0]); A(P[pair][1]); }
