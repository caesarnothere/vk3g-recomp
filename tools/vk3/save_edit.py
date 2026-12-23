"""Make a late-game TEST save from one of ours (never the player's own: it writes a copy into a new folder).

Usage: python -I tools/vk3/save_edit.py <save_dir> <out_dir> <ItemDataTable.pp> [--party N] [--money G]

What it knows of savedata00.dat (0xc5db8 bytes, the game data block as it is in memory -- the load, fn_811c9b48,
checks the size and copies it in; fn_8107301c checks a table, no checksum seen):
  party base P = 0x58; the party list at P+0x39cb8: 7 x {kind, slot} (kind -1 ends it), the one in control at P+0x39cf0.
  member records, 0x748 bytes each (fn_810979a6): kind 0 the hero at P; kind 1 at P+0x748 (29); kind 2 at P+0xda70
  (88: the named characters -- Paul, Veronica, Marie, Galvani...); kind 3 at P+0x35b30 (3: Carlos); kind 4 at P+0x37108 (6).
  a record: +0x20 short name, +0x40 name, +0x60 HP, +0x64 SP, +0x6c/+0x70/+0x74 main / sub 1 / sub 2 class (-1 none),
  +0x80 and +0xd4 the hands (0x54 each: name[0x40], item id, 1.0f, -1, -1, -1; hand 0 the shield, hand 1 the weapon),
  +0x3c0 20 x 16-byte class entries {level, exp, 0, class id} (level 0: not opened; the save screen's "Lv.%d").
  the bag at 0x3d53c: 4 groups (weapons, armour, items, important) x 300 entries of 0x5c bytes {id (-1 free), count,
  byte flag, name[0x40] at +9, 1.0f at +0x4c, -1 x3} (fn_81084764); filled by the game itself: RECOMP_VK3_GIVE, then
  RECOMP_VK3_SAVE_DUMP writes the game data from memory (hooks.c). The money: int64 at 0xa5590 (the scripts' MoneyData,
  cap 9,999,999,999; a sale 0 -> 90 seen there). The clan name: 0x3b39d (PartyData Get/SetClanName).

The preset: the party filled to N (default 7) from the named characters, every member given a main class and two
sub-classes with levels, all 20 classes opened, and a weapon of a different kind each (ItemDataTable field 2), so the
party wheel shows real, varied data. Names of the added characters in English (their records hold Japanese).
"""
import os, shutil, struct, sys

SIZE = 0xc5db8
P = 0x58
REC = 0x748
BASE = {0: P, 1: P + 0x748, 2: P + 0xda70, 3: P + 0x35b30, 4: P + 0x37108}

# (kind 2 slot, English name, main class, sub 1, sub 2, levels, weapon category)
# classes: 1 Prisoner 2 Fighter 3 Mage 4 Priest 5 Thief 6 Akatoki 7 Archer 8 Machine 9 Soldier 10 Samurai 11 Ninja
#          12 Shaman 13 Merchant 14 Amazon 15 Night Fever 16 Hero of Legend 17 Freeman 18 Alchemist 19 Berserker 20 Bunny Girl
# weapons: 0 sword 1 two-handed 2 katana 3 ninja blade 4 bow 5 staff 6 mace 7 knuckles 8 spear 9 machine arms
ADDED = [
    (44, "Veronica", 4, 3, 12, (32, 18, 9), 6),
    (45, "Baldes", 10, 11, 2, (35, 21, 12), 2),
    (49, "Vladimir", 8, 9, 19, (28, 16, 7), 9),
    (50, "Galvani", 18, 3, 13, (30, 14, 6), 5),
    (51, "Roger", 7, 5, 14, (33, 19, 10), 4),
]
HERO = (3, 4, 16, (45, 30, 22), 5)        # the hero: Mage / Priest / Hero of Legend, a staff
CARLOS = (2, 19, 9, (40, 25, 15), 1)      # Carlos: Fighter / Berserker / Soldier, a two-handed sword


def items(path):
    """ItemDataTable.pp (PAPA): the weapons and shields, {kind: [(id, name), ...]}. They are ids 0..607, in blocks by
    kind (field 2); later items (armour, rings, class tokens) reuse field 2 for their own kinds. "Dummy" ones left out."""
    d = open(path, "rb").read()
    assert d[:4] == b"PAPA", "not a PAPA table"
    n = struct.unpack_from("<I", d, 16)[0]
    out = {}
    for i in range(min(n, 608)):
        o = struct.unpack_from("<I", d, 20 + 4 * i)[0]
        if o + 8 > len(d):
            continue
        size, nf = struct.unpack_from("<II", d, o)
        if nf < 4:
            continue
        cat = struct.unpack_from("<i", d, o + 8 + 8)[0]
        so = struct.unpack_from("<I", d, o + 8 + 12)[0]
        name = d[o + so:o + size].split(b"\0")[0] if 8 + 4 * nf <= so < size else b""
        desc = struct.unpack_from("<I", d, o + 8 + 4 * 123)[0] if nf > 123 else 0
        dummy = "ダミー".encode() in name or b"Dummy" in name or (8 + 4 * nf <= desc < size and "ダミー".encode() in d[o + desc:o + size].split(b"\0")[0])
        if name and not dummy:
            out.setdefault(cat, []).append((i, name))
    return out


def set_classes(d, r, jobs, lvls):
    for j in range(1, 21):                               # every class opened
        e = r + 0x3c0 + 16 * (j - 1)
        if struct.unpack_from("<i", d, e)[0] < 1:
            struct.pack_into("<i", d, e, 1)
    for k in range(3):
        struct.pack_into("<i", d, r + 0x6c + 4 * k, jobs[k])
        struct.pack_into("<i", d, r + 0x3c0 + 16 * (jobs[k] - 1), lvls[k])


def set_weapon(d, r, item, kind):
    iid, name = item
    e = r + 0x80 + 0x54                                  # hand 1, the main hand: the weapon (the game's party list shows it)
    d[e:e + 0x40] = name[:0x3f].ljust(0x40, b"\0")
    struct.pack_into("<ifiii", d, e + 0x40, iid, 1.0, -1, -1, -1)
    e0 = r + 0x80                                        # hand 0: a shield stays beside a sword or a mace; else empty
    if not (kind in (0, 6) and struct.unpack_from("<i", d, e0 + 0x40)[0] >= 569):
        d[e0:e0 + 0x40] = bytes(0x40)
        struct.pack_into("<ifiii", d, e0 + 0x40, -1, 1.0, -1, -1, -1)


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    src, dst, table = sys.argv[1:4]
    n = int(sys.argv[sys.argv.index("--party") + 1]) if "--party" in sys.argv else 7
    money = int(sys.argv[sys.argv.index("--money") + 1]) if "--money" in sys.argv else None
    d = bytearray(open(os.path.join(src, "savedata00.dat"), "rb").read())
    assert len(d) == SIZE, "not a VK3 GOLD save (size %#x)" % len(d)
    if os.path.exists(dst):
        sys.exit("%s exists: give a new folder" % dst)
    it = items(table)
    def pick(cat):   # a later one of its kind, English-named if the (partial) translation has one
        en = [x for x in it[cat] if x[1].isascii()]
        v = en or it[cat]
        return v[len(v) * 2 // 3]

    party = [struct.unpack_from("<ii", d, P + 0x39cb8 + 8 * i) for i in range(7)]
    party = [e for e in party if 0 <= e[0] <= 4]
    hero = BASE[0]
    set_classes(d, hero, HERO[:3], HERO[3]); set_weapon(d, hero, pick(HERO[4]), HERO[4])
    for kind, slot in party:
        if kind == 3:
            r = BASE[3] + REC * slot
            set_classes(d, r, CARLOS[:3], CARLOS[3]); set_weapon(d, r, pick(CARLOS[4]), CARLOS[4])
    for slot, name, j0, j1, j2, lv, wc in ADDED:
        if len(party) >= n:
            break
        r = BASE[2] + REC * slot
        assert struct.unpack_from("<i", d, r + 0x60)[0] > 0, "kind 2 slot %d is empty" % slot
        nm = name.encode()
        d[r + 0x40:r + 0x60] = nm.ljust(0x20, b"\0")
        set_classes(d, r, (j0, j1, j2), lv); set_weapon(d, r, pick(wc), wc)
        party.append((2, slot))
    for i in range(7):
        k, s = party[i] if i < len(party) else (-1, 0)
        struct.pack_into("<ii", d, P + 0x39cb8 + 8 * i, k, s)

    if money is not None:
        struct.pack_into("<q", d, 0xa5590, money)
    os.makedirs(dst)
    for f in os.listdir(src):                            # the slot's other files (.slot0) as they were
        if f != "savedata00.dat":
            shutil.copy2(os.path.join(src, f), os.path.join(dst, f))
    open(os.path.join(dst, "savedata00.dat"), "wb").write(d)
    print("party:", party, "money:", struct.unpack_from("<q", d, 0xa5590)[0])
    for kind, slot in party:
        r = BASE[kind] + REC * slot
        jobs = struct.unpack_from("<iii", d, r + 0x6c)
        lv = [struct.unpack_from("<i", d, r + 0x3c0 + 16 * (j - 1))[0] for j in jobs]
        w = d[r + 0x80 + 0x54:r + 0x80 + 0x54 + 0x40].split(b"\0")[0].decode("utf-8", "replace")
        print("  %-10s classes %s levels %s weapon %s" % (d[r + 0x40:r + 0x60].split(b"\0")[0].decode("utf-8", "replace"), jobs, lv, w))


if __name__ == "__main__":
    main()
