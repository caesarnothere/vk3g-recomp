"""Inventory of the menu manager's 116 views for the mouse (stage 3, "100% mouse in every menu", step 1).

Static, from the game's own data (no run needed; a run showed only views 1 and 3 have their layouts loaded in the
plaza: the others load on opening):
  - work/stage3/menu-classes.txt: views (ctor, vtable, layout strings), MENU_TYPE controllers and the views they use;
  - the 1.05 eboot ELF: each view's vtable slots +0x50 + 4*code, the per-key hooks the shared list's key handler
    (fn_8119d9f0) calls for codes 0..9 (0 ○, 1 ×, 2 △?, 3 □?, 4 ↓, 5 ↑, 6 →, 7 ←, 8 R, 9 L: from the controllers'
    calls, pad index 12 up -> 5, 14 down -> 4, 13 right -> 6, 15 left -> 7, 5 R -> 8, 4 L -> 9); a slot is the view's
    own when it differs from the list base's vtable (0x81612bb0) and is not an empty function. No view hooks 8 / 9:
    pages and tabs (L / R) are the controllers' (below);
  - the controllers (MENU_TYPE): the pad keys their code checks -- fn_8112b972 (pressed) / fn_8112ba5e (repeating)
    with the game's pad index in r0: 0 △, 1 ○, 2 ×, 3 □ (Vita bits 12..15), 4 L, 5 R (bits 8, 9), 8 SELECT, 11 START,
    12 ↑, 13 →, 14 ↓, 15 ← (bits 4..7; deduced from use counts and the arrows' codes) -- walked from the controller's
    vtable through calls 3 deep inside the controllers' code (0x810d0000..0x8113c000);
  - the recompiled C: which sub-objects the view's ctor builds (the shared cursor fn_8100285c, ...);
  - the layouts (.ana, tools/vk3/ana.py): parts drawn from tab, arrow and button textures.
Use: python -I tools/vk3/menu_inventory.py <recomp dir> <eboot.bin.elf> <Data dir> <out.md>
"""
import glob
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ana import read_ana  # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
CLASSES = os.path.join(ROOT, 'work', 'stage3', 'menu-classes.txt')
LIST_VT, BASE_VT = 0x81612bb0, 0x81607ef8
KEYS = ['○', '×', '△', '□', '↓', '↑', '→', '←', 'R', 'L']
PAD = {0: '△', 1: '○', 2: '×', 3: '□', 4: 'L', 5: 'R', 8: 'SELECT', 11: 'START', 12: '↑', 13: '→', 14: '↓', 15: '←'}
CURSOR_CTOR = 0x8100285c

# the survey's verdict per MENU_TYPE (TOOLS "Menu survey", 2026-12-17, with the shop by its path)
WORKS = {0x06, 0x07, 0x08, 0x09, 0x0a, 0x0d, 0x10, 0x12, 0x15, 0x19, 0x1b, 0x1d, 0x1e, 0x20, 0x21, 0x22, 0x24, 0x25,
         0x2a, 0x31, 0x3d, 0x3f, 0x40, 0x41, 0x42, 0x43, 0x44, 0x56, 0x5a}
PARTLY = {0x1a, 0x27}
EMPTY = {0x13, 0x14, 0x1c, 0x26, 0x1f, 0x23, 0x48, 0x49}
TOUCH = {0x2b, 0x2c, 0x2e, 0x30}
NET = set(range(0x5d, 0x6e))
NOTMENU = {0x6e, 0x6f, 0x70, 0x71}


def verdict(t):
    for s, v in ((WORKS, 'works'), (PARTLY, 'partly'), (EMPTY, 'empty'), (TOUCH, 'touch'), (NET, 'net'),
                 (NOTMENU, 'not a menu')):
        if t in s:
            return v
    return 'unreached'


class Elf:
    def __init__(self, path):
        self.b = open(path, 'rb').read()
        ph, n = struct.unpack_from('<I', self.b, 0x1c)[0], struct.unpack_from('<H', self.b, 0x2c)[0]
        self.segs = []
        for i in range(n):
            t, off, va, _, fs, _ = struct.unpack_from('<6I', self.b, ph + 32 * i)
            if t == 1:
                self.segs.append((va, off, fs))

    def u16(self, va):
        for b, o, s in self.segs:
            if b <= va < b + s:
                return struct.unpack_from('<H', self.b, o + va - b)[0]
        return None

    def u32(self, va):
        lo, hi = self.u16(va), self.u16(va + 2)
        return None if lo is None or hi is None else lo | hi << 16

    def resolve(self, fn):
        """a thumb function address (odd) -> the real function behind push {r4,lr}; bl X; pop {r4,pc} thunks"""
        a = fn & ~1
        for _ in range(3):
            if self.u16(a) == 0xb510 and self.u16(a + 6) == 0xbd10:
                h1, h2 = self.u16(a + 2), self.u16(a + 4)
                if h1 >> 11 == 0b11110 and (h2 >> 14) & 3 == 3:
                    s = (h1 >> 10) & 1
                    j1, j2 = (h2 >> 13) & 1, (h2 >> 11) & 1
                    i1, i2 = 1 - (j1 ^ s), 1 - (j2 ^ s)
                    off = (s << 24) | (i1 << 23) | (i2 << 22) | ((h1 & 0x3ff) << 12) | ((h2 & 0x7ff) << 1)
                    if s:
                        off -= 1 << 25
                    a = (a + 6 + off) & 0xffffffff
                    if h2 & 0x1000 == 0:  # blx: ARM target
                        a &= ~3
                    continue
            break
        return a

    def empty(self, a):
        return self.u16(a) == 0x4770  # bx lr


def parse_classes():
    views, types = {}, {}
    sec = None
    for line in open(CLASSES, encoding='utf-8'):
        if line.startswith('## A)'):
            sec = 'A'
            continue
        if line.startswith('## B)'):
            sec = 'B'
            continue
        if line.startswith('## C)'):
            sec = None
        p = [x.strip() for x in line.split('|')]
        if sec == 'B' and re.match(r'0x[0-9a-f]{2}$', p[0]):
            views[int(p[0], 16)] = {'ctor': int(p[1], 16), 'vt': int(p[2], 16),
                                    'layouts': [x.strip() for x in p[4].split(',') if x.strip().endswith('.ana')],
                                    'chain': p[5]}
        if sec == 'A' and re.match(r'0x[0-9a-f]{2} ', p[0]):
            t = int(p[0][:4], 16)
            name = p[0][5:].strip()
            vs = [int(x, 16) for x in re.findall(r"'(0x[0-9a-f]+)'", line)]
            types[t] = {'name': name, 'views': vs, 'vt': int(p[4], 16) if p[4].startswith('0x') else 0}
    return views, types


def scan_calls(rdir):
    """each function's bl targets, and its pad checks (check function, pad index from the last movs r0 before it)"""
    fnre = re.compile(r'^void fn_([0-9a-f]+)\(Cpu')
    ins = re.compile(r'^L_[0-9a-f]+: /\* (.*?) \*/')
    calls, pads, cur, win = {}, {}, None, []
    for f in sorted(glob.glob(os.path.join(rdir, 'game_part*.c'))):
        for line in open(f, encoding='utf-8', errors='replace'):
            m = fnre.match(line)
            if m:
                cur = int(m.group(1), 16)
                calls[cur], pads[cur], win = [], set(), []
                continue
            if cur is None:
                continue
            m = ins.match(line)
            if not m:
                continue
            t = m.group(1)
            win = (win + [t])[-4:]
            mm = re.match(r'bl #0x([0-9a-f]+)$', t)
            if mm:
                a = int(mm.group(1), 16)
                calls[cur].append(a)
                if a in (0x8112b972, 0x8112ba5e):
                    for x in win[-4:-1]:
                        q = re.match(r'movs r0, #(\w+)$', x)
                        if q:
                            pads[cur].add(int(q.group(1), 0))
    return calls, pads


def controller_keys(elf, calls, pads, vt):
    keys, seen, stack = set(), set(), []
    for k in range(32):
        s = elf.u32(vt + 4 * k)
        if s and 0x810d0000 <= (s & ~1) < 0x8113c000:
            stack.append((elf.resolve(s), 0))
        elif s and 0x81370000 <= (s & ~1) < 0x81380000:
            stack.append((elf.resolve(s), 0))
    while stack:
        fn, d = stack.pop()
        if fn in seen:
            continue
        seen.add(fn)
        keys |= pads.get(fn, set())
        if d < 3:
            for t in calls.get(fn, []):
                if 0x810d0000 <= t < 0x8113c000:
                    stack.append((t, d + 1))
    return keys


ART = [('tabs', re.compile(r'tub|tab', re.I)),
       ('arrows', re.compile(r'arw|arrow|_rl$|icon_lr', re.I)),
       ('buttons', re.compile(r'^btn_|^shop_(tch|dt|btl)_|title_list', re.I)),
       ('numbers', re.compile(r'^menu_common_num$'))]


def layout_art(data, rel):
    paths = glob.glob(os.path.join(data, '**', rel.replace('/', os.sep)), recursive=True)
    if not paths:
        return None
    a = read_ana(paths[0])
    found = {}
    for i, n in enumerate(a['textures']):
        k = sum(1 for p in a['parts'] if p['tex'] == i)
        if not k:
            continue
        for kind, rx in ART:
            if rx.search(n):
                found.setdefault(kind, []).append('%s x%d' % (n, k))
    return found


def main():
    rdir, elfp, data, out = sys.argv[1:5]
    elf = Elf(elfp)
    views, types = parse_classes()
    calls, pads = scan_calls(rdir)
    used_by = {}
    for t, d in types.items():
        for v in d['views']:
            if v > 1:  # view 1 (menu_common: help bar, title) is used by nearly all
                used_by.setdefault(v, []).append(t)
    rows = []
    for vi in sorted(views):
        v = views[vi]
        islist = '0x8119d3fe' in v['chain']
        ref = LIST_VT if islist else BASE_VT
        own = []
        for k in range(10):
            s, r = elf.u32(v['vt'] + 0x50 + 4 * k), elf.u32(ref + 0x50 + 4 * k)
            if s is not None and s != r and not elf.empty(elf.resolve(s)):
                own.append(KEYS[k])
        sub = set()
        stack = [(v['ctor'], 0)]
        while stack:
            fn, d = stack.pop()
            for t in calls.get(fn, []):
                if t == CURSOR_CTOR:
                    sub.add('cursor')
                if d < 2 and t not in (0x81009490, 0x8119d3fe, 0x8100a41e, 0x81241f48):
                    stack.append((t, d + 1))
        art = {}
        for lay in v['layouts']:
            a = layout_art(data, lay)
            for kk, vv in (a or {}).items():
                art.setdefault(kk, []).extend(vv)
        ts = used_by.get(vi, [])
        rows.append((vi, islist, 'cursor' in sub, own, art, v['layouts'], ts))
    with open(out, 'w', encoding='utf-8', newline='\n') as f:
        f.write('# Menu inventory: the 116 views (generated by tools/vk3/menu_inventory.py, do not edit by hand)\n\n')
        f.write('keys = the per-key hooks of its own vtable (codes 0..9 of the shared list key handler; L / R = pages or '
                'tabs); art = drawn tab / arrow / button parts in its layouts (static); types = MENU_TYPEs whose '
                'controller uses it, with the survey verdict.\n\n')
        f.write('| view | list base | cursor | own keys | art (layouts) | layouts | MENU_TYPE (verdict) |\n|---|---|---|---|---|---|---|\n')
        for vi, il, cu, own, art, lays, ts in rows:
            arts = '; '.join('%s: %s' % (k, ', '.join(vv)) for k, vv in art.items())
            tv = ', '.join('%02x %s (%s)' % (t, types[t]['name'] or '?', verdict(t)) for t in ts)
            f.write('| %d | %s | %s | %s | %s | %s | %s |\n' % (vi, 'yes' if il else '', 'yes' if cu else '',
                    ' '.join(own), arts, ', '.join(os.path.basename(x) for x in lays), tv))
    order = [12, 14, 15, 13, 1, 2, 0, 3, 4, 5, 8, 11]
    with open(out, 'a', encoding='utf-8', newline='\n') as f:
        f.write('\n## MENU_TYPEs: the keys their controllers read\n\n')
        f.write('L / R = pages or tabs (need clickable arrows / tabs or the help bar); ← → in a list = values or '
                'columns; △ □ SELECT = extra actions (help bar). Views: the views it uses besides 1 (help bar).\n\n')
        f.write('| MENU_TYPE | name | verdict | controller keys | views |\n|---|---|---|---|---|\n')
        for t in sorted(types):
            d = types[t]
            ks = controller_keys(elf, calls, pads, d['vt']) if d['vt'] else set()
            f.write('| %02x | %s | %s | %s | %s |\n' % (t, d['name'] or '?', verdict(t),
                    ' '.join(PAD[k] for k in order if k in ks), ', '.join(str(v) for v in d['views'] if v != 1)))
    print('views', len(rows), 'list', sum(r[1] for r in rows), 'cursor', sum(r[2] for r in rows),
          'with L/R', sum(1 for r in rows if 'L' in r[3] or 'R' in r[3]),
          'with art', sum(1 for r in rows if r[4]))


if __name__ == '__main__':
    main()
