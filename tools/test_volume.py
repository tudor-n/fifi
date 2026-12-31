#!/usr/bin/env python3
"""The volume her display sets (bytes 254/255) on a simulated fifi (PC). No message may hold up driving, a touch or Stop."""
from sim_fifi import *
import sim_fifi
S = 8.0            # she's listening by then
go([(0.5, lambda: vol(30))], 10); check("switched on: the first fifi at the saved volume", W.levels == [30] and clips() == ["fifi"], W.levels, clips())
go([], 12, novol=True); check("display dead: says fifi anyway, full", clips() == ["fifi"] and W.levels == [100], W.levels, clips())
go([(0.5, lambda: vol(40))], 10, volt=6.3); check("empty battery: fiii at the saved volume", clips() == ["fii_sleepy"] and W.levels == [40], W.levels, clips())
go([(S, lambda: vol(50, True)), (S + .4, lambda: vol(50))], S + 4); check("say it: one fifi at the new volume", clips() == ["fifi", "fifi"] and W.levels[-1] == 50, W.levels, clips())
go([(S + i * .05, lambda: vol(50, True)) for i in range(60)], S + 5); check("  held on: said once", clips() == ["fifi", "fifi"], clips())
def half(): M[254] = 20                                            # 255 not written yet
go([(S, half)], S + 2); check("half written: ignored", W.level == 100, W.level)
go(sticks(S, S + 3, 100, 0) + [(S + 1 + i * .05, lambda i=i: vol(i % 100, True)) for i in range(30)] + [(S + 2.6, lambda: vol(70))], S + 6)
check("while driving: drives on, no late fifi, new volume kept", 230 < W.x < 320 and clips() == ["fifi"] and W.level == 70, "x %.0f" % W.x, clips(), W.level)
go(sticks(S, S + 3, 100, 0) + [(S + 1 + i * .05, lambda i=i: vol(i % 100)) for i in range(40)] + [(S + 1.5, lambda: cmd(hl.CMD_PAUSE))], S + 6)
check("touched while volume streams: stops, fi?", W.x < 150 and "fi_q" in clips(), "x %.0f" % W.x, clips())
go([(S, lambda: route([(0, 0), (300, 0)]))] + [(S + 2 + i * .05, lambda i=i: vol(i % 100)) for i in range(40)] + [(S + 2.5, lambda: frame(0, 0, 255))], S + 8)
check("phone's Stop while volume streams", W.x < 200 and M[9] == remote.W_PHONE, "x %.0f" % W.x, M[9])
# a long drag on a bar: the finger still knocks on her body later than KNOCK_MS, so the display says "touch" again while it's held
def touch(): cmd(hl.CMD_TOUCH)
go([(S, touch), (S + 1.5, tap)], S + 6); check("knock 1.5 s after one touch message: taken for a tap on her body, emote", len(clips()) == 2, clips())
go([(S, touch), (S + 1.1, touch), (S + 1.5, tap)], S + 6); check("  told again 0.4 s before it: no emote", clips() == ["fifi"], clips())
sim_fifi.finish()
