"""Valhalla Knights 3 GOLD for PC: the installer without a window. The window calls the same commands with --json.

  vk3setup scan <folder|file>...                 what is in them
  vk3setup install --from <folder|file> [--from ...] [--to <folder>]     find everything, build the game, put the English in
      --game / --update / --firmware <path>      this copy, whatever else was found
      --dlc <path> (again for more)              only these packs; --no-dlc: none; without either, every pack found
      --licence <path>                           a work.bin, .rif or a text file with a zRIF line
      Started again after a stop, it goes on where it was; the same command without --from is enough then.
  vk3setup add-dlc <folder|file>... [--to <folder>]      more DLC for a game that is installed, without building it again
  vk3setup prepare --from <game> [--update ...] [--firmware ...] [--licence ...] [--to <folder>]     for RecompLauncher: install, said in its
      words (`progress 0.4 Text`, `wrong-input <id> <why>`); run again, it does only what is missing, and needs no --from once the game is in
  vk3setup status | repair | uninstall | report | play [--windowed|--fullscreen]     [--to <folder>]
  vk3setup copy-saves <folder of another install> [--to <folder>]

  --to: the game's folder; without it, the folder this program is in (or its recompdata, when a launcher put the game there). Something inside an archive: "D:\\my.zip|folder/inside".
  @file: more arguments from a text file, one a line.
  --json: one JSON object a line. --progress: `progress 0.4 Text` lines (RecompLauncher).
  Exit code: 0 done, 1 something the player can put right (it says what), 2 wrong command, 3 an error of ours.
"""
import os
import sys
import traceback

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import common  # noqa: E402
from common import Problem, Say  # noqa: E402
import find  # noqa: E402
import install as I  # noqa: E402

TAKES = {"--from", "--game", "--update", "--firmware", "--dlc", "--licence", "--to"}
FLAGS = {"--no-dlc", "--json", "--progress", "--no-check", "--windowed", "--fullscreen", "--keep-program"}


def args_of(argv):
    a = {k: [] for k in TAKES} | {"flags": set(), "rest": []}
    argv = [y for x in argv for y in (open(x[1:], encoding="utf-8").read().splitlines() if x.startswith("@") and os.path.isfile(x[1:]) else [x])]
    it = iter(argv)
    for x in it:
        k, eq, v = x.partition("=")
        if k in TAKES:
            v = v if eq else next(it, None)
            if not v:
                raise SystemExit(usage(f"{k} needs a path"))
            a[k].append(v)
        elif x in FLAGS:
            a["flags"].add(x)
        elif x.startswith("--"):
            raise SystemExit(usage(f"unknown option {x}"))
        else:
            a["rest"].append(x)
    return a


def usage(why=""):
    print((why + "\n\n" if why else "") + __doc__)
    return 2


def look(paths, place, say):
    tmp = os.path.join(place.cache if os.path.isfile(place.file) or place.own else os.path.join(os.environ.get("TEMP", "."), "vk3setup"), "scan")
    f = find.scan(paths, tmp, (lambda d: say.event("looking", folder=d)), skip=[place.lib, common.APP, place.app])
    say.note(f"looked in {' ; '.join(paths)}: {f.files} files")
    for n in f.notes[:200]:
        say.note("  " + n)
    for i in f.items:
        say.note(f"  {i.kind} {i.title} {i.version} {i.form} {i.cid} licence={i.licence or '-'} {i.where()}" + (f"  !! {i.problem}" if i.problem else ""))
    for w in f.wrong:
        raise Problem(f"Not found: {w}", "Check the path.", "folder")
    return f


def kept(place):
    d = os.path.join(place.lib, "licenses")
    return [f[:-4] for f in os.listdir(d)] if os.path.isdir(d) else []


def gather(a, place, say):
    """the parts by --from, then the ones named one by one put over them"""
    items = look(a["--from"] + a["--licence"], place, say).items if a["--from"] or a["--licence"] else []
    for opt, kind in (("--game", "game"), ("--update", "update"), ("--firmware", "firmware")):
        if a[opt]:
            own = look(a[opt], place, say).items
            got = [i for i in own if i.kind == kind]
            if not got:
                raise Problem(f"There is no {kind} in {a[opt][-1]}.", {"firmware": f"Choose PSVUPDAT.PUP, version {find.FIRMWARE_VERSION}.", "update": f"Choose the folder patch\\PCSG00307 or the .pkg file of update {find.UPDATE_VERSION}."}.get(kind, ""), kind)
            items = [i for i in items if i.kind != kind] + got + [i for i in own if i.kind == "licence"]
    if a["--dlc"]:
        own = look(a["--dlc"], place, say).items
        items = [i for i in items if i.kind != "dlc"] + [i for i in own if i.kind in ("dlc", "licence", "archive")]
    if "--no-dlc" in a["flags"]:
        items = [i for i in items if i.kind != "dlc"]
    return items, find.Parts(items, kept(place))


def show(items, parts, say):
    if say.mode == "json":
        say.event("found", items=[i.public() for i in items if i.kind != "licence"],
                  dlc=[i.public() | {"english": I.dlc_name(i)} for i in parts.dlc.values()], licences=sorted(parts.licences))
        return
    games = parts.games or parts.merged
    row = lambda name, got, miss: say.out(f"{name + ':':<13}{'; '.join(f'{i.version}  {i.where()}' for i in got) or miss}")
    row("Game", games, "not found")
    if games and not all(i.licence for i in games):
        say.out("Licence:     not found")
    row("Update 1.05", parts.updates, "in the game already" if parts.merged and not parts.games else "not found")
    row("Firmware", parts.firmware, f"not found. PSVUPDAT.PUP: {I.FIRMWARE_URL}")
    d = parts.dlc.values()
    say.out(f"DLC:         {len(d)} found" + (f", {sum(not i.licence for i in d)} without a licence" if any(not i.licence for i in d) else ""))
    for i in d:
        say.out(f"              {I.dlc_name(i)}" + ("" if i.licence else "  (no licence)"))
    for i in parts.others:
        say.out(f"Not used:    {i.problem}  {i.where()}")


def main(argv):
    if not argv or argv[0] in ("help", "--help", "-h", "/?"):
        return usage()
    cmd, a = argv[0], args_of(argv[1:])
    say = Say("json" if "--json" in a["flags"] else "launcher" if "--progress" in a["flags"] or cmd == "prepare" else "text")
    dest = a["--to"][-1] if a["--to"] else common.home()
    place = None
    try:
        place = I.Place(I.resolve(dest))
        if cmd == "scan":
            if not a["rest"]:
                return usage("scan: a folder or a file")
            f = look(a["rest"], place, say)
            show(f.items, find.Parts(f.items, kept(place)), say)
            I.remove(os.path.join(os.environ.get("TEMP", "."), "vk3setup"))
        elif cmd == "install":
            if place.built() and place.state.get("version") == common.version() and not (a["--from"] or a["--dlc"]):
                say.progress(1, "Already built")
                return 0
            named = [k for k in TAKES - {"--to"} if a[k]]
            if not named and not place.built():   # going on after a stop: what was chosen then (what is gone from its place is left out)
                for k, v in place.state.get("chosen", {}).items():
                    if k == "--no-dlc":
                        a["flags"].add(k)
                    elif k in TAKES:
                        a[k] = [x for x in v if os.path.exists(common.lp(x.partition("|")[0]))]
            elif named:
                place.state["chosen"] = {k: [os.path.abspath(x) if "|" not in x else os.path.abspath(x.partition("|")[0]) + "|" + x.partition("|")[2] for x in a[k]]
                                         for k in named} | ({"--no-dlc": True} if "--no-dlc" in a["flags"] else {})
            items, parts = gather(a, place, say)
            if say.mode != "launcher" and items:
                show(items, parts, say)
            bad = I.install(place, say, parts, check="--no-check" not in a["flags"])
            I.remove(os.path.join(os.environ.get("TEMP", "."), "vk3setup"))
            say.event("done", folder=place.dest, dlc=len(place.addons()), left_out=bad)
            if say.mode == "text":
                say.out(f"Ready: {place.dest}")
        elif cmd == "prepare":
            if place.state["done"].get("game"):   # (what the game was made from may be gone since)
                a.update({k: [x for x in a[k] if os.path.exists(common.lp(x.partition("|")[0]))] for k in TAKES - {"--to"}})
            picked = {k: a[k] for k in sorted(TAKES - {"--to"}) if a[k]}
            if place.built() and place.state.get("version") == common.version() and picked in ({}, place.state.get("picked")):
                I.finish(place, True)
                say.progress(1, "Already built")
                return 0
            say.progress(0, "Looking at your files")
            a["--from"] = a["--from"] + I.beside(a["--from"])
            I.install(place, say, gather(a, place, say)[1])
            place.state["picked"] = picked
            place.save()
        elif cmd == "add-dlc":
            if not a["rest"]:
                return usage("add-dlc: a folder or files")
            box = I.in_box(place) if place.data and [os.path.normcase(os.path.abspath(x)) for x in a["rest"]] == [os.path.normcase(place.box)] else ""
            try:
                f = look(a["rest"], place, say)
                new, bad = I.add_dlc(place, say, find.Parts(f.items, kept(place)))
            except Problem as p:
                if box and p.part == "dlc":   # (nothing of use in the folder: said once, not at every start)
                    place.state["box"] = box
                    place.save()
                raise
            if box:
                place.state["box"] = box
                place.save()
            say.event("done", added=new, dlc=len(place.addons()), left_out=bad)
            if say.mode == "text":
                say.out(f"DLC added: {len(new)}. In the game now: {len(place.addons())}.")
        elif cmd == "status":
            s = {"folder": place.dest, "installed": place.built(), "started": bool(place.state["done"]), "version": place.state.get("version"),
                 "this_version": common.version(), "dlc": place.addons(), "needs": I.space_needed(place), "free": common.free_space(place.dest),
                 "saves": os.path.isdir(os.path.join(place.saves, "savedata0")) and bool(os.listdir(os.path.join(place.saves, "savedata0")))}
            say.event("status", **s)
            if say.mode != "json":
                for k, v in s.items():
                    say.out(f"{k}: {len(v) if k == 'dlc' else v}")
        elif cmd == "repair":
            I.repair(place, say)
            say.event("done", folder=place.dest)
        elif cmd == "uninstall":
            I.uninstall(place, say, "--keep-program" not in a["flags"])
            say.event("done", folder=place.dest)
            if say.mode == "text":
                say.out("The game is removed. Your saves are kept: " + place.saves)
        elif cmd == "copy-saves":
            if len(a["rest"]) != 1:
                return usage("copy-saves: one folder")
            I.copy_saves(a["rest"][0], place)
            say.event("done")
        elif cmd == "report":
            import report
            out, text = report.make(place)
            say.event("report", file=out, text=text)
            if say.mode != "json":
                say.out(out or text)
        elif cmd == "play":
            return I.play(place, say, [f for f in ("--windowed", "--fullscreen") if f in a["flags"]])
        else:
            return usage(f"unknown command {cmd}")
        return 0
    except Problem as p:
        say.problem(p)
        I.keep_problem(place, say, p)
        return 1
    except KeyboardInterrupt:
        return 1
    except Exception as e:
        say.note(traceback.format_exc())
        full = isinstance(e, OSError) and (e.errno == 28 or getattr(e, "winerror", 0) == 112)
        I.keep_problem(place, say, Problem(repr(e)))
        say.problem(Problem(*I.REASONS[0][1:]) if full else Problem("The installer stopped on an error of its own: " + repr(e)[:300], "Create a report and send it to us."))
        if say.mode != "json" and not (place and say.log):
            traceback.print_exc()
        return 1 if full else 3


if __name__ == "__main__":
    for s in (sys.stdout, sys.stderr):
        s.reconfigure(encoding="utf-8", errors="backslashreplace", line_buffering=True)
    JOB = common.die_together()
    sys.exit(main(sys.argv[1:]))
