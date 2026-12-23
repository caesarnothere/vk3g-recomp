"""The game's own icon (sce_sys/icon0.png of the player's copy) as a Windows icon for the game's program and its shortcut."""
import struct
import zlib


def pixels(png):
    """a PNG as Vita copies have it (8 bits, not interlaced) -> width, height, rows of (r, g, b, a)"""
    if png[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("not a PNG")
    at, parts = 8, {}
    while at < len(png):
        n, kind = struct.unpack_from(">I4s", png, at)
        parts[kind] = parts.get(kind, b"") + png[at + 8:at + 8 + n]
        at += 12 + n
    w, h, bits, colour, _, _, lace = struct.unpack(">IIBBBBB", parts[b"IHDR"])
    if bits != 8 or lace or colour not in (2, 3, 6) or not 0 < w <= 1024 or not 0 < h <= 1024:
        raise ValueError("a PNG of another kind")
    step = {2: 3, 3: 1, 6: 4}[colour]
    raw, line, rows = zlib.decompress(parts[b"IDAT"]), w * step, []
    before = bytearray(line)
    for y in range(h):
        f, cur = raw[y * (line + 1)], bytearray(raw[y * (line + 1) + 1:(y + 1) * (line + 1)])
        for x in range(line):
            a, b, c = cur[x - step] if x >= step else 0, before[x], before[x - step] if x >= step else 0
            if f == 4:
                p = a + b - c
                add = min((abs(p - a), 0, a), (abs(p - b), 1, b), (abs(p - c), 2, c))[2]
            else:
                add = (0, a, b, (a + b) // 2)[f]
            cur[x] = (cur[x] + add) & 255
        before = cur
        if colour == 3:
            pal, al = parts[b"PLTE"], parts.get(b"tRNS", b"")
            rows.append([(pal[i * 3], pal[i * 3 + 1], pal[i * 3 + 2], al[i] if i < len(al) else 255) for i in cur])
        else:
            rows.append([tuple(cur[i:i + 3]) + (cur[i + 3] if step == 4 else 255,) for i in range(0, line, step)])
    return w, h, rows


def scaled(w, h, rows, n):
    """n x n, each pixel the mean of what it covers"""
    out = []
    for y in range(n):
        y0, y1 = y * h // n, max((y + 1) * h // n, y * h // n + 1)
        row = []
        for x in range(n):
            x0, x1 = x * w // n, max((x + 1) * w // n, x * w // n + 1)
            box = [rows[j][i] for j in range(y0, y1) for i in range(x0, x1)]
            row.append(tuple(sum(c[k] for c in box) // len(box) for k in range(4)))
        out.append(row)
    return out


def ico(png, sizes=(16, 24, 32, 48, 64, 128)):
    w, h, rows = pixels(png)
    head, body, at = struct.pack("<HHH", 0, 1, len(sizes)), b"", 6 + 16 * len(sizes)
    for n in sizes:
        px = b"".join(bytes((b, g, r, a)) for row in reversed(scaled(w, h, rows, n)) for r, g, b, a in row)
        img = struct.pack("<IiiHHIIiiII", 40, n, n * 2, 1, 32, 0, len(px), 0, 0, 0, 0) + px + bytes((n + 31) // 32 * 4 * n)
        head += struct.pack("<BBBBHHII", n, n, 0, 0, 1, 32, len(img), at + len(body))
        body += img
    return head + body
