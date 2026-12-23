import struct, zlib, sys, os
sys.path.insert(0, os.path.dirname(__file__)); import gdat
def png(path, w, h, rows):
    raw = b"".join(b"\0" + bytes(r) for r in rows)
    def ch(t, d): return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + ch(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + ch(b"IDAT", zlib.compress(raw, 6)) + ch(b"IEND", b""))
def c565(c): return ((c >> 11) & 31) * 255 // 31, ((c >> 5) & 63) * 255 // 63, (c & 31) * 255 // 31
def morton(x, y):
    r = 0
    for b in range(16): r |= ((x >> b) & 1) << (2 * b) | ((y >> b) & 1) << (2 * b + 1)
    return r
def decode_bc3(d, w, h, mode, step=2):
    bw, bh = w // 4, h // 4
    rows = [bytearray(bw * (4 // step) * 3) for _ in range(bh * (4 // step))]
    for by in range(bh):
        for bx in range(bw):
            if mode == "linear": k = by * bw + bx
            else:  # morton over a square of min(bw,bh), squares side by side
                s = min(bw, bh); k = (bx // s + by // s * (bw // s)) * s * s + morton(bx % s, by % s)
                if mode == "morton_yx": k = (bx // s + by // s * (bw // s)) * s * s + morton(by % s, bx % s)
            p = k * 16
            c0, c1, idx = struct.unpack_from("<HHI", d, p + 8)
            a, b = c565(c0), c565(c1)
            pal = (a, b, tuple((2 * x + y) // 3 for x, y in zip(a, b)), tuple((x + 2 * y) // 3 for x, y in zip(a, b)))
            for py in range(0, 4, step):
                rr = rows[by * (4 // step) + py // step]
                for px in range(0, 4, step):
                    col = pal[(idx >> (2 * (py * 4 + px))) & 3]
                    o = (bx * (4 // step) + px // step) * 3; rr[o:o + 3] = bytes(col)
    return bw * (4 // step), bh * (4 // step), rows
if __name__ == "__main__":
    f, i, mode, out = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4]
    for k, e in gdat.entries(f):
        if k == i:
            m, h, d = gdat.unpack(e); w, hh = struct.unpack_from(">HH", d, 0); w *= 256; hh *= 256
            ow, oh, rows = decode_bc3(d[12:], w, hh, mode); png(out, ow, oh, rows); print(out, w, hh)
