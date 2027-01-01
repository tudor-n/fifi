"""Random touches: real firmware/ (simulated, sim_fifi.py) + the real map.c, with the display's link.c / on_touch() / map task redone here.
   A violation: she moves (6 mm / 8 deg) more than 1.2 s after a press that meant "stop", except backing away from an edge.
   Takes minutes, not one of the normal tests. Run by hand:  N=300 SEED=0 [GLITCH=.05] python3 tools/fuzz_touch.py
   (GLITCH: chance per 50 ms that the link reads badly for a while). Keep Disp in step with head/main/ when that changes."""
import os, time as rt
s=open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "test_map.py")).read()
exec(s[:s.index("def show(h)")])
import collections
N=int(os.environ.get("N","60")); GL=float(os.environ.get("GLITCH","0")); SEED=int(os.environ.get("SEED","0"))
S=8.0; IS=(hl.CMD_GO,hl.CMD_TAP,hl.CMD_PATH); R=random.Random()
_bo=remote.Remote.back_off; backing=[0]
def bo(r,f):
    backing[0]+=1
    try: _bo(r,f)
    finally: backing[0]-=1
remote.Remote.back_off=bo
class Disp:
    """link.c + on_touch() + map.c, queue of 8"""
    def __init__(s):
        Head.n+=1; so="%s/map%d.so"%(B,Head.n); subprocess.run(["cp",B+"/map.so",so]); s.c=ctypes.CDLL(so); s.c.map_go.restype=ctypes.c_bool; s.c.map_init()
        s.q=[]; s.pend=None; s.seq=0; s.starts=0; s.ttaken=0; s.b=dict(state=0,wait=0,starting=False,online=False); s.tgood=-9e9; s.beat=None; s.scrub=False; s.badtill=0
        s.tap_at=0; s.lasttap=-9e9; s.due=0; s.log=[]; s.hold=None; s.viol=[]; s.stat=collections.Counter()
    def nav(s): a=(ctypes.c_int*9)(); s.c.t_info(a); return a[4]
    def send(s,c,a=0,do=None):
        if len(s.q)>=8: s.stat["full"]+=1; return False
        if c in IS: s.starts+=1; s.b["starting"]=True
        s.q.append((c,a,do)); s.log.append((round(W.us/1e6-S,2),{1:"TAP",2:"GO",3:"STOP",5:"TOUCH",6:"PATH",7:"PAUSE"}[c],a)); return True
    def moving(s): return s.b["online"] and (s.b["starting"] or s.b["state"] in (hl.GESTURE,hl.ROUTE,hl.DRIVE))
    def loop(s):
        now=W.us
        if GL and now>s.badtill+1.5e6 and R.random()<GL: s.badtill=now+R.choice((6e4,2e5,6e5,9e5))
        good=now>=s.badtill; took=False
        if good:
            s.tgood=now
            if not s.pend: s.seq=M[8]
            elif M[8]==s.seq: took=s.pend[0] in IS; s.pend=None
        on=now-s.tgood<=1e6
        shown=good and M[3] in (hl.GESTURE,hl.ROUTE,hl.DRIVE)
        if took: s.starts-=1; s.ttaken=now
        if not on or shown or now-s.ttaken>=6e5: s.ttaken=0
        s.b["online"]=on; s.b["starting"]=bool(on and (s.starts or s.ttaken))
        if good:
            s.b["state"]=M[3]; s.b["wait"]=M[1]>>7
            if M[2]!=s.beat: s.beat=M[2]; s.c.t_feed(M[3],M[9],M[7],*struct.unpack_from("<hhh",M,10),M[29],M[30],M[31])
            if s.scrub: M[16]=0; s.scrub=False
        if not s.pend and s.q: s.pend=s.q.pop(0); s.seq=(s.seq+1)&255; s.tsend=now
        if s.pend and good:
            c,a,do=s.pend
            if do: do()
            M[16],M[17]=c,a; M[18]=s.seq; s.scrub=False
        if s.pend and now-s.tsend>2e6:
            if s.pend[0] in IS: s.starts-=1; s.scrub=True
            s.stat["dropped"]+=1; s.pend=None
    def press(s):
        t=W.us
        plans=s.nav()==1 and not (s.b["online"] and s.b["state"]==hl.ROUTE)
        if s.moving() and not plans:
            a=int(bool(s.b["wait"]) and not s.b["starting"]); s.tap_at=0; ok=s.send(hl.CMD_PAUSE,a)
            real=M[1]>>7
            if a and real: s.hold=None; s.stat["carry on"]+=1
            else: s.hold=[t,"PAUSE %d%s%s"%(a," (stale)" if a else "","" if ok else " FULL"),None]; s.stat["stale" if a else "stop"]+=1
        elif plans: s.tap_at=0; s.c.map_stop(); ok=s.send(hl.CMD_STOP); s.hold=[t,"nav STOP"+("" if ok else " FULL"),None]; s.stat["nav stop"]+=1
        else:
            s.send(hl.CMD_TOUCH); s.stat["touch"]+=1
            if abs(W.vl)>8 or abs(W.vr)>8 or backing[0]: s.stat["TOUCH while she moves, state %d"%M[3]]+=1
            if t-s.lasttap>4e5: s.tap_at=t+4e5+8e4
            else: s.tap_at=0
            s.lasttap=t
    def step(s):
        k=W.done//1000
        if k%50==0: s.loop()
        if k%100==0: s.c.map_tick()
        if k%20==0:
            o=ctypes.c_int.in_dll(s.c,"out_cmd")
            if o.value>=0:
                if not s.due: s.due=W.us+R.choice((2e4,1.5e5,3e5))
                elif W.us>=s.due:
                    if o.value!=hl.CMD_PATH: s.send(o.value); o.value=-1; s.due=0
                    elif s.nav()!=1: o.value=-1; s.due=0
                    elif not s.q:
                        n=ctypes.c_int.in_dll(s.c,"out_n").value; xy=(ctypes.c_int16*104).in_dll(s.c,"out_xy"); p=[(xy[2*i],xy[2*i+1]) for i in range(n)]; m=ctypes.c_int.in_dll(s.c,"out_mode").value
                        s.send(hl.CMD_PATH,0,lambda:put(p,m)); o.value=-1; s.due=0
            if s.tap_at and W.us>s.tap_at: s.tap_at=0; s.hold=None; s.b["online"] and s.send(hl.CMD_TAP)
        h=s.hold
        if h and k%20==0 and W.us-h[0]>1.2e6:
            if h[2] is None or backing[0]: h[2]=(W.x,W.y,W.h)
            elif math.hypot(W.x-h[2][0],W.y-h[2][1])>6 or abs(W.h-h[2][2])>8:
                s.viol.append((round(W.us/1e6-S,2),h[1],round(h[0]/1e6-S,2),M[3])); s.hold=None
def put(pts,mode):
    M[40],M[41]=len(pts),mode; d=b"".join(struct.pack("<hh",int(x),int(y)) for x,y in pts); M[46:46+len(d)]=d
    struct.pack_into("<I",M,42,binascii.crc32(d,binascii.crc32(bytes(M[40:42]))))
tot=collections.Counter(); T0=rt.time(); nv=0
for n in range(SEED,SEED+N):
    random.seed(n); R.seed(n); d=Disp(); SEC=40
    bx=[(x,y,x+R.randint(40,150),y+R.randint(40,150)) for x,y in ((R.randint(200,700),R.randint(-300,250)) for _ in range(R.randint(0,3)))]
    low=[b for b in bx if R.random()<.4]; desk=(-300,-300,R.choice((450,700,1300)),R.choice((90,300,500)))
    ev=[]; t=.05
    while t<SEC-6:
        def st():
            if d.moving() or d.nav()==1: return
            k=R.random(); d.hold=None; d.tap_at=0
            if k<.75: d.c.map_go(R.randint(300,900),R.randint(-250,250),R.choice((1,2))); d.log.append((round(W.us/1e6-S,2),"map_go",0))
            else: p=[(0,0),(R.randint(150,400),R.randint(-60,60))]; m=R.choice((1,2)); d.send(hl.CMD_PATH,0,lambda:put(p,m))
        ev.append((S+t,st))
        u=t+R.choice((.05,.3,.6,1,2,3,4,6))*R.uniform(.7,1.3)
        for _ in range(R.choice((1,1,2,3,4))): ev.append((S+u,d.press)); u+=R.choice((.12,.2,.35,.6,1.2,2.5))*R.uniform(.8,1.2)
        t=u+R.choice((-.3,.1,.3,.6,1,2,4))
    # a press aimed at the moment she stops by herself
    seen=[0,0]
    def each():
        d.step()
        if M[3]!=seen[0]: seen[0]=M[3]; R.random()<.25 and W.script.insert(0,(W.us/1e6,d.press))
    go(ev,S+SEC,desk=desk,boxes=bx,low=low,each=each)
    tot.update(d.stat)
    if d.viol:
        nv+=len(d.viol)
        for v in d.viol: out("seed",n,"MOVED at %.2f after %s at %.2f, state %d"%v,[l for l in d.log if v[2]-2.5<l[0]<=v[0]])
out(N,"runs",round(rt.time()-T0),"s violations",nv,dict(tot))
