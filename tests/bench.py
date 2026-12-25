"""Measure the standalone renderer in a disposable, headless Wayland session."""
from pathlib import Path
import os, json, subprocess, tempfile, time

root = Path.cwd()
seconds = float(os.environ.get("SECONDS_PER_CASE","6"))
hz = int(os.environ.get("TEST_HZ","144"))
renderer=Path(os.environ.get("RENDERER",root/"plugin/asciispace")).resolve()
scenes = [("static",0,0,0,120),("snow",0,0,44,60),("motion",1,1,0,60)]
scenes.extend(("frost",1,1,44,fps) for fps in [15,30,60,90,120])
scenes.append(("blizzard",1,1,160,120))

def measure(home, name,motion,shimmer,snow,fps,settings=None,rate=1):
    scene=home/"scene"
    if rate>1:
        settings+=f" {rate} {time.monotonic():.9f} {int(time.time())}"
    scene.write_text(settings or f"0 5 94 0 {shimmer} {snow} 80 {fps} 020308 3 F4F7FF 7181A0 F4F7FF 100 0 {motion} 80")
    with subprocess.Popen([renderer, home],stdout=subprocess.PIPE,text=True) as proc:
        try:
            assert proc.stdout.readline().strip()=="ready"
            def sample():
                (home/"sample").write_text("1")
                count=int(proc.stdout.readline().split()[1])
                cpu=int(Path(f"/proc/{proc.pid}/schedstat").read_text().split()[0])
                return time.monotonic(),count,cpu
            time.sleep(.8)
            start,initial,before=sample()
            time.sleep(seconds)
            finish,final,after=sample()
            rss=int(next(s.split()[1] for s in Path(f"/proc/{proc.pid}/status").read_text().splitlines() if s.startswith("VmRSS:")))
            scene.write_text("off")
            proc.wait(timeout=3)
            dt=finish-start
            count=final-initial
            assert proc.returncode==0
        finally:
            if proc.poll() is None: proc.kill()
    cpu=(after-before)/1e9*100/dt
    print(f"{name:14} {fps:3d} {count/dt:6.1f} {cpu:6.2f} {rss/1024:5.2f}",flush=True)

if os.environ.get("JUPITER"):
    scenes=[]
    baseline=os.environ["JUPITER"]=="baseline"
    cases=[
        ("ultra-51",51,4,120,0,0), ("classic-100",100,2,24,0,0),
        ("ultra-100",100,4,120,0,0), ("snow-51",51,4,60,44,0),
        ("shimmer-51",51,4,24,0,1)]
    if not baseline:
        cases.append(("no-stars-51",51,4,120,0,0))
    for name,size,detail,cap,snow,shimmer in cases:
        line=f"25 5 {size} 0 {shimmer} {snow} 80 {cap} 000000 {detail} FFFFFF 777777 F4F7FF 121 0 1 65"
        if baseline:
            line+=f" {int(time.time())} 0 0 0"
        else:
            stars=0 if name=="no-stars-51" else 220
            line+=f" 1 1 {stars} FFFFFF FFFFFF"
        scenes.append((name,0,shimmer,snow,cap,line))

    if os.environ["JUPITER"]=="stars":
        scenes=[]
        for name,flags,amount in [("still",1,276),("twinkle",3,276),("drift",5,276),
                                  ("both",7,276),("dense",7,600)]:
            settings=f"25 5 38 0 0 0 80 120 000000 4 FFFFFF 777777 FFFFFF 84 0 1 89 {flags} 1 {amount} FFFFFF FFFFFF"
            scenes.append((name,0,0,0,120,settings))
    if os.environ["JUPITER"]=="speed":
        settings=scenes[0][-1]
        scenes=[(f"orbit-{rate}x",0,0,0,120,settings,rate) for rate in (1,60,300,1200,3600)]

if os.environ.get("COSMOS"):
    scenes=[]
    names=["whirlpool","nursery","comet","binary","helix","sombrero","pulsar","sun"]
    cases=[(shape,name,24,1) for shape,name in enumerate(names,26)]
    if os.environ["COSMOS"]=="budget":
        cases=[(26,"whirlpool-12",12,1),(26,"stars-only",24,0)]
    for shape,name,cap,motion in cases:
        settings=f"{shape} 5 100 0 0 0 80 {cap} 030711 4 C0EFFF 4169CF FFFFFF 100 0 {motion} 100 7 1 220 FFDB9C C0EFFF"
        scenes.append((name,motion,0,0,cap,settings))

with tempfile.TemporaryDirectory(dir=root/"build") as tmp:
    home=Path(tmp)
    for var in ["WAYLAND_DISPLAY","DISPLAY","SWAYSOCK","NIRI_SOCKET","DBUS_SESSION_BUS_ADDRESS"]:
        os.environ.pop(var,None)
    os.environ.update(HOME=tmp,XDG_RUNTIME_DIR=tmp,WLR_BACKENDS="headless",WLR_RENDERER="pixman",
                      WLR_LIBINPUT_NO_DEVICES="1",ASCIISPACE_STATS="1")
    cfg=home/"sway.conf"
    cfg.write_text(f"xwayland disable\noutput HEADLESS-1 mode --custom 1920x1080@{hz}Hz\n")
    with subprocess.Popen(["sway","-c",cfg]) as wm:
        try:
            time.sleep(.8)
            os.environ["WAYLAND_DISPLAY"]=next(p.name for p in home.glob("wayland-*") if p.is_socket())
            os.environ["SWAYSOCK"]=str(next(home.glob("sway-ipc*.sock")))
            mode=json.loads(subprocess.check_output(["swaymsg","-t","get_outputs","-r"]))[0]["current_mode"]
            print(mode,seconds,"seconds per case",flush=True)
            assert mode["width"]==1920 and mode["height"]==1080
            print("scene          cap   fps   cpu%   MiB")
            for case in scenes: measure(home,*case)
        finally:
            wm.terminate()
