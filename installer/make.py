"""Puts together the folder a player gets: our installer, the parts of Nativ it uses, our pack and the translation.

    python -I installer/make.py <out folder> [--zip | --release]

--release is what goes to GitHub: it refuses while VERSION is not above every version in releases.txt or common.py has no REPO,
makes the .zip and writes the version down in releases.txt (commit it; the tag on GitHub is "v" + the version: "Check" reads it).

Nothing of the game, the firmware or a licence is taken: the lists below name what goes in, and check() looks through the
result once more. Out:
    Valhalla Knights 3 GOLD.exe     the program: its window, and the game's start (installer/window, compiled here)
    vk3setup.cmd        the installer without a window (installer/core, `vk3setup help`)
    README.txt, LICENSE.txt
    recomplauncher.json what RecompLauncher asks the player for and starts (the file in the top folder)
    app/window          the window's page
    app/core            our code            app/vk3, app/translation   the translation and the scripts that apply it
    app/nativ           Nativ: pipeline, decrypt, recompiler, runtime (with patches/nativ-runtime), compiler; our pack only
    app/python          Nativ's Python      app/7zip                   for archives
"""
import fnmatch
import hashlib
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
NATIV = os.path.join(ROOT, "external", "nativ-win", "ProjectNativ")
SEVEN = os.path.join(ROOT, "external", "7zip")
TITLE = "PCSG00307"
VERSION = open(os.path.join(HERE, "VERSION"), encoding="ascii").read().strip()

NAME = "Valhalla Knights 3 GOLD"

SKIP = ["__pycache__", "*.pyc", "*.pdb"]
# (folder or file under Nativ, what of it stays behind)
PARTS = [("LICENSE", []), ("THIRD_PARTY.md", []), ("README.md", []), ("requirements.txt", []), ("assets/brand", ["*.icns"]),
         ("decrypt", []), ("pipeline", ["tests"]), ("recompiler", ["tests"]), ("runtime", ["android", "macos", "linux"]), ("third_party", []),
         ("toolchain/SDL3", []), ("toolchain/ffmpeg", []), ("toolchain/zlib", [])]
LLVM = "toolchain/llvm-mingw/"
LLVM_BIN = ["clang.exe", "clang++.exe", "clang-23.exe", "clang-target-wrapper.exe", "ld.lld.exe", "libLLVM-23.dll", "libclang-cpp.dll", "libc++.dll",
            "libunwind.dll", "libwinpthread-1.dll", "libffi-8.dll", "mingw32-common.cfg", "x86_64-w64-windows-gnu.cfg", "x86_64-pc-windows-gnu.cfg",
            "x86_64-w64-mingw32-clang.exe", "x86_64-w64-mingw32-clang++.exe", "x86_64-w64-mingw32-windres.exe", "llvm-rc.exe", "llvm-symbolizer.exe", "llvm-windres.exe"]
PY_SKIP = SKIP + ["pip", "pip-*", "venv", "ensurepip", "idlelib", "test", "turtledemo", "include", "libs", "Scripts", "tcl", "tkinter", "_tkinter.pyd",
                  "tcl86t.dll", "tk86t.dll", "SelfTest"]
VK3 = ["translation.py", "xbb.py", "gdat.py", "gtex.py", "pictures.py", "signs.py", "pic.c"]
FORBIDDEN = re.compile(r"\.(elf|self|suprx|skprx|vpk|pkg|pup|psarc|xbb|pp|tex|csh|rif|gxp|sav|img)$|(^|/)(work|eboot|keystone)(\.bin)?$|param\.sfo$", re.I)


RELEASES = os.path.join(HERE, "releases.txt")


def not_ready():
    """why this cannot be released yet, or nothing"""
    num = lambda v: tuple(int(x) for x in v.split("."))
    if not re.fullmatch(r"\d+\.\d+\.\d+", VERSION):
        return "VERSION must be three numbers: " + VERSION
    out = [x.split()[0] for x in open(RELEASES, encoding="ascii") if x.strip()] if os.path.isfile(RELEASES) else []
    if out and num(VERSION) <= max(map(num, out)):
        return "version %s is out already (%s): raise installer/VERSION first" % (max(out, key=num), VERSION)
    if 'REPO = ""' in open(os.path.join(HERE, "core", "common.py"), encoding="utf-8").read():
        return "core/common.py REPO is empty: players could not check for updates"


def tree(src, dst, skip=()):
    skip = list(SKIP) + list(skip)
    ignore = lambda d, names: {n for n in names if any(fnmatch.fnmatch(n, s) for s in skip)}
    if os.path.isdir(src):
        shutil.copytree(src, dst, ignore=ignore, dirs_exist_ok=True)
    else:
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copy2(src, dst)


def window(out):
    """the window's program: its version is VERSION"""
    src, work, tools = os.path.join(HERE, "window"), os.path.join(ROOT, "work", "inst", "window"), os.path.join(NATIV, "toolchain", "llvm-mingw", "bin")
    os.makedirs(work, exist_ok=True)
    for f in ("host.cpp", "host.manifest", "icon.ico"):
        shutil.copy2(os.path.join(src, f), os.path.join(work, f))
    n = ",".join((VERSION.split("-")[0].split(".") + ["0"] * 4)[:4])
    rows = [("FileDescription", NAME), ("ProductName", NAME), ("FileVersion", VERSION), ("ProductVersion", VERSION), ("OriginalFilename", NAME + ".exe")]
    with open(os.path.join(work, "host.rc"), "w", encoding="ascii", newline="\n") as f:
        f.write('1 ICON "icon.ico"\n1 24 "host.manifest"\n1 VERSIONINFO FILEVERSION %s PRODUCTVERSION %s FILEOS 0x40004 FILETYPE 1\n{\n BLOCK "StringFileInfo" { BLOCK "040904b0" {\n%s } }\n BLOCK "VarFileInfo" { VALUE "Translation", 0x409, 1200 }\n}\n'
                % (n, n, "".join('  VALUE "%s", "%s"\n' % r for r in rows)))
    subprocess.run([os.path.join(tools, "x86_64-w64-mingw32-windres.exe"), "host.rc", "-O", "coff", "-o", "host_res.o"], cwd=work, check=True)
    subprocess.run([os.path.join(tools, "x86_64-w64-mingw32-clang++.exe"), "-std=c++17", "-O2", "-s", "-static", "-municode", "-mwindows", "-Wall", "-Wno-delete-non-abstract-non-virtual-dtor",
                    "host.cpp", "host_res.o", "-o", "host.exe", "-lole32", "-luuid", "-lshell32", "-lshlwapi", "-ldwmapi", "-ladvapi32"], cwd=work, check=True)
    shutil.copy2(os.path.join(work, "host.exe"), os.path.join(out, NAME + ".exe"))


def files_of(top):
    for d, _, fs in os.walk(top):
        for f in fs:
            p = os.path.join(d, f)
            yield os.path.relpath(p, top).replace(os.sep, "/"), p


def check(out):
    bad = [r for r, _ in files_of(out) if FORBIDDEN.search(r)]
    # a Vita program, package or firmware under any name
    for r, p in files_of(out):
        with open(p, "rb") as f:
            head = f.read(5)
        if head[:4] in (b"SCE\0", b"\x7fPKG", b"\0PSF") or head == b"SCEUF":
            bad.append(r)
    return sorted(set(bad))


def notes(p):
    """Russian letters in a text file"""
    b = open(p, "rb").read()
    return b"\0" not in b[:4096] and re.search("[\u0400-\u04ff]", b.decode("utf-8", "ignore")) is not None


def main(argv):
    if not argv or argv[0].startswith("-"):
        sys.exit(__doc__)
    if "--release" in argv and not_ready():
        sys.exit("NOT RELEASED: " + not_ready())
    out = os.path.abspath(argv[0])
    mark = os.path.join(out, "app", "version.txt")
    if os.path.isdir(out) and os.listdir(out):
        if not os.path.isfile(mark):
            sys.exit(out + ": not empty, and not a folder made here")
        shutil.rmtree(os.path.join(out, "app"))   # (a game built in it stays)
    shutil.rmtree(os.path.join(out, "cache", "window"), ignore_errors=True)   # (the window was tried from it)
    if os.path.isfile(os.path.join(out, "cache", "window.json")):
        os.remove(os.path.join(out, "cache", "window.json"))
    app = os.path.join(out, "app")
    n = os.path.join(app, "nativ")
    for part, skip in PARTS:
        tree(os.path.join(NATIV, part), os.path.join(n, part), skip)
    tc = os.path.join(NATIV, LLVM)
    for f in LLVM_BIN:
        if os.path.exists(os.path.join(tc, "bin", f)):
            tree(os.path.join(tc, "bin", f), os.path.join(n, LLVM, "bin", f))
    tree(os.path.join(tc, "LICENSE.TXT"), os.path.join(n, LLVM, "LICENSE.TXT"))
    tree(os.path.join(tc, "include"), os.path.join(n, LLVM, "include"), ["*.idl"])
    tree(os.path.join(tc, "x86_64-w64-mingw32"), os.path.join(n, LLVM, "x86_64-w64-mingw32"), ["bin", "*asan*", "*omp*"])
    tree(os.path.join(tc, "lib", "clang", "23", "include"), os.path.join(n, LLVM, "lib/clang/23/include"), ["arm_*", "altivec*", "riscv*", "hexagon*", "hvx*", "openmp_wrappers", "cuda_wrappers", "hlsl*"])
    tree(os.path.join(tc, "lib/clang/23/lib/windows/libclang_rt.builtins-x86_64.a"), os.path.join(n, LLVM, "lib/clang/23/lib/windows/libclang_rt.builtins-x86_64.a"))
    # our pack, and the firmware libraries' functions our runs found (offsets only)
    tree(os.path.join(ROOT, "packs", TITLE), os.path.join(n, "packs", TITLE), ["controls-temp.ini"])
    seeds = os.path.join(NATIV, "library", "decrypted", "seeds")
    for f in os.listdir(seeds) if os.path.isdir(seeds) else []:
        have = os.path.join(n, "recompiler", "seeds", f)
        lines = set(open(os.path.join(seeds, f)).read().split("\n")) | (set(open(have).read().split("\n")) if os.path.isfile(have) else set())
        with open(have, "w", newline="\n") as o:
            o.write("".join(x + "\n" for x in sorted(lines) if x.strip()))
    tree(os.path.join(NATIV, "python"), os.path.join(app, "python"), PY_SKIP)
    for f in ("7z.exe", "7z.dll", "License.txt", "readme.txt"):
        tree(os.path.join(SEVEN, f), os.path.join(app, "7zip", f))
    for f in VK3:
        tree(os.path.join(ROOT, "tools", "vk3", f), os.path.join(app, "vk3", f))
    r = subprocess.run([sys.executable, "-I", os.path.join(ROOT, "tools", "vk3", "official.py"), "build"], cwd=ROOT, capture_output=True, text=True,
                       encoding="utf-8", errors="replace", env=dict(os.environ, PYTHONIOENCODING="utf8", PYTHONUTF8="1"))
    if r.returncode:
        sys.exit("official.py build failed:\n" + r.stdout[-800:] + r.stderr[-800:])
    tree(os.path.join(ROOT, "work", "official"), os.path.join(app, "translation"))
    tree(os.path.join(HERE, "core"), os.path.join(app, "core"), ["tests"])
    tree(os.path.join(HERE, "vk3setup.cmd"), os.path.join(out, "vk3setup.cmd"))
    tree(os.path.join(ROOT, "recomplauncher.json"), os.path.join(out, "recomplauncher.json"))
    lic = os.path.join(HERE, "github", "LICENSE")
    for src, name in ((os.path.join(HERE, "README.txt"), "README.txt"), (lic if os.path.isfile(lic) else os.path.join(ROOT, "LICENSE"), "LICENSE.txt")):
        with open(os.path.join(out, name), "w", encoding="ascii", newline="\r\n") as f:   # (for Notepad)
            f.write(open(src, encoding="ascii").read())
    tree(os.path.join(HERE, "window", "page.html"), os.path.join(app, "window", "page.html"))
    window(out)
    # the version Nativ stamps a build with: it changes with anything the game's program is made from
    h = hashlib.sha1()
    for r, p in sorted(files_of(n)):
        if r.startswith(("runtime/", "recompiler/", "packs/", "third_party/", "pipeline/")):
            h.update(r.encode() + b"\0" + open(p, "rb").read())
    open(os.path.join(n, "version.txt"), "w", newline="\n").write("vk3-%s-%s\n" % (VERSION, h.hexdigest()[:10]))
    t = hashlib.sha1()
    for top in ("translation", "vk3"):
        for r, p in sorted(files_of(os.path.join(app, top))):
            t.update(r.encode() + b"\0" + open(p, "rb").read())
    c = hashlib.sha1()
    for r, p in sorted(files_of(os.path.join(app, "core"))):
        c.update(r.encode() + b"\0" + open(p, "rb").read())
    # the version, then what tells two makes of it apart: the translation, Nativ with our pack, our own code
    open(mark, "w", newline="\n").write("%s\n%s\n%s\n%s\n" % (VERSION, t.hexdigest()[:10], h.hexdigest()[:10], c.hexdigest()[:10]))
    # what belongs to this version: the installer takes away files an older one left when it was unpacked over it
    names = sorted(r for r, _ in files_of(app)) + ["files.txt"]
    open(os.path.join(app, "files.txt"), "w", encoding="utf-8", newline="\n").write("".join(x + "\n" for x in names))
    bad = check(out)
    if bad:
        sys.exit("game or firmware files in the result:\n  " + "\n  ".join(bad[:20]))
    ours = [r for r, p in files_of(out) if not r.startswith("app/python/") and os.path.getsize(p) < 30e6 and notes(p)]
    if ours:   # what a player gets is in English only
        sys.exit("our working notes (Russian) in the result:\n  " + "\n  ".join(ours[:20]))
    if 'REPO = ""' in open(os.path.join(HERE, "core", "common.py"), encoding="utf-8").read():
        print("NOT FOR A RELEASE: core/common.py REPO is empty (the project page, reports and the update check are off)")
    size = sum(os.path.getsize(p) for _, p in files_of(app))
    print("made %s: version %s, %d files, %.0f MB" % (out, VERSION, sum(1 for _ in files_of(app)), size / 1e6))
    if "--zip" in argv or "--release" in argv:
        z = os.path.join(os.path.dirname(out), "Valhalla-Knights-3-GOLD-PC-%s-Windows-x64.zip" % VERSION)
        if os.path.exists(z):
            os.remove(z)
        subprocess.run([os.path.join(SEVEN, "7z.exe"), "a", "-tzip", "-mx=7", "-bso0", "-bsp0", z, NAME + ".exe", "vk3setup.cmd", "README.txt", "LICENSE.txt", "recomplauncher.json", "app"], cwd=out, check=True)
        print("packed %s: %.0f MB" % (z, os.path.getsize(z) / 1e6))
    if "--release" in argv:
        with open(RELEASES, "a", encoding="ascii", newline="\n") as f:
            f.write(" ".join(open(mark).read().split()) + "\n")
        print("released: commit installer/releases.txt; on GitHub the tag is v%s" % VERSION)


if __name__ == "__main__":
    main(sys.argv[1:])
