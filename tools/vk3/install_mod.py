"""Our translation (+ the official layer) -> the game's own mod folder repatch/english (Data, pc, textures, ja).
    python -I tools/vk3/install_mod.py
"""
import os, shutil, subprocess, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import tr_table as X

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))


def step(*args):
    r = subprocess.run([sys.executable, "-I", *args], cwd=ROOT, capture_output=True, text=True, encoding="utf8",
                       env=dict(os.environ, PYTHONIOENCODING="utf8"))
    print("\n".join((r.stdout + r.stderr).splitlines()[-3:]))
    if r.returncode:
        sys.exit("failed: " + args[0])


if __name__ == "__main__":
    for p in (X.APP0, X.PATCH0):
        if not os.path.isdir(p):
            sys.exit("no folder " + p)
    step(os.path.join(HERE, "official.py"), "build")
    step(os.path.join(HERE, "translation.py"), "apply", X.APP0, X.PATCH0, "work/official", "work/mod-official")
    for d in ("Data", "pc", "textures", "ja"):
        shutil.copytree(os.path.join(ROOT, "work/mod-official", d),
                        os.path.join(os.path.dirname(X.APP0), "repatch", "english", d), dirs_exist_ok=True)
    print("installed")
