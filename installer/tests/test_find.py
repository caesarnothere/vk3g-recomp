"""The finder on made-up copies (no game files): python -I -X utf8 installer/tests/test_find.py <a folder made by make.py> <empty temp folder>"""
import os
import struct
import subprocess
import sys
import zipfile

DIST, TMP = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
sys.path.insert(0, os.path.join(DIST, "app", "core"))
import common  # noqa: E402,F401
import find  # noqa: E402
from vitadecrypt import rif, sfo  # noqa: E402

GAME = "JP0507-PCSG00307_00-RELEASE000000000"
bad = 0


def ok(name, cond, got=""):
    global bad
    bad += not cond
    print(("ok    " if cond else "FAIL  ") + name + ("" if cond else f"   {got}"))


def make_sfo(cat, cid, ver="01.00", title="テスト"):
    return sfo.build_sfo({"APP_VER": ver, "CATEGORY": cat, "CONTENT_ID": cid, "TITLE": title, "TITLE_ID": cid[7:16]})


def lic(cid, aid=find.FAKE_AID):
    return rif.build_rif(cid, b"k" * 16, aid=aid)


def copy(cat, cid, ver="01.00", work=True, eboot=True):
    f = {"sce_sys/param.sfo": make_sfo(cat, cid, ver), "sce_pfs/files.db": b"x" * 100}
    if work:
        f["sce_sys/package/work.bin"] = lic(cid)
    if eboot and cat != "ac":
        f["eboot.bin"] = b"e" * 3000
    return f


def put(top, files):
    for n, b in files.items():
        p = common.lp(os.path.join(TMP, top, *n.split("/")))
        os.makedirs(os.path.dirname(p), exist_ok=True)
        open(p, "wb").write(b)
    return os.path.join(TMP, top)


def zipped(name, files, raw=False):
    p = os.path.join(TMP, name)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    with zipfile.ZipFile(p, "w", zipfile.ZIP_DEFLATED) as z:
        for n, b in files.items():
            z.writestr(n, b)
    if raw:   # an old archiver's names: Shift-JIS bytes, not marked as anything
        b = open(p, "rb").read()
        for u in ("ゲーム".encode(), ):
            sj = "ゲーム".encode("cp932")
            b = b.replace(u, sj + b"___"[:len(u) - len(sj)])
        # the UTF-8 mark (bit 11) off in both headers
        out = bytearray(b)
        for mark, at in ((b"PK\3\4", 6), (b"PK\1\2", 8)):
            i = out.find(mark)
            while i >= 0:
                out[i + at + 1] &= ~8
                i = out.find(mark, i + 4)
        open(p, "wb").write(out)
    return p


def scan(*paths):
    f = find.scan(paths, os.path.join(TMP, "scan-tmp"))
    return f, find.Parts(f.items)


under = lambda pre, files: {pre + k: v for k, v in files.items()}
dlc = lambda n: f"JP0507-PCSG00307_00-DLCPACK{n:09}"

d = put("a deep/1/2/3/4/5/6/7/8/9/10/παιχνίδι & é 测试", copy("gd", GAME))
f, p = scan(os.path.join(TMP, "a deep"))
ok("a folder 12 levels down, any letters", len(p.games) == 1 and p.games[0].licence == "yes", f.items)
put("long/" + "/".join(["очень длинное имя папки " + str(i) * 20 for i in range(9)]), copy("gp", GAME, "01.05", work=False))
f, p = scan(os.path.join(TMP, "long"))
ok("a path longer than 260", len(p.updates) == 1 and len(p.updates[0].path) > 260, f.items)

z = zipped("b/all.zip", {**under("ゲーム/app/PCSG00307/", copy("gd", GAME)), **under("ゲーム/patch/PCSG00307/", copy("gp", GAME, "01.05", work=False)),
                         **under("ゲーム/addcont/a/", copy("ac", dlc(1))), **under("ゲーム/addcont/b/", copy("ac", dlc(2), work=False))}, raw=True)
f, p = scan(z)
ok("a .zip with Shift-JIS names", (len(p.games), len(p.updates), len(p.dlc)) == (1, 1, 2), f.items)
ok("DLC without a licence is marked", [i.licence for i in p.dlc.values()] == ["yes", ""], p.dlc)
if p.games:
    out = os.path.join(TMP, "out1")
    find.unpack(z, p.games[0].inner, out)
    got = [q for q, ds, _ in os.walk(out) if "sce_sys" in ds]
    ok("only that folder comes out of it", len(got) == 1 and os.path.getsize(os.path.join(got[0], "eboot.bin")) == 3000, got)
    f, p = scan(p.games[0].ref())
    ok("the same part named by archive|folder", len(f.items) == 1 and len(p.games) == 1, f.items)

z = zipped("c/top.vpk", copy("gd", GAME))
f, p = scan(z)
ok("a .vpk with the game at its top", len(p.games) == 1 and p.games[0].inner == "", f.items)
inner = open(z, "rb").read()
f, p = scan(zipped("d/outer.zip", {"x/one.zip": inner, "x/dlc.rif": lic(dlc(3)), **under("dlc 3/", copy("ac", dlc(3), work=False))}))
ok("an archive in an archive, and a licence beside its DLC", len(p.games) == 1 and [i.licence for i in p.dlc.values()] == ["yes"], f.items)
for ext in ("7z",):
    s = put("e src", under("PCSG00307/", copy("gd", GAME)))
    subprocess.run([find.SEVEN, "a", "-bso0", os.path.join(TMP, "e." + ext), "PCSG00307"], cwd=s, check=True)
    f, p = scan(os.path.join(TMP, "e." + ext))
    ok("a ." + ext, len(p.games) == 1 and p.games[0].licence == "yes", f.items)
    subprocess.run([find.SEVEN, "a", "-bso0", "-psecret", os.path.join(TMP, "locked." + ext), "PCSG00307"], cwd=s, check=True)
    subprocess.run([find.SEVEN, "a", "-bso0", "-psecret", "-mhe=on", os.path.join(TMP, "locked2." + ext), "PCSG00307"], cwd=s, check=True)
    f, p = scan(os.path.join(TMP, "locked." + ext), os.path.join(TMP, "locked2." + ext))
    ok("with a password: said so", len(p.others) == 2 and all("password" in i.problem for i in p.others), f.items)
open(os.path.join(TMP, "half.zip"), "wb").write(inner[:len(inner) // 2])
f, p = scan(os.path.join(TMP, "half.zip"))
ok("a half-downloaded .zip: said so", len(p.others) == 1 and p.others[0].kind == "archive", f.items)

z = put("zrif", {"licence.txt": rif.encode_zrif(lic(GAME)).encode(), "bound.rif": lic(dlc(9), 0x1234)})
f, p = scan(z)
ok("a zRIF line in a text file", GAME in p.licences, f.items)
ok("a licence bound to a console is not used", dlc(9) not in p.licences and dlc(9) in p.bound, f.items)

ALIEN = "JP0000-PCSG00999_00-RELEASE000000000"
wrong = copy("gd", GAME) | {"sce_sys/package/work.bin": lic(ALIEN)}
for name, at in (("a folder", put("wrong licence", wrong)), ("a .zip", zipped("wrong licence.zip", {"app/" + k: v for k, v in wrong.items()}))):
    f, p = scan(at)
    ok(f"another game's licence inside the copy, {name}: said so", not p.games[0].licence and "another game (PCSG00999)" in p.why(GAME), f.items)
f, p = scan(put("no licence", copy("gd", GAME, work=False)), put("alien", {"work.bin": lic(ALIEN)}))
ok("another game's licence given apart: said so", not p.games[0].licence and "another game (PCSG00999)" in p.why(GAME), f.items)
f, p = scan(put("bound beside", copy("gd", GAME) | {"sce_sys/package/work.bin": lic(GAME, 0x1234)}))
ok("a licence bound to a console inside the copy: said so", not p.games[0].licence and "bound to a console" in p.why(GAME), f.items)
f, p = scan(put("both", copy("gd", GAME)), os.path.join(TMP, "alien"))
ok("the right licence with another game's beside it", p.games[0].licence == "yes", f.items)

for cid, word in (("UP0000-PCSE00244_00-X", "US"), ("EP0000-PCSB00432_00-X", "European"), ("JP0507-PCSG00076_00-X", "not GOLD"), ("JP0000-PCSG00999_00-X", "another game")):
    cid = cid[:-1] + "RELEASE000000000"
    f, p = scan(put("ed " + cid[7:16], copy("gd", cid)))
    ok("named: " + word, not p.games and len(p.others) == 1 and word in p.others[0].problem, f.items)
f, p = scan(put("v", copy("gp", GAME, "01.03", work=False)))
ok("an older update: said so", not p.updates and "1.05" in p.others[0].problem, f.items)
f, p = scan(put("m", copy("gd", GAME, "01.05")))
ok("a game with the update in it", len(p.merged) == 1 and not p.games, f.items)
f, p = scan(put("n", copy("gd", GAME, eboot=False)))
ok("a copy without eboot.bin: said so", not p.games and "eboot.bin" in p.others[0].problem, f.items)
f, p = scan(put("s", {**copy("gd", GAME), "sce_module/steroid.suprx": b"x"}))
ok("a Vitamin copy: said so", not p.games and "Vitamin" in p.others[0].problem, f.items)
f, p = scan(put("psv", {"game.psv": b"PSV\0" + b"\0" * (2 << 20)}))
ok("a .psv: said so", "cartridge" in p.others[0].problem, f.items)
f, p = scan(put("t1", copy("gd", GAME)), put("t2", copy("gd", GAME)), os.path.join(TMP, "t1"))
ok("two copies, one of them named twice", len(p.games) == 2, f.items)
f, p = scan(put("nd", under("x/", copy("ac", "JP0507-PCSG00307_00-NEWPACK000000099"))))
ok("a DLC we have no name for", len(p.dlc) == 1, f.items)


def pup(ver, size, end):
    h = bytearray(0x400)
    h[:5] = b"SCEUF"
    struct.pack_into("<I", h, 0x10, ver)
    struct.pack_into("<I", h, 0x18, 1)
    struct.pack_into("<QQQ", h, 0x80, 1, 0x400, end - 0x400)
    return bytes(h) + b"\0" * (size - 0x400)


f, p = scan(put("fw1", {"any name.bin": pup(0x03740011, 2 << 20, 2 << 20)}))
ok("firmware 3.74 under another name", len(p.firmware) == 1, f.items)
f, p = scan(put("fw2", {"PSVUPDAT.PUP": pup(0x03650011, 5000, 5000)}))
ok("another firmware: which one it is", not p.firmware and "3.65" in p.others[0].problem, f.items)
f, p = scan(put("fw3", {"PSVUPDAT.PUP": pup(0x03740011, 5000, 90000)}))
ok("firmware not downloaded to the end", not p.firmware and "not complete" in p.others[0].problem, f.items)
os.makedirs(os.path.join(TMP, "loop"), exist_ok=True)
import _winapi  # noqa: E402
if not os.path.isjunction(os.path.join(TMP, "loop", "back")):
    _winapi.CreateJunction(os.path.join(TMP, "loop"), os.path.join(TMP, "loop", "back"))
f, p = scan(os.path.join(TMP, "loop"))
ok("a folder that links back to itself", not f.items)
os.rmdir(os.path.join(TMP, "loop", "back"))
print("failed: %d" % bad)
sys.exit(bool(bad))
