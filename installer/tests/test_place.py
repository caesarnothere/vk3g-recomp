"""The install's rules about folders, saves and leftovers, without a build: python -I -X utf8 installer/tests/test_place.py <made folder> <empty temp folder>"""
import json
import os
import sys

DIST, TMP = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
sys.path.insert(0, os.path.join(DIST, "app", "core"))
import common  # noqa: E402
import find  # noqa: E402
import install as I  # noqa: E402

bad = 0


def ok(name, cond, got=""):
    global bad
    bad += not cond
    print(("ok    " if cond else "FAIL  ") + name + ("" if cond else f"   {got}"))


def refused(f, word):
    try:
        f()
    except common.Problem as p:
        return word in p.text + p.fix
    return False


def put(p, text="x"):
    os.makedirs(os.path.dirname(p), exist_ok=True)
    open(p, "w", encoding="utf-8").write(text)


j = os.path.join
put(j(TMP, "other", "photo.jpg"))
ok("a folder with other files: ours goes into one of its own", I.resolve(j(TMP, "other")) == j(TMP, "other", I.FOLDER))
os.makedirs(j(TMP, "empty"), exist_ok=True)
ok("an empty folder is taken as it is", I.resolve(j(TMP, "empty")) == j(TMP, "empty") and I.resolve(j(TMP, "new")) == j(TMP, "new"))
ok("a name too long: said so", refused(lambda: I.check_place(j(TMP, "x" * 130), 0), "too long"))
ok("not enough space: said so", refused(lambda: I.check_place(j(TMP, "empty"), 1 << 50), "Not enough space"))
ok("a drive that is not there", refused(lambda: I.check_place("Q:\\VK3", 0), "not there"))
ok("a network drive", refused(lambda: I.check_place("\\\\server\\x", 0), "network"))
ok("a folder Windows does not let us write to", refused(lambda: I.check_place(os.environ["SystemRoot"] + "\\System32\\vk3", 0), "does not let"))

d = j(TMP, "inst")
p = I.Place(d)
put(j(d, "game", "decrypted", common.TITLE, "app0", "data.bin"))
put(j(d, "game", "decrypted", common.TITLE, "recomp", "fs", "savedata0", "savedata00.dat"), "my save")   # (a real folder: before the links)
put(j(d, "cache", "x"))
put(j(d, "my notes.txt"), "mine")
p.mark("game", "1.00")
I.relink(p)
ok("saves the game wrote itself go to saves/", open(j(d, "saves", "savedata0", "savedata00.dat")).read() == "my save" and os.path.isjunction(j(p.fs, "savedata0")))
os.rename(d, d + " moved")
p = I.Place(d + " moved")
I.relink(p)
ok("the folder moved: the links point to its new place", open(j(p.fs, "savedata0", "savedata00.dat")).read() == "my save" and os.path.isfile(j(p.fs, "app0", "data.bin")))
with I.alone(p):
    ok("a second installer in the same folder is refused", refused(lambda: I.alone(p).__enter__(), "already working"))
put(j(p.dest, "game", "decrypted", ".add.123", "half"))
I.clear_leftovers(p)
ok("a stopped run's half-made folder goes", not os.path.exists(j(p.dest, "game", "decrypted", ".add.123")))
p.state["version"] = ["9.0.0", "x"]
p.save()
ok("an older program over a newer install is refused", refused(lambda: I.install(p, common.Say("json"), find.Parts([])), "newer version"))
p.state["version"] = ["0.0.1", "x"]
for n in range(5):
    os.makedirs(j(p.dest, "saves-backup", f"2020-01-0{n + 1}-000000"), exist_ok=True)
I.keep_saves(p)
b = sorted(os.listdir(j(p.dest, "saves-backup")))
ok("another version: a copy of the saves first, three kept", len(b) == 3 and os.path.isfile(j(p.dest, "saves-backup", b[-1], "savedata0", "savedata00.dat")), b)
q = I.Place(j(TMP, "inst2"))
I.copy_saves(p.dest, q)
ok("saves copied from another install, the old ones stay", os.path.isfile(j(q.saves, "savedata0", "savedata00.dat")) and os.path.isfile(j(p.saves, "savedata0", "savedata00.dat")))
ok("never over saves that are there", refused(lambda: I.copy_saves(p.dest, q), "of its own"))
exe = j(p.out, "game_host.exe")
import shutil  # noqa: E402
import subprocess  # noqa: E402
shutil.copyfile(j(os.environ["SystemRoot"], "System32", "ping.exe"), exe)
run = subprocess.Popen([exe, "-n", "30", "127.0.0.1"], stdout=subprocess.DEVNULL)
ok("the game is running: uninstall is refused", refused(lambda: I.uninstall(p, common.Say("json")), "running"))
run.kill()
run.wait()
I.uninstall(p, common.Say("json"))
left = sorted(os.listdir(p.dest))
ok("uninstall: saves and the player's own files stay, the rest goes", left == ["my notes.txt", "saves", "saves-backup"] and open(j(p.saves, "savedata0", "savedata00.dat")).read() == "my save", left)
ok("a folder that is not ours is not touched", refused(lambda: I.uninstall(I.Place(j(TMP, "other")), common.Say("json")), "no install"))

import re  # noqa: E402
raw = []   # (glob reads [1] in a folder's name as a pattern: found on a whole install, the program did not link)
for top in ("runtime", "recompiler", "pipeline", "decrypt"):
    for q, _, fs in os.walk(j(DIST, "app", "nativ", top)):
        for f in fs:
            if f.endswith(".py") and f != "steam.py":
                raw += [f"{f}: {x.strip()[:90]}" for x in open(j(q, f), encoding="utf-8") if re.search(r"glob\.i?glob\((?!glob\.escape)", x) and "glob.escape" not in x]
ok("brackets in the folder's name: no search takes them for a pattern", not raw, raw)

put(j(TMP, "app", "files.txt"), "a/new.c\nfiles.txt\n")
put(j(TMP, "app", "a", "new.c"))
put(j(TMP, "app", "a", "old.c"))
I.drop_old_files(j(TMP, "app"))
ok("files only an older version had go", os.listdir(j(TMP, "app", "a")) == ["new.c"])

L = j(TMP, "launcher", "recompdata")   # a launcher's folder for what the game makes: the program stays outside it
put(j(L, "something of the launcher's.txt"))
real, I.home = I.home, lambda: L
q = I.Place(I.resolve(L))
ok("a launcher's data folder is taken as it is, with our program outside it", q.dest == L and q.data and q.own and q.app == common.APP and q.program == common.PROGRAM)
I.finish(q, True)
ok("the mark of a whole install comes and goes", os.path.isfile(q.finished) and (I.finish(q, False), not os.path.exists(q.finished))[1])
put(j(q.w, "app0", "data.bin"))
put(j(q.fs, "app0", "data.bin"), "a second copy")
I.relink(q)
ok("a link copied as a folder becomes a link again", os.path.isjunction(j(q.fs, "app0")) and open(j(q.fs, "app0", "data.bin")).read() == "x")
ok("an empty DLC folder is there and asks for nothing", os.path.isdir(q.box) and not I.in_box(q))
put(j(q.box, "DLCPACK1", "a"))
put(j(q.out, "game_host.exe"))
q.state["ready"] = True
one = I.in_box(q)
ok("a pack put into it is seen", I.box_new(q))
q.state["box"] = one
ok("the same packs are not looked at again", not I.box_new(q))
put(j(q.box, "DLCPACK2", "a"))
ok("one more is", I.box_new(q))
put(j(TMP, "copy", "app", common.TITLE, "x"))
put(j(TMP, "copy", "addcont", common.TITLE, "x"))
ok("only the game was named: its DLC is found beside it", I.beside([j(TMP, "copy", "app", common.TITLE)]) == I.beside([j(TMP, "copy", "app")]) == [j(TMP, "copy", "addcont", common.TITLE)] and not I.beside([j(TMP, "copy")]))
q.mark("game", "1.00")
I.uninstall(q, common.Say("json"))
ok("uninstall in a launcher's folder leaves the program alone", os.path.isfile(j(common.APP, "version.txt")) and not os.path.exists(q.lib))
I.home = real
o = I.Place(j(TMP, "plain"))
os.makedirs(o.dest)
I.finish(o, True)
ok("elsewhere there is no mark", not os.path.exists(o.finished) and not o.data)

codes, seen, keep = [I.RESTART, I.RESTART, 0], [], (I.Place.built, I.run, I.relink, I.Place.nv)
I.Place.built, I.relink, I.Place.nv = (lambda self: True), (lambda place: None), (lambda self: ["nv"])
I.run = lambda argv, say, env, *a: (seen.append((argv[-1], env.get("RECOMP_CAN_RESTART"))), (codes.pop(0), []))[1]
g = I.Place(j(TMP, "again"))
g.state.pop("processor", None)
ok("a game that asks for a restart is started again, one that quits is not", I.play(g, common.Say("json"), ["--windowed"]) == 0 and seen == [("--windowed", "1")] * 3, seen)
I.Place.built, I.run, I.relink, I.Place.nv = keep

import report  # noqa: E402
os.environ["USERNAME"] = "Ιωάννης"
t = report.private("C:\\Users\\Ιωάννης\\Games, c:/users/иван/x, Ιωάννης said".encode()).decode()
ok("the report has no user name", "ван" not in t, t)
os.makedirs(j(TMP, "ro"), exist_ok=True)
r = I.Place(j(TMP, "ro"))
put(r.reports, "a file where the folder should be")
out, _ = report.make(r)
ok("reports/ cannot be written: the report goes to the temporary folder", out and not out.startswith(r.dest), out)
if out:
    os.remove(out)
print("failed: %d" % bad)
sys.exit(bool(bad))
