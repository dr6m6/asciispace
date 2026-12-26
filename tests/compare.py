"""Compare complete wallpaper paths inside the disposable headless session."""
import os
from pathlib import Path
import subprocess
import sys
import time

backend, shell, directory = sys.argv[1:]
home = Path.home()
matches = []
for pid in subprocess.check_output(["pgrep", "-x", "asciispace(-rend)?"], text=True).split():
    try:
        args = Path(f"/proc/{pid}/cmdline").read_bytes().split(b"\0")
    except FileNotFoundError:
        continue
    if os.fsencode(directory) in args:
        matches.append((pid, args))
assert len(matches) == 1, matches
worker, args = matches[0]
assert (b"--layer" in args) == (backend == "native"), args

def cpu(pid):
    fields = Path(f"/proc/{pid}/stat").read_text().split()
    return (int(fields[13]) + int(fields[14])) / os.sysconf("SC_CLK_TCK")

def capture(name):
    path = home / (name + ".png")
    subprocess.run(["grim", "-g", "540,120 840x840", path], check=True)
    data = path.read_bytes()
    assert len(data) > 50000, "missing or blank wallpaper"
    return data

frames = set()
for i in range(5):
    frames.add(capture(f"frame-{i}"))
    time.sleep(.19)
assert len(frames) == 5, "frames repeated"
start = time.monotonic()
a, b = cpu(shell), cpu(worker)
time.sleep(5)
duration = time.monotonic() - start
shell_load = (cpu(shell) - a) * 100 / duration
worker_load = (cpu(worker) - b) * 100 / duration
print(f"{backend} 1080p luna 24 fps target, cpu core %: shell {shell_load:.1f}, "
      f"renderer {worker_load:.1f}, total {shell_load+worker_load:.1f}")
assert capture("last") not in frames, "motion stalled"
