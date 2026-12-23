"""Where things are, long paths, child programs that never outlive us, and what is said to whoever listens."""
import ctypes
import json
import os
import subprocess
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))   # <program>/app/core
APP = os.path.dirname(HERE)
PROGRAM = os.path.dirname(APP)
NATIV = os.path.join(APP, "nativ")
TITLE = "PCSG00307"
NAME = "Valhalla Knights 3 GOLD"
EXE = NAME + ".exe"      # the window (installer/window/host.cpp)
REPO = "caesarnothere/vk3g-recomp"      # "owner/name" on GitHub: the project page, the issues, the update check
ROOT_FILES = (EXE, "vk3setup.cmd", "LICENSE.txt", "README.txt", "recomplauncher.json")      # ours beside app/
NOWIN = 0x08000000   # CREATE_NO_WINDOW
LAUNCHER = os.environ.get("RECOMPLAUNCHER") == "1"   # started by RecompLauncher: the folder and updates are its business
DATA = os.path.join(PROGRAM, "recompdata")           # where it keeps all a game makes: beside our program, which stays in one copy
sys.path[:0] = [os.path.join(NATIV, "pipeline"), os.path.join(NATIV, "decrypt")]


def lp(p):
    """a path Windows takes at any length"""
    p = os.path.abspath(p)
    if p.startswith("\\\\?\\"):
        return p
    return "\\\\?\\UNC\\" + p[2:] if p.startswith("\\\\") else "\\\\?\\" + p


def nolp(p):
    return "\\\\" + p[8:] if p.startswith("\\\\?\\UNC\\") else p[4:] if p.startswith("\\\\?\\") else p


def home():
    """the folder of the game this program looks after when no other is named: its own, or the launcher's one for data"""
    d = os.environ.get("RECOMPLAUNCHER_DATA") if LAUNCHER else ""
    return os.path.abspath(d) if d else DATA if os.path.isfile(os.path.join(DATA, "install.json")) else PROGRAM


def version():
    try:
        return open(os.path.join(APP, "version.txt"), encoding="ascii").read().split()
    except OSError:
        return ["dev", "dev"]


def die_together():
    """every program we start ends with us, however we end (a job that Windows closes): a stopped install leaves nothing running"""
    k = ctypes.WinDLL("kernel32", use_last_error=True)
    k.CreateJobObjectW.restype = k.GetCurrentProcess.restype = ctypes.c_void_p
    k.AssignProcessToJobObject.argtypes = [ctypes.c_void_p, ctypes.c_void_p]
    k.SetInformationJobObject.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_void_p, ctypes.c_uint32]
    job = k.CreateJobObjectW(None, None)
    info = (ctypes.c_byte * 144)()   # JOBOBJECT_EXTENDED_LIMIT_INFORMATION; LimitFlags at 16
    ctypes.c_uint32.from_buffer(info, 16).value = 0x2000 | 0x800   # KILL_ON_JOB_CLOSE, BREAKAWAY_OK (the uninstaller's last step)
    k.SetInformationJobObject(job, 9, info, len(info))
    k.AssignProcessToJobObject(job, k.GetCurrentProcess())
    return job   # (never closed by us)


class Problem(Exception):
    """something the player can put right: what is wrong, and what to do. part: which row of the window it belongs to"""

    def __init__(self, text, fix="", part=""):
        super().__init__(text)
        self.text, self.fix, self.part = text, fix, part


INPUTS = ("game", "update", "firmware", "licence")   # what recomplauncher.json asks the player for


class Say:
    """what goes out. text: lines to read; launcher: RecompLauncher's `progress 0.4 Text`; json: one object a line (the window)"""

    def __init__(self, mode="text"):
        self.mode, self.at, self.last, self.log = mode, 0.0, ("", 0.0), None
        self.early = []   # what was noted before there was a log: written into it when it opens
        self.lock = threading.Lock()

    def out(self, s):
        try:
            sys.stdout.write(s + "\n")
            sys.stdout.flush()
        except (OSError, ValueError):   # (the reader has gone)
            pass

    def note(self, s):
        """for the log alone"""
        line = time.strftime("%H:%M:%S ") + s.rstrip() + "\n"
        with self.lock:
            self.early = (self.early + [line])[-3000:]
            self._write()

    def _write(self):
        """what waits goes into the log; on a full disk it keeps waiting: the log must never stop the work, or hide why it stopped"""
        if self.log and self.early:
            try:
                self.log.write("".join(self.early).encode("utf-8", "replace"))   # (no buffer: nothing is left to fail at the end)
                self.early = []
            except OSError:
                pass

    def open_log(self, path):
        with self.lock:
            self.log = open(path, "ab", buffering=0)
            self._write()

    def line(self, s):
        self.note(s)
        if self.mode == "json":
            self.out(json.dumps({"event": "line", "text": s}, ensure_ascii=False))
        else:
            self.out(s)

    def event(self, name, **kw):
        if self.mode == "json":
            self.out(json.dumps({"event": name, **kw}, ensure_ascii=False))

    def progress(self, share, text):
        self.at = max(self.at, min(share, 1.0))
        if text == self.last[0] and self.at - self.last[1] < 0.004:
            return
        new = text != self.last[0]
        self.last = (text, self.at)
        if new:
            self.note("== " + text)
        if self.mode == "launcher":
            self.out(f"progress {round(self.at, 3):g} {text}")
        elif self.mode == "json":
            self.out(json.dumps({"event": "progress", "at": round(self.at, 4), "text": text}, ensure_ascii=False))
        elif new or int(self.at * 20) != int((self.at - 0.004) * 20):
            self.out(f"{self.at * 100:3.0f}%  {text}")

    def problem(self, p):
        self.note("PROBLEM " + p.text + (" / " + p.fix if p.fix else ""))
        if self.mode == "launcher" and p.part in INPUTS:
            self.out(f"wrong-input {p.part} " + " ".join((p.text + " " + p.fix).split()))
        elif self.mode == "json":
            self.out(json.dumps({"event": "problem", "part": p.part, "text": p.text, "fix": p.fix}, ensure_ascii=False))
        else:
            self.out(p.text + ("\n" + p.fix if p.fix else ""))


def child_env(**more):
    """a child's environment: Windows' own variables only -- a developer's compiler or Python settings, or another Nativ's,
    must not reach the build (Nativ issue #173)"""
    bad = ("PYTHON", "ATIV_", "NATIV_", "RECOMP_", "TEST_", "CPATH", "C_INCLUDE", "CPLUS_INCLUDE", "OBJC", "LIBRARY_PATH", "CC", "CXX", "CFLAGS",
           "CXXFLAGS", "LDFLAGS", "CCC_", "CLANG", "JOBS", "TARGET", "VERIFY", "PROFILE", "WINE", "EXTRA_ENV", "FORCE", "ANALYZER", "EXPORT_",
           "BUILD_EXTRA", "VITA_", "TIMEOUT", "SHOT_EVERY", "COMPILER_PATH", "SDKROOT", "INCLUDE", "LIB")
    whole = {"CC", "CXX", "JOBS", "TARGET", "VERIFY", "PROFILE", "FORCE", "LIB", "INCLUDE", "TIMEOUT", "WINE", "ANALYZER"}
    e = {k: v for k, v in os.environ.items()
         if not any((k.upper() == b) if b in whole else k.upper().startswith(b) for b in bad)}
    e.update({"PYTHONUTF8": "1", **{k: v for k, v in more.items() if v is not None}})
    return e


def run(argv, say, env, cwd=None, on_line=None):
    """a program, each line it prints to the log and to on_line; -> (its exit code, its last lines)"""
    t0 = time.time()
    names = [str(a) for a in argv[argv.index("utf8") + 3:]] if "utf8" in argv else [str(a) for a in argv]   # (without Python's own options)
    say.note("run " + " ".join(names))
    p = subprocess.Popen([str(a) for a in argv], env=env, cwd=cwd, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                         creationflags=NOWIN)
    tail = []
    for raw in p.stdout:
        s = raw.decode("utf-8", "replace").rstrip()
        if s:
            say.note("  " + s)
            tail = (tail + [s])[-40:]
            if on_line:
                on_line(s)
    code = p.wait()
    say.note(f"  -> exit {code}{f' ({code & 0xffffffff:#x})' if code > 255 or code < 0 else ''} after {time.time() - t0:.0f} s")
    return code, tail


def cores():
    """processor threads this program may use (Python's own count on Windows does not see a limit put on it)"""
    k = ctypes.windll.kernel32
    k.GetCurrentProcess.restype = ctypes.c_void_p
    k.GetProcessAffinityMask.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_size_t), ctypes.POINTER(ctypes.c_size_t)]
    a, b = ctypes.c_size_t(), ctypes.c_size_t()
    k.GetProcessAffinityMask(k.GetCurrentProcess(), ctypes.byref(a), ctypes.byref(b))
    return min(a.value.bit_count() or 64, os.cpu_count() or 1)


def free_memory():
    m = (ctypes.c_ulonglong * 8)()
    ctypes.cast(m, ctypes.POINTER(ctypes.c_ulong))[0] = 64
    ctypes.windll.kernel32.GlobalMemoryStatusEx(m)
    return m[2]


def free_space(d):
    while not os.path.isdir(lp(d)):
        up = os.path.dirname(d)
        if up == d:
            return 0
        d = up
    n = ctypes.c_ulonglong()
    ctypes.windll.kernel32.GetDiskFreeSpaceExW(lp(d) + "\\", ctypes.byref(n), None, None)
    return n.value
