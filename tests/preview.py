"""Check color and continuity on the studio's centered, snow-free scene."""
import json
from pathlib import Path
import subprocess
import sys

scene = json.loads(Path(sys.argv[1]).read_text())["scene"]
expected = bytes.fromhex(scene["bg"][1:])
frames = []
for _ in range(90):
    data = subprocess.check_output(["grim", "-t", "ppm", "-g", "535,365 352x188", "-"])
    pixels = data.split(b"\n", 3)[-1]
    assert len(pixels) == 352 * 188 * 3
    for corner in (pixels[:3], pixels[-3:]):
        assert all(abs(a-b) <= 1 for a,b in zip(corner, expected)), (
            f"preview background #{corner.hex()} instead of #{expected.hex()}"
        )
    frames.append((hash(pixels), max(pixels)-min(pixels)))
print("preview samples", len(frames), "distinct", len(set(frames)), "low contrast", sum(c < 50 for _,c in frames), "min",min(c for _,c in frames))
assert len(set(frames)) >= 5, "stalled preview"
assert all(c >= 50 for _,c in frames), "preview flashed blank"
