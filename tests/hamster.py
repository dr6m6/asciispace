"""Exercise a real right hold and left strokes on a private Sway background."""
import math
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

sys.dont_write_bytecode = True

root = Path.cwd()
seconds = float(os.environ.get("SECONDS_PER_CASE", "5"))
renderer = Path(os.environ.get("RENDERER", root / "plugin/asciispace")).resolve()


def check_position(x, y, name):
    ppm = subprocess.check_output(["grim", "-t", "ppm", "-"])
    data = ppm.split(b"\n", 3)[-1]
    assert len(data) == 1920 * 1080 * 3
    points = [divmod(i, 1920) for i in range(0, 1920 * 1080, 13) if data[3*i] > 80]
    assert points
    cy, cx = (sum(axis) / len(points) for axis in zip(*points))
    assert math.hypot(x-cx, y-cy) < 32, (name, cx, cy)
    assert all(abs(a-x) < 175 and abs(b-y) < 175 for b, a in points), name


def test(home):
    # Import only after connecting the disposable compositor.
    from pointer import event
    def move(x,y):
        event(1,x,y,1920,1080)

    scene = home / "scene"
    scene.write_text("35 2 100 0 0 0 100 30 07080C 4 FFF2D6 FFAE52 FFFFFF 100 0 1 100 1 16752007")
    proc = subprocess.Popen([renderer, home], stdout=subprocess.PIPE, text=True)

    def sample():
        (home / "sample").write_text("1")
        count = int(proc.stdout.readline().split()[1])
        cpu = int(Path(f"/proc/{proc.pid}/schedstat").read_text().split()[0])
        return time.monotonic(), count, cpu

    def measure(name, move=None):
        start, frames, before = sample()
        while (t := time.monotonic() - start) < seconds:
            if move:
                move(t)
            time.sleep(.025 if move else seconds)
        end, count, after = sample()
        print(f"{name:15} {(count-frames)/(end-start):5.1f} fps   {(after-before)*1e-7/(end-start):5.2f}% of one core", flush=True)

    try:
        assert proc.stdout.readline().strip() == "ready"
        measure("run")
        move(1550, 780)
        event(2,273,1)
        time.sleep(3.9)
        check_position(1550, 780, "first target")
        measure("follow", lambda t: move(round(960+510*math.cos(t)), round(500+180*math.sin(t))))
        move(390, 320)
        time.sleep(3.8)
        check_position(390, 320, "second target in same hold")
        measure("held still")
        check_position(390, 320, "stay")
        event(2,273,0)
        event(2,272,1)
        measure("stroke", lambda t: move(round(390+46*math.sin(9*t)), 320))
        check_position(390, 320, "pet")
        event(2,272,0)
        time.sleep(2.2)
        scene.write_text("35 2 27 2 1 44 80 87 07080C 4 FFF1D7 807C9E FFAACA 128 0 1 200 1 15835800")
        time.sleep(.5)
        measure("small + petals")
        # A complete circle under one hold exercises the turn-specific frame cap.
        scene.write_text("35 2 100 0 0 0 100 60 07080C 4 FFF2D6 FFAE52 FFFFFF 100 0 1 100 1 16752007 1")
        time.sleep(.5)
        move(1190,540)
        event(2,273,1)
        time.sleep(3)
        def circle(t):
            angle = 2 * math.pi * t / seconds
            move(round(960 + 230*math.cos(angle)), round(540 + 230*math.sin(angle)))
        measure("full turn", circle)
        event(2,273,0)
        scene.write_text("35 2 100 0 0 0 100 30 07080C 4 FFF2D6 FFAE52 FFFFFF 100 0 0 100 1 16752007")
        time.sleep(.5)
        measure("paused")
        scene.write_text("off")
        assert proc.wait(timeout=3) == 0
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait()


with tempfile.TemporaryDirectory(dir=root / "build") as directory:
    home = Path(directory)
    runtime = home / "run"
    runtime.mkdir(mode=0o700)
    for var in ["WAYLAND_DISPLAY", "DISPLAY", "SWAYSOCK", "NIRI_SOCKET", "DBUS_SESSION_BUS_ADDRESS"]:
        os.environ.pop(var, None)
    os.environ.update(HOME=directory, XDG_RUNTIME_DIR=str(runtime), WLR_BACKENDS="headless",
                      WLR_RENDERER="pixman", WLR_LIBINPUT_NO_DEVICES="1", ASCIISPACE_STATS="1")
    cfg = home / "sway.conf"
    cfg.write_text("xwayland disable\noutput HEADLESS-1 mode --custom 1920x1080@144Hz\n")
    with subprocess.Popen(["sway", "-c", cfg]) as wm:
        try:
            time.sleep(.8)
            os.environ["WAYLAND_DISPLAY"] = next(p.name for p in runtime.glob("wayland-*") if p.is_socket())
            os.environ["SWAYSOCK"] = str(next(runtime.glob("sway-ipc*.sock")))
            test(home)
        finally:
            wm.terminate()
