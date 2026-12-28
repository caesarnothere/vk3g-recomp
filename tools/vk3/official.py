"""The official English text of VK3 (US PCSE00244) as a layer over our translation, made from the user's own dump.

    python -I tools/vk3/official.py count                how much of GOLD the US release covers, and why a line is not taken
    python -I tools/vk3/official.py build [<out dir>]    our translation + the layer -> work/official (then translation.py apply)
    python -I tools/vk3/official.py names                names that differ from ours (Japanese, official, ours), tab separated
    python -I tools/vk3/official.py freeze               writes translation/official.json from notes.json (done once, 2026-12-22)

The official text is Sony's / Marvelous's: it stays under work/ (ignored by git) and never goes into translation/; the
kit for players has it (installer/make.py; the user's decision, 2026-12-22). The US dump, decrypted: VK3_US or work/us/app0. The GOLD dump: as in tr_table.py.

Messages pair by block and label, table records by their own id; tables without one (items, enemies, jobs, tribes) by
aligning the columns that are not text. The text is put into GOLD's own tags, voice cues and pages (tr_table.build), so
only the words come from the US release. The names a character may be given (the program's own lists) are the US program's,
by their place in the list; translation.py apply writes them to the mod's pc/program.txt. A line stays ours when
  - translation/official.json names it (id -> reason): the older line read against the Japanese and corrected there;
  - the US release has no text for it ("NoMsg", "-", Japanese left);
  - it no longer fits GOLD: other numbers, placeholders, speaker, or a check() error.
"""
import collections
import difflib
import json
import os
import re
import shutil
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import tr_table as X  # noqa: E402
import translation as T  # noqa: E402
import xbb  # noqa: E402

US = os.environ.get("VK3_US") or os.path.join(X.ROOT, "work", "us", "app0")
OUT = os.path.join(X.ROOT, "work", "official")
KEEP = os.path.join(X.ROOT, "translation", "official.json")
P, M = "Data/Parameter/", "Data/Menu/StringData/"
# table -> (id column or None = align, columns of the signature to align by, [groups of GOLD columns], GOLD column -> US column)
# A group is taken whole or not at all: a sentence runs on through its columns.
SAME = lambda c: c  # noqa: E731
SPEC = {
    (P + "CharMakeAppList.pp", ""): (2, None, [[3]], SAME),
    (P + "JobParam.xbb", "JobParameterTable.pp"): (None, (2,), [[1]], SAME),
    (P + "LoadingTutorialParamTable.pp", ""): (1, None, [[2]], SAME),
    (P + "TribeParamTable.pp", ""): (2, None, [[1]], SAME),
    (P + "EnemyParam.xbb", "MonsterList.pp"): ("index", None, [[3]], SAME),
    (P + "EnemyPartyParam.xbb", "PartyList.pp"): (1, None, [[2]], SAME),
    (P + "ItemDataTable.pp", ""): (None, (1, 2, 4), [[3], [123, 124, 125]], lambda c: c - 21 if c > 100 else c),
    (P + "NPCList.pp", ""): (2, None, [[3], [4], [5]], SAME),
    (P + "QuestDataTable.pp", ""): (2, None, [[3], [25], [26], [31], [36], [41], [46]], lambda c: c - 1 if c > 7 else c),
    (P + "SkillData.xbb", "SkillParamTable.pp"): (1, None, [[7]], SAME),
    (P + "GashaponPlaceData.pp", ""): (1, None, [[2], [17, 18, 19]], SAME),
}
# Ours on purpose, though the US release has the table:
#   MenuStringDataTable, TutorialParam, descriptions of jobs and races: interface text; ours goes with the program strings
#       (all ours) and the PC keys, the US abbreviations (SKL, LCK) do not;
#   descriptions of skills: GOLD changed what skills do, the US text tells the old effect;
#   DLCParam: GOLD gives the same ids to other goods.
EFFECT = re.compile(r"(?i)\b(?:increas|decreas|rais|boost|restor|recover|block|prevent|cure|heal|reduc|lower|resist)\w*")
NONE = {"", "-", "?", "*unknown*", "NoMsg", "dummy"}


def us_file(rel):
    return open(os.path.join(US, *rel.split("/")), "rb").read()


def body(d):
    return [r["fields"] for r in xbb.papa_records(d, xbb.column_types(d)) if not r.get("end")]


def pairs(g, u, key, sig):
    """GOLD record index -> US record."""
    if key == "index":
        return dict(enumerate(u)) if len(g) == len(u) else {}
    if key is not None:
        ids = collections.Counter(x[key] for x in u if x)
        by = {x[key]: x for x in u if x and ids[x[key]] == 1}
        n = collections.Counter(x[key] for x in g if x)
        return {j: by[x[key]] for j, x in enumerate(g) if x and x[key] in by and n[x[key]] == 1}
    a, b = ([tuple(x[c] for c in sig) if x else () for x in t] for t in (g, u))
    out = {}
    for i, j, n in difflib.SequenceMatcher(None, a, b, autojunk=False).get_matching_blocks():
        out.update({i + k: u[j + k] for k in range(n) if a[i + k]})
    return out


def nums(s):
    return set(X.NUM.findall(X.TAG.sub("", s).translate(X.Z2H)))


def refit(r, us):
    """The US words in the frame of GOLD's line -> (text, "") or (None, reason)."""
    if r["kind"] == "talk" or r["kind"] == "system":
        a, b = (re.search(r"<NAME_[^>]*>", s) for s in (r["jp"], us))
        if (a and a.group()) != (b and b.group()):
            return None, "speaker"
        up = [p[1].strip("\r\n ") for p in X.pages(us)[0]]
        n = len(X.pages(r["jp"])[0])
        if len(up) < n:
            return None, "pages"
        up = up[:n - 1] + [" ".join(up[n - 1:])]
        if r["kind"] == "talk":
            up = [re.sub(r"\s+", " ", re.sub(r"<VOICE[^>]*>", "", p)) for p in up]
        en, why = X.build(r, " | ".join(up))
    else:
        en, why = us.rstrip(" "), ""
    if en is None:
        return None, "pages"
    # numbers: GOLD changed some prices, floors, percents. Ours has been read against the Japanese: the judge
    if r["en"]:
        a, b, o = nums(r["jp"]), nums(en), nums(r["en"])
        if (a - b) - (a - o) or (b - a) - (o - a):
            return None, "numbers"
    err, _ = X.check(dict(r, status="done"), en)
    return (None, "check: " + re.sub(r"[\[:].*", "", err[0])) if err else (en, "")


def layer():
    """({id: (row, official text)}, {id: (row, reason it stays ours)}, table cells {(rel, name, key): {col: [crc, text]}})"""
    keep = json.load(open(KEEP, encoding="utf-8"))["ours"] if os.path.exists(KEEP) else {}
    rs = X.rows()
    take, stay, cells = {}, {}, {}
    msg = {}
    for e in xbb.read(us_file(T.MSG)):
        for f in xbb.papa_records(e["data"]):
            if f["fields"] and T.label_of(f):
                msg.setdefault((e["name"], T.label_of(f)), f["fields"][2])
    by = {r["id"]: r for r in rs}
    for r in rs:
        if r["id"][0] == "e":
            stay[r["id"]] = (r, "program string")
        if r["id"][0] != "m":
            continue
        us = msg.get(tuple(r["id"].split("|")[1:3]))
        why = "GOLD only" if us is None else "no US text" if us in NONE or X.JP.search(us) else "kept: corrected" if r["id"] in keep else ""
        if r["status"] == "skip":
            why = "not text"
        en = None
        if not why:
            en, why = refit(r, us)
        if en is None:
            stay[r["id"]] = (r, why)
        else:
            take[r["id"]] = (r, en)
    for (rel, name), (key, sig, groups, col) in SPEC.items():
        gd, ud = dict(T.tables_of(T.game_file(X.APP0, X.PATCH0, rel)))[name], dict(T.tables_of(us_file(rel)))[name]
        g, u = body(gd), body(ud)
        pr = pairs(g, u, key, sig)
        k = X.load(rel)["tables"].get(name, {}).get("key")
        for j, x in enumerate(g):
            if not x:
                continue
            kk = str(x[k]) if k is not None else str(j)
            for grp in groups:
                ids = [f"t|{rel}|{name}|{kk}|{c}" for c in grp]
                rows = [by[i] for i in ids if i in by]
                if not rows:
                    continue
                y, why, new = pr.get(j), "", {}
                if y is None:
                    why = "GOLD only"
                elif any(i in keep for i in ids):
                    why = "kept: corrected"
                elif all(r["status"] in ("skip", "todo") for r in rows):
                    why = "not text"
                elif y[col(grp[0])] in NONE or X.JP.search(" ".join(str(y[col(c)]) for c in grp)):
                    why = "no US text"
                else:
                    y = [v.strip(" \r\n") if isinstance(v, str) else v for v in y]
                    jp = " ".join(x[c] for c in grp)
                    ours = " ".join((by[i]["en"] or x[c]) if i in by else x[c] for i, c in zip(ids, grp))
                    en = " ".join(y[col(c)] for c in grp)
                    a, b, o = nums(jp), nums(en), nums(ours)
                    if (a - b) - (a - o) or (b - a) - (o - a):
                        why = "numbers"
                    elif not en.isascii():
                        why = "signs"
                    elif len(grp) > 1 and ("【" in jp and "[" not in en or len(EFFECT.findall(en)) > len(EFFECT.findall(ours))):
                        why = "another effect"             # GOLD's own properties; an effect the Japanese of GOLD does not name
                    for i, c in zip(ids, grp):
                        t = y[col(c)].rstrip(" ")
                        if i in by and t not in NONE and not why:
                            err, _ = X.check(dict(by[i], status="done"), t)
                            why = "check: " + re.sub(r"[\[:].*", "", err[0]) if err else ""
                        if t != x[c]:
                            new[str(c)] = [T.crc(x[c]), t, 2]
                if why:
                    stay.update({r["id"]: (r, why) for r in rows})
                else:
                    cells.setdefault((rel, name, kk), {}).update(new)
                    take.update({r["id"]: (r, y[col(int(r["id"].rsplit("|", 1)[1]))]) for r in rows})
    # A name the US release writes in two ways: the way of its own dialogue wins; a mere plural or a typing slip is no other name.
    words = lambda t: re.findall(r"[A-Za-z0-9'+-]+", t)  # noqa: E731
    talk = collections.Counter()                           # every run of 1-6 words of the dialogue, counted once
    for t in msg.values():
        w = words(X.TAG.sub(" ", t))
        talk.update(tuple(w[x:x + n]) for n in range(1, 7) for x in range(len(w) - n + 1))
    said = lambda n: talk[tuple(words(n))]  # noqa: E731
    for i, (r, en) in list(take.items()):
        f = i.split("|")
        if f[0] != "t" or f[4] not in NAMES.get(f[1].split("/")[-1].split(".")[0], "") or not r["en"] or r["en"] == en:
            continue
        o = r["en"]
        if en in SLIPS or en.lower() in (o.lower(), o.lower() + "s") or o.lower() == en.lower() + "s" or said(o) > said(en):
            del take[i]
            stay[i] = (r, "name as in the US dialogue")
            cells.get((f[1], f[2], f[3]), {}).pop(f[4], None)
    for r in rs:
        if r["id"] not in take and r["id"] not in stay:
            stay[r["id"]] = (r, "table not in the US release's layout")
    return take, stay, cells


SLIPS = {"Skull Babarian"}
KATA = "[ァ-ヺー・]"
NAMES = {"ItemDataTable": "3", "SkillData": "7", "QuestDataTable": "3", "EnemyPartyParam": "2", "EnemyParam": "3", "NPCList": "345"}


def renames(take):
    """[(Japanese, ours, official)]: names that change with the layer, longest first; only where one Japanese name has one
    official name, so our lines (GOLD's own story, quests, descriptions) can say the same."""
    ours, off = collections.defaultdict(set), collections.defaultdict(set)
    for i, (r, en) in take.items():
        f = i.split("|")
        if f[0] == "t" and f[4] in NAMES.get(f[1].split("/")[-1].split(".")[0], "") and len(r["jp"]) > 2 and r["en"]:
            ours[r["jp"]].add(r["en"])
            off[r["jp"]].add(en)
    out = [(j, min(ours[j]), min(off[j])) for j in ours if len(ours[j]) == len(off[j]) == 1 and ours[j] != off[j]]
    return sorted(((j, a, b) for j, a, b in out if len(a) > 3), key=lambda x: -len(x[0]))


def whole(j, jp):
    """The name in the text, not as a part of a longer katakana word (Chris in Christopher)."""
    if j not in jp:
        return None
    m = re.compile((f"(?<!{KATA})" if re.match(KATA, j) else "") + re.escape(j) + (f"(?!{KATA})" if re.search(KATA + r"\Z", j) else ""))
    return m if m.search(jp) else None


def follow(r, ren):
    """Our line with the official names, or None when nothing changes or it does not fit."""
    if not r["en"] or r["id"][0] == "e":
        return None
    jp, en = r["jp"], r["en"]
    # by page, the leading tags (window, name, voice) left out: build() puts back the Japanese line's own
    ps = [p[1].strip("\r\n ") for p in X.pages(en)[0]] if X.flows(r) else [en]
    if r["kind"] == "talk":
        ps = [re.sub(r"\s+", " ", p) for p in ps]
    old = list(ps)
    for j, a, b in ren:
        m = whole(j, jp)
        if m:
            jp = m.sub("\0", jp)                           # (a longer name first: its part is not a name of its own)
            pat = r"(?<![A-Za-z])" + r"\s+".join(map(re.escape, a.split(" "))) + r"(?![a-rt-z])"   # (over a line's end too)
            ps = [re.sub(pat, lambda _: b, p) for p in ps]
    if ps == old:
        return None
    if X.flows(r):
        n = len(X.pages(r["jp"])[0])
        if len(ps) < n:
            return None
        new, _ = X.build(r, " | ".join(ps[:n - 1] + [" ".join(ps[n - 1:])]))
    else:
        new = "\n".join(X.wrap(ps[0], X.LIMIT["quest"])) if r["kind"] == "quest" else ps[0]
    if new is None or X.check(dict(r, status="done"), new)[0]:
        return None
    return new


# The program's lists of names, 32 bytes a name: GOLD's three (the 1st is the start of the others) and the US program's (file offset).
# GOLD's 0-649 are the US 0-649, its 800-1149 the US 650-999; 650-799 and 1150-1249 are GOLD's own (2026-12-22).
LISTS = ((0x814bfe60, 800), (0x8154fa78, 1250), (0x8155bba0, 1250))
US_LIST = 0x495df0


def program_names(rs, ren):
    """e| id -> (row, official text) of the program's strings: the lists of names, and a string that is just a name of the tables."""
    us = us_file("eboot.bin.elf")
    name = lambda i: us[US_LIST + 32 * i:US_LIST + 32 * i + 32].rstrip(b"\0").decode("utf-8")  # noqa: E731
    if (name(0), name(649 + 350)) != ("Alexis", "Lysov"):
        sys.exit("the US program's list of names is not where it should be")
    tables = {j: b for j, _, b in ren}
    by = {r["id"]: r for r in rs if r["id"][0] == "e"}
    out = {i: (r, tables[r["jp"]]) for i, r in by.items() if r["en"] and r["jp"] in tables}
    for base, n in LISTS:
        for i in range(n):
            k = i if i < 650 else i - 150 if 800 <= i < 1150 else None
            r = by.get("e|%08x" % (base + 32 * i))
            if k is not None and r:
                out[r["id"]] = (r, name(k))
    return {i: (r, en) for i, (r, en) in out.items() if en != r["en"] and len(en.encode()) <= len(r["jp"].encode())}


def place(r):
    return "Msg" if r["id"][0] == "m" else "program" if r["id"][0] == "e" else ":".join(r["scene"].split(":")[1:3]).split(".")[0]


def same(a, b):
    f = lambda s: re.sub(r"\s+", " ", X.TAG.sub(" ", s or "")).strip().lower()  # noqa: E731
    return f(a) == f(b)


def cmd_count():
    take, stay, _ = layer()
    t = collections.defaultdict(collections.Counter)
    for r, en in take.values():
        t[place(r)]["official, as ours" if same(r["en"], en) else "official, other words"] += 1
    for r, why in stay.values():
        t[place(r)][why] += 1
    for p, c in t.items():
        print(f"{p}: {sum(c.values())}  " + "; ".join(f"{k} {n}" for k, n in c.most_common()))
    print(f"all: {len(take)} official, {len(stay)} stay ours")


# what an item's hidden skill adds: tag -> the columns of SkillParamTable.pp, (plain number, per cent)
GAINS = {"STR": (161, 0), "VIT": (162, 0), "TEC": (163, 0), "INT": (164, 0), "SPI": (165, 0), "DEX": (166, 0), "Max Weight": (175, 0), "Max HP": (168, 176),
         "Max SP": (169, 177), "Melee": (0, 178), "Ranged": (0, 179), "Magic": (0, 180), "Defense": (0, 181), "Magic Def.": (0, 182)}


def gains(doc):
    """"[Max HP Up]" -> "[Max HP +500]" in the items' effect lines. The game itself never shows these numbers (the details say 0: the
    gain is in a hidden skill; a player's question, 2026-12-28): item column 5 -> ItemSpecialEffect.pp (kind 5) -> the skill's columns."""
    recs = lambda d: [r["fields"] for r in xbb.papa_records(d, xbb.column_types(d)) if r.get("fields")]  # noqa: E731
    file = lambda rel: T.game_file(X.APP0, X.PATCH0, P + rel)  # noqa: E731
    items, effects = recs(file("ItemDataTable.pp")), recs(file("ItemSpecialEffect.pp"))
    skills = {f[1]: f for e in xbb.read(file("SkillData.xbb")) if e["name"] == "SkillParamTable.pp" for f in recs(e["data"])}
    n = 0
    for k, c in doc["tables"][""]["records"].items():
        e = effects[items[int(k)][5]] if "124" in c and 0 < items[int(k)][5] < len(effects) else None
        if not e or e[2] != 5:
            continue
        sk = skills[e[3]]

        def put(m):
            v, per = [(x - (1 << 32) if x >> 31 else x) for x in (sk[i] if i else 0 for i in GAINS.get(m.group(1), (0, 0)))]
            if (v or per) and ((v or per) > 0) == (m.group(2) == "Up"):
                return "[%s %+d%s]" % (m.group(1), v or per, "" if v else "%")
            return m.group()
        new = re.sub(r"\[([^\]]+?) (Up|Down)\]", put, c["124"][1])
        if new != c["124"][1]:
            c["124"] = [c["124"][0], new, 1]
            n += 1
    return n


def cmd_build(out):
    take, stay, cells = layer()
    ren, moved, lost = renames(take), {}, []
    for i, (r, _) in stay.items():
        if any(a in (r["en"] or "") and whole(j, r["jp"]) and a in (r["en"] or "") for j, a, _ in ren):
            new = follow(r, ren)
            (moved.__setitem__(i, new) if new else lost.append(i))
    prog = program_names([r for r, _ in stay.values()], ren)
    lost = [i for i in lost if i not in prog]
    if os.path.isdir(out):
        shutil.rmtree(out)
    shutil.copytree(X.TR, out)
    ja = os.path.join(X.ROOT, "translation", "ja")            # (the game in Japanese: its signs, the PC interface's words)
    if os.path.isdir(ja):
        shutil.copytree(ja, os.path.join(out, "ja"))
    docs = {}

    def doc(rel):
        if rel not in docs:                                # (read once: the message file alone takes 10 ms and more)
            docs[rel] = X.load(rel)
        return docs[rel]
    for i, (r, en) in take.items():
        if i[0] == "m":
            _, b, lab = i.split("|", 2)
            doc(T.MSG)["blocks"].setdefault(b, {})[lab] = {"jp": T.crc(r["jp"]), "text": en}
    for (rel, name, k), c in cells.items():
        doc(rel)["tables"].setdefault(name, {"key": None, "records": {}})["records"].setdefault(k, {}).update(c)
    for i, en in moved.items():
        r = stay[i][0]
        if i[0] == "m":
            _, b, lab = i.split("|", 2)
            doc(T.MSG)["blocks"].setdefault(b, {})[lab] = {"jp": T.crc(r["jp"]), "text": en}
        elif i[0] == "t":
            _, rel, name, k, c = i.split("|")
            doc(rel)["tables"][name]["records"][k][c] = [T.crc(r["jp"]), en, 1]
    for i, (r, en) in prog.items():
        doc(T.EBOOT)["strings"][i[2:]] = [T.crc(r["jp"]), en, 1]
    numbers = gains(doc(P + "ItemDataTable.pp"))
    with open(os.path.join(os.path.dirname(US), "renamed.tsv"), "w", encoding="utf-8", newline="\n") as f:
        for i, en in moved.items():
            f.write("\t".join((i, stay[i][0]["en"], en)).replace("\r", "").replace("\n", "\\n") + "\n")
        f.write("".join(f"LEFT\t{i}\n" for i in lost))
    for rel, d in docs.items():
        with open(os.path.join(out, *rel.split("/")) + ".json", "w", encoding="utf-8", newline="\n") as f:
            json.dump(d, f, ensure_ascii=False, indent=1, sort_keys=True)
    print(f"{out}: {len(take)} official lines over ours; {len(ren)} names, {len(moved)} of our lines follow them, "
          f"{len(lost)} do not fit (work/us/renamed.tsv); {len(prog)} names in the program; {numbers} items show what they add")


def cmd_names():
    take, _, _ = layer()
    for i, (r, en) in sorted(take.items()):
        if i[0] == "t" and len(r["jp"]) < 24 and not same(r["en"], en):
            print("\t".join((place(r), i.split("|")[3], r["jp"], en, r["en"] or "")).replace("\n", "\\n"))


def cmd_freeze():
    notes = json.load(open(X.NOTES, encoding="utf-8"))
    ours = {i: w for i, w in json.load(open(KEEP, encoding="utf-8"))["ours"].items() if w != "corrected"}   # ours for another reason
    ours.update({i: "corrected" for i, (st, _) in notes.items() if st == "mended"})
    with open(KEEP, "w", encoding="utf-8", newline="\n") as f:
        json.dump({"ours": ours}, f, indent=1, sort_keys=True)
        f.write("\n")
    print(f"{len(ours)} lines stay ours")


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    cmd = sys.argv[1] if len(sys.argv) > 1 else ""
    if cmd == "build":
        cmd_build(sys.argv[2] if len(sys.argv) > 2 else OUT)
    elif cmd in ("count", "names", "freeze"):
        {"count": cmd_count, "names": cmd_names, "freeze": cmd_freeze}[cmd]()
    else:
        sys.exit(__doc__)
