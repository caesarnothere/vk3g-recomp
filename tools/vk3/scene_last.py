"""The last shots of the scenes / maps played by tools\\vk3-scenes.ps1, from their sheets, on one picture.
    python -I tools/vk3/scene_last.py <out.png> <shots of each> <names per row> <name>...      (work/stage3/scene-logs/<name>.png)
"""
import os, struct, sys, zlib

D = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "work", "stage3", "scene-logs")
out, k, cols, names = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), sys.argv[4:]
CW, CH = 480, 272   # a cell of contact_sheet.py (8 a row, no PNG filter)


def cells(path):
    b = open(path, "rb").read(); W, H = struct.unpack(">II", b[16:24]); i = 8; z = b""
    while i < len(b):
        n = struct.unpack(">I", b[i:i + 4])[0]
        if b[i + 4:i + 8] == b"IDAT": z += b[i + 8:i + 8 + n]
        i += 12 + n
    raw = zlib.decompress(z); row = W * 3 + 1; r = []
    for c in range((W // CW) * (H // CH)):
        x, y = (c % 8) * CW, (c // 8) * CH
        cell = []
        for v in range(0, CH, 2):
            at = (y + v) * row + 1 + x * 3; line = raw[at:at + CW * 3]; o = bytearray(CW // 2 * 3)
            for ch in range(3): o[ch::3] = line[ch::6]
            cell.append(o)
        r.append(cell)
    while len(r) > 1 and not any(any(l) for l in r[-1]): r.pop()   # the empty cells at the end
    return r[-k:]


w, h = CW // 2, CH // 2; rows = (len(names) + cols - 1) // cols; W = cols * k * w
lines = [bytearray(W * 3) for _ in range(rows * h)]
for n, name in enumerate(names):
    for j, c in enumerate(cells(os.path.join(D, name + ".png"))):
        ox = ((n % cols) * k + j) * w * 3
        for y in range(h): lines[(n // cols) * h + y][ox:ox + w * 3] = c[y]
raw = b"".join(b"\0" + bytes(l) for l in lines)
def chunk(t, b): return struct.pack(">I", len(b)) + t + b + struct.pack(">I", zlib.crc32(t + b) & 0xffffffff)
open(out, "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, rows * h, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))
