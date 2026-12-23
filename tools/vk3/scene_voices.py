"""Were the voices of the scenes played by tools\\vk3-scenes.ps1 heard? From work/stage3/scene-logs/*.txt.
    python -I tools/vk3/scene_voices.py [<scene> ...]
One line a scene: cues shown (first pages of the messages), story voices asked for / found / heard, own voices asked for.
Heard: the sound engine started a stream within 60 frames of the voice and it gave sound.
"""
import glob, os, re, sys

D = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "work", "stage3", "scene-logs")


def one(path):
    cue = own_cue = asked = on = heard = own = 0
    files, want, wrong, silent, wait, play, frame = 0, None, [], [], None, {}, 0
    for s in open(path, encoding="utf-8", errors="replace"):
        m = re.search(r"frame (\d+)", s)
        frame = int(m[1]) if m else frame
        t = re.findall(r"<(STORY_\w+|VOICE_\w+)>", s) if not s.startswith("vk3 voice") else []
        if t and t[0].startswith("STORY"):   # V0001 is the file ..._V000
            b, n = t[0].rsplit("_V", 1); cue += 1; want = "%s_V%03d" % (b, int(n) - 1)
        elif t: own_cue += 1
        elif re.search(r"STORY_\w+\.gtd", s):
            f = re.search(r"(STORY_\w+)\.gtd", s)[1]; files += 1
            if want and f != want: wrong.append("cue wants %s, played %s" % (want, f))
            want = None
        elif "story asked" in s:
            if wait: silent.append(wait)
            asked += 1; wait = s.strip(); play = {}
        elif "own asked" in s: own += 1
        elif "story on" in s: on += 1
        elif wait and (m := re.match(r"vo: (v\d+) play ", s)): play[m[1]] = 1
        elif wait and (m := re.match(r"vo: (v\d+) def 6 first audible", s)) and m[1] in play:
            heard += 1; wait = None
    if wait: silent.append(wait)
    return cue, own_cue, asked, on, heard, own, silent, wrong


tot = [0] * 6
for p in sorted(glob.glob(os.path.join(D, "*.txt"))):
    n = os.path.basename(p)[:-4]
    if len(sys.argv) > 1 and n not in sys.argv[1:]: continue
    r = one(p); tot = [a + b for a, b in zip(tot, r)]
    if any(r[:6]): print(f"{n}: story cues {r[0]}, asked {r[2]}, found {r[3]}, heard {r[4]}; own cues {r[1]}, asked {r[5]}")
    for s in r[6]: print("   SILENT", s)
    for s in r[7]: print("   WRONG", s)
print("all: story cues %d, own cues %d, story asked %d, found %d, heard %d, own asked %d" % tuple(tot))
