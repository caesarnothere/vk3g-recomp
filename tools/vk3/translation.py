"""The English translation as our own text data, applied to the player's own dump of the game.

    python -I tools/vk3/translation.py apply <app0> <patch0> <translation dir> <out dir>
    python -I tools/vk3/translation.py pack-header <translation dir> <packs/PCSG00307/tr_eboot.h>

The repository can never hold game files, so the translation lives in `translation/en/` as JSON: one file per game
file (`Data/Msg/Msg.xbb.json`, `Data/Parameter/ItemDataTable.pp.json`, ...). `apply` reads the player's 1.05 dump
(patch0 over app0) and writes the translated game files; a line is replaced only when the Japanese it replaces has
the CRC32 recorded with it, so another game version or an already patched file is never mistranslated.

JSON layout (UTF-8):
  {"kind": "msg", "blocks": {block: {label: {"jp": crc32 of the Japanese text, "fields": [record fields]}}}}
      a message record is rebuilt whole from "fields" (some lines carry the US release's extra fields);
      our own lines (tr_table.py) are {"jp": crc32, "text": English}: only the message changes;
      in the two kinds below our own entries carry a third element, 1;
  {"kind": "eboot", "strings": {"vaddr hex": ["crc32 hex", English]}}: strings of the program (decrypted eboot.bin.elf),
      written in place over the Japanese (NUL-padded; never longer);
  {"kind": "table", "tables": {table ("" for a .pp file): {"key": column or null,
      "records": {key value (or 1.05 index when null): {column: ["crc32 hex", English]}}}}}
      only the text columns of the 1.05 record change.
"""
import json
import os
import re
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import xbb  # noqa: E402
from xbb import build_record, label_of  # noqa: E402

MSG = "Data/Msg/Msg.xbb"
TABLES = ["Data/Menu/StringData/MenuStringDataTable.pp", "Data/Parameter/CharMakeAppList.pp", "Data/Parameter/JobParam.xbb",
          "Data/Parameter/LoadingTutorialParamTable.pp", "Data/Parameter/StaffRollParam.pp",
          "Data/Parameter/TribeParamTable.pp", "Data/Parameter/DLCParam.pp", "Data/Parameter/EnemyParam.xbb",
          "Data/Parameter/EnemyPartyParam.xbb", "Data/Parameter/ItemDataTable.pp", "Data/Parameter/NPCList.pp",
          "Data/Parameter/QuestDataTable.pp", "Data/Parameter/SkillData.xbb", "Data/Parameter/TutorialParam.pp",
          "Data/Parameter/GashaponPlaceData.pp"]


def crc(s):
    return "%08x" % zlib.crc32(s.encode("utf-8", "surrogateescape"))


def game_file(app0, patch0, rel):
    for root in (patch0, app0):
        p = os.path.join(root, *rel.split("/"))
        if os.path.exists(p):
            return open(p, "rb").read()
    raise FileNotFoundError(rel)


def tables_of(data):
    """[(table name, PAPA bytes)]: the file itself ("") or the PAPA entries of an XBB pack."""
    if data[:4] == b"PAPA":
        return [("", data)]
    return [(e["name"], e["data"]) for e in xbb.read(data) if e["data"][:4] == b"PAPA"]


EBOOT = "eboot.bin.elf"
SPEC = r"%[-+ #0]*\d*(?:\.\d+)?(?:hh|h|ll|l|z)?[diouxXcsfeEgGp]"


def elf_segments(elf):
    import struct
    ph = struct.unpack_from("<I", elf, 0x1c)[0]
    n = struct.unpack_from("<H", elf, 0x2c)[0]
    return [struct.unpack_from("<IIIIIIII", elf, ph + 32 * i) for i in range(n)]   # type, off, vaddr, paddr, filesz...


def apply_eboot(elf, doc, stats):
    elf = bytearray(elf)
    seg = elf_segments(bytes(elf))
    for va, (jp, en, *_) in doc["strings"].items():
        va = int(va, 16)
        off = next((sg[1] + va - sg[2] for sg in seg if sg[2] <= va < sg[2] + sg[4]), None)
        end = elf.index(b"\0", off) if off is not None else None
        b = en.encode("utf-8")
        if off is None or crc(elf[off:end].decode("utf-8", "surrogateescape")) != jp or len(b) > end - off:
            stats["skipped"] += 1
            continue
        elf[off:end] = b + b"\0" * (end - off - len(b))
        stats["applied"] += 1
    return bytes(elf)


# ---------------------------------------------------------------- apply to a dump

WIN = "<FUKI_SYSTEM_WINDOW>"
PAGE_HEAD = re.compile(r"\A(?:<(?:NAME_|FUKI_|VOICE|STORY_|SPEED_|QUAKE|NOT_CHANGE|HOLD|WAIT)[^<>]*>|\r\n)*")
WIN_LINES = 5


def set_low(jp, en):
    """A message of the system window stands as low as the Japanese one: the lines holding only a full-width space, which
    the Japanese starts a page with, go before the English too (a plain empty line at the top takes no room in the game)."""
    if not jp.startswith(WIN) or "\u3000\n" not in jp:
        return en
    jps, ens = (re.split(r"([\r\n]*<PAGE>[\r\n]*)", x) for x in (jp, en))
    if len(jps) != len(ens):
        return en
    for i in range(0, len(ens), 2):
        rest = jps[i][PAGE_HEAD.match(jps[i]).end():]
        low = re.match(r"(?:\u3000+\n)*", rest).group().count("\n")
        if low:
            head = PAGE_HEAD.match(ens[i]).group()
            text = ens[i][len(head):].lstrip("\u3000 \n")
            ens[i] = head + "\u3000\n" * max(0, min(low, WIN_LINES - text.count("\n") - 1)) + text
    return "".join(ens)


def apply_msg(data, doc, stats):
    ents = []
    for e in xbb.read(data):
        tr = doc["blocks"].get(e["name"])
        if tr:
            recs = []
            for r in xbb.papa_records(e["data"]):
                lab = label_of(r)
                x = tr.get(lab) if lab else None
                if x and crc(r["fields"][2]) == x["jp"]:
                    # "text": only the message changes, the game's other fields stay
                    f = list(x["fields"]) if "fields" in x else r["fields"][:2] + [x["text"]] + r["fields"][3:]
                    f[2] = set_low(r["fields"][2], f[2])
                    r = {"raw": build_record(f)}
                    stats["applied"] += 1
                elif x:
                    stats["skipped"] += 1
                recs.append(r)
            e = dict(e, data=xbb.papa_build(recs))
        ents.append(e)
    return xbb.build(ents)


def apply_table(d, tab, stats):
    types = xbb.column_types(d)
    k = tab["key"]
    recs = xbb.papa_records(d, types)
    body = [r for r in recs if not r.get("end")]
    out = []
    for j, r in enumerate(body):
        f = r["fields"]
        cols = tab["records"].get(str(f[k]) if k is not None and f else str(j)) if f else None
        if cols:
            f = list(f)
            changed = False
            for c, (jp, en, *_) in cols.items():
                c = int(c)
                if c < len(f) and isinstance(f[c], str) and crc(f[c]) == jp:
                    f[c] = en; changed = True; stats["applied"] += 1
                else:
                    stats["skipped"] += 1
            if changed:
                r = {"raw": build_record(f)}
        out.append(r)
    return xbb.papa_build(out)


def cmd_apply(app0, patch0, tr_dir, out_dir):
    if not os.path.isdir(patch0):   # built from 1.00 the files would lose what the 1.05 update added
        sys.exit("no 1.05 update folder: %r" % patch0)
    stats = {"applied": 0, "skipped": 0}
    for root, _, files in os.walk(tr_dir):
        for fn in files:
            if not fn.endswith(".json"):
                continue
            rel = os.path.relpath(os.path.join(root, fn), tr_dir)[:-5].replace("\\", "/")
            doc = json.load(open(os.path.join(root, fn), encoding="utf-8"))
            if doc["kind"] in ("captions", "signs"):   # pictures with words: drawn below
                continue
            if doc["kind"] == "ui":   # our own interface words (no game file): "key = text" lines the pack reads
                dst = os.path.join(out_dir, *rel.split("/")) + ".txt"
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                with open(dst, "w", encoding="utf-8", newline="\n") as f:
                    f.write("".join(f"{k} = {v}\n" for k, v in doc["strings"].items()))
                stats["applied"] += len(doc["strings"])
                continue
            data = game_file(app0, patch0, rel)
            if doc["kind"] == "script":   # a game script with a few lines of ours: each old line must be there exactly once
                new = data
                for old, ours in doc["edits"]:
                    old, ours = (x.replace("\n", "\r\n").encode("ascii") for x in (old, ours))
                    if new.count(old) != 1:
                        sys.exit("%s: line not found once: %r" % (rel, old))
                    new = new.replace(old, ours)
                    stats["applied"] += 1
            elif doc["kind"] == "msg":
                new = apply_msg(data, doc, stats)
            elif doc["kind"] == "eboot":
                new = apply_eboot(data, doc, stats)
                # the same strings for the pack's hooks.c, which writes them before its own table (tr_eboot.h): address, CRC, text
                os.makedirs(os.path.join(out_dir, "pc"), exist_ok=True)
                with open(os.path.join(out_dir, "pc", "program.txt"), "w", encoding="utf-8", newline="\n") as f:
                    f.write("".join("%s %s %s\n" % (va, x[0], x[1].replace("\\", "\\\\").replace("\n", "\\n").replace("\r", "\\r"))
                                    for va, x in sorted(doc["strings"].items())))
            elif data[:4] == b"PAPA":
                new = apply_table(data, doc["tables"][""], stats) if "" in doc["tables"] else data
            else:
                ents = [dict(e, data=apply_table(e["data"], doc["tables"][e["name"]], stats))
                        if e["name"] in doc["tables"] else e for e in xbb.read(data)]
                new = xbb.build(ents)
            dst = os.path.join(out_dir, *rel.split("/"))
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            open(dst, "wb").write(new)
    import pictures
    print("captions: %d, drawn now %d" % pictures.draw(app0, tr_dir, out_dir))
    import signs
    print("signs: %d, drawn now %d" % signs.draw(app0, tr_dir, out_dir))
    if os.path.isdir(os.path.join(tr_dir, "ja")):   # the game in Japanese: its own signs (its words of the PC interface went to ja/pc above)
        print("signs in Japanese: %d, drawn now %d" % signs.draw(app0, os.path.join(tr_dir, "ja"), os.path.join(out_dir, "ja"), True))
    print(f"applied {stats['applied']}, skipped (Japanese not as recorded) {stats['skipped']}")


def cmd_pack_header(tr_dir, out_h):
    """The program strings as a C table for the pack's hooks.c (written into guest memory at start, each only where
    the Japanese still has its recorded CRC32 and length): our text, no game bytes."""
    doc = json.load(open(os.path.join(tr_dir, EBOOT + ".json"), encoding="utf-8"))

    def c_str(s):
        b = s.encode("utf-8")
        return '"' + "".join(chr(x) if 32 <= x < 127 and chr(x) not in '"\\?' else "\\%03o" % x for x in b) + '"'
    lines = ["/* generated by tools/vk3/translation.py pack-header from translation/en/eboot.bin.elf.json: do not edit */",
             "static const struct { uint32_t va, crc; const char *en; } vk3_tr_strings[] = {"]
    for va, (crc_jp, en, *_) in sorted(doc["strings"].items()):
        lines.append(f"\t{{0x{va}u, 0x{crc_jp}u, {c_str(en)}}},")
    lines.append("};")
    # "long": whole words for places whose Japanese has fewer bytes; hooks.c swaps them in as the game sets the text
    lines.append("static const struct { uint32_t va; const char *en; } vk3_tr_long[] = {")
    lines += [f"\t{{0x{va}u, {c_str(en)}}}," for va, en in sorted(doc.get("long", {}).items())] + ["};"]
    with open(out_h, "w", encoding="ascii", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    print(f"{out_h}: {len(doc['strings'])} strings")


if __name__ == "__main__":
    cmd = sys.argv[1]
    if cmd == "apply":
        cmd_apply(*sys.argv[2:6])
    elif cmd == "pack-header":
        cmd_pack_header(*sys.argv[2:4])
    else:
        sys.exit(__doc__)
