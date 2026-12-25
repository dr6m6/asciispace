"""Look for empty frames while the built-in scene animates in the studio."""
import subprocess

frames = []
for _ in range(90):
    data = subprocess.check_output(["grim", "-t", "ppm", "-g", "535,365 352x188", "-"])
    pixels = data.split(b"\n", 3)[-1]
    frames.append((hash(pixels), max(pixels)-min(pixels)))
print("preview samples", len(frames), "distinct", len(set(frames)), "low contrast", sum(c < 50 for _,c in frames), "min",min(c for _,c in frames))
assert len(set(frames)) >= 5, "stalled preview"
assert all(c >= 50 for _,c in frames), "preview flashed blank"
