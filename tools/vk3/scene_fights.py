"""How the fights of the scenes played by tools\\vk3-scenes.ps1 (RECOMP_VK3_WIN) ended. From work/stage3/<result>.tsv and scene-logs.
    python -I tools/vk3/scene_fights.py battles [-v]
won: every enemy fell by the party's blows; forced: the last ones were set to 0 HP; went on: another scene, a message or a map came
after the first fight (a later one is mostly the next map's own enemies); no fight: the scene never got to it in its time.
"""
import collections, os, re, sys

D = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "work", "stage3")
c = collections.Counter()
for line in open(os.path.join(D, sys.argv[1] + ".tsv"), encoding="utf-8"):
    name, verdict, last = line.split("\t")[:3]
    n = fights = ends = 0; step = 0; after = []
    for s in open(os.path.join(D, "scene-logs", name + ".txt"), encoding="utf-8", errors="replace"):
        if "a fight, party" in s: fights += 1
        elif "no enemy left" in s: ends += 1; step = max(step, int(re.search(r"step (\d)", s)[1])) if ends == 1 else step
        elif ends and (s.startswith("open app0:Data/Script/") or s.startswith("vk3 msg") or s.startswith("<")): after.append(s.strip()[:70])
    how = verdict if verdict != "ok" else "no fight" if not fights else "not over" if not ends else ("won" if step < 2 else "forced") + (", went on" if after else ", nothing after")
    c[how] += 1
    if "-v" in sys.argv or how not in ("won, went on", "forced, went on"): print(f"{name}: {how} (fights {fights}, ended {ends}, last frame {last}) {after[:1]}")
print(dict(c))
