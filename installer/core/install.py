"""The install itself, step by step, each step's end written down: stopped at any moment, it goes on from the last one.

In the player's folder:
    app/ vk3setup.cmd    the program (copied here when it was started from another folder)
    game/                the game, decrypted and built (Nativ's library)
    saves/               saves and trophies: nothing here ever deletes them
    settings/ cache/ logs/ reports/     install.json: what is done
"""
import concurrent.futures
import contextlib
import ctypes
import json
import msvcrt
import os
import re
import shutil
import sys
import threading
import time

import find
from common import APP, DATA, EXE, NAME, PROGRAM, ROOT_FILES, TITLE, Problem, child_env, cores, free_memory, free_space, home, lp, nolp, run, version
from find import FIRMWARE_VERSION

FIRMWARE_URL = "https://www.playstation.com/en-us/support/hardware/psvita/system-software/"
FOLDER = NAME
MAX_PATH_HERE = 120      # the longest folder name an install takes: the compiler inside does not know Windows' long paths
GB = 1 << 30
EARLY_LOG = os.path.join(os.environ.get("TEMP", ".") if home() == PROGRAM else home(), "vk3setup-last.log")
# what the parts take on the disk, measured (docs: installer/README.md)
SIZE_APP, SIZE_GAME, SIZE_WORK = int(0.55 * GB), int(2.3 * GB), int(1.0 * GB)
# the steps as the window names them, and the share of the time each takes (measured)
STEPS = [("copy", "Getting ready", 0.03), ("firmware", "Decrypting the firmware", 0.035), ("game", "Decrypting the game and update", 0.115), ("update", "Decrypting the game and update", 0.02),
         ("analyze", "Building the program for your PC", 0.14), ("recompile", "Building the program for your PC", 0.145),
         ("build", "Building the program for your PC", 0.29), ("english", "English translation", 0.165), ("dlc", "DLC", 0.045), ("check", "Checking", 0.015)]
BUILD_LINES = 132        # files the compiler goes through


class Place:
    def __init__(self, dest):
        self.dest = os.path.abspath(dest)
        j = lambda *a: os.path.join(self.dest, *a)
        self.app, self.nativ, self.lib, self.saves = j("app"), j("app", "nativ"), j("game"), j("saves")
        self.settings, self.cache, self.logs, self.reports = j("settings"), j("cache"), j("logs"), j("reports")
        self.file = j("install.json")
        self.icon = j("game", "icon.ico")
        self.w = os.path.join(self.lib, "decrypted", TITLE)
        self.out = os.path.join(self.w, "recomp")
        self.fs = os.path.join(self.out, "fs")
        # own: played with the program we are running from. data: a launcher's folder for what the game makes, inside the program's own
        self.data = os.path.normcase(self.dest) in (os.path.normcase(DATA), os.path.normcase(home())) and os.path.normcase(self.dest) != os.path.normcase(PROGRAM)
        self.own = self.data or os.path.normcase(self.dest) == os.path.normcase(PROGRAM)
        self.program = PROGRAM if self.own else self.dest
        if self.data:
            self.app, self.nativ = APP, os.path.join(APP, "nativ")
        self.box = j("dlc")   # (data: the player puts packs here, the launcher has a button that opens it; they go in at the next start)
        self.finished = j("installed.txt")   # (data: there only while the whole install is; recomplauncher.json names it)
        try:
            self.state = json.load(open(self.file, encoding="utf-8"))
        except (OSError, ValueError):
            self.state = {}
        self.state.setdefault("done", {})
        self.lock = threading.RLock()   # (two steps may end at once)

    def save(self):
        t = self.file + ".new"
        with self.lock:
            with open(t, "w", encoding="utf-8", newline="\n") as f:
                json.dump(self.state, f, ensure_ascii=False, indent=1)
            os.replace(t, self.file)

    def done(self, step, sig):
        return self.state["done"].get(step) == sig

    def mark(self, step, sig):
        with self.lock:
            self.state["done"][step] = sig
            self.save()

    def unmark(self, *steps):
        with self.lock:
            for s in steps:
                self.state["done"].pop(s, None)
            self.save()

    def python(self, *script):
        """a script of ours or Nativ's: -I keeps other Pythons' settings out, and with them PYTHONUTF8, so UTF-8 is asked for here"""
        p = os.path.join(self.app, "python", "python.exe")
        return [p if os.path.isfile(p) else sys.executable, "-I", "-X", f"cpu_count={cores()}", "-X", "utf8", "-X", "pycache_prefix=" + os.path.join(self.cache, "pycache"), os.path.join(*script)]

    def nv(self):
        return self.python(self.nativ, "pipeline", "vitarecomp.py")

    def env(self, **more):
        tmp = os.path.join(self.cache, "tmp")
        os.makedirs(tmp, exist_ok=True)
        return child_env(ATIV_DUMP=self.lib, ATIV_CACHE=self.cache, ATIV_PREFS=self.settings, TMP=tmp, TEMP=tmp,
                         PYTHON_CPU_COUNT=str(cores()),
                         PYTHONPYCACHEPREFIX=os.path.join(self.cache, "pycache"),
                         RECOMP_SETTINGS_SHARED=os.path.join(self.settings, "settings.ini"), **more)

    def built(self):
        return bool(self.state.get("ready")) and os.path.isfile(os.path.join(self.out, "game_host.exe"))

    def addons(self):
        d = os.path.join(self.w, "addcont")
        return sorted(n for n in os.listdir(d) if os.path.isfile(os.path.join(d, n, "game.json"))) if os.path.isdir(d) else []


def resolve(dest):
    """the folder an install goes to: the one named -- or one of ours inside it, when it holds other files"""
    d = os.path.abspath(dest)
    if Place(d).data:
        return d
    ours = lambda p: os.path.isfile(os.path.join(p, "install.json")) or os.path.isfile(os.path.join(p, "app", "core", "install.py"))
    if os.path.isdir(d) and os.listdir(d) and not ours(d):
        d = os.path.join(d, FOLDER)
    return d


def check_place(d, need, make=True):
    """make: the folder is made; without it nothing is left behind (the window looks before the player has decided)"""
    if len(d) > MAX_PATH_HERE:
        raise Problem("The name of the install folder is too long.", f"Choose a folder with a shorter path, {MAX_PATH_HERE} letters at most (now {len(d)}).", "folder")
    if d.startswith("\\\\"):
        raise Problem("The game cannot be installed on a network drive.", "Choose a folder on a drive of this PC.", "folder")
    if any(c in d for c in '"\n;%'):
        raise Problem("The name of the install folder has a character the compiler cannot take: \" ; or %.", "Choose another folder.", "folder")
    drive = os.path.splitdrive(d)[0] + "\\"
    fs = ctypes.create_unicode_buffer(64)
    if not ctypes.windll.kernel32.GetVolumeInformationW(drive, None, 0, None, None, None, fs, 64):
        raise Problem(f"Drive {drive} is not there.", "Choose another folder.", "folder")
    if fs.value.upper() not in ("NTFS", "REFS"):
        raise Problem(f"Drive {drive} uses {fs.value}. The game needs a drive with NTFS, Windows' own format.", "Choose a folder on another drive.", "folder")
    free = free_space(d)   # (before the folder is made: a refusal leaves nothing behind)
    if free < need:
        raise Problem(f"Not enough space on drive {drive}: {need / GB:.1f} GB is needed, {free / GB:.1f} GB is free.", "Free some space or choose a folder on another drive.", "folder")
    try:
        at = d
        if make:
            os.makedirs(d, exist_ok=True)
        while not os.path.isdir(at):
            at = os.path.dirname(at)
        t = os.path.join(at, ".write-test")
        with open(t, "w") as f:
            f.write("x")
        os.remove(t)
    except OSError:
        raise Problem("Windows does not let the installer write in this folder.", "Choose another folder, for example one next to your other games.", "folder")


def processor():
    import winreg
    with contextlib.suppress(OSError):
        with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r"HARDWARE\DESCRIPTION\System\CentralProcessor\0") as k:
            return str(winreg.QueryValueEx(k, "ProcessorNameString")[0]).strip()
    return ""


def video_cards():
    """how many video cards Vulkan sees here; -1: no Vulkan at all"""
    try:
        vk = ctypes.WinDLL("vulkan-1.dll")
    except OSError:
        return -1
    info = (ctypes.c_uint64 * 8)(1)   # VkInstanceCreateInfo: its type, the rest nothing
    inst, n = ctypes.c_void_p(), ctypes.c_uint32()
    if vk.vkCreateInstance(info, None, ctypes.byref(inst)):
        return -1
    vk.vkEnumeratePhysicalDevices(inst, ctypes.byref(n), None)
    vk.vkDestroyInstance(inst, None)
    return n.value


def room(most):
    """how many programs at once this PC takes: one per two processor threads and per 2 GB of free memory; 1: one after another"""
    return max(1, min(most, cores() // 2, free_memory() // (2 * GB)))


def finish(place, yes):
    """data: the mark of a whole install goes before anything is changed and comes when all of it is there"""
    if yes and place.data:
        with open(place.finished, "w", encoding="ascii", newline="\n") as f:
            f.write(" ".join(version()) + "\n")
        os.makedirs(place.box, exist_ok=True)
    elif not yes:
        remove(place.finished)


def in_box(place):
    """what lies in the folder for DLC, as one short word; "": nothing"""
    import hashlib
    rows = []
    for q, _, fs in os.walk(lp(place.box)) if place.data else ():
        for f in fs:
            with contextlib.suppress(OSError):
                s = os.stat(os.path.join(q, f))
                rows.append((os.path.relpath(os.path.join(q, f), lp(place.box)), s.st_size, int(s.st_mtime)))
    return hashlib.sha1(repr(sorted(rows)).encode("utf-8", "replace")).hexdigest()[:16] if rows else ""


def box_new(place):
    """packs were put into the folder for DLC since the last look"""
    now = in_box(place) if place.built() else ""
    return bool(now) and now != place.state.get("box")


def beside(paths):
    """the update and DLC of a copy of which only the game was named: <copy>/app or <copy>/app/PCSG00307 -> <copy>/patch, <copy>/addcont"""
    more = []
    for x in paths:
        p = os.path.abspath(x.partition("|")[0])
        if os.path.basename(p).upper() == TITLE:
            p = os.path.dirname(p)
        if os.path.basename(p).lower() == "app" and os.path.isdir(lp(p)):
            more += [d for d in (os.path.join(os.path.dirname(p), n, TITLE) for n in ("patch", "addcont")) if os.path.isdir(lp(d))]
    return more


def check_pc():
    """said before anything is built, not after"""
    if sys.getwindowsversion().build < 18362:
        raise Problem("This version of Windows is too old.", "The game needs Windows 10 version 1903 or newer, 64-bit.")
    if video_cards() < 1:
        raise Problem("No video card with Vulkan was found.", "Install the newest driver from the site of the card's maker (NVIDIA, AMD or Intel), then try again.")


def newer_there(place):
    """a version number of the install higher than this program's"""
    num = lambda v: [int(x) for x in re.findall(r"\d+", v)[:3]]
    old = (place.state.get("version") or ["0"])[0]
    return old if num(old) > num(version()[0]) else ""


def keep_saves(place):
    """a copy of the saves before another version of the program touches the game; the last three are kept"""
    src = os.path.join(place.saves, "savedata0")
    if not place.state.get("version") or place.state["version"] == version() or not (os.path.isdir(src) and os.listdir(src)):
        return
    top = os.path.join(place.dest, "saves-backup")
    shutil.copytree(src, os.path.join(top, time.strftime("%Y-%m-%d-%H%M%S"), "savedata0"))
    for old in sorted(os.listdir(top))[:-3]:
        if re.fullmatch(r"\d{4}-\d\d-\d\d-\d{6}", old):
            remove(os.path.join(top, old))


@contextlib.contextmanager
def alone(place):
    """one install at a time in a folder"""
    os.makedirs(place.cache, exist_ok=True)
    f = open(os.path.join(place.cache, "lock"), "a+")
    try:
        f.seek(0)
        msvcrt.locking(f.fileno(), msvcrt.LK_NBLCK, 1)
    except OSError:
        f.close()
        raise Problem("The installer is already working in this folder.", "Wait until it is done, or close the other window.")
    awake = ctypes.windll.kernel32.SetThreadExecutionState
    awake(0x80000001)   # (ES_CONTINUOUS | ES_SYSTEM_REQUIRED: a laptop does not fall asleep in the middle)
    try:
        yield
    finally:
        awake(0x80000000)
        f.close()


def running(place):
    """the game is being played now: Windows lets nobody write to a program that runs"""
    exe = os.path.join(place.out, "game_host.exe")
    if os.path.isfile(exe):
        try:
            open(exe, "r+b").close()
        except OSError:
            return True
    return False


def not_running(place):
    if running(place):
        raise Problem("The game is running.", "Close it, then try again.")


def remove(p):
    from winfs import remove_tree, remove_file
    if os.path.isjunction(p):
        os.rmdir(p)
    elif os.path.isdir(p):
        remove_tree(p)
    elif os.path.lexists(p):
        remove_file(p)


def link(target, at):
    import _winapi
    if os.path.isjunction(at):
        if os.path.normcase(nolp(os.readlink(at)).rstrip("\\")) == os.path.normcase(target):
            return
        os.rmdir(at)
    os.makedirs(target, exist_ok=True)
    _winapi.CreateJunction(target, at)


def whole(at):
    """a link that a program copying the folder turned into a second copy of the files: the copy goes, the link comes back"""
    if os.path.isdir(at) and not os.path.isjunction(at):
        remove(at)


def relink(place):
    """the folders the game sees, by their full names: made again when the player has moved the whole folder"""
    os.makedirs(place.fs, exist_ok=True)
    for n in ("savedata0", "trophy"):
        at, target = os.path.join(place.fs, n), os.path.join(place.saves, n)
        if os.path.isdir(at) and not os.path.isjunction(at):   # (saves the game made before the link was there)
            os.makedirs(place.saves, exist_ok=True)
            if not os.path.isdir(target) or not os.listdir(target):
                if os.path.isdir(target):
                    os.rmdir(target)
                os.rename(at, target)
            else:
                os.rename(at, target + time.strftime("-%Y%m%d-%H%M%S"))
        link(target, at)
    for n in ("app0_patched", "app0"):
        if os.path.isdir(os.path.join(place.w, n)):
            whole(os.path.join(place.fs, "app0"))
            link(os.path.join(place.w, n), os.path.join(place.fs, "app0"))
            break


COPY = "Choose another copy, or copy it from the Vita again."
HELD = r"WinError 32|WinError 5\b|Permission denied|being used by another"
REASONS = [   # what a step's last lines say -> what the player is told
    (r"no space (left )?on|not enough space|WinError 112|Errno 28|IO failure", "The disk is full.", "Free some space, then choose Continue: the finished steps are kept."),
    (r"out of memory|bad_alloc|MemoryError|WinError 1455|paging file|Cannot allocate", "There was not enough memory to build the game.", "Close other programs, then choose Continue."),
    (r"WinError 225|WinError 226|virus|potentially unwanted", "The antivirus stopped a file of the installer.", "Allow the game's folder in the antivirus, then choose Continue."),
    (r"Smart App Control|WinError 4551|WinError 1260", "Windows blocked a program made on this PC (Smart App Control or a company rule).", "Choose Repair to build it again. If it is blocked again, Smart App Control has to be off for this game."),
    (HELD, "Another program holds a file of the game.", "Close the game and programs that look into its folder, then choose Continue."),
    (r"ICV mismatch|tampered", "This copy of the game or update is damaged.", COPY, "game"),   # before the licence: this message names both
    (r"wrong klicensee|needs a klicensee|needs its own licence", "The licence does not belong to this copy.", "Choose the work.bin or .rif file that was made together with it.", "licence"),
    (r"PfsError|PkgError|SfoError|hash mismatch|signature|corrupt|files\.db|unicv", "This copy of the game or update is damaged.", COPY, "game"),
    (r"does not match a version", "The game's program in this copy was changed or is another version.", COPY, "game"),
    (r"PupError|not a Vita firmware|SCEUF", "The firmware file is damaged.", "Download PSVUPDAT.PUP from Sony's site again.", "firmware"),
]


class Work:
    def __init__(self, place, say):
        self.p, self.say, self.base = place, say, {}
        self.side = None      # the English translation made while the code is taken apart: [thread, its error, its share done]
        at = 0.0
        for k, text, share in STEPS:
            self.base[k] = (at, share, text)
            at += share

    def tick(self, step, share):
        at, all_, text = self.base[step]
        share = min(max(share, 0), 1)
        e = self.base["english"][1]
        if step == "english" and self.side and self.side[2] < 1:   # (shown with the step in front)
            self.side[2] = min(share, 0.99)
            return
        self.say.progress(at + all_ * share + (e * self.side[2] if self.side and at < self.base["english"][0] else 0), text)

    def fail(self, step, code, tail):
        t = "\n".join(tail)
        for rx, text, fix, *part in REASONS:
            if re.search(rx, t, re.I) and (not part or step in ("firmware", "game", "update", "dlc", "analyze")):   # (a compiler's "signature" is no damaged copy)
                f = re.search(r"PfsError: (.+?): sector \d+: ICV", t)
                if f:
                    text = f"This copy is damaged: {f[1]}."
                raise Problem(text, fix, *part)
        last = next((x for x in reversed(tail) if x.strip()), "")
        raise Problem(f"This step did not finish: {self.base[step][2]}.", f"Choose Continue to try again. If it stops here again, create a report. ({last[:200]})")

    def nativ(self, step, *args, on_line=None, ok=(0,), **env):
        for pause in (3, 10, 0):   # (an antivirus looks into files just written and holds their folder for a moment: the step again)
            code, tail = run([*self.p.nv(), *args], self.say, self.p.env(**env), self.p.lib, on_line)
            if code in ok or not pause or not re.search(HELD, "\n".join(tail), re.I):
                break
            self.say.note(f"a file is held by another program: again in {pause} s")
            time.sleep(pause)
        if code not in ok:
            self.fail(step, code, tail)
        return tail

    def take(self, it, name):
        """a copy as a path Nativ reads: in an archive, unpacked first"""
        if it.inner is None:
            return it.path if len(it.path) < 200 else lp(it.path)
        d = os.path.join(self.p.cache, "unpack", name)
        remove(d)
        if free_space(self.p.cache) < it.size + GB:
            raise Problem(f"Not enough space to unpack {os.path.basename(it.path)}: {(it.size + GB) / GB:.1f} GB is needed.", "Free some space, then choose Continue.", "folder")
        try:
            find.unpack(it.path, it.inner, d)
        except find.ArchiveError as e:
            raise Problem(f"{os.path.basename(it.path)}: {e}.", "Choose another copy.", it.kind)
        if it.form != "folder":
            return next(os.path.join(q, fs[0]) for q, _, fs in os.walk(d) if fs)
        # (the names above the game's own folder may have been written differently: the folder is found by what it holds)
        for q, ds, _ in os.walk(lp(d)):
            if any(x.lower() == "sce_sys" for x in ds):
                short = os.path.join(self.p.cache, "unpack", name + "-game")
                remove(short)
                os.rename(q, lp(short))
                remove(lp(d))
                return short
        raise Problem(f"{os.path.basename(it.path)} did not unpack as expected.", "Unpack it yourself and choose the folder.", it.kind)

    def leave(self, *names):
        for n in names:
            for x in (n, n + "-game", n + ".names"):
                remove(os.path.join(self.p.cache, "unpack", x))

    def watch(self, step, folder_start, size):
        """the progress of a step that says nothing: how much it has written"""
        stop = threading.Event()

        def look():
            while not stop.wait(1.5):
                n = 0
                top = os.path.join(self.p.lib, "decrypted")
                for d in (os.listdir(top) if os.path.isdir(top) else []):
                    if d.startswith(folder_start):
                        for q, _, fs in os.walk(os.path.join(top, d)):
                            for f in fs:
                                with contextlib.suppress(OSError):
                                    n += os.path.getsize(os.path.join(q, f))
                self.tick(step, n / size if size else 0)
        t = threading.Thread(target=look, daemon=True)
        t.start()
        return stop

    # ---- the steps

    def copy_program(self):
        p, sig = self.p, version()
        drop_old_files(APP)
        if p.own or p.done("copy", sig):
            return
        self.tick("copy", 0)
        new = p.app + ".new"
        remove(new)
        shutil.copytree(APP, new, ignore=shutil.ignore_patterns("__pycache__"))
        try:
            for f in ROOT_FILES:   # (first: a window open there holds its own program)
                if os.path.isfile(os.path.join(PROGRAM, f)):
                    shutil.copy2(os.path.join(PROGRAM, f), os.path.join(p.dest, f))
            remove(p.app)
        except PermissionError:
            raise Problem("The program in the install folder is open.", "Close its window, then choose Continue.")
        os.rename(new, p.app)
        p.mark("copy", sig)

    def firmware(self, it):
        p = self.p
        fw = os.path.join(p.lib, "firmware", FIRMWARE_VERSION)
        if p.done("firmware", FIRMWARE_VERSION) and os.path.isdir(fw):
            return
        self.tick("firmware", 0)
        src = self.take(it, "firmware")
        self.nativ("firmware", "firmware", src)
        if not os.path.isdir(fw):
            raise Problem(f"This firmware file is not {FIRMWARE_VERSION}.", f"Download it again: {FIRMWARE_URL}", "firmware")
        for d in os.listdir(fw):   # the game needs a few libraries of it: os0/us and vs0/sys/external
            if d == "vs0":
                for q in ("vs0", os.path.join("vs0", "sys")):
                    for x in os.listdir(os.path.join(fw, q)):
                        if x not in ("sys", "external"):
                            remove(os.path.join(fw, q, x))
            elif d not in ("os0", "version.txt"):
                remove(os.path.join(fw, d))
        self.leave("firmware")
        p.mark("firmware", FIRMWARE_VERSION)

    def licences(self, parts):
        """into the library's own store, by content id; Nativ finds each copy's there"""
        d = os.path.join(self.p.lib, "licenses")
        os.makedirs(d, exist_ok=True)
        for cid, data in parts.licences.items():
            if cid[7:16] == TITLE and re.fullmatch(r"[A-Za-z0-9_-]+", cid):
                with open(os.path.join(d, cid + ".rif"), "wb") as f:
                    f.write(data)

    def add(self, step, it):
        p = self.p
        have = os.path.join(p.w, "app0" if step == "game" else "patch0", "game.json")
        if p.done(step, it.version if it else p.state["done"].get(step)) and os.path.isfile(have):
            return
        if it is None:
            raise Problem("The game was not found." if step == "game" else "Update 1.05 was not found.", "", step)
        self.tick(step, 0)
        p.unmark(step, "import", "analyze", "recompile", "build", "english", "check")
        w = self.watch(step, ".add.", it.size or (1450 << 20 if step == "game" else 90 << 20))
        try:
            src = self.take(it, step)
            self.nativ(step, "add", src, "--no-build")
        finally:
            w.set()
        if not os.path.isfile(have):
            raise Problem(f"{it.name or 'The copy'} could not be decrypted.", "Check that the licence belongs to it, or choose another copy.", step)
        self.leave(step)
        p.mark(step, it.version)

    def beside(self, f, *a):
        """f at the same time as what follows: taking the code apart keeps one processor core busy, the pictures others"""
        def go():
            try:
                f(*a)
            except Exception as e:
                self.side[1] = e
            self.side[2] = 1.0
        self.side = [threading.Thread(target=go, daemon=True), None, 0.0]
        self.side[0].start()

    def join(self):
        if self.side:
            self.side[0].join()
            if self.side[1]:
                raise self.side[1]

    def program(self, then=None):
        """then: what may run beside it, started when there is work here at all"""
        p = self.p
        tools = open(os.path.join(p.nativ, "version.txt"), encoding="ascii").read().strip()
        sig = tools + ":" + str(p.state["done"].get("game")) + ":" + str(p.state["done"].get("update"))
        if p.done("build", sig) and os.path.isfile(os.path.join(p.out, "game_host.exe")):
            return
        p.state["ready"] = False
        if not p.done("import", sig):
            self.nativ("analyze", "import", TITLE)
            p.mark("import", sig)
        relink(p)
        if then and not p.done("recompile", sig):
            then()
        if not p.done("analyze", sig):
            self.tick("analyze", 0.02)
            n = [0]

            def seen(s):
                n[0] += 1
                self.tick("analyze", n[0] / 8)
            self.nativ("analyze", "analyze", TITLE, on_line=lambda s: seen(s) if "functions" in s else None)
            p.mark("analyze", sig)
        if not p.done("recompile", sig):
            self.tick("recompile", 0)
            m = [0]

            def made(s):
                m[0] += 1
                self.tick("recompile", m[0] / 14)
            self.nativ("recompile", "recompile", TITLE, on_line=made)
            p.mark("recompile", sig)
        self.tick("build", 0)
        self.icon()
        k = [sum(1 for q, _, fs in os.walk(p.out) if "obj_" in q for f in fs if f.endswith(".o"))]   # (compiled before a stop)

        def compiled(s):
            if re.search(r" \([\d.]+ s\)$", s):   # (the compiler's path, a file, its seconds)
                k[0] += 1
                self.tick("build", k[0] / BUILD_LINES)
        self.nativ("build", "build", TITLE, on_line=compiled, RECOMP_ICON_FILE=p.icon if os.path.isfile(p.icon) else None)
        if not os.path.isfile(os.path.join(p.out, "game_host.exe")):
            raise Problem("The antivirus or Windows removed the program made for the game.", "Allow the game's folder in the antivirus, then choose Continue.")
        p.unmark("check")
        p.state["processor"] = processor()
        p.mark("build", sig)

    def icon(self):
        """the game's own picture for its program and shortcut; without it, ours"""
        import icon
        try:
            with open(os.path.join(self.p.w, "app0", "sce_sys", "icon0.png"), "rb") as f:
                data = icon.ico(f.read())
            with open(self.p.icon, "wb") as f:
                f.write(data)
        except Exception as e:   # (never a reason to stop)
            self.say.note(f"the game's icon was not taken: {e!r}")

    def english(self, us=""):
        p = self.p
        sig = version()[1] + ":" + str(p.state["done"].get("game")) + (":us" if us else "")
        mod = os.path.join(p.w, "repatch", "english")
        if os.path.isdir(mod) and (p.done("english", sig) or (not us and p.done("english", sig + ":us"))):
            return
        self.tick("english", 0)
        app0, patch0 = os.path.join(p.w, "app0"), os.path.join(p.w, "patch0")
        if not os.path.isdir(patch0):
            patch0 = app0
        new = os.path.join(p.cache, "english")
        stop = threading.Event()

        def look():   # (the pictures are most of the work: 550 MB of them)
            while not stop.wait(1.5):
                n = 0
                for q, _, fs in os.walk(new):
                    for f in fs:
                        with contextlib.suppress(OSError):
                            n += os.path.getsize(os.path.join(q, f))
                self.tick("english", n / 590e6)
        threading.Thread(target=look, daemon=True).start()
        try:
            clang = os.path.join(p.nativ, "toolchain", "llvm-mingw", "bin", "x86_64-w64-mingw32-clang.exe")
            code, tail = run([*p.python(p.app, "vk3", "translation.py"), "apply", app0, patch0, os.path.join(p.app, "translation"), new], self.say,
                             p.env(VK3_CC=clang, VK3_WORK=p.cache, VK3_US=us or "none"), p.cache)
        finally:
            stop.set()
        if code:
            self.fail("english", code, tail)
        m = re.search(r"applied (\d+), skipped .* (\d+)", "\n".join(tail))
        if not m or int(m.group(2)):
            self.say.note("english: lines left as they were: " + (m.group(2) if m else "?"))
        os.makedirs(os.path.dirname(mod), exist_ok=True)
        old = mod + ".old"
        remove(old)
        if os.path.isdir(mod):
            os.rename(mod, old)
        os.rename(new, mod)
        remove(old)
        p.unmark("check")
        p.mark("english", sig)

    def dlc(self, items):
        """packs not in the game yet; -> the names of those that would not go in"""
        have, made = set(self.p.addons()), [0]
        items = [i for i in items if i.cid.rsplit("-", 1)[-1] not in have]
        if items and os.path.isdir(self.p.fs):   # (the link to the folder of packs, before the first one: several are put in at once)
            at = os.path.join(self.p.fs, "addcont0")
            if not os.path.isjunction(at):
                os.makedirs(os.path.join(self.p.w, "addcont"), exist_ok=True)
                link(os.path.join(self.p.w, "addcont"), at)

        def put(n, it):
            """-> why it would not go in, or None"""
            if not it.licence:
                return f"{dlc_name(it)}: no licence"
            try:
                self.nativ("dlc", "add", self.take(it, f"dlc{n}"))
            except Problem as e:
                if not e.part and not e.text.startswith("This step"):   # the disk, the memory, the antivirus: not the pack's fault
                    raise
                return f"{dlc_name(it)}: " + ("the licence is not this pack's" if e.part == "licence" else "the copy is damaged" if e.part else "could not be decrypted")
            finally:
                self.leave(f"dlc{n}")
                made[0] += 1
                self.tick("dlc", made[0] / len(items))
        if items:
            self.tick("dlc", 0)
        with concurrent.futures.ThreadPoolExecutor(room(4)) as ex:
            todo = [ex.submit(put, n, it) for n, it in enumerate(items)]
            try:
                bad = [b for b in [t.result() for t in todo] if b]
            finally:
                ex.shutdown(wait=True, cancel_futures=True)   # (after a full disk: the packs not begun are left)
        for b in bad:
            self.say.line("DLC left out: " + b)
        return bad

    def check(self):
        """the game is started out of sight for a moment: it opens its files and draws"""
        p = self.p
        sig = str(p.state["done"].get("build"))
        if p.done("check", sig):
            return
        self.tick("check", 0)
        relink(p)
        test = os.path.join(p.out, "test_win")
        code, tail = run([*p.nv(), "test", TITLE], self.say,
                         p.env(TEST_FRAMES="300", TIMEOUT="150", TEST_COVERAGE="0", EXTRA_ENV="RECOMP_SPEED=4"), p.lib)
        with contextlib.suppress(OSError):
            shutil.copyfile(os.path.join(test, "test.log"), os.path.join(p.logs, "check.log"))
        if code:
            t = "\n".join(tail)
            if re.search(REASONS[3][0], t):
                p.unmark("build")
                self.fail("check", code, tail)
            if re.search(r"vulkan|no GPU|VK_", t, re.I):
                raise Problem("The game was built, but the video card did not start it.", "Update the video card's driver, then choose Continue. The game needs Vulkan.")
            raise Problem("The game was built, but it did not start.", "Choose Continue to try again. If it stops here again, create a report.")
        cleanup_test(test)
        p.mark("check", sig)

    def tidy(self):
        """what only the building needed"""
        p = self.p
        for f in os.listdir(p.out):
            q = os.path.join(p.out, f)
            if f.startswith("obj_") or re.fullmatch(r"(game|mod_\w+)(_part\d+)?\.[ch]", f) or f.endswith(".rsp"):
                remove(q)
        p.unmark("recompile")   # (its result is gone: a repair makes it again)
        for d in ("tmp", "unpack", "scan", "english"):
            remove(os.path.join(p.cache, d))


def drop_old_files(app):
    """a new version unpacked over an old one: what only the old one had goes (an old hook file would be built in)"""
    try:
        names = set(open(os.path.join(app, "files.txt"), encoding="utf-8").read().split("\n"))
    except OSError:
        return
    for q, ds, fs in os.walk(app):
        ds[:] = [d for d in ds if d != "__pycache__"]
        for f in fs:
            if os.path.relpath(os.path.join(q, f), app).replace(os.sep, "/") not in names:
                remove(os.path.join(q, f))


def keep_problem(place, say, p):
    """the last problem at the top of a report; without a log yet, what was noted goes to a file the report takes too"""
    with contextlib.suppress(OSError):
        if place and os.path.isfile(place.file):
            place.state["problem"] = f"{time.strftime('%Y-%m-%d %H:%M:%S')} at \"{say.last[0]}\" {say.at * 100:.0f}%: {p.text} {p.fix}"
            place.save()
        if not say.log or say.early:   # (early: a full disk took no more of the log)
            with open(EARLY_LOG, "w", encoding="utf-8", errors="replace") as f:
                f.write("".join(say.early))


def cleanup_test(test):
    fs = os.path.join(test, "fs")
    for n in os.listdir(fs) if os.path.isdir(fs) else []:   # (links first, never through them)
        if os.path.isjunction(os.path.join(fs, n)):
            os.rmdir(os.path.join(fs, n))
    remove(test)


def dlc_name(it):
    names = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "dlc_names.json"), encoding="utf-8"))
    return names.get(it.cid.rsplit("-", 1)[-1]) or it.name or it.cid


def space_needed(place, parts=None):
    n = 0 if place.own or place.state["done"].get("copy") else SIZE_APP
    if not place.state["done"].get("game"):
        n += SIZE_GAME
    if not place.built():
        n += SIZE_WORK
    for i in (parts or []):
        if i is not None and i.inner is not None and i.kind == "game":
            n += i.size
    return n


def clear_leftovers(place):
    """what a stopped run left half-made"""
    top = os.path.join(place.lib, "decrypted")
    for d in (os.listdir(top) if os.path.isdir(top) else []):
        if d.startswith((".add.", ".addon.")):
            remove(os.path.join(top, d))
    fw = os.path.join(place.lib, "firmware")
    for d in (os.listdir(fw) if os.path.isdir(fw) else []):
        if d.startswith((".new.", ".sa0.")):
            remove(os.path.join(fw, d))
    remove(os.path.join(place.cache, "tmp"))
    remove(os.path.join(place.cache, "unpack"))


def open_log(place, say, what):
    os.makedirs(place.logs, exist_ok=True)
    f = os.path.join(place.logs, "install.log")
    if os.path.isfile(f) and os.path.getsize(f) > 4 << 20:
        os.replace(f, os.path.join(place.logs, "install.prev.log"))
    say.open_log(f)
    say.note(f"free: disk {free_space(place.dest) / GB:.1f} GB, memory {free_memory() / GB:.1f} GB")
    say.note(f"---- {what}, {time.strftime('%Y-%m-%d')}, version {' '.join(version())}, folder {place.dest}")


def pick(parts, place, licence_problem=True):
    """the copies an install takes, or a Problem that names what is missing; a part already in the game needs no copy"""
    d = place.state["done"]
    have_game, have_upd = d.get("game"), d.get("update") or d.get("game") == find.UPDATE_VERSION
    game = upd = fw = None
    other = lambda k: next((i for i in parts.others if i.kind == k and i.title in find.EDITIONS), None) or next((i for i in parts.others if i.kind == k), None)
    if not have_game:
        games = parts.games or parts.merged
        if not games:
            o = other("game") or next((i for i in parts.others if i.kind in ("dump", "archive")), None)
            raise Problem(o.problem if o else "The game was not found.", (o.where() if o else "Choose the folder or archive with your copy of the Japanese GOLD, PCSG00307."), "game")
        if len(games) > 1:
            raise Problem(f"{len(games)} copies of the game were found. Choose one of them (--game):", "\n".join("  " + i.ref() for i in games), "game")
        game = games[0]
        if not game.licence:
            raise Problem("The licence of the game was not found.", "It is a work.bin or .rif file, or a text file with its zRIF line, made together with the copy." +
                          parts.why(game.cid), "licence")
    if not have_upd and not (game and game.version == find.UPDATE_VERSION):
        if not parts.updates:
            o = other("update")
            raise Problem(o.problem if o else "Update 1.05 was not found.", o.where() if o else "The game cannot be built without it. It is the folder patch\\PCSG00307 or a .pkg file.", "update")
        upd = parts.updates[0]
    if not d.get("firmware"):
        if not parts.firmware:
            o = other("firmware")
            raise Problem(o.problem if o else f"The PS Vita firmware {FIRMWARE_VERSION} was not found.", f"Download PSVUPDAT.PUP from Sony's site: {FIRMWARE_URL}", "firmware")
        fw = parts.firmware[0]
    return game, upd, fw


def install(place, say, parts, dlc=None, check=True):
    """everything that is not done yet. dlc: the packs to put in (None: all found)"""
    check_pc()
    if newer_there(place) and not place.data:   # (a launcher may go back to an older release: the program is built again)
        raise Problem(f"A newer version, {newer_there(place)}, is installed in this folder.", f"Use the newer program; this one is {version()[0]}.", "folder")
    game, upd, fw = pick(parts, place)
    check_place(place.dest, space_needed(place, [game, upd, fw]))
    not_running(place)
    with alone(place):
        open_log(place, say, "install")
        for i in (game, upd, fw):
            if i:
                say.note(f"{i.kind} {i.version} {i.form}: {i.where()}")
        finish(place, False)
        clear_leftovers(place)
        keep_saves(place)
        os.makedirs(place.lib, exist_ok=True)
        os.makedirs(place.settings, exist_ok=True)
        place.state.pop("problem", None)   # (an old one would keep the window from going on by itself)
        place.save()
        w = Work(place, say)
        t0 = time.time()
        w.copy_program()
        w.licences(parts)
        if room(2) < 2:
            w.firmware(fw)
        with concurrent.futures.ThreadPoolExecutor(1) as ex:   # (the firmware beside the game: neither needs the other)
            f = ex.submit(w.firmware, fw)
            try:
                w.add("game", game)
            except Problem:
                if f.done():
                    f.result()   # (the firmware's own problem came first)
                raise
            f.result()
        if upd or place.state["done"].get("update"):
            w.add("update", upd)
        us = next((i.path for i in parts.us if i.inner is None and not os.path.exists(os.path.join(i.path, "sce_pfs"))), "")
        w.program(lambda: room(2) > 1 and w.beside(w.english, us))
        w.join()
        w.english(us)   # (nothing to do when it was made beside)
        bad = w.dlc(list(parts.dlc.values()) if dlc is None else dlc)
        relink(place)
        if check:
            w.check()
        w.tidy()
        place.state["ready"] = True
        place.state.pop("chosen", None)
        place.state.pop("problem", None)
        place.state["version"] = version()
        place.save()
        finish(place, True)
        say.note(f"ready in {time.time() - t0:.0f} s, DLC {len(place.addons())}")
        say.progress(1.0, "Ready")
        return bad


def add_dlc(place, say, parts):
    if not place.built():
        raise Problem("The game is not installed in this folder yet.", "", "folder")
    if not parts.dlc:
        o = next((i for i in parts.others if i.kind == "dlc"), None)
        raise Problem(o.problem if o else "No DLC was found.", o.where() if o else "", "dlc")
    with alone(place):
        open_log(place, say, "add DLC")
        clear_leftovers(place)
        w = Work(place, say)
        w.licences(parts)
        before = set(place.addons())
        bad = w.dlc(list(parts.dlc.values()))
        for d in ("tmp", "unpack", "scan"):
            remove(os.path.join(place.cache, d))
        return sorted(set(place.addons()) - before), bad


def repair(place, say):
    """the game's program and the translation made again from the files kept in the folder"""
    if not place.state["done"].get("game"):
        raise Problem("There is no game in this folder to repair.", "Install it first.", "folder")
    not_running(place)
    with alone(place):
        open_log(place, say, "repair")
        place.unmark("import", "analyze", "recompile", "build", "english", "check")
        remove(place.out + ".old")
        remove(os.path.join(place.cache, "english"))
    return install(place, say, find.Parts([]), [])


def uninstall(place, say, program=True):
    """the game goes, the saves stay; only what the installer made itself is touched"""
    if not os.path.isfile(place.file):
        raise Problem("There is no install of ours in this folder.", "", "folder")
    not_running(place)
    with alone(place):
        relink_saves_out(place)
    drop_shortcut(place)
    caches = [os.path.join(place.cache, x) for x in os.listdir(place.cache) if not x.startswith("window")] if os.path.isdir(place.cache) else []
    for d in (place.lib, *caches, place.settings, place.logs):   # (cache/window, window2...: the open window's own, it goes last)
        try:
            remove(d)
        except OSError:
            raise Problem("Some files are in use.", "Close the game, then choose Uninstall again.")
    remove(place.finished)
    remove(place.file)
    if not place.own:
        remove(place.cache)
        remove(place.app)
        for f in ROOT_FILES:
            remove(os.path.join(place.dest, f))
        with contextlib.suppress(OSError):
            os.rmdir(place.dest)   # (only when nothing is left in it)
    elif program:
        remove_program(place)


def remove_program(place):
    """the program we are running from: Windows' own shell takes it away when we and the window have ended"""
    import subprocess
    if not place.own or place.data or os.path.isfile(place.file):   # (data: the program is the launcher's to take away)
        return
    gone = f'for /l %i in (1,1,40) do if exist "{EXE}" (del /q "{EXE}" 2>nul & ping -n 2 127.0.0.1 >nul)'
    cmd = " & ".join(["ping -n 4 127.0.0.1 >nul", gone, "rmdir /s /q app", "rmdir /s /q cache", *(f'del /q "{f}"' for f in ROOT_FILES[1:]),
                      f'cd .. & rmdir "{os.path.basename(place.dest)}"'])   # (the last: only when the folder is empty)
    subprocess.Popen('cmd.exe /d /s /c "' + cmd + ' >nul 2>nul"', cwd=place.dest, creationflags=0x08000000 | 0x01000000, stdin=subprocess.DEVNULL,
                     stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def drop_shortcut(place):
    """our shortcut on the desktop, while it is still ours: the player may have made another with this name"""
    s = place.state.get("shortcut") or {}
    with contextlib.suppress(OSError):
        if os.path.isfile(s.get("file", "")):
            data, names = open(s["file"], "rb").read(), [s["target"].encode("utf-16-le")]
            with contextlib.suppress(UnicodeError):   # (Windows writes a path its own code page can hold only in that)
                names.append(s["target"].encode("mbcs", "strict"))
            if any(x in data for x in names):
                os.remove(s["file"])
    if place.state.pop("shortcut", None):
        place.save()


def relink_saves_out(place):
    """saves out of the game's folder before it goes (they are in saves/ already, unless a link was never made)"""
    if os.path.isdir(place.fs):
        relink(place)
        for n in os.listdir(place.fs):
            if os.path.isjunction(os.path.join(place.fs, n)):
                os.rmdir(os.path.join(place.fs, n))


def copy_saves(old, place):
    """the saves of an install in another folder; the old ones stay where they are"""
    src = os.path.join(os.path.abspath(old), "saves")
    if not os.path.isdir(os.path.join(src, "savedata0")):
        raise Problem("There are no saves in that folder.", "", "folder")
    dst = os.path.join(place.saves, "savedata0")
    if os.path.isdir(dst) and any(fs for _, _, fs in os.walk(dst)):
        raise Problem("This install has saves of its own already.", "They were left as they are.", "folder")
    shutil.copytree(src, place.saves, dirs_exist_ok=True)


RESTART = 86   # the game's exit code that asks to be started again (OVERLAY_EXIT_RESTART, runtime patch 0034)


def play(place, say, flags=()):
    if not place.built():
        raise Problem("The game is not installed yet, or its install was not finished.", "Start the installer to go on.", "folder")
    if place.state.get("processor") not in (None, "", processor()):
        raise Problem("The game was built for another processor.", "Choose Repair: it is built again for this PC. Your saves stay.")
    relink(place)
    code = RESTART
    while code == RESTART:   # (F10 > Language, "Restart now")
        code, tail = run([*place.nv(), "run", TITLE, "", "--", *flags], say,
                         place.env(RECOMP_WINDOW_TITLE=f"{NAME}: The Complete PC Overhaul, v{place.state.get('version', version())[0]}", RECOMP_CAN_RESTART="1"), place.lib)
    if code and any("Windows blocked" in x for x in tail):
        raise Problem(REASONS[3][1], REASONS[3][2])
    if code and code != 130:   # (130: stopped from outside, Windows is shutting down)
        raise Problem("The game closed because of an error.", "Start it again. If it happens again, create a report and tell us what you were doing.", "game closed")
    return code
