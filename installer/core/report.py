"""One .zip for a bug report: what was done and on what PC. No game files, licences, keys, saves, and no user name."""
import contextlib
import ctypes
import os
import platform
import re
import subprocess
import time
import winreg
import zipfile

from install import EARLY_LOG
from common import free_memory, free_space, version


def private(data):
    """user folders and the user's name out of a text (bytes in, bytes out)"""
    from redact import redact
    home, user = os.path.expanduser("~"), os.environ.get("USERNAME", "")
    for h in {home, home.replace("\\", "/"), home.replace("\\", "\\\\")}:
        data = re.sub(re.escape(h.encode("utf-8")), b"~", data, flags=re.I)
    data = redact(data)
    for w in {user, os.path.basename(home), platform.node()}:
        if len(w) > 2:
            data = re.sub(rb"(?<![A-Za-z0-9])" + re.escape(w.encode("utf-8")) + rb"(?![A-Za-z0-9])", b"<user>", data, flags=re.I)
    return data


def _reg(root, path, name):
    try:
        with winreg.OpenKey(root, path) as k:
            return winreg.QueryValueEx(k, name)[0]
    except OSError:
        return ""


def machine():
    lm = winreg.HKEY_LOCAL_MACHINE
    cur = r"SOFTWARE\Microsoft\Windows NT\CurrentVersion"
    rows = [("Windows", f"{platform.release()} {_reg(lm, cur, 'DisplayVersion')} build {_reg(lm, cur, 'CurrentBuild')}.{_reg(lm, cur, 'UBR')}"),
            ("Processor", f"{str(_reg(lm, r'HARDWARE\DESCRIPTION\System\CentralProcessor\0', 'ProcessorNameString')).strip()}, {os.cpu_count()} threads")]
    n = ctypes.c_ulonglong()
    if ctypes.windll.kernel32.GetPhysicallyInstalledSystemMemory(ctypes.byref(n)):
        rows.append(("Memory", f"{n.value >> 20} GB"))
    cls = r"SYSTEM\CurrentControlSet\Control\Class\{4d36e968-e325-11ce-bfc1-08002be10318}"
    for i in range(12):
        d = _reg(lm, f"{cls}\\{i:04}", "DriverDesc")
        if d:
            rows.append(("Video card", f"{d}, driver {_reg(lm, f'{cls}\\{i:04}', 'DriverVersion')}"))
    rows.append(("Smart App Control", {0: "off", 1: "on", 2: "evaluation"}.get(_reg(lm, r"SYSTEM\CurrentControlSet\Control\CI\Policy", "VerifiedAndReputablePolicyState"), "unknown")))
    return rows


def about(place, items=()):
    d = place.state.get("done", {})
    rows = [("Last problem", place.state.get("problem", "none")), ("Report made", time.strftime("%Y-%m-%d %H:%M")), ("Version", " ".join(version())),
            ("Installed version", " ".join(place.state.get("version") or ["-"]))] + machine()
    rows += [("Free", f"disk {free_space(place.dest) >> 30} GB, memory {free_memory() >> 20} MB")]
    rows += [("Install folder", f"{place.dest} ({len(place.dest)} letters)"), ("Finished", "yes" if place.state.get("ready") else "no"),
             ("Steps done", ", ".join(f"{k} {v if isinstance(v, str) else ' '.join(map(str, v))}" for k, v in d.items()) or "none"),
             ("DLC", f"{len(place.addons())}: {' '.join(place.addons())}")]
    rows += [("Found", f"{i.kind} {i.title} {i.version} {i.form}{' in an archive' if i.inner is not None else ''} {i.problem}") for i in items if i.kind != "licence"]
    return "".join(f"{k}: {v}\n" for k, v in rows)


def named(place, path, b):
    """a crash in the game's log is addresses inside a program built on this very PC: nobody else can read them, so the
    function names are put next to them here (only while that program is still the one that wrote the log)"""
    exe = os.path.join(place.out, "game_host.exe")
    tool = os.path.join(place.nativ, "toolchain", "llvm-mingw", "bin", "llvm-symbolizer.exe")
    at = sorted(set(re.findall(rb"game_host\.exe\+(0x[0-9a-f]+)", b)))[:400]
    try:
        if not at or os.path.getmtime(path) < os.path.getmtime(exe):
            return b
        r = subprocess.run([tool, "--obj=" + exe, "--relative-address", "--no-inlines", "--output-style=GNU", "--functions=linkage"],
                           input=b"\n".join(at) + b"\n", capture_output=True, timeout=60, creationflags=0x08000000)
        names = dict(zip(at, r.stdout.replace(b"\r", b"").split(b"\n")[::2]))
    except (OSError, subprocess.SubprocessError):
        return b
    return re.sub(rb"game_host\.exe\+(0x[0-9a-f]+)", lambda m: m[0] + b"  " + names.get(m[1], b"??"), b)


def make(place, items=()):
    """-> (the .zip, "") or (None, the text to copy) when nowhere can be written"""
    text = about(place, items) + "\nNo game files, licences, keys, saves or user names are in this report.\n"
    files = [(os.path.join(place.logs, f), "logs/" + f) for f in ("install.log", "install.prev.log", "check.log")]
    files += [(EARLY_LOG, "logs/before-install.log")]
    files += [(os.path.join(place.out, f), "game/" + f) for f in ("session.log", "session.prev.log", "settings.ini")]
    files += [(os.path.join(place.settings, "settings.ini"), "settings.ini")]
    name = f"VK3-report-{time.strftime('%Y-%m-%d-%H%M%S')}.zip"
    for d in (place.reports, os.environ.get("TEMP") or ""):
        if not d:
            continue
        try:
            os.makedirs(d, exist_ok=True)
            out = os.path.join(d, name)
            with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
                z.writestr("about.txt", private(text.encode("utf-8")))
                for p, n in files:
                    if os.path.isfile(p):
                        with open(p, "rb") as f:
                            f.seek(max(0, os.path.getsize(p) - (8 << 20)))
                            z.writestr(n, private(named(place, p, f.read())))
            return out, ""
        except OSError:
            with contextlib.suppress(OSError, UnboundLocalError):   # (a half of it, when the disk is full)
                os.remove(out)
            continue
    return None, private(text.encode("utf-8")).decode("utf-8")
