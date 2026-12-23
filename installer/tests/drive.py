"""An installed copy played by script, out of sight: its own saves folder, the player's settings (shaders in the background, scale 4).

    python -I -X utf8 installer/tests/drive.py <installed folder> <shots folder> [frames after the plaza] [savedata0 folder to put in first]
"""
import os
import shutil
import sys

D, OUT = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
N = int(sys.argv[3]) if len(sys.argv) > 3 else 300
sys.path.insert(0, os.environ.get("VK3_CORE") or os.path.join(D, "app", "core"))   # (VK3_CORE: a newer core than the copy has)
import common  # noqa: E402
import install as I  # noqa: E402

p, say = I.Place(D), common.Say()
if len(sys.argv) > 4:
    shutil.copytree(sys.argv[4], os.path.join(p.saves, "savedata0"), dirs_exist_ok=True)
say.log = open(os.path.join(p.logs, "drive.log"), "wb", buffering=0)
I.relink(p)
plaza = 3000
keys = ["1500-1506:8", "2100-2106:8"] + [f"{f}-{f + 6}:2000" for f in range(2400, plaza - 60, 150)] + [f"{plaza + 100}-{plaza + 106}:1000"]
if os.environ.get("VK3_KEYS"):   # a whole input of its own (a file), N is then the last frame
    keys, plaza = [open(os.environ["VK3_KEYS"]).read().strip()], 0
extra = {"RECOMP_HEADLESS": "1", "RECOMP_SPEED": "4", "RECOMP_GPU_ASYNC": "1", "RECOMP_RENDER_SCALE": "4", "RECOMP_INPUT": ",".join(keys),
         "RECOMP_SHOT": "100", "RECOMP_SHOT_LAST": str(plaza + N)}
code, tail = common.run([*p.nv(), "run", common.TITLE], say, p.env(**extra), p.lib)
os.makedirs(OUT, exist_ok=True)
for f in os.listdir(p.out):
    if f.startswith("shot_"):
        shutil.move(os.path.join(p.out, f), os.path.join(OUT, f))
print("exit", code, len(os.listdir(OUT)), "shots")
