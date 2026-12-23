"""The game's own pictures with words on them (menu tabs, buttons, prompts), redrawn in English at four times the size, and
the rest of the interface's pictures enlarged the same way (sharp at 4K).

    python -I tools/vk3/signs.py <app0> <translation dir> <out dir>     (also run by translation.py apply)

translation/en/pc/signs.json:
  "signs": the picture ("archive:entry" of the player's dump), its hash (the name the texture pack knows it by), its size,
           "ops": what of the Japanese is taken away, in the picture's own pixels, half-open boxes x0 y0 x1 y1:
               clear (nothing left)   fade (gone by y1)   rise (whole again by y1)   row / col (filled across / down from the pixels beside the box)   swoosh (the quest's)
           "text": lines of ours: t (or "@key" of ui_text.json), x and align l / c, cy the capitals' middle, cap their height,
               style (STYLES), gap between the letters' ink, wide the ink's width (x is then where the ink begins), max the widest it may be, arc the radius of the circle the line stands on,
               high its height over the font's own (the game's wide, low letters)
           "us": the same picture in the official English release (VK3_US or work/us/app0, the player's own copy): taken whole
               instead with "us_ops" (icon: x y r, a round of the Japanese one, whose buttons are GOLD's; then dx dy and at of the picture it is better taken from) and
               "us_text"; ops and text above are then only for a player without that copy
  "up":    pictures only enlarged ("up2": twice, not four times).
  "fonts": the letters of all running text (one bit deep in the game: steps at 4K), each drawn smooth in its own cell: the
           font's table and its pages in the table's order ("archive:entry", hash).
translation/ja/pc/signs.json: the same for the game in Japanese (its small signs set anew in the message font, the painted ones
enlarged), drawn to <out dir>/ja; the fonts and the pictures without words are the ones above.
Out: <out dir>/textures/vk3ui/<hash>.dds. Nothing of the game is stored here: the pictures come from the player's dump, the
words and the drawing are ours. The words follow the official release where it has them (Consumable, Pending, Search...).
"""
import array
import concurrent.futures
import ctypes
import json
import math
import os
import struct
import subprocess
import sys
import threading
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gdat  # noqa: E402
import pictures  # noqa: E402

S = 4
CAPS = 26            # the capitals' height in the font's own pixels
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = os.path.join(os.path.dirname(os.path.abspath(__file__)), "pic.c")
CC = os.environ.get("VK3_CC") or os.path.join(ROOT, "external/nativ-win/ProjectNativ/toolchain/llvm-mingw/bin/x86_64-w64-mingw32-clang.exe")
FONT_VERSION, FONT_ROUND, FONT_MID = 6, 4.6, 0.44   # the running text: how much of its steps is rounded off (pic_line), how bold
JA_VERSION = 4   # the Japanese letters, in the running text and on the signs: pic_taut
VERSION = 4, 2       # raised when the enlarging / the painting changes: all pictures / those with words are made again

# layers under the letters, then their colour (top, bottom): (kind, colour, opacity, grown px, blur px, dx, dy), in the picture's pixels
WHITE, RED, GREY, INK = (1, 1, 1), (0.663, 0.008, 0.008), (0.478, 0.478, 0.478), (0.13, 0.13, 0.13)
STYLES = {
    "white": ([], WHITE, WHITE, 1),
    "red": ([], RED, RED, 1),
    "dim": ([], GREY, GREY, 1),
    "ink": ([], INK, INK, 1),
    "brown": ([], (0.36, 0.25, 0.22), (0.36, 0.25, 0.22), 1),
    "light": ([((0, 0, 0), 0.8, 0, 0, 1, 1)], WHITE, WHITE, 1),
    "outline": ([((0, 0, 0), 0.9, 1, 0, 0, 0)], WHITE, WHITE, 1),
    "icon": ([((0, 0, 0), 0.75, 1, 1, 0, 0)], WHITE, WHITE, 1),
    "icon_on": ([((1, 0.55, 0.25), 0.8, 3, 2, 0, 0), ((1, 1, 1), 1, 2, 0, 0, 0)], RED, RED, 1),
    "icon_in": ([((1, 1, 1), 1, 2.8, 0, 0, 0)], RED, RED, 1),   # (over the picture's own glow)
    "icon_ja": ([((1, 0.55, 0.25), 0.8, 4.6, 2, 0, 0), ((1, 1, 1), 1, 3.4, 0, 0, 0)], RED, RED, 1),   # (as wide as the original Japanese has it)
    "clear": ([((0.05, 0.05, 0.05), 0.75, 1, 0, 4, 3), ((0, 0, 0), 1, 1, 0, 0, 0)], (1, 1, 1), (0.62, 0.6, 0.55), 1),
    "love": ([((0.75, 0, 0.75), 0.7, 3, 2, 0, 1), ((0.8, 0.1, 0.8), 1, 1, 0, 0, 0)], (1, 0.62, 1), (0.97, 0.42, 0.95), 1),
    "hot": ([((1, 0.1, 0), 0.55, 2, 1, 0, 0), ((0.25, 0, 0), 0.85, 1, 0.5, 1, 1)], (1, 0.42, 0.08), (0.9, 0.12, 0), 1),
    "warm": ([((1, 0.35, 0), 0.55, 2, 1, 0, 0), ((0.3, 0.1, 0), 0.85, 1, 0.5, 1, 1)], (1, 0.8, 0.1), (1, 0.5, 0), 1),
    "pale": ([((0.9, 0.8, 0), 0.55, 2, 1, 0, 0), ((0.3, 0.25, 0), 0.85, 1, 0.5, 1, 1)], (1, 1, 0.65), (0.95, 0.88, 0.35), 1),
}
RAISED = {"hot": ((1, 0.8, 0.55), (0.6, 0, 0)), "warm": ((1, 1, 0.7), (0.75, 0.25, 0)), "pale": ((1, 1, 1), (0.65, 0.55, 0.1))}   # the letters' lit and shaded rims


def lib():
    dll = os.path.join(os.environ.get("VK3_WORK") or os.path.join(ROOT, "work"), "pic-%08x.dll" % zlib.crc32(open(SRC, "rb").read()))
    if not os.path.exists(dll):   # (named by its source: a player's copy keeps the older version's, and file dates say nothing there)
        subprocess.check_call([CC, "-O3", "-ffast-math", "-march=x86-64-v2", "-shared", "-o", dll + ".new", SRC])
        os.replace(dll + ".new", dll)
    d = ctypes.CDLL(dll)
    F, P, I = ctypes.c_float, ctypes.c_void_p, ctypes.c_int
    d.pic_dec.argtypes = [ctypes.c_char_p, I, I, I, I, P]
    d.pic_up.argtypes = [P, I, I, I, P]
    d.pic_line.argtypes = [ctypes.c_char_p, I, I, P, I, I, F, F]
    d.pic_taut.argtypes = [ctypes.c_char_p, I, I, P, I, I]
    d.pic_rim.argtypes = [P, I, I, I, I, I]
    d.pic_soft.argtypes = [P, I, I, I, I]
    d.pic_paint.argtypes = [P, I, I, P, I, I, I, I, P, P, I, I, F]
    d.pic_turn.argtypes = [P, I, I, F, F, F, P, I, I, F, F]
    d.pic_bc3.argtypes = [P, I, I, P, P]
    return d


class Dump:
    def __init__(self, app0):
        self.app0, self.files = app0, {}

    def entry(self, at):
        arc, k = at.split(":")
        if arc not in self.files:
            self.files[arc] = open(os.path.join(self.app0, f"masterPSP2/GxArchivedFile{arc}.dat"), "rb").read()
        d = self.files[arc]
        off, size = struct.unpack_from("<II", d, 8 + 8 * int(k))
        return gdat.unpack(d[off:off + size])[2]


def take_away(px, w, h, op, jp=None):
    kind = op[0]
    x0, y0, x1, y1 = (op[1:] + [0])[:4]

    def get(x, y):
        o = 4 * (y * w + x)
        return px[o:o + 4]

    def mix(a, b, f):
        return bytes(round(p + (q - p) * f) for p, q in zip(a, b))
    if kind == "icon":
        cx, cy, r = op[1:4]
        sx, sy = op[4:6] if len(op) > 5 else (0, 0)
        for y in range(int(cy - r), int(cy + r) + 2):
            for x in range(int(cx - r), int(cx + r) + 2):
                f, o = max(0.0, min(1.0, r + 0.5 - math.hypot(x + 0.5 - cx, y + 0.5 - cy))), 4 * (y * w + x)
                q = 4 * ((y + sy) * w + x + sx)
                px[o:o + 4] = mix(px[o:o + 4], jp[q:q + 4], f)
    elif kind == "clear":
        for y in range(y0, y1):
            px[4 * (y * w + x0):4 * (y * w + x1)] = bytes(4 * (x1 - x0))
    elif kind == "row":
        for y in range(y0, y1):
            a, b = get(x0 - 1, y), get(x1, y)
            px[4 * (y * w + x0):4 * (y * w + x1)] = b"".join(mix(a, b, (x - x0 + 1) / (x1 - x0 + 1)) for x in range(x0, x1))
    elif kind == "col":
        for x in range(x0, x1):
            a, b = get(x, y0 - 1), get(x, y1)
            for y in range(y0, y1):
                px[4 * (y * w + x):4 * (y * w + x) + 4] = mix(a, b, (y - y0 + 1) / (y1 - y0 + 1))
    elif kind == "fade":   # gone by y1
        for y in range(y0, y1):
            for x in range(x0, x1):
                o = 4 * (y * w + x) + 3
                px[o] = px[o] * (y1 - y) // (y1 - y0 + 1)
    elif kind in ("blank", "dark"):   # the old letters gone into their white outline / dark halo, what is around them kept
        for y in range(y0, y1):
            for x in range(x0, x1):
                o = 4 * (y * w + x)
                if kind == "dark":
                    px[o:o + 4] = bytes((0, 0, 0, min(px[o + 3], 170)))
                elif px[o + 3] >= 235:
                    px[o:o + 4] = bytes((255, 255, 255, 255))
    elif kind == "rise":   # nothing at y0, whole again by y1
        for y in range(y0, y1):
            for x in range(x0, x1):
                o = 4 * (y * w + x) + 3
                px[o] = px[o] * (y - y0 + 1) // (y1 - y0 + 1)
    elif kind == "swoosh":   # the stroke's light body: its upper edge a bow from op[5] at the ends to op[6] in its middle
        lo, hi = op[5], op[6]
        for x in range(x0, x1):
            u = 2 * (x - x0) / (x1 - x0) - 1
            top, v = lo + (hi - lo) * (1 - u * u), round(235 - (105 * (-u) ** 1.5 if u < 0 else 40 * u))
            for y in range(y0, y1 + (2 if -0.55 < u < 0.75 else 0)):   # (its lower edge falls away to the right)
                px[4 * (y * w + x):4 * (y * w + x) + 4] = bytes((v, v, v, round(255 * max(0.0, min(1.0, y + 1 - top)))))
                if u > 0.8 and y >= 85 - 15 * (u - 0.8):   # the second stroke's dark edge begins
                    px[4 * (y * w + x):4 * (y * w + x) + 3] = bytes(3)
    else:
        raise ValueError(kind)


class Latin:
    """The official release's own smooth letters (FontBaseOutline), the very ones its signs are written in."""

    def __init__(self, us, d):
        name, first = "FontBaseOutline", 11847
        raw = open(os.path.join(us.app0, f"finalizedCommon/VK3/Font/{name}_table.csh"), "rb").read()
        t = zlib.decompress(raw[raw.index(b"BILZ") + 16:])
        n, self.g, pages = struct.unpack_from(">II", t, 0), {}, {}
        for i in range(n[1]):
            off = [x & 0x7fffff for x in struct.unpack_from(">%dI" % n[0], t, 8 + 4 * i * n[0])]
            ch = t[off[0]:t.index(b"\0", off[0])].decode("utf-8", "replace")
            if len(ch) == 1 and " " < ch <= "~":
                p, x, y = (struct.unpack_from(">I", t, o)[0] for o in off[1:4])
                w, h, lsb, top, adv = (struct.unpack_from(">f", t, o)[0] for o in off[4:9])
                if p not in pages:
                    e, b = us.entry("000:%d" % (first + p)), ctypes.create_string_buffer(256 * 256 * 4)
                    if struct.unpack_from("<HH", e, 0) != (256, 256) or not d.pic_dec(e[12:], len(e) - 12, 256, 256, e[6] >> 4, b):
                        raise ValueError(name)
                    pages[p] = b.raw[3::4]
                self.g[ch] = [bytes(pages[p][(y + r) * 256 + x:(y + r) * 256 + min(256, x + math.ceil(w))]) for r in range(math.ceil(h)) if y + r < 256], lsb, top, adv
        rows, _, top, _ = self.g["H"]
        ink = [k for k, r in enumerate(rows) if max(r) > 127]
        self.up, self.cap = math.ceil(top) + 4, ink[-1] + 1 - ink[0]
        self.low = round(top) - ink[-1] - 1            # the baseline seen from the table's
        self.h, self.space = self.up + round(self.cap * 0.5), self.cap * 0.6

    def ink(self, c):
        """The columns the letter's ink takes in its cell"""
        x = [i for i, v in enumerate(map(max, *self.g[c][0])) if v > 100]
        return x[0], x[-1] + 1

    def line(self, s, gap=None):
        """(width, rows of coverage, baseline row); between the letters' ink always the same gap, as in the official signs"""
        gap = self.cap * 0.095 if gap is None else gap
        at, pen = [], 4.0
        for c in s:
            if c == " ":
                pen += self.space
                continue
            a, b = self.ink(c)
            at.append((c, round(pen - a)))
            pen += b - a + gap
        w = math.ceil(pen) + 8
        rows = [bytearray(w) for _ in range(self.h)]
        for c, x0 in at:
            src, _, top, _ = self.g[c]
            y0 = self.up - round(top) + self.low
            for y, r in enumerate(src):
                for x, v in enumerate(r):
                    if v and 0 <= y0 + y < self.h and 0 <= x0 + x < w and v > rows[y0 + y][x0 + x]:
                        rows[y0 + y][x0 + x] = v
        return w, rows, self.up


class Painter:
    def __init__(self, app0, words, us=None, ja=False):
        self.font, self.d, self.words, self.ja = pictures.Font(app0, ja), lib(), words, ja
        self.latin = Latin(us, self.d) if us else None

    def cover(self, e):
        """The line's coverage: (bytes, w, h, baseline row, x where the pen starts)."""
        s, cap, own = e["t"], e["cap"] * S, self.latin
        if own and all(c == " " or c in own.g for c in s):
            gap = e["gap"] * own.cap / e["cap"] if "gap" in e else None
            if "wide" in e:   # the ink's width given: the letters set apart to fill it
                ink = [x for x, v in enumerate(map(max, *own.line(s, 0)[1])) if v > 100]
                gap = (e["wide"] * own.cap / e["cap"] - (ink[-1] + 1 - ink[0])) / (len(s) - s.count(" ") - 1)
            (lw, rows, low), caps, sg, mid = own.line(s, gap), own.cap, 2.6, 0.45
        else:   # the message font: one bit deep, its steps smoothed out
            (lw, rows), low, caps, sg, mid = self.font.line(s)[:2], 30, CAPS, 4.6, 0.44
        f = cap / caps
        pen = next(x for x, v in enumerate(map(max, *rows)) if v > 100) if "wide" in e else 3
        fx = min(f, e["max"] * S / (lw - 8)) if "max" in e else f   # too wide: narrower, down to 85 %, then smaller too
        f = min(f, fx / 0.85)
        w, h = round(lw * fx), round(len(rows) * f * (high := e.get("high", 1)))
        c = ctypes.create_string_buffer(w * h)
        px = b"".join(bytes(r) for r in rows)
        if self.ja:
            self.d.pic_taut(px, lw, len(rows), c, w, h)
        else:
            self.d.pic_line(px, lw, len(rows), c, w, h, sg, mid)
        return c.raw, w, h, round(low * f * high), pen * fx, caps * f * high

    def text(self, cv, W, H, e):
        layers, top, bot, alpha = STYLES[e["style"]]
        c, w, h, base, pen, cap = self.cover(e)
        pad = 12 * S
        x = e["x"] * S - (w / 2 if e.get("align", "l") == "c" else pen)
        y = e["cy"] * S + cap / 2 - base
        if "arc" in e:
            plane, x0, y0 = self.arc(e, c, w, h, base, cap, W, H), 0, 0
            pw, ph, g0, g1 = W, H, round(e["cy"] * S - cap), round(e["cy"] * S + cap)
        else:
            pw, ph, plane = w + 2 * pad, h + 2 * pad, bytearray((w + 2 * pad) * (h + 2 * pad))
            for r in range(h):
                o = (r + pad) * pw + pad
                plane[o:o + w] = c[r * w:(r + 1) * w]
            x0, y0, g0, g1 = round(x) - pad, round(y) - pad, round(pad + base - cap), pad + base
        col = lambda t: (ctypes.c_float * 3)(*t)  # noqa: E731
        for rgb, a, grow, blur, dx, dy in layers:
            b = ctypes.create_string_buffer(bytes(plane), pw * ph)
            self.d.pic_soft(b, pw, ph, round(grow * S), round(blur * S))
            self.d.pic_paint(cv, W, H, b, pw, ph, x0 + dx * S, y0 + dy * S, col(rgb), col(rgb), 0, 0, a)
        b = ctypes.create_string_buffer(bytes(plane), pw * ph)
        self.d.pic_paint(cv, W, H, b, pw, ph, x0, y0, col(top), col(bot), g0, g1, alpha)
        for rgb, k in zip(RAISED.get(e["style"], ()), (4, -4)):
            b = ctypes.create_string_buffer(bytes(plane), pw * ph)
            self.d.pic_rim(b, pw, ph, k, k, 1)
            self.d.pic_paint(cv, W, H, b, pw, ph, x0, y0, col(rgb), col(rgb), 0, 0, 0.8)

    def arc(self, e, c, w, h, base, cap, W, H):
        """The line bent: cut in the gaps between its letters, each piece turned about the circle's middle below."""
        plane = ctypes.create_string_buffer(W * H)
        ink = [any(c[r * w + x] for r in range(h)) for x in range(w)]
        x, R = 0, e["arc"] * S
        while x < w:
            if not ink[x]:
                x += 1
                continue
            x1 = x
            while x1 < w and ink[x1]:
                x1 += 1
            gw = x1 - x + 4
            piece = bytearray(gw * h)
            for r in range(h):
                piece[r * gw + 2:r * gw + 2 + x1 - x] = c[r * w + x:r * w + x1]
            ang = ((x + x1) / 2 - w / 2) / R
            cx, cy = e["x"] * S + R * math.sin(ang), e["cy"] * S + cap / 2 + R * (1 - math.cos(ang))
            self.d.pic_turn(bytes(piece), gw, h, gw / 2, float(base), ang, plane, W, H, cx, cy)
            x = x1
        return plane.raw


def dds(w, h, levels, data):
    head = struct.pack("<4sIIIIIII44xII4sIIIIIIIIII", b"DDS ", 124, 0xA1007, h, w, len(data), 0, levels,
                       32, 4, b"DXT5", 0, 0, 0, 0, 0, 0x401008, 0, 0, 0, 0)
    return head + data


class Budget:
    """Memory for the pictures made at once: half of what is free now; one that takes more is made alone."""

    def __init__(self):
        m = (ctypes.c_ulonglong * 8)()   # MEMORYSTATUSEX: its length first, the free memory at 16
        ctypes.cast(m, ctypes.POINTER(ctypes.c_ulong))[0] = 64
        ctypes.windll.kernel32.GlobalMemoryStatusEx(m)
        self.all, self.used, self.free = min(m[2] // 2, 8 << 30), 0, threading.Condition()

    def __call__(self, make, size):
        n = size[0] * size[1] * 2000   # (measured: about 2 GB for 1024x1024)
        with self.free:
            self.free.wait_for(lambda: not self.used or self.used + n <= self.all)
            self.used += n
        try:
            return make()
        finally:
            with self.free:
                self.used -= n
                self.free.notify_all()


def one(p, dump, us, e, text, path):
    """One picture made and written; False: the dump holds another one there."""
    d, (w, h) = dump.entry(e["at"]), e["size"]
    fmt = d[6] >> 4
    px = ctypes.create_string_buffer(w * h * 4)
    if struct.unpack_from("<HH", d, 0) != (w, h) or fmt > 2 or not p.d.pic_dec(d[12:], len(d) - 12, w, h, fmt, px):
        return False
    ops, jp = e.get("ops"), px.raw
    if us and "us" in e:
        d = us.entry(e["us"])
        if struct.unpack_from("<HH", d, 0) != (w, h) or not p.d.pic_dec(d[12:], len(d) - 12, w, h, d[6] >> 4, px):
            return False
        ops = e.get("us_ops")
    if ops:
        b = bytearray(px.raw)
        for op in ops:
            src = jp
            if op[0] == "icon" and len(op) > 6:   # the round of another picture, a cleaner one
                d, q = dump.entry(op[6]), ctypes.create_string_buffer(w * h * 4)
                sw, sh = struct.unpack_from("<HH", d, 0)
                p.d.pic_dec(d[12:], len(d) - 12, sw, sh, d[6] >> 4, z := ctypes.create_string_buffer(sw * sh * 4))
                for y in range(min(h, sh)):
                    n = 4 * min(w, sw)
                    q[4 * w * y:4 * w * y + n] = z[4 * sw * y:4 * sw * y + n]
                src = q.raw
            take_away(b, w, h, op, src)
        px = ctypes.create_string_buffer(bytes(b), len(b))
    s = e.get("s", S)
    W, H = w * s, h * s
    cv = (ctypes.c_float * (W * H * 4))()
    p.d.pic_up(px, w, h, s, cv)
    for t in text:
        p.text(cv, W, H, t)
    out, lev = ctypes.create_string_buffer(W * H * 3 // 2 + 4096), ctypes.c_int()
    n = p.d.pic_bc3(cv, W, H, out, ctypes.byref(lev))
    with open(path, "wb") as f:
        f.write(dds(W, H, lev.value, out.raw[:n]))
    return True


def font_cells(app0, table):
    """page -> [(x, y, w, h, Japanese)] of a font's letters"""
    raw = open(os.path.join(app0, f"finalizedCommon/VK3/Font/{table}_table.csh"), "rb").read()
    t = zlib.decompress(raw[raw.index(b"BILZ") + 16:])
    nf, cnt = struct.unpack_from(">II", t, 0)
    out = {}
    for i in range(cnt):
        off = [x & 0x7fffff for x in struct.unpack_from(">6I", t, 8 + 4 * i * nf)]
        ch = t[off[0]:t.index(b"\0", off[0])].decode("utf-8", "replace")
        pg, x, y = (struct.unpack_from(">I", t, o)[0] for o in off[1:4])
        w, h = (int(struct.unpack_from(">f", t, o)[0]) for o in off[4:6])
        out.setdefault(pg, set()).add((x, y, w, h, "\u3000" <= ch[:1] < "\uff00"))
    return {k: sorted(v) for k, v in out.items()}


def font_page(d, dump, e, cells, path):
    """One page of a font made and written, as white letters: the game's shader takes their alpha."""
    b, (w, h), m = dump.entry(e["at"]), e["size"], 3
    if struct.unpack_from("<HH", b, 0) != (w, h) or len(b) < 12 + w * h:
        return False
    px, W, H = b[12:12 + w * h], w * S, h * S
    a = bytearray(W * H)
    for x, y, cw, ch, japanese in cells:
        cw, ch = min(cw, w - x), min(ch, h - y)
        if cw <= 0 or ch <= 0:
            continue
        lw, lh = cw + 2 * m, ch + 2 * m
        src = bytearray(lw * lh)
        for r in range(ch):
            src[(r + m) * lw + m:(r + m) * lw + m + cw] = px[(y + r) * w + x:(y + r) * w + x + cw]
        c = ctypes.create_string_buffer(lw * S * lh * S)
        if japanese:
            d.pic_taut(bytes(src), lw, lh, c, lw * S, lh * S)
        else:
            d.pic_line(bytes(src), lw, lh, c, lw * S, lh * S, FONT_ROUND, FONT_MID)
        out = c.raw   # (letters stand one pixel apart: each may use half of the gap)
        x0, x1 = max(0, x * S - 2), min(W, (x + cw) * S + 2)
        for r in range(max(0, y * S - 2), min(H, (y + ch) * S + 2)):
            o = (r - (y - m) * S) * lw * S + x0 - (x - m) * S
            a[r * W + x0:r * W + x1] = out[o:o + x1 - x0]
    cv = (ctypes.c_float * (W * H * 4))()
    f = [v / 255 for v in range(256)]
    plane = array.array("f", map(f.__getitem__, a))
    for c in range(4):
        cv[c::4] = plane
    out, lev = ctypes.create_string_buffer(W * H * 3 // 2 + 4096), ctypes.c_int()
    d.pic_bc3(cv, W, H, out, ctypes.byref(lev))
    n = sum((W >> i) * (H >> i) for i in range(3))   # (down to the game's own size: smaller, the letters would run into each other)
    with open(path, "wb") as o:
        o.write(dds(W, H, 3, out.raw[:n]))
    return True


def draw(app0, tr_dir, out_dir, ja=False):
    src = os.path.join(tr_dir, "pc", "signs.json")
    if not os.path.exists(src):
        return 0, 0
    doc = json.load(open(src, encoding="utf-8"))
    words = {} if ja else json.load(open(os.path.join(tr_dir, "pc", "ui_text.json"), encoding="utf-8"))["strings"]
    dst = os.path.join(out_dir, "textures", "vk3ui")
    os.makedirs(dst, exist_ok=True)
    state = os.path.join(dst, "made.json")
    old = json.load(open(state, encoding="utf-8")) if os.path.exists(state) else {}
    usdir = os.environ.get("VK3_US") or os.path.join(ROOT, "work", "us", "app0")
    us = Dump(usdir) if not ja and os.path.exists(os.path.join(usdir, "masterPSP2/GxArchivedFile000.dat")) else None
    new, jobs = {}, []
    for e in doc["signs"] + [dict(at=a, hash=h, size=[w, hh]) for a, h, w, hh in doc["up"]] + [dict(at=a, hash=h, size=[w, hh], s=2) for a, h, w, hh in doc.get("up2", [])]:
        name = e["hash"] + ".dds"
        text = [dict(t, t=words[t["t"][1:]] if t["t"][0] == "@" else t["t"]) for t in e.get("us_text" if us and "us" in e else "text", [])]
        sig = json.dumps([VERSION[:2 if "ops" in e else 1], e["at"], us and [e.get("us"), e.get("us_ops")], e.get("ops"), text, [repr((STYLES[t["style"]], RAISED.get(t["style"]))) for t in text]] + ([JA_VERSION] if ja and text else []), ensure_ascii=False)
        if name in new:
            continue
        new[name] = sig
        if old.get(name) != sig or not os.path.exists(os.path.join(dst, name)):
            jobs.append((e, text, os.path.join(dst, name)))
    dump, pages = Dump(app0), []
    for fo in doc.get("fonts", []):
        cells = None
        for k, (at, hsh, w, h) in enumerate(fo["pages"]):
            name = hsh + ".dds"
            new[name] = sig = json.dumps(["font", FONT_VERSION, at, FONT_ROUND, FONT_MID])
            if old.get(name) != sig or not os.path.exists(os.path.join(dst, name)):
                cells = cells or font_cells(app0, fo["table"])
                pages.append((dict(at=at, size=[w, h]), cells.get(k, []), os.path.join(dst, name)))
    if pages:
        d = lib()
        dump.entry(pages[0][0]["at"])
        with concurrent.futures.ThreadPoolExecutor(min(6, os.cpu_count() or 1)) as pool:
            for (e, _, path), ok in zip(pages, pool.map(lambda j: font_page(d, dump, *j), pages)):
                if not ok:
                    print("signs: not the font expected, left as it is:", e["at"])
                    del new[os.path.basename(path)]
    if jobs:   # the work is the library's, outside Python's lock: a few pictures at once
        p = Painter(app0, words, us, ja)
        for at in {e["at"][:3] + ":0" for e, _, _ in jobs}:
            dump.entry(at)
        if us:
            us.entry("000:0")
        jobs.sort(key=lambda j: -j[0]["size"][0] * j[0]["size"][1])
        room = Budget()
        with concurrent.futures.ThreadPoolExecutor(min(6, os.cpu_count() or 1)) as pool:
            for (e, _, path), ok in zip(jobs, pool.map(lambda j: room(lambda: one(p, dump, us, *j), j[0]["size"]), jobs)):
                if not ok:
                    print("signs: not the picture expected, left as it is:", e["at"])
                    del new[os.path.basename(path)]
    for f in os.listdir(dst):   # what the list no longer has
        if f.endswith(".dds") and f not in new:
            os.remove(os.path.join(dst, f))
    json.dump(new, open(state, "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    return len(new), len(jobs) + len(pages)


if __name__ == "__main__":
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    print("signs: %d, drawn now %d" % draw(*sys.argv[1:4]))
