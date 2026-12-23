"""Contact sheet of Nativ's shot_*.ppm files (P6), half size, N columns -> one PNG. No dependencies."""
import glob, os, struct, sys, zlib

src, out, cols = sys.argv[1], sys.argv[2], int(sys.argv[3]) if len(sys.argv) > 3 else 4

def read_ppm(p):
    d = open(p, "rb").read()
    parts, i = [], 0
    while len(parts) < 4:
        while d[i:i+1].isspace(): i += 1
        if d[i:i+1] == b"#":
            while d[i:i+1] != b"\n": i += 1
            continue
        j = i
        while not d[j:j+1].isspace(): j += 1
        parts.append(d[i:j]); i = j
    i += 1
    w, h = int(parts[1]), int(parts[2])
    return w, h, d[i:i + w * h * 3]

files = sorted(glob.glob(os.path.join(src, "shot_*.ppm")))
shots = [read_ppm(f) for f in files]
w, h = shots[0][0] // 2, shots[0][1] // 2
rows = (len(shots) + cols - 1) // cols
W, H = cols * w, rows * h
canvas = bytearray(W * H * 3)
for n, (sw, sh, px) in enumerate(shots):
    ox, oy = (n % cols) * w, (n // cols) * h
    for y in range(h):
        srow = (y * 2) * sw * 3
        drow = ((oy + y) * W + ox) * 3
        line = px[srow:srow + sw * 3]
        canvas[drow:drow + w * 3] = b"".join(line[x * 6:x * 6 + 3] for x in range(w))
raw = b"".join(b"\0" + bytes(canvas[y * W * 3:(y + 1) * W * 3]) for y in range(H))
def chunk(t, b): return struct.pack(">I", len(b)) + t + b + struct.pack(">I", zlib.crc32(t + b) & 0xffffffff)
png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b"")
open(out, "wb").write(png)
print(out, W, H, [os.path.basename(f) for f in files])
