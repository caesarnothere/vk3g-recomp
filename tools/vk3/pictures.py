"""The game's captions that are pictures: white text on a clear 1024x128 texture, faded in by the story scenes
(ScreenEffect, GxArchivedFile011.dat). Drawn here from our text in the game's own font, at twice the size.

    python tools/vk3/pictures.py <app0> <translation dir> <out dir>      (also run by translation.py apply)

translation/en/pc/captions.json: per archive entry the hash the texture pack knows it by, and its text or the message
label that has it already ("MES_EV_GOLD_09/MSG_GOLD_09_901"). Out: <out dir>/textures/vk3/<hash>.png, which the runtime
takes as replacements (RECOMP_TEXTURE_PACK, runtime/gfx/texpack.c). Nothing of the game is stored: the font is read from
the player's dump, the texts are ours. The font's layout: packs/PCSG00307/wheels.c font_load.
"""
import json
import os
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gdat  # noqa: E402

SCALE = 2            # the pictures' size over the game's
CAP = 14.5           # the capitals' height and the lines' distance, in the game's pixels
PITCH = 27
SPACE = 11           # the space's advance in the font's units (its own, 6, is a kana text's)


class Font:
    def __init__(self, app0, kanji=False):   # kanji: every character, not the Latin ones alone
        raw = open(os.path.join(app0, "finalizedCommon/VK3/Font/FontBase_table.csh"), "rb").read()
        j = raw.index(b"BILZ")
        t = zlib.decompress(raw[j + 16:])
        nf, cnt = struct.unpack_from(">II", t, 0)
        self.g = {}
        for i in range(cnt):
            off = [x & 0x7fffff for x in struct.unpack_from(">9I", t, 8 + 4 * i * nf)]
            ch = t[off[0]:t.index(b"\0", off[0])].decode("utf-8", "replace")
            if len(ch) == 1 and (kanji or ord(ch) < 128):
                page, x, y = (struct.unpack_from(">I", t, o)[0] for o in off[1:4])
                w, h, lsb, top, adv = (struct.unpack_from(">f", t, o)[0] for o in off[4:9])
                self.g[ch] = (page, x, y, int(w), int(h), lsb, top, adv)
        order = sorted(range(14), key=str)   # page p is entry 13 + its name's rank ("FontBase_10" before "FontBase_2")
        need = {g[0] for g in self.g.values()}
        self.pages = {}
        for k, e in gdat.entries(os.path.join(app0, "masterPSP2/GxArchivedFile008.dat")):
            if 13 <= k < 27 and order[k - 13] in need:
                self.pages[order[k - 13]] = gdat.unpack(e)[2][12:12 + 512 * 512]

    def line(self, s):
        """A line at the font's own size (capitals 22 px): (width, 40 rows of coverage 0..255, baseline at row 30)."""
        w = int(sum(self.g[c][7] if c in self.g and c != " " else SPACE for c in s)) + 8
        rows = [bytearray(w) for _ in range(40)]
        pen = 3.0
        for c in s:
            if c == " " or c not in self.g:
                pen += SPACE
                continue
            page, gx, gy, gw, gh, lsb, top, adv = self.g[c]
            px, x0, y0 = self.pages[page], round(pen + lsb), round(30 - top)
            for y in range(gh):
                if 0 <= y0 + y < 40:
                    src, r = px[(gy + y) * 512 + gx:(gy + y) * 512 + gx + gw], rows[y0 + y]
                    for x, v in enumerate(src):
                        if v and 0 <= x0 + x < w:
                            r[x0 + x] = max(r[x0 + x], v)
            pen += adv
        return w, rows


def _weights(n, m):
    """Catmull-Rom taps for m samples over n."""
    out, sc = [], n / m
    fs = max(sc, 1.0)

    def cubic(x):
        x = abs(x)
        return (1.5 * x - 2.5) * x * x + 1 if x < 1 else ((-0.5 * x + 2.5) * x - 4) * x + 2 if x < 2 else 0.0
    for o in range(m):
        c = (o + 0.5) * sc
        lo, hi = max(0, int(c - 2 * fs)), min(n, int(c + 2 * fs) + 1)
        w = [cubic((i + 0.5 - c) / fs) for i in range(lo, hi)]
        t = sum(w) or 1
        out.append((lo, [x / t for x in w]))
    return out


def resize(rows, w, h, W, H):
    wx, wy = _weights(w, W), _weights(h, H)
    mid = [[sum(r[lo + i] * k for i, k in enumerate(ws)) for lo, ws in wx] if any(r) else None for r in rows]
    out = []
    for lo, ws in wy:
        acc = [0.0] * W
        for i, k in enumerate(ws):
            r = mid[lo + i]
            if r:
                acc = [a + b * k for a, b in zip(acc, r)]
        # the edges firmed up after the stretch, as keyicons.c label_cov does (the font is one bit deep)
        line = bytearray(W)
        for x, v in enumerate(acc):
            v = (v / 255 - 0.2) / 0.6
            if v > 0:
                v = min(v, 1.0)
                line[x] = round(255 * v * v * (3 - 2 * v))
        out.append(line)
    return out


def png_white(path, w, h, alpha):
    raw = b"".join(b"\0" + b"".join(b"\xff\xff\xff" + bytes((a,)) for a in r) if any(r) else b"\0" + b"\xff\xff\xff\0" * w for r in alpha)

    def ch(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + ch(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)) + ch(b"IDAT", zlib.compress(raw, 6)) + ch(b"IEND", b""))


def caption(font, text, w, h):
    W, H, f = w * SCALE, h * SCALE, CAP * SCALE / 22
    out = [bytearray(W) for _ in range(H)]
    lines = text.split("\n")
    for n, s in enumerate(lines):
        lw, rows = font.line(s)
        tw, th = round(lw * f), round(40 * f)
        if tw > W - 80 * SCALE:
            tw = W - 80 * SCALE
        im = resize(rows, lw, 40, tw, th)
        mid = H / 2 + (n - (len(lines) - 1) / 2) * PITCH * SCALE
        x0, y0 = (W - tw) // 2, round(mid + CAP * SCALE / 2 - 30 * f)
        for y, r in enumerate(im):
            if 0 <= y0 + y < H:
                out[y0 + y][x0:x0 + tw] = r
    return W, H, out


def draw(app0, tr_dir, out_dir):
    src = os.path.join(tr_dir, "pc", "captions.json")
    if not os.path.exists(src):
        return 0, 0
    doc = json.load(open(src, encoding="utf-8"))
    msg = json.load(open(os.path.join(tr_dir, "Data/Msg/Msg.xbb.json"), encoding="utf-8"))["blocks"]
    dst = os.path.join(out_dir, "textures", "vk3")
    os.makedirs(dst, exist_ok=True)
    state = os.path.join(dst, "made.json")   # what each picture was drawn from: only changed ones are drawn again
    old = json.load(open(state, encoding="utf-8")) if os.path.exists(state) else {}
    new, font, made = {}, None, 0
    for key, e in doc["captions"].items():
        text = e.get("text")
        if text is None:
            block, label = e["label"].split("/")
            m = msg[block][label]
            text = (m["text"] if "text" in m else m["fields"][2]).replace("\r", "")
        text = "\n".join(s.strip() for s in text.strip("\n").split("\n"))
        name, sig = e["hash"] + ".png", f"{SCALE} {CAP} {PITCH} {SPACE} {text}"
        path, new[name] = os.path.join(dst, name), sig
        if old.get(name) == sig and os.path.exists(path):
            continue
        font = font or Font(app0)
        W, H, a = caption(font, text, *e["size"])
        png_white(path, W, H, a)
        made += 1
    json.dump(new, open(state, "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    return len(new), made


if __name__ == "__main__":
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    print("captions: %d, drawn now %d" % draw(*sys.argv[1:4]))
