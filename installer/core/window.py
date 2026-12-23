"""What the window shows and does. The window's program (window/host.cpp) starts this and passes lines between it and the page:
in, one JSON object a line, {"do": ...}; out, {"event": "state", ...}, all of what the page draws, or "@verb<tab>..." for the
window's program itself. Long work is vk3setup.py's own commands run with --json, so stopping is ending that program.

Nothing here builds or changes the game: everything a player can do in the window can be done with vk3setup.cmd too.
"""
import contextlib
import ctypes
import json
import os
import re
import subprocess
import sys
import tempfile
import threading
import time
import traceback

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import common  # noqa: E402
from common import EXE, HERE, LAUNCHER, NOWIN, REPO, Problem, Say  # noqa: E402
import find  # noqa: E402
import install as I  # noqa: E402
import vk3setup as V  # noqa: E402

MEMORY = os.path.join(common.home(), "cache", "window.json")   # {"dest": the last install folder, "stopped": the player pressed Stop}
STEPS = ["Decrypting the game and update", "Building the program for your PC", "English translation", "DLC", "Checking"]
KNOWN_DLC = 38   # the packs that are translated and known to work, 35 of them common; dlc_names.json also names the ones the game lists but few people have
PARTS = ("game", "update", "firmware")
SITE = f"https://github.com/{REPO}" if REPO else ""


class Cancelled(Exception):
    pass


class Quiet(Say):
    """what the core says while it is called from here: only the log, and the folders it looks in"""

    def __init__(self, looking):
        super().__init__("json")
        self.looking = looking

    def out(self, s):
        pass

    def event(self, name, **kw):
        if name == "looking":
            self.looking(kw["folder"])


def shown(it):
    """where a copy is, for the player: one from an archive inside an archive has only a place of ours"""
    m = re.search(r"\\scan\\[0-9a-f]{12}\\(?:x\\)?(.+)", it.where())
    return "Inside another archive: " + m[1] if m else it.where()


def gb(n):
    return f"{n / I.GB:.1f}" if n < 10 * I.GB else f"{n / I.GB:.0f}"


def newest(api="https://api.github.com"):
    """the last release: {"version", "url"}, or {} when there is none. Asks GitHub for a public page, sends nothing about the player"""
    import urllib.error
    import urllib.request
    q = urllib.request.Request(f"{api}/repos/{REPO}/releases/latest", headers={"User-Agent": "installer", "Accept": "application/vnd.github+json"})
    try:
        with urllib.request.urlopen(q, timeout=15) as r:
            d = json.load(r)
    except urllib.error.HTTPError as e:
        if e.code == 404:
            return {}
        raise
    return {"version": d["tag_name"].lstrip("v"), "url": f"{SITE}/releases/tag/{d['tag_name']}"}


def num(v):
    return [int(x) for x in re.findall(r"\d+", v)[:3]]


class Window:
    def __init__(self):
        self.lock = threading.RLock()
        self.out_lock = threading.Lock()
        self.sent = 0.0
        self.child, self.stopping, self.cancel = None, False, False
        try:
            self.memory = json.load(open(MEMORY, encoding="utf-8"))
        except (OSError, ValueError):
            self.memory = {}
        self.screen, self.busy = "list", False
        self.clear()
        self.run = {"title": "", "at": 0, "step": 0, "steps": [], "tip": False}
        self.fail = {}
        self.report = None
        self.up = {}          # the result of Check
        self.msg = ""         # one line on the screen "already installed"
        self.after_uninstall = False
        self.say = Quiet(self.looking)
        old = "" if LAUNCHER else self.memory.get("dest", "")
        if old and not os.path.isfile(os.path.join(old, "install.json")):   # (removed or moved since)
            old = ""
        here = I.Place(common.home())
        self.place = I.Place(old) if old and not here.state["done"] else here

    def clear(self):
        self.folders, self.items, self.choice, self.off, self.scan_at, self.looked = [], [], {}, set(), "", False

    # ---- out

    def send(self, line):
        with self.out_lock:
            try:
                sys.stdout.write(line + "\n")
                sys.stdout.flush()
            except (OSError, ValueError):
                pass

    def host(self, verb, *args):
        self.send("\t".join(["@" + verb, *(re.sub(r"[\t\r\n]+", " ", a) for a in args)]))

    def push(self, often=False):
        """the whole state to the page; often: called many times a second, some are left out"""
        with self.lock:
            now = time.monotonic()
            if often and now - self.sent < 0.12:
                return
            self.sent = now
            self.send(json.dumps(self.state(), ensure_ascii=False))

    def looking(self, d):
        if self.cancel:
            raise Cancelled
        self.scan_at = d
        self.push(often=True)

    # ---- what there is

    def parts(self):
        items = [i for i in self.items if i.kind not in self.choice or i.problem or i.ref() == self.choice[i.kind]]
        return find.Parts(items, V.kept(self.place))

    def rows(self, p):
        done = self.place.state["done"]
        merged = done.get("game") == find.UPDATE_VERSION
        other = lambda k: next((i for i in p.others if i.kind == k and i.title in find.EDITIONS), None) or next((i for i in p.others if i.kind == k), None)
        out = {}
        for k in PARTS:
            got = {"game": p.games or p.merged, "update": p.updates, "firmware": p.firmware}[k]
            all_ = [i for i in self.items if i.kind == k and not i.problem]
            copies = [{"ref": i.ref(), "where": shown(i)} for i in all_]
            if done.get(k) or (k == "update" and merged):
                r = {"st": "kept"}
            elif k == "update" and p.merged and not p.games:
                r = {"st": "ok", "text": "In the game already"}
            elif not got:
                o = other(k) or (k == "game" and next((i for i in p.others if i.kind in ("dump", "archive")), None))
                r = {"st": "bad", "text": f"{o.problem} {o.where()}"} if o else {"st": "no"}
            elif k == "game" and len(got) > 1:
                r = {"st": "ask"}
            else:
                r = {"st": "ok", "text": (f"{got[0].title} · {got[0].version} · " if k == "game" else "") + shown(got[0]), "ref": got[0].ref()}
            out[k] = r | {"copies": copies}
        g = out["game"]
        game = next((i for i in (p.games or p.merged) if g["st"] == "ok"), None)
        if game and not game.licence:   # (the row is there only when the licence was not beside the game)
            out["licence"] = {"st": "bad", "text": "Not found. It is the work.bin or .rif file, or a text file with the zRIF line, made together with the copy."
                              + p.why(game.cid)}
        elif game and any(i.kind == "licence" and i.cid == game.cid and not i.problem for i in self.items) and not game.data:
            lic = next(i for i in self.items if i.kind == "licence" and i.cid == game.cid and not i.problem)
            out["licence"] = {"st": "ok", "text": lic.where()}
        return out

    def chosen(self, p, rows):
        """-> (the names of what is still missing, the install command's arguments, the parts taken)"""
        names = {"game": "Game", "update": "Update 1.05", "licence": "Licence", "firmware": "PS Vita firmware 3.74"}
        miss = [names[k] for k in ("game", "licence", "update", "firmware") if k in rows and rows[k]["st"] in ("no", "bad")]
        args, take = [], []
        for k, got in (("game", p.games or p.merged), ("update", p.updates), ("firmware", p.firmware)):
            if rows[k]["st"] == "ok" and got and "ref" in rows[k]:
                args += ["--" + k, got[0].ref()]
                take.append(got[0])
        packs = [i for c, i in p.dlc.items() if i.licence and c not in self.off]
        for i in packs:
            args += ["--dlc", i.ref()]
        if not packs:
            args.append("--no-dlc")
        need = {i.cid for i in take + packs}
        for i in self.items:
            if i.kind == "licence" and not i.problem and i.cid in need:
                args += ["--licence", i.ref()]
        for i in p.us[:1]:   # (its letters are used for the pictures with words)
            args += ["--from", i.ref()]
        return miss, args, take

    def where(self, take):
        """the install folder's row: what it needs, or why it will not do"""
        need = I.space_needed(self.place, take)
        r = {"path": self.place.dest, "need": gb(need), "free": gb(common.free_space(self.place.dest)), "bad": "", "hidden": LAUNCHER}
        try:
            I.check_place(self.place.dest, need, make=False)
        except Problem as p:
            r["bad"] = f"{p.text} {p.fix}"
        return r

    def state(self):
        s = {"event": "state", "screen": self.screen, "version": common.version()[0], "site": SITE, "launcher": LAUNCHER, "busy": self.busy, "report": self.report,
             "news": f"{SITE}/releases/tag/v{common.version()[0]}" if SITE else ""}
        if self.screen in ("list", "scan"):
            p = self.parts()
            rows = self.rows(p)
            miss, _, take = self.chosen(p, rows)
            packs = [{"cid": c, "name": I.dlc_name(i), "on": bool(i.licence) and c not in self.off, "lic": bool(i.licence)} for c, i in sorted(p.dlc.items())]
            bad = next((f"{i.problem} {i.where()}" for i in p.others if i.kind == "dlc"), "") if not packs else ""
            s |= {"rows": rows, "miss": miss, "folders": self.folders, "scan": self.scan_at, "dlc": packs, "dlcBad": bad, "dest": self.where(take), "looked": self.looked, "msg": self.msg,
                  "dlcIn": len(self.place.addons())}
        elif self.screen == "run":
            s |= {"run": self.run}
        elif self.screen == "fail":
            s |= {"fail": self.fail}
        elif self.screen == "have":
            v = (self.place.state.get("version") or ["?"])
            newer = I.newer_there(self.place)
            s |= {"dest": {"path": self.place.dest}, "have": len(self.place.addons()), "known": KNOWN_DLC, "msg": self.msg, "up": self.up, "newer": newer,
                  "update": "" if newer or v == common.version() else common.version()[0], "installed": v[0], "saves": self.saves()}
        elif self.screen in ("done", "gone"):
            s |= {"dest": {"path": self.place.dest}, "shortcut": bool(self.place.state.get("shortcut")), "msg": self.msg, "saves": self.saves(), "savesAt": self.place.saves}
        return s

    def saves(self):
        d = os.path.join(self.place.saves, "savedata0")
        return os.path.isdir(d) and any(fs for _, _, fs in os.walk(d))

    # ---- in

    def remember(self, **kw):
        self.memory.update(kw)
        with contextlib.suppress(OSError):
            os.makedirs(os.path.dirname(MEMORY), exist_ok=True)
            with open(MEMORY, "w", encoding="utf-8") as f:
                json.dump(self.memory, f, ensure_ascii=False)

    def home(self):
        """the screen this folder calls for"""
        st = self.place.state
        self.msg, self.report = "", None
        if self.place.built():
            self.screen = "have"
            s = st.get("shortcut") or {}
            exe = os.path.join(self.place.program, EXE)
            if s and s.get("target") != exe and os.path.isfile(s.get("file", "")):   # (the folder was moved: the shortcut follows)
                self.host("shortcut", exe, self.place.icon)
        elif (st.get("chosen") or st["done"].get("game")) and not self.memory.get("stopped") and not st.get("problem"):   # the window was closed in the middle: on from there
            self.install(again=True)
            return
        else:
            self.screen = "list"
            paths = [x for v in st.get("chosen", {}).values() if isinstance(v, list) for x in v]
            paths = [x for x in dict.fromkeys(paths) if os.path.exists(common.lp(x.partition("|")[0]))]
            if paths:
                self.scan(paths)
                return
        self.push()

    def thread(self, f, *a):
        def go():
            try:
                f(*a)
            except Exception:
                self.crashed()
        threading.Thread(target=go, daemon=True).start()

    def crashed(self):
        t = traceback.format_exc()
        self.say.note(t)
        self.busy = False
        self.show_fail("The installer stopped on an error of its own", t.strip().splitlines()[-1][:300], "Create a report and send it to us.", again="", back=True)

    def scan(self, paths, kind=None, folders=None):
        """looks in the paths; kind: the player chose them for this part, so they take the place of what was found for it"""
        if self.busy:
            return
        self.busy, self.cancel, self.scan_at, self.screen, self.msg = True, False, paths[0], "scan", ""

        def go():
            try:
                got = V.look(paths, self.place, self.say).items
            except Cancelled:
                got = None
            except Problem as p:
                got, self.msg = None, p.text
            with self.lock:
                self.busy, self.screen = False, "list"
                if got is not None:
                    self.looked = True
                    self.take(got, kind)
                    for f in folders or []:
                        if f not in self.folders:
                            self.folders.append(f)
                self.push()
        self.thread(go)
        self.push()

    def take(self, got, kind):
        new = [i for i in got if i.kind == kind] if kind else []
        if kind in PARTS:
            if not new:
                # (one of the kinds that are named for what they are: a Vitamin copy, an archive that would not open)
                bad = next((i for i in got if i.problem), None)
                self.msg = f"{bad.problem} {bad.where()}" if bad else {"game": "There is no copy of the game there.", "update": "Update 1.05 is not there.", "firmware": "This is not a PS Vita firmware file."}[kind]
                return
            self.items = [i for i in self.items if i.kind != kind]
            self.choice.pop(kind, None)
        elif kind == "licence" and not new and not any(i.data for i in got):
            self.msg = "There is no licence there."
            return
        elif kind == "licence":   # (only the licences: a copy they lie in was not asked for)
            got = [i for i in got if i.kind == "licence"] + [find.Item("licence", "file", cid=i.cid, path=i.path, inner=i.inner, data=i.data) for i in got if i.kind != "licence" and i.data]
        elif kind == "dlc" and not new:
            bad = next((i for i in got if i.problem), None)
            self.msg = f"{bad.problem} {bad.where()}" if bad else "No DLC was found there."
        have = {(i.kind, i.ref().lower()) for i in self.items}
        self.items += [i for i in got if (i.kind, i.ref().lower()) not in have]

    def look_for_dlc(self, paths):
        """on the screen of an installed game: straight in"""
        self.work("Adding DLC", ["add-dlc", *paths], lambda e: self.added(e))

    def added(self, e):
        self.home()
        n, bad = len(e.get("added", [])), e.get("left_out", [])
        self.msg = (f"{n} added." if n else "Nothing new was added.") + (" Left out: " + "; ".join(bad) + "." if bad else "")
        self.push()

    def install(self, again=False):
        args = []
        if not again:
            p = self.parts()
            rows = self.rows(p)
            miss, args, take = self.chosen(p, rows)
            if miss or rows["game"]["st"] == "ask" or self.where(take)["bad"]:
                return self.push()
        self.remember(dest=self.place.dest, stopped=False)
        steps = STEPS if again or "--no-dlc" not in args else [s for s in STEPS if s != "DLC"]
        self.work("Building the game", ["install", *args], self.installed, steps=steps, tip=True)

    def installed(self, e):
        left = e.get("left_out", [])
        self.clear()
        self.screen, self.msg, self.report = "done", ("DLC left out: " + "; ".join(left) + "." if left else ""), None
        if not LAUNCHER and not self.place.state.get("shortcut"):
            self.host("shortcut", os.path.join(self.place.program, EXE), self.place.icon)
        self.push()

    def work(self, title, args, then, steps=(), tip=False):
        """one of vk3setup's commands, its progress on the screen"""
        if self.busy:
            return
        self.busy, self.stopping = True, False
        self.screen, self.report, self.msg = "run", None, ""
        self.run = {"title": title, "at": self.run["at"] if self.fail.get("again") == "Continue" and tip else 0, "step": 0, "steps": list(steps), "tip": tip}
        self.fail = {}

        def go():
            end, problem = {}, None
            code = 3
            for e in self.command(args):
                k = e.get("event")
                if k == "progress":
                    self.run["at"] = e["at"]
                    if e["text"] in steps:
                        self.run["step"] = steps.index(e["text"])
                    self.push(often=True)
                elif k == "done":
                    end = e
                elif k == "problem":
                    problem = e
                elif k == "exit":
                    code = e["code"]
            with self.lock:
                self.busy = False
                self.place = I.Place(self.place.dest)
                if self.stopping:
                    self.remember(stopped=True)
                    self.home()
                elif code == 0:
                    then(end)
                else:
                    p = problem or {"text": "The installer's program ended without a word.", "fix": "Choose Continue to try again. If it stops here again, create a report."}
                    if args[0] == "add-dlc":   # (the game is as it was: said on its own screen)
                        self.home()
                        self.msg = f"{p['text']} {p['fix']}".strip()
                        self.push()
                        return
                    self.retry = (title, args, then, steps, tip)
                    self.show_fail({"install": "The game could not be built", "repair": "The game could not be built", "uninstall": "The game could not be removed"}.get(args[0], "This could not be finished"),
                                   p["text"], p["fix"], again="Continue", back=bool(p.get("part")) or args[0] != "install")
        self.thread(go)
        self.push()

    def command(self, args):
        """vk3setup.py <args> --json: its events, then {"event": "exit"}"""
        f = None
        if len(args) > 3:   # (35 packs by name are more than a command line should hold)
            fd, f = tempfile.mkstemp(".txt", "vk3-")
            with open(fd, "w", encoding="utf-8", newline="\n") as o:
                o.write("\n".join(args[1:]))
            args = [args[0], "@" + f]
        p = subprocess.Popen([sys.executable, "-I", "-X", "utf8", "-B", os.path.join(HERE, "vk3setup.py"), *args, "--json", "--to", self.place.dest],
                             stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, creationflags=NOWIN)
        self.child = p
        if self.stopping:
            p.kill()
        for raw in p.stdout:
            try:
                e = json.loads(raw.decode("utf-8", "replace"))
            except ValueError:
                continue
            if isinstance(e, dict):
                yield e
        code = p.wait()
        self.child = None
        if f:
            with contextlib.suppress(OSError):
                os.remove(f)
        yield {"event": "exit", "code": code}

    def show_fail(self, title, text, fix, again="Continue", back=False):
        with self.lock:
            self.screen, self.report = "fail", None
            self.fail = {"title": title, "text": text, "fix": fix, "again": again, "back": back, "at": self.run["at"]}
            self.push()

    def play(self, flags=(), hidden=False):
        """the window goes when the game's own is there, and comes back only when something went wrong"""
        if self.busy:
            return
        self.busy = True
        self.push()

        def shown():
            while self.busy:
                if game_window(self.place):
                    self.host("hide")
                    return
                time.sleep(0.15)

        def go():
            if not hidden:
                threading.Thread(target=shown, daemon=True).start()
            problem, code = None, 3
            for e in self.command(["play", *flags]):
                if e.get("event") == "problem":
                    problem = e
                elif e.get("event") == "exit":
                    code = e["code"]
            self.busy = False
            if problem is None and code in (0, 130):
                self.host("quit")
                return
            p = problem or {"text": "The game did not start.", "fix": "Start it again. If it happens again, create a report."}
            self.run["at"] = 0
            self.host("problem", p["text"], p["fix"])
            self.show_fail("The game stopped", p["text"], p["fix"], again="Play", back=True)
            self.host("unhide")
        self.thread(go)

    def check_updates(self):
        if LAUNCHER:
            return
        self.up = {"st": "asking"}
        self.push()

        def go():
            try:
                r = newest()
                new = r and num(r["version"]) > num(common.version()[0])
                self.up = {"st": "new", **r} if new else {"st": "latest"}
            except Exception as e:
                self.say.note(f"update check: {e!r}")
                self.up = {"st": "no-answer"}
            self.push()
        self.thread(go)

    def do(self, m):
        k = m.get("do")
        if k == "state":
            self.push()
        elif k == "shortcut-made":
            if m["file"]:
                self.place.state["shortcut"] = {"file": m["file"], "target": m["target"]}
                self.place.save()
            else:
                self.msg = "Windows did not let us put a shortcut on the desktop."
            self.push()
        elif k == "stop":
            self.stopping = self.cancel = True
            c = self.child
            if c:
                with contextlib.suppress(OSError):
                    c.kill()   # (what it started ends with it)
        elif self.busy:
            return
        elif k in ("folder", "part", "use", "pack", "dest", "install") and self.screen != "list":
            return
        elif k == "folder":
            self.scan(m["paths"], folders=m["paths"])
        elif k == "drop":
            if self.screen == "have":
                self.look_for_dlc(m["paths"])
            elif self.screen == "list":
                self.scan(m["paths"], folders=m["paths"])
        elif k == "part":
            self.scan(m["paths"], kind=m["part"])
        elif k == "use":
            self.choice[m["part"]] = m["ref"]
            self.push()
        elif k == "pack":
            (self.off.discard if m["on"] else self.off.add)(m["cid"])
            self.push()
        elif k == "dest":
            self.place = I.Place(I.resolve(m["paths"][0]))
            self.msg = ""
            if self.place.state["done"] or self.place.state.get("chosen"):
                self.remember(dest=self.place.dest, stopped=True)
                self.up = {}
                if self.place.built():
                    self.home()
            self.push()
        elif k == "install":
            self.install()
        elif k == "update":
            self.remember(dest=self.place.dest, stopped=False)
            self.work("Building the game", ["install"], self.updated, steps=[s for s in STEPS if s != "DLC"], tip=True)
        elif k == "continue":
            if self.fail.get("again") == "Play":
                self.play()
            elif getattr(self, "retry", None):
                self.remember(stopped=False)
                title, args, then, steps, tip = self.retry
                self.work(title, ["install"] if args[0] in ("install", "repair") else args, then, steps, tip)
            else:   # (the window was opened on an install that had stopped on a problem)
                self.install(again=True)
        elif k == "home":
            self.remember(stopped=True)
            self.home()
        elif k == "add-dlc":
            self.look_for_dlc(m["paths"])
        elif k == "repair":
            self.remember(dest=self.place.dest, stopped=False)
            self.work("Building the game", ["repair"], self.updated, steps=[s for s in STEPS if s != "DLC"], tip=True)
        elif k == "uninstall":
            self.work("Removing the game", ["uninstall", "--keep-program"], self.removed)
        elif k == "copy-saves":
            try:
                I.copy_saves(m["paths"][0], self.place)
                self.msg = "Saves copied. The old ones stay where they were."
            except (Problem, OSError) as e:
                self.msg = str(e)
            self.push()
        elif k == "shortcut":
            if m["on"]:
                self.host("shortcut", os.path.join(self.place.program, EXE), self.place.icon)
            else:
                I.drop_shortcut(self.place)
            self.push()
        elif k == "play":
            self.play()
        elif k == "check":
            self.check_updates()
        elif k == "report":
            import report
            out, text = report.make(self.place, self.items)
            self.report = {"file": out or "", "short": os.path.relpath(out, self.place.dest) if out and os.path.normcase(out).startswith(os.path.normcase(self.place.dest)) else out or "", "text": text}
            self.push()

    def updated(self, e):
        self.home()
        self.msg = "Ready. Your saves are as they were."
        self.push()

    def removed(self, e):
        self.after_uninstall = self.place.own and not self.place.data
        self.memory = {}
        with contextlib.suppress(OSError):
            os.remove(MEMORY)
        self.screen = "gone"
        self.push()


def game_window(place):
    """is there a window of the game's program yet"""
    u, k = ctypes.windll.user32, ctypes.windll.kernel32
    k.OpenProcess.restype = ctypes.c_void_p
    k.QueryFullProcessImageNameW.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.c_wchar_p, ctypes.c_void_p]
    k.CloseHandle.argtypes = [ctypes.c_void_p]
    want, seen = os.path.normcase(os.path.join(place.out, "game_host.exe")), []

    @ctypes.WINFUNCTYPE(ctypes.c_int, ctypes.c_void_p, ctypes.c_void_p)
    def each(w, _):
        if u.IsWindowVisible(ctypes.c_void_p(w)):
            pid, n, b = ctypes.c_uint32(), ctypes.c_uint32(2000), ctypes.create_unicode_buffer(2000)
            u.GetWindowThreadProcessId(ctypes.c_void_p(w), ctypes.byref(pid))
            h = k.OpenProcess(0x1000, 0, pid.value)
            if h:
                if k.QueryFullProcessImageNameW(h, 0, b, ctypes.byref(n)) and os.path.normcase(common.nolp(b.value)) == want:
                    seen.append(w)
                k.CloseHandle(h)
        return not seen
    u.EnumWindows(each, None)
    return bool(seen)


def main(argv):
    w = Window()
    if argv[:1] == ["--play"]:
        flags = argv[1:]
        if LAUNCHER and os.environ.get("RECOMPLAUNCHER_MODE") == "bigpicture" and "--windowed" not in flags:
            flags = ["--fullscreen", *(f for f in flags if f != "--fullscreen")]
        if I.box_new(w.place):   # packs the player put into the launcher's DLC folder: first in, then on to the game
            w.host("unhide")
            w.work("Adding DLC", ["add-dlc", w.place.box], lambda e: w.added(e) if e.get("left_out") else w.play(flags))
        else:
            w.play(flags, hidden=True)
    else:
        st = w.place.state
        if st.get("problem") and st["done"] and not w.place.built() and not w.memory.get("stopped"):
            text = re.sub(r"^.*?%: ", "", st["problem"])
            w.show_fail("The game could not be built", text, "", again="Continue", back=True)
        else:
            w.home()
    for line in sys.stdin.buffer:
        try:
            m = json.loads(line.decode("utf-8"))
        except ValueError:
            continue
        with w.lock:
            try:
                w.do(m)
            except Exception:
                w.crashed()
    # the window is closed
    c = w.child
    if c:
        with contextlib.suppress(OSError):
            c.kill()
            c.wait(10)
    if w.after_uninstall:
        I.remove_program(w.place)


if __name__ == "__main__":
    for s in (sys.stdout, sys.stderr):
        s.reconfigure(encoding="utf-8", errors="backslashreplace")
    JOB = common.die_together()
    main(sys.argv[1:])
    sys.stdout.flush()
    os._exit(0)
