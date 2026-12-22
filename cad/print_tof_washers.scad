// 17 Dec: top-hat washers for the ToF boards' ears (2.91 mm holes): sleeve centres the board, flange clamps it.
// M1.7x5 through washer (2 mm flange) + board ~1.8 mm into the holder's 2 mm pad (1.4 mm pilot drilled by hand). 6 needed (2 per sensor) + 4 spares. PETG, flange down,
// 0.12-0.16 mm layers, no supports. If a sleeve breaks off it still works as a flat washer.
include <fifi_lib.scad>
for (i = [0:9]) translate([(i % 5) * 8, floor(i / 5) * 8, 0]) tof_washer();
