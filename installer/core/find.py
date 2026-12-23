"""What the player's folders and archives hold: the game, its update, DLC, licences, the firmware file -- by content, never
by name -- at any depth, also in .zip / .vpk / .7z / .rar (and archives inside those). Nothing is written beside the
player's files; archives inside archives are unpacked into the installer's own temporary folder.

scan(paths, tmp) -> Found. An Item names where it is: `path` (a file or folder on the disk) and `inner` (the folder or file
inside the archive `path`, "" for its top; None: not in an archive).
"""
import dataclasses
import hashlib
import os
import re
import struct
import subprocess

from vitadecrypt import pkg as PKG
from vitadecrypt import rif as RIF
from vitadecrypt import sfo as SFO

from common import HERE, NOWIN, TITLE, lp, nolp

SEVEN = os.path.join(os.path.dirname(HERE), "7zip", "7z.exe")
ARCHIVES = (".zip", ".vpk", ".7z", ".rar", ".001")
SKIP_DIRS = {"$recycle.bin", "system volume information", "$windows.~bt", "windows.old"}
RECALL = 0x400000 | 0x1000   # a file kept in the cloud: reading it would download it
KINDS = {"gd": "game", "gp": "update", "ac": "dlc", "gda": "game", "gdc": "game"}
PKG_KINDS = {"app": "game", "patch": "update", "dlc": "dlc"}
EDITIONS = {   # the other releases of the game: not what is needed, but worth naming
    "PCSE00244": "Valhalla Knights 3, the US version",
    "PCSB00432": "Valhalla Knights 3, the European version",
    "PCSG00076": "Valhalla Knights 3, the first Japanese version (not GOLD)",
}
GAME_VERSION, UPDATE_VERSION, FIRMWARE_VERSION = "1.00", "1.05", "3.74"
FAKE_AID = 0x0123456789ABCDEF   # a licence that works away from its console (NoNpDrm)
CID = re.compile(r"^[A-Z]{2}\d{4}-([A-Z]{4}\d{5})_\d\d-([A-Za-z0-9_]{1,16})$")
HEAD = 1 << 22   # of a package inside an archive: its header and param.sfo


@dataclasses.dataclass
class Item:
    kind: str                 # game | update | dlc | firmware | licence | dump (a kind of copy we cannot use) | archive (one that would not open)
    form: str = ""            # folder | pkg | pup | file
    title: str = ""
    version: str = ""
    name: str = ""
    cid: str = ""
    path: str = ""
    inner: str | None = None
    size: int = 0
    licence: str = ""         # yes: its own beside it | "" none
    problem: str = ""         # why it cannot be used, for the player
    note: str = ""
    data: bytes = dataclasses.field(default=b"", repr=False)   # a licence's 512 bytes

    def where(self):
        return self.path if self.inner is None else self.path + (" > " + self.inner.replace("/", "\\") if self.inner else "")

    def ref(self):
        """how a path on the command line names it (find.at reads it back)"""
        return self.path if self.inner is None else self.path + "|" + self.inner

    def public(self):
        return {k: v for k, v in dataclasses.asdict(self).items() if k != "data"} | {"where": self.where(), "ref": self.ref()}


class ArchiveError(Exception):
    pass


def seven(args, **kw):
    # (a wrong password given at once: an archive with one fails instead of asking)
    return subprocess.Popen([SEVEN, *args, "-p-", "-y", "-sccUTF-8", "-scsUTF-8", "-bd"], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                            stderr=subprocess.PIPE, creationflags=NOWIN, **kw)


def why(err, out=b""):
    t = (err + out).decode("utf-8", "replace")
    if "password" in t.lower():
        return "the archive has a password: unpack it yourself first"
    if "Missing volume" in t or "Unexpected end" in t:
        return "a part of the archive is missing, or its download was not finished"
    return "the archive is damaged or not complete"


def listing(arc):
    """[(name, size, is folder)] of an archive, in its order"""
    p = seven(["l", "-slt", "-ba", nolp(arc)])
    out, err = p.communicate()
    if p.returncode > 1:
        raise ArchiveError(why(err, out[-2000:]))
    rows, cur = [], {}
    for line in out.decode("utf-8", "replace").split("\n") + ["Path = "]:
        k, eq, v = line.rstrip("\r").partition(" = ")
        if not eq and line.rstrip("\r").endswith(" ="):
            k, v = line.rstrip("\r")[:-2], ""
        if k == "Path":
            if cur.get("Path"):
                d = cur.get("Folder") == "+" or cur.get("Attributes", "").startswith("D")
                if cur.get("Encrypted") == "+":
                    raise ArchiveError("the archive has a password: unpack it yourself first")
                rows.append((cur["Path"].replace("\\", "/"), int(cur.get("Size") or 0), d))
            cur = {}
        cur[k] = v
    return rows


def _names(tmp, names):
    os.makedirs(lp(tmp), exist_ok=True)
    f = os.path.join(tmp, "names.txt")
    with open(lp(f), "w", encoding="utf-8", newline="\n") as o:
        o.write("\ufeff" + "".join(n.replace("/", "\\") + "\n" for n in names))
    return f


def read_files(arc, rows, tmp):
    """the content of small files of an archive: {name: bytes}. 7-Zip writes them one after another, in the archive's order"""
    if not rows:
        return {}
    p = seven(["e", "-so", "-spd", nolp(arc), "-i@" + _names(tmp, [r[0] for r in rows])])
    out, err = p.communicate()
    if p.returncode > 1 or len(out) != sum(r[1] for r in rows):
        raise ArchiveError(why(err))
    res, at = {}, 0
    for n, size, _ in rows:
        res[n] = out[at:at + size]
        at += size
    return res


def read_head(arc, name, tmp, n):
    p = seven(["e", "-so", "-spd", nolp(arc), "-i@" + _names(tmp, [name])])
    head = p.stdout.read(n)
    p.kill()
    p.communicate()
    return head


def unpack(arc, inner, dst, tick=None):
    """one folder (or file) of an archive, or all of it (""), into dst"""
    p = seven(["x", "-spd", nolp(arc), "-o" + nolp(dst), "-bsp1", "-bso0"] + (["-i@" + _names(dst + ".names", [inner])] if inner else []))
    buf = b""
    while True:
        b = p.stdout.read(64)
        if not b:
            break
        buf = (buf + b)[-200:]
        m = re.findall(rb"(\d+)%", buf)
        if m and tick:
            tick(int(m[-1]) / 100)
    err = p.stderr.read()
    if p.wait() > 1:
        raise ArchiveError("there is not enough space on the disk" if b"enough space" in err else why(err))


def title_of(cid, tid=""):
    m = CID.match(cid or "")
    return tid or (m.group(1) if m else "")


def from_sfo(data):
    i = SFO.get_app_info(SFO.parse_sfo(data))
    return Item(KINDS.get(i.category, "other"), "folder", title_of(i.content_id, i.title_id), i.app_version, i.title, i.content_id)


def from_pkg(read, size):
    i = PKG._head(read, size)[0]
    return Item(PKG_KINDS.get(i.kind, "other"), "pkg", title_of(i.content_id, i.title_id), i.app_version, i.title, i.content_id, size=size)


def from_pup(head, size):
    v, = struct.unpack_from("<I", head, 0x10)
    it = Item("firmware", "pup", version=f"{(v >> 24) & 0xff:x}.{(v >> 16) & 0xff:02x}", name="PS Vita firmware", size=size)
    # the table of its parts: the furthest end of one is the file's size (sceutils' format: from 0x80, 32 bytes each)
    n, = struct.unpack_from("<I", head, 0x18) if len(head) >= 0x1c else (0,)
    ends = [sum(struct.unpack_from("<QQ", head, 0x80 + 32 * k + 8)) for k in range(min(n, 200)) if len(head) >= 0x80 + 32 * k + 24]
    if ends and max(ends) > size:
        it.problem = "The firmware file is not complete: download it again."
    return it


def from_licence(data):
    try:
        rif = RIF.licence_bytes(data)
        i = RIF.parse_rif(rif)
    except Exception:
        return None
    if not CID.match(i.content_id):
        return None
    it = Item("licence", "file", i.title_id, cid=i.content_id, data=rif)
    if i.aid != FAKE_AID:
        it.problem = "This licence is bound to a console. Start the game once on the Vita with the NoNpDrm plugin, then copy the new one."
    return it


def licence_name(n, size):
    low = n.lower()
    return size in (512, 1024) or (40 < size < 4096 and low.endswith((".txt", ".zrif", ".rif", ".bin")))


class Found:
    def __init__(self):
        self.items, self.seen, self.files, self.wrong = [], set(), 0, []
        self.notes = []   # what could not be read, for the log

    def add(self, it, path, inner=None):
        it.path, it.inner = nolp(path), inner
        key = (it.path.lower(), it.inner)
        if key not in self.seen:
            self.seen.add(key)
            self.items.append(it)
        return it


def _checked(it):
    """what is wrong with a copy we recognised, said for the player"""
    if it.problem or it.kind in ("licence", "archive", "dump", "firmware"):
        if it.kind == "firmware" and not it.problem and it.version != FIRMWARE_VERSION:
            it.problem = f"This is firmware {it.version}. Version {FIRMWARE_VERSION} is needed."
        return it
    if it.title in EDITIONS:
        what = {"update": "the update for ", "dlc": "DLC for "}.get(it.kind, "")
        it.problem = f"This is {what}{EDITIONS[it.title]} ({it.title}). The Japanese GOLD is needed: {TITLE}."
    elif it.title != TITLE:
        it.problem = f"This is another game: {it.name or it.title} ({it.title})."
    elif it.kind == "game" and it.version not in (GAME_VERSION, UPDATE_VERSION):
        it.problem = f"This is version {it.version} of the game. Version {GAME_VERSION} is needed."
    elif it.kind == "update" and it.version != UPDATE_VERSION:
        it.problem = f"This is update {it.version}. Update {UPDATE_VERSION} is needed."
    return it


def _folder(found, d, names):
    """d has a sce_sys folder: a copied game, update or DLC"""
    try:
        with open(os.path.join(d, "sce_sys", "param.sfo"), "rb") as f:
            it = from_sfo(f.read())
    except Exception:
        return False
    low = {n.lower() for n in names}
    if it.kind in ("game", "update"):
        if os.path.exists(os.path.join(d, "sce_module", "steroid.suprx")) or "mai_moe" in low:
            it.problem = "This copy was made with Vitamin or MaiDumpTool, which change the game. A NoNpDrm copy is needed."
        elif "eboot.bin" not in low:
            it.problem = "This copy is not complete: eboot.bin is missing."
    found.add(_checked(it), d)
    wb = os.path.join(d, "sce_sys", "package", "work.bin")
    if os.path.isfile(wb):
        with open(wb, "rb") as f:
            lic = from_licence(f.read())
        if lic and lic.cid == it.cid:
            it.licence, it.data = "" if lic.problem else "yes", lic.data
            if lic.problem:
                it.note = lic.problem
        if lic and (lic.problem or lic.cid != it.cid):   # (kept apart: Parts.why says what is wrong with it)
            found.add(lic, wb)
    return True


def _file(found, p, size, attrs, tmp, depth, explicit=False):
    low = p.lower()
    known = low.endswith((".pkg", ".pup") + ARCHIVES)
    if not explicit and attrs & RECALL and not known:
        return
    try:
        if not (known or explicit or size > 1 << 20 or licence_name(low, size)):
            return
        with open(p, "rb") as f:
            head = f.read(16)
            if head[:4] == b"\x7fPKG":
                def read(o, n):
                    f.seek(o)
                    return f.read(n)
                it = from_pkg(read, size)
                total, = struct.unpack(">Q", read(0x18, 8))
                if total > size:
                    it.problem = "The file is not complete: copy or download it again."
                found.add(_checked(it), p)
            elif head[:5] == b"SCEUF":
                f.seek(0)
                found.add(_checked(from_pup(f.read(0x2000), size)), p)
            elif head[:4] == b"PSV\0":
                found.add(Item("dump", "file", problem="This is a cartridge image (.psv), which is not supported. A NoNpDrm copy (a folder or .zip) is needed."), p)
            elif head[:4] in (b"PK\3\4", b"Rar!") or head[:6] == b"7z\xbc\xaf\x27\x1c" or low.endswith(".001"):
                if low.endswith((".docx", ".xlsx", ".pptx", ".jar", ".apk", ".epub", ".odt")) or re.search(r"\.(part0*([2-9]|1\d)|part0*[2-9]\d+)\.rar$", low):
                    return
                _archive(found, p, tmp, depth)
            elif size <= 4096:
                f.seek(0)
                it = from_licence(f.read())
                if it:
                    found.add(it, p)
            elif low.endswith((".zip", ".vpk", ".7z", ".rar")):
                raise ArchiveError(why(b""))
    except ArchiveError as e:
        found.add(Item("archive", "file", problem=f"{os.path.basename(p)}: {e}."), p)
    except (OSError, ValueError, struct.error, IndexError) as e:
        found.notes.append(f"not read: {nolp(p)}: {e!r}")
        if low.endswith((".pkg", ".pup")):
            found.add(Item("archive", "file", problem=f"{os.path.basename(p)} cannot be read: {'it is damaged or not a PS Vita file' if not isinstance(e, OSError) else e.strerror}."), p)


def _archive(found, arc, tmp, depth):
    rows = listing(arc)
    files = [r for r in rows if not r[2]]
    if any(r[0].lower().endswith("sce_module/steroid.suprx") or "/mai_moe/" in "/" + r[0].lower() for r in files):
        found.add(Item("dump", "folder", problem="This copy was made with Vitamin or MaiDumpTool, which change the game. A NoNpDrm copy is needed."), arc, "")
        return
    roots = {r[0][:-len("sce_sys/param.sfo")].rstrip("/") for r in files if ("/" + r[0]).lower().endswith("/sce_sys/param.sfo")}
    inside = lambda n: any(not t or n.startswith(t + "/") for t in roots)
    small = [r for r in files if ("/" + r[0]).lower().endswith("/sce_sys/param.sfo") or ("/" + r[0]).lower().endswith("/sce_sys/package/work.bin")
             or (not inside(r[0]) and licence_name(r[0], r[1]))]
    data = read_files(arc, small, tmp)
    names = {r[0].lower() for r in files}
    for t in sorted(roots):
        pre = t + "/" if t else ""
        at = {k.lower(): v for k, v in data.items() if k.startswith(pre)}
        try:
            it = from_sfo(at[pre.lower() + "sce_sys/param.sfo"])
        except Exception:
            continue
        it.size = sum(r[1] for r in files if r[0].startswith(pre))
        if it.kind in ("game", "update") and pre.lower() + "eboot.bin" not in names:
            it.problem = "This copy is not complete: eboot.bin is missing."
        found.add(_checked(it), arc, t)
        wb = at.get(pre.lower() + "sce_sys/package/work.bin")
        lic = from_licence(wb) if wb else None
        if lic and lic.cid == it.cid:
            it.licence, it.data = "" if lic.problem else "yes", lic.data
            it.note = lic.problem
        if lic and (lic.problem or lic.cid != it.cid):
            found.add(lic, arc, pre + "sce_sys/package/work.bin")
    for n, size, _ in files:
        if inside(n):
            continue
        low = n.lower()
        if n in data:
            it = from_licence(data[n])
            if it:
                found.add(it, arc, n)
        elif low.endswith((".pkg", ".pup")):
            head = read_head(arc, n, tmp, min(size, HEAD))
            try:
                it = from_pkg(lambda o, k: head[o:o + k], size) if head[:4] == b"\x7fPKG" else from_pup(head, size) if head[:5] == b"SCEUF" else None
            except (ValueError, struct.error, IndexError):
                it = Item("archive", "file", problem=f"{n} cannot be read: it is damaged or not a PS Vita file.")
            if it:
                found.add(_checked(it), arc, n)
        elif low.endswith((".zip", ".vpk", ".7z", ".rar")) and depth < 3:
            d = os.path.join(tmp, hashlib.sha1(f"{nolp(arc)}|{n}|{size}|{os.path.getmtime(arc)}".encode("utf-8", "surrogatepass")).hexdigest()[:12])
            if not os.path.isdir(lp(d)):
                unpack(arc, n, d + ".new")
                os.rename(lp(d + ".new"), lp(d))
            for q, _, fs in os.walk(lp(d)):
                for f in fs:
                    p = os.path.join(q, f)
                    _file(found, p, os.path.getsize(p), 0, tmp, depth + 1)


def scan(paths, tmp, tick=None, skip=()):
    """every part under the paths (files or folders, or an Item's ref "archive|inside")"""
    found = Found()
    done = set()
    skip = {os.path.normcase(os.path.abspath(s)) for s in skip}
    for path in paths:
        arc, bar, inner = path.partition("|")
        top = os.path.abspath(arc)
        if bar or os.path.isfile(lp(top)):
            if not os.path.isfile(lp(top)):
                found.wrong.append(arc)
                continue
            sub = Found()
            _file(sub, lp(top), os.path.getsize(lp(top)), 0, tmp, 0, explicit=True)
            for it in sub.items:
                if not bar or it.inner == inner:
                    found.add(it, it.path, it.inner)
            continue
        if not os.path.isdir(lp(top)):
            found.wrong.append(path)
            continue
        todo = [lp(top)]
        while todo:
            d = todo.pop()
            try:
                st = os.stat(d)
                if (st.st_dev, st.st_ino) in done or os.path.normcase(nolp(d)) in skip:
                    continue
                done.add((st.st_dev, st.st_ino))   # (a folder reached twice, or a link back up)
                entries = sorted(os.scandir(d), key=lambda e: e.name)
            except OSError as e:
                found.notes.append(f"folder not read: {nolp(d)}: {e.strerror}")
                continue
            if tick:
                tick(nolp(d))
            names = [e.name for e in entries]
            if any(n.lower() == "sce_sys" for n in names) and _folder(found, d, names):
                continue
            for e in entries:
                try:
                    if e.is_dir():
                        if e.name.lower() not in SKIP_DIRS:
                            todo.append(e.path)
                    else:
                        s = e.stat()
                        found.files += 1
                        _file(found, e.path, s.st_size, getattr(s, "st_file_attributes", 0), tmp, 0)
                except OSError as x:
                    found.notes.append(f"not read: {nolp(e.path)}: {x.strerror}")
    return found


class Parts:
    """a scan sorted into what an install takes: one list for each part, the usable ones first"""

    def __init__(self, items, kept=()):
        self.licences = {i.cid: i.data for i in items if i.kind == "licence" and not i.problem} | {
            i.cid: i.data for i in items if i.data and i.licence == "yes"}
        have = set(self.licences) | set(kept)
        self.bound = {i.cid for i in items if i.kind == "licence" and i.problem}
        self.foreign = [i for i in items if i.kind == "licence" and not i.problem and i.title != TITLE]
        ok = lambda k: [i for i in items if i.kind == k and not i.problem]
        self.games, self.updates, self.firmware = ok("game"), ok("update"), ok("firmware")
        self.dlc, self.others = {}, [i for i in items if i.problem and i.kind != "licence"]
        for i in ok("dlc"):
            i.licence = "yes" if i.cid in have else ""
            old = self.dlc.get(i.cid)
            if old is None or (i.licence and not old.licence):
                self.dlc[i.cid] = i
        for i in self.games:   # (a copy decrypted already, Vita3K's, may do without one)
            i.licence = "yes" if i.cid in have else "plain" if i.form == "folder" and i.inner is None and not os.path.exists(lp(os.path.join(i.path, "sce_pfs"))) else ""
        # the game with the update already put in (Vita3K keeps it so): both parts at once
        self.merged = [i for i in self.games if i.version == UPDATE_VERSION]
        self.games = [i for i in self.games if i.version != UPDATE_VERSION]
        self.us = [i for i in items if i.kind == "game" and i.title == "PCSE00244"]

    def why(self, cid):
        """more about a licence that was not found: one was, but it will not do"""
        if cid in self.bound:
            return " The one found is bound to a console. Start the game once on the Vita with the NoNpDrm plugin, then copy the new one."
        if self.foreign:
            i = self.foreign[-1]   # (the last one given)
            return f" The one found is for {EDITIONS.get(i.title, 'another game')} ({i.title}): {i.where()}"
        return ""
