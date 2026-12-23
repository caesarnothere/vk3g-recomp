"""The translator's table: every text of the game in one place, batches to translate, the automatic check, the import.

    python -I tools/vk3/tr_table.py export                      all text -> work/tr/table.jsonl, and a summary by file
    python -I tools/vk3/tr_table.py batch <name> <selector>...  the untranslated lines of the selectors, short form
                                                               (--old: the lines of the earlier partial translation too)
    python -I tools/vk3/tr_table.py import <name> [--dry]       work/tr/batches/<name>.en -> check -> translation/en
    python -I tools/vk3/tr_table.py fix <file> [--dry]          corrections "id <TAB> was <TAB> now <TAB> why"
    python -I tools/vk3/tr_table.py fill <selector>...          repeats of what we have translated already
    python -I tools/vk3/tr_table.py audit [--all]               the check over everything translated (default: our lines)
    python -I tools/vk3/tr_table.py show <selector>...          Japanese and English side by side, short form

The dump is found through VK3_DUMP or in Nativ's library. The table and the batches hold Japanese game text: they stay
under work/ (ignored by git). Only our English with labels and CRC32s goes to translation/en (see translation.py).

Selectors: "msg:BLOCK" (fnmatch: msg:MES_EV_GOLD_*), "msg:BLOCK/LABEL", "tab:File" or "tab:File:Table:col", "elf",
"elf:VA-VA". The id of a row: m|block|label, t|file|table|key|column, e|address.

Short form, one line per different text (the same Japanese of the same speaker is translated once):
    12 Speaker: text          speaker only when it changes
    |                         <PAGE> (the page break; its line ends are the game's own, put back by the import)
    [R:..] [B:..] [G:..]      <RED>..</RED>, <BLUE>.., <GREEN>..
    {me}                      <MYNAME>
    /                         (Japanese of a system window) its line end; the English writes \\n where one must stay
    \\n                        a line break that must stay where it is (windows that are not speech)
Tags at the start of a text or of a page (window, name, voice, speed) are left out and put back by the import.
A batch's translation is a file of lines "number<TAB>English[<TAB>## note]"; an English of "=" keeps the Japanese
(marked skip), "number>>a;b;c" gives numbers in a row, "?" leaves the line untranslated with its note (flag). Speech is wrapped by the import to the window's
width by the game's own font; a page longer than three lines gets a page of its own.
"""
import fnmatch
import json
import os
import re
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import translation as T  # noqa: E402
import xbb  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DUMP = os.environ.get("VK3_DUMP") or os.path.join(ROOT, "external/nativ-win/ProjectNativ/library/decrypted/PCSG00307")
APP0, PATCH0 = os.path.join(DUMP, "app0"), os.path.join(DUMP, "patch0")
TR = os.path.join(ROOT, "translation", "en")
WORK = os.path.join(ROOT, "work", "tr")
NOTES = os.path.join(ROOT, "translation", "notes.json")   # our flags and skips: id -> [status, note] (no Japanese)
JP = re.compile(r"[぀-ヺー-ヿ㐀-鿿]")
FULL = re.compile(r"[　-〿！-～]")
TAG = re.compile(r"<[^<>]*>")
LEAD = re.compile(r"\A(?:<(?:NAME_|FUKI_|VOICE|STORY_|SPEED_|QUAKE|NOT_CHANGE|HOLD|WAIT)[^<>]*>|[\r\n])+")
PAGE = re.compile(r"[\r\n]*<PAGE>[\r\n]*")
LINES = 3


# ---------------------------------------------------------------- the font

def font_widths():
    """Advance of each character of FontBase (the table's layout: packs/PCSG00307/wheels.c, font_load)."""
    raw = open(os.path.join(APP0, "finalizedCommon/VK3/Font/FontBase_table.csh"), "rb").read()
    j = raw.index(b"BILZ")
    t = zlib.decompress(raw[j + 16:])
    nf, cnt = struct.unpack_from(">II", t, 0)
    out = {}
    for i in range(cnt):
        off = [x & 0x7fffff for x in struct.unpack_from(">9I", t, 8 + 4 * i * nf)]
        e = t.index(b"\0", off[0])
        out[t[off[0]:e].decode("utf-8", "replace")] = struct.unpack_from(">f", t, off[8])[0]
    return out


FONT = None


def width(s):
    global FONT
    if FONT is None:
        FONT = font_widths()
    s = s.replace("<MYNAME>", "Wwwwwwww")
    s = re.sub(r"<(MOJI|ITEMNAME|CHARANAME)\d*>", "Wwwwwwwwww", s)
    s = re.sub(r"<BUTTON_\w+>|<STICK_\w+>", "WW", s)
    return sum(FONT.get(c, FONT.get("W", 20)) for c in TAG.sub("", s))


# ---------------------------------------------------------------- rows

def load(rel):
    p = os.path.join(TR, *rel.split("/")) + ".json"
    if os.path.exists(p):
        return json.load(open(p, encoding="utf-8"))
    return {"kind": "table", "tables": {}}


def save(rel, doc):
    p = os.path.join(TR, *rel.split("/")) + ".json"
    os.makedirs(os.path.dirname(p), exist_ok=True)
    with open(p, "w", encoding="utf-8", newline="\n") as f:
        json.dump(doc, f, ensure_ascii=False, indent=1, sort_keys=True)
        f.write("\n")


def en_of(x):
    return None if x is None else x["text"] if "text" in x else x["fields"][2]


def rows():
    notes = json.load(open(NOTES, encoding="utf-8")) if os.path.exists(NOTES) else {}
    out = []

    def add(rid, scene, speaker, kind, jp, en, ours):
        st, note = notes.get(rid, ["", ""])
        status = st or ("todo" if en is None else "done" if ours else "old")
        if st == "flag" and en is not None:
            status = "done?"
        out.append(dict(id=rid, scene=scene, speaker=speaker, kind=kind, jp=jp, en=en, status=status, note=note))
    doc = load(T.MSG)["blocks"]
    for e in xbb.read(T.game_file(APP0, PATCH0, T.MSG)):
        tr = doc.get(e["name"], {})
        for r in xbb.papa_records(e["data"]):
            lab = T.label_of(r)
            if not lab or not JP.search(r["fields"][2]):
                continue
            jp = r["fields"][2]
            m = re.search(r"<NAME_([^>]*)>", jp)
            kind = "talk" if "TALK_WINDOW" in jp else "system" if "<FUKI" in jp else "plain"
            x = tr.get(lab)
            add(f"m|{e['name']}|{lab}", "msg:" + e["name"], m.group(1) if m else "", kind, jp, en_of(x), bool(x) and "text" in x)
    for rel in T.TABLES:
        doc = load(rel)
        short = rel.split("/")[-1].split(".")[0]
        for name, d in T.tables_of(T.game_file(APP0, PATCH0, rel)):
            tab = doc["tables"].get(name, {"key": None, "records": {}})
            k = tab["key"]
            body = [r for r in xbb.papa_records(d, xbb.column_types(d)) if not r.get("end")]
            for j, r in enumerate(body):
                f = r["fields"]
                if not f:
                    continue
                key = str(f[k]) if k is not None else str(j)
                cols = tab["records"].get(key, {})
                for c, v in enumerate(f):
                    if isinstance(v, str) and JP.search(v):
                        x = cols.get(str(c))
                        kind = "quest" if short == "QuestDataTable" and c != 3 else "cell"
                        add(f"t|{rel}|{name}|{key}|{c}", f"tab:{short}:{name.split('.')[0]}:{c}", "", kind, v,
                            x[1] if x else None, bool(x) and len(x) > 2)
    doc = load(T.EBOOT)["strings"]
    elf = open(os.path.join(PATCH0, T.EBOOT), "rb").read()
    seg = [s for s in T.elf_segments(elf) if s[0] == 1]
    for m in re.finditer(rb"[^\0]{3,}", elf):
        b = m.group()
        if m.start() == 0 or not any(0xe3 <= c <= 0xe9 for c in b):
            continue
        # (a string right after a table of pointers has no zero before it: the first aligned place it reads from)
        for at in [0] + list(range(-m.start() % 4 or 4, len(b) - 5, 4)):
            try:
                s = b[at:].decode("utf-8")
            except UnicodeDecodeError:
                continue
            if JP.search(s) and not any(ord(c) < 32 and c not in "\r\n\t" for c in s) and (at == 0 or JP.match(s) or s[0] in "[<%- "):
                break
        else:
            continue
        start = m.start() + at
        va = next((x[2] + start - x[1] for x in seg if x[1] <= start < x[1] + x[4]), None)
        if va is None:
            continue
        x = doc.get("%08x" % va)
        add("e|%08x" % va, "elf:%08x" % va, "", "elf", s, x[1] if x else None, bool(x) and len(x) > 2)
    return out


def select(rs, sels):
    out = []
    for r in rs:
        for s in sels:
            if s.startswith("msg:") and "/" in s:
                ok = r["id"].startswith("m|") and fnmatch.fnmatchcase(r["scene"] + "/" + r["id"].split("|")[2], s)
            elif s.startswith("elf") and "-" in s:
                a, b = (int(x, 16) for x in s[4:].split("-"))
                ok = r["id"].startswith("e|") and a <= int(r["id"][2:], 16) <= b
            elif s == "elf":
                ok = r["id"].startswith("e|")
            else:
                ok = fnmatch.fnmatchcase(r["scene"], s) or r["scene"].startswith(s + ":")
            if ok:
                out.append(r)
                break
    return out


# ---------------------------------------------------------------- short form

def pages(jp):
    """[(leading tags, text)] by page, and the separators between the pages."""
    parts, seps = PAGE.split(jp), PAGE.findall(jp)
    out = []
    for p in parts:
        m = LEAD.match(p)
        out.append((m.group() if m else "", p[m.end():] if m else p))
    return out, seps


def short(text, jp=False, flow=True):
    ps, _ = pages(text)
    s = " | ".join(p[1].strip("\r\n") if flow else p[1] for p in ps)
    if flow:
        s = re.sub(r"[\r\n]+", "" if jp else " ", s)
    else:
        s = s.replace("\r", "\\r").replace("\n", "\\n")
    s = s.replace("・・・", "…").replace("<MYNAME>", "{me}")
    return re.sub(r"<(RED|BLUE|GREEN)>(.*?)</\1>", lambda m: f"[{m.group(1)[0]}:{m.group(2)}]", s)


def flows(r):
    return r["kind"] in ("talk", "system")


def wrap(s, limit):
    """Words into lines no wider than the limit; a forced break is \\n."""
    lines = []
    for par in s.split("\n"):
        cur = ""
        for w in par.split(" "):
            t = (cur + " " + w) if cur else w
            if cur and width(t) > limit:
                lines.append(cur)
                cur = w
            else:
                cur = t
        lines.append(cur)
    return lines


# The room of a window in the font's units. Seen in the game 2026-12-22: a line of 880 touches the bubble's right edge
# (the US release has such lines); 820 leaves a margin.
# The quest card: its Japanese lines are 20-21 full-width characters at most.
LIMIT = {"talk": 820, "system": 860, "quest": 740}


def build(r, en):
    """The game's text from the short English: tags, page ends and line ends as the Japanese has them."""
    en = re.sub(r"\[([RBG]):(.*?)\]", lambda m: "<%s>%s</%s>" % (({"R": "RED", "B": "BLUE", "G": "GREEN"}[m.group(1)],) * 1 +
                                                                 (m.group(2),) + ({"R": "RED", "B": "BLUE", "G": "GREEN"}[m.group(1)],)), en)
    en = en.replace("{me}", "<MYNAME>").replace("…", "...").replace("\\r", "\r").replace("\\n", "\n")
    en = en.replace("’", "'").replace("“", '"').replace("”", '"').replace("—", "--")
    if r["kind"] == "quest":                               # one page; \\n between paragraphs, the rest is wrapped
        return "\n".join(wrap(en, LIMIT["quest"])), ""
    ps, seps = pages(r["jp"])
    if not flows(r):
        es = en.split(" | ") if " | " in en else [en]
        if len(es) != len(ps):
            return None, f"pages {len(es)}, Japanese {len(ps)}"
        out = ""
        for i, (lead, _) in enumerate(ps):
            out += lead + es[i] + (seps[i] if i < len(seps) else "")
        return out, ""
    es = [x.strip(" ") for x in en.split("|")]
    if len(es) != len(ps):
        return None, f"pages {len(es)}, Japanese {len(ps)}"
    out = ""
    for i, (lead, body) in enumerate(ps):
        ls = wrap(es[i], LIMIT[r["kind"]])
        n = LINES if r["kind"] == "talk" else max(LINES, body.strip("\r\n").count("\n") + 1)
        if len(ls) > n:                                    # another page: break after a sentence if one ends near
            chunks, sents = [], re.split(r"(?<=[.!?~])\s+", es[i].replace("\n", " "))
            cur = ""
            for s in sents:
                t = (cur + " " + s) if cur else s
                if cur and len(wrap(t, LIMIT[r["kind"]])) > n:
                    chunks.append(cur)
                    cur = s
                else:
                    cur = t
            chunks.append(cur)
            ls = []
            for c in chunks:
                w = wrap(c, LIMIT[r["kind"]])
                ls += ["\n".join(w[a:a + n]) for a in range(0, len(w), n)]
            text = "\n<PAGE>\n".join(ls)
        else:
            text = "\n".join(ls)
        out += lead + text + (seps[i] if i < len(seps) else "")
    return out, ""


# ---------------------------------------------------------------- the check

CORE = re.compile(r"<(?!/?PAGE)[^<>]*>")
SPEC = re.compile(T.SPEC.replace("[-+ #0]", "[-+#0]"))
NUM = re.compile(r"\d+")
Z2H = str.maketrans("０１２３４５６７８９％", "0123456789%")


def check(r, en):
    """(errors, warnings) of a built English text against its Japanese."""
    err, warn, jp = [], [], r["jp"]
    if not en.strip():
        err.append("empty")
    if JP.search(en):
        err.append("Japanese left")
    a, b = sorted(CORE.findall(jp)), sorted(CORE.findall(en))
    if "HELLS_SKILL_ESCAPE" in r["id"]:                    # the script never gives this name: the game would show 「キャラ名××」
        a = [t for t in a if t not in ("<CHARANAME0>", "<RED>", "</RED>")]
    if a != b and r["kind"] == "elf" and (JP.search("".join(a)) or "＜" in jp):
        a = b                                              # a text in angle brackets, not a tag
    if a != b:
        la, lb = list(a), list(b)
        for t in b:
            if t in la:
                la.remove(t)
                lb.remove(t)
        # the player's name may be said more or less often; colours must only be balanced
        soft = [t for t in la + lb if t == "<MYNAME>" or re.match(r"</?(RED|BLUE|GREEN|WHITE|BLACK)>", t)]
        (warn if len(soft) == len(la) + len(lb) else err).append(f"tags lost {la} extra {lb}")
        for c in ("RED", "BLUE", "GREEN", "WHITE", "BLACK"):
            if en.count(f"<{c}>") != en.count(f"</{c}>") and jp.count(f"<{c}>") == jp.count(f"</{c}>"):
                err.append(f"{c} not closed")
    if sorted(SPEC.findall(jp)) != sorted(SPEC.findall(en)):
        err.append(f"format {SPEC.findall(jp)} != {SPEC.findall(en)}")
    if FULL.search(en):
        warn.append("full-width sign")
    if any(ord(c) > 126 and width(c) and c not in FONT for c in TAG.sub("", en)):
        err.append("a sign the font lacks: " + "".join(sorted({c for c in en if ord(c) > 126 and c not in FONT})))
    if r["kind"] == "elf" and len(en.encode("utf-8")) > len(jp.encode("utf-8")):
        err.append(f"{len(en.encode())} bytes, room for {len(jp.encode())}")
    if flows(r):
        for p in PAGE.split(en):
            ls = LEAD.sub("", p).strip("\r\n").split("\n")
            if r["kind"] == "talk" and len(ls) > LINES:
                err.append(f"{len(ls)} lines on a page")
            if sum(len(TAG.sub("", ln)) for ln in ls) > 250:   # the window has 256 letters (hooks.c vk3_msgroom); more crash the game
                err.append("more than 250 letters on a page")
            for ln in ls:
                if width(ln) > LIMIT[r["kind"]] * (1.01 if r["status"] != "old" else 1.09):
                    err.append(f"too wide: {ln[:50]}")
    elif r["kind"] == "quest":
        n = en.count("\n") + 1
        room = 14 if r["id"].endswith("|25") else 3
        if n > room:
            err.append(f"{n} lines, room for {room}")
        if any(width(ln) > LIMIT["quest"] for ln in en.split("\n")):
            err.append("too wide")
    elif jp.count("\n") < en.count("\n"):
        warn.append(f"{en.count(chr(10)) + 1} lines, Japanese {jp.count(chr(10)) + 1}")
    if "MenuStringDataTable" in r["id"] and "\n" in jp and any(width(ln) > 690 for ln in en.split("\n")):
        err.append("too wide for the yes / no window")       # it cuts a line at 703 (seen in the game 2026-12-23)
    if not flows(r) and "\n" not in jp and len(jp) > 1 and width(en) > max(width(jp) * 1.6, 230) and r["kind"] == "cell":
        warn.append(f"wide: {width(en) / width(jp):.1f} of the Japanese")
    nj, ne = set(NUM.findall(TAG.sub("", jp).translate(Z2H))), set(NUM.findall(TAG.sub("", en)))
    if nj - ne:
        warn.append(f"number missing {sorted(nj - ne)}")
    for j, e in glossary():
        if j in jp and not any(x.lower() in " ".join(en.split()).lower() for x in e):
            warn.append(f"glossary {j} = {e[0]}")
    return err, warn


GLOSS = None


def glossary():
    """work/tr/glossary.tsv: Japanese <TAB> English[; other allowed forms] <TAB> note. Only the terms marked ! are checked."""
    global GLOSS
    if GLOSS is None:
        GLOSS = []
        p = os.path.join(WORK, "glossary.tsv")
        if os.path.exists(p):
            for ln in open(p, encoding="utf-8"):
                f = ln.rstrip("\n").split("\t")
                if len(f) > 1 and f[0].startswith("!"):
                    GLOSS.append((f[0][1:], [x.strip() for x in f[1].split(";")]))
    return GLOSS


# ---------------------------------------------------------------- commands

def cmd_export():
    rs = rows()
    os.makedirs(WORK, exist_ok=True)
    with open(os.path.join(WORK, "table.jsonl"), "w", encoding="utf-8", newline="\n") as f:
        for r in rs:
            f.write(json.dumps(r, ensure_ascii=False) + "\n")
    tot = {}
    for r in rs:
        s = "talk" if r["id"][0] == "m" else r["scene"].split(":")[1] if r["id"][0] == "t" else "program"
        d = tot.setdefault(s, {})
        d[r["status"]] = d.get(r["status"], 0) + 1
        d["all"] = d.get("all", 0) + 1
    for s, d in tot.items():
        print(f"{s:28}", ", ".join(f"{k} {v}" for k, v in sorted(d.items())))


def key_of(r):
    jp = r["jp"]
    if r["kind"] == "system":                              # a system window's own lines are worth seeing: /
        jp = PAGE.sub("<PAGE>", jp)
        m = LEAD.match(jp)
        k = m.end() if m else 0
        jp = jp[:k] + jp[k:].replace("\r", "").replace("\n", " / ")
    return (short(jp, True, flows(r)), r["speaker"], r["kind"], len(pages(r["jp"])[0]))


def cmd_batch(name, sels, old=False):
    rs = rows()
    todo = [r for r in select(rs, sels) if r["status"] == "todo" or old and r["status"] == "old"]
    ids, order = {}, []
    for r in todo:
        k = key_of(r)
        if k not in ids:
            ids[k] = []
            order.append(k)
        ids[k].append(r["id"])
    os.makedirs(os.path.join(WORK, "batches"), exist_ok=True)
    json.dump([ids[k] for k in order], open(os.path.join(WORK, "batches", name + ".json"), "w"))
    scene = spk = None
    if order and all(ids[k][0][0] != "m" and len(k[0]) < 24 for k in order):   # short cells: ten to a line
        for a in range(0, len(order), 10):
            print(f"{a + 1}>>" + ";".join(k[0] for k in order[a:a + 10]))
        print(f"== {len(order)} texts, {len(todo)} rows")
        return
    for n, k in enumerate(order, 1):
        r = next(x for x in todo if x["id"] == ids[k][0])
        if r["scene"].split(":")[:2] != scene and r["id"][0] == "m":
            scene = r["scene"].split(":")[:2]
            print("##", scene[1])
        who = "" if k[1] == spk else (k[1] or "-") + ": " if r["id"][0] == "m" else ""
        spk = k[1]
        print(f"{n} {who}{k[0]}")
    print(f"== {len(order)} texts, {len(todo)} rows")


def put(docs, rid, r, en):
    a = rid.split("|")
    if a[0] == "m":
        docs.setdefault(T.MSG, load(T.MSG))["blocks"].setdefault(a[1], {})[a[2]] = {"jp": T.crc(r["jp"]), "text": en}
    elif a[0] == "t":
        doc = docs.setdefault(a[1], load(a[1]))
        doc["tables"].setdefault(a[2], {"key": None, "records": {}})["records"].setdefault(a[3], {})[a[4]] = [T.crc(r["jp"]), en, 1]
    else:
        docs.setdefault(T.EBOOT, load(T.EBOOT))["strings"][a[1]] = [T.crc(r["jp"]), en, 1]


def write_out(docs, notes):
    for rel, doc in docs.items():
        save(rel, doc)
    if notes:
        old = json.load(open(NOTES, encoding="utf-8")) if os.path.exists(NOTES) else {}
        old.update(notes)
        with open(NOTES, "w", encoding="utf-8", newline="\n") as f:
            json.dump({k: v for k, v in old.items() if v}, f, ensure_ascii=False, indent=0, sort_keys=True)
            f.write("\n")


def cmd_import(name, dry):
    rs = rows()
    by = {r["id"]: r for r in rs}
    ids = json.load(open(os.path.join(WORK, "batches", name + ".json")))
    docs, notes, seen, n_ok, n_err, n_warn, n_flag, lines = {}, {}, set(), 0, 0, 0, 0, []
    for ln in open(os.path.join(WORK, "batches", name + ".en"), encoding="utf-8-sig"):
        ln = ln.rstrip("\r\n")
        m = re.match(r"(\d+)>>(.*)", ln)
        if m:
            lines += [f"{int(m.group(1)) + i}\t{x.strip()}" for i, x in enumerate(m.group(2).split(";"))]
        elif ln.strip() and not ln.startswith("#"):
            lines.append(ln)
    for ln in lines:
        f = ln.split("\t")
        n = int(f[0])
        note = f[2].lstrip("# ") if len(f) > 2 else ""
        if n in seen:
            print(f"{n}: twice in the file")
            n_err += 1
        seen.add(n)
        if f[1] in ("=", "?"):
            for rid in ids[n - 1]:
                notes[rid] = ["skip" if f[1] == "=" else "flag", note]
            n_flag += 1
            continue
        for q, rid in enumerate(ids[n - 1]):
            r = by[rid]
            en, why = build(r, f[1])
            err, warn = ([why], []) if en is None else check(r, en)
            if err:
                n_err += 1
                print(f"{n} STOP {'; '.join(err)}")
                break
            if warn and q == 0:
                n_warn += 1
                print(f"{n} warn {'; '.join(warn)}")
            put(docs, rid, r, en)
            if note:
                notes[rid] = ["flag", note]
            n_ok += 1
    miss = [n for n in range(1, len(ids) + 1) if n not in seen]
    if miss:
        print("not in the file:", miss)
    if not dry:
        write_out(docs, notes)
    print(f"{'dry run: ' if dry else ''}{n_ok} rows in, {n_err} stopped, {n_warn} warned, {n_flag} kept / flagged, {len(miss)} missing")


def cmd_fix(path, dry):
    rs = rows()
    by = {r["id"]: r for r in rs}
    docs, n = {}, 0
    for ln in open(path, encoding="utf-8-sig"):
        f = ln.rstrip("\r\n").split("\t")
        if len(f) < 4:
            continue
        r = by.get(f[0])
        if not r or r["en"] is None or short(r["en"], False, flows(r)) != f[1]:
            print("skipped (not as it was):", f[0])
            continue
        en, why = build(r, f[2])
        err, warn = ([why], []) if en is None else check(r, en)
        if err:
            print("STOP", f[0], err)
            continue
        put(docs, f[0], r, en)
        n += 1
    if not dry:
        write_out(docs, {})
    print(n, "corrected")


def cmd_fill(sels, dry):
    """Untranslated rows whose exact Japanese we have already translated elsewhere (same kind; speech: same speaker)."""
    rs = rows()
    mem = {}
    for r in rs:
        if r["status"].startswith("done"):
            mem.setdefault(("cell" if r["kind"] in ("cell", "elf") else r["speaker"], r["jp"]), r["en"])
    docs, n = {}, 0
    for r in select(rs, sels):
        en = mem.get(("cell" if r["kind"] in ("cell", "elf") else r["speaker"], r["jp"])) if r["status"] == "todo" else None
        if en and not check(r, en)[0]:
            put(docs, r["id"], r, en)
            n += 1
    if not dry:
        write_out(docs, {})
    print(n, "rows filled from our own translation")


def cmd_audit(every):
    rs = rows()
    print("window limits", {k: round(v) for k, v in LIMIT.items()})
    n = ne = nw = 0
    for r in rs:
        if r["en"] is None or (r["status"] == "old" and not every):
            continue
        n += 1
        err, warn = check(r, r["en"])
        if err or warn:
            ne += bool(err)
            nw += not err
            print(r["id"], "STOP" if err else "warn", "; ".join(err + warn))
    by = {}
    for r in rs:
        if r["en"] is not None and r["status"] != "old":
            by.setdefault((r["jp"], r["speaker"]), set()).add(r["en"])
    print(f"{n} lines: {ne} with errors, {nw} with warnings; the same Japanese in different English: "
          f"{sum(len(v) > 1 for v in by.values())}")


def cmd_show(sels):
    for r in select(rows(), sels):
        fl = flows(r)
        print(f"{r['id']} [{r['status']}] {r['speaker']}: {short(r['jp'], True, fl)}\n    {short(r['en'], False, fl) if r['en'] else '-'}")


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    a = sys.argv[1:]
    dry = "--dry" in a
    a = [x for x in a if x not in ("--dry",)]
    if a[:1] == ["export"]:
        cmd_export()
    elif a[:1] == ["batch"] and len(a) > 2:
        cmd_batch(a[1], [x for x in a[2:] if x != "--old"], "--old" in a)
    elif a[:1] == ["import"] and len(a) == 2:
        cmd_import(a[1], dry)
    elif a[:1] == ["fix"] and len(a) == 2:
        cmd_fix(a[1], dry)
    elif a[:1] == ["fill"] and len(a) > 1:
        cmd_fill(a[1:], dry)
    elif a[:1] == ["audit"]:
        cmd_audit("--all" in a)
    elif a[:1] == ["show"] and len(a) > 1:
        cmd_show(a[1:])
    else:
        sys.exit(__doc__)
