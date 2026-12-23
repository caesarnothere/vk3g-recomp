# VK3 (OROCHI) GxArchivedFile*.dat reader: "GDAT", u32 n, n x (u32 off, u32 size); an entry: 0x80-byte header
# (big-endian magic, e.g. "\0xet" = tex) then "BILZ" u32be raw size, u32be packed size, u32be ?, zlib stream.
import struct, zlib, sys, os, glob
def entries(path):
    d = open(path, "rb").read()
    assert d[:4] == b"GDAT"
    n = struct.unpack_from("<I", d, 4)[0]
    for i in range(n):
        off, size = struct.unpack_from("<II", d, 8 + 8 * i)
        yield i, d[off:off + size]
def unpack(e):
    j = e.find(b"BILZ", 0, 0x200)
    if j < 0: return e[:4], None, e
    raw, packed = struct.unpack_from(">II", e, j + 4)
    try: return e[:4], e[:j], zlib.decompress(e[j + 16:j + 16 + packed])
    except Exception as x: return e[:4], e[:j], None
if __name__ == "__main__":
    import collections
    for f in sys.argv[1:]:
        c = collections.Counter()
        for i, e in entries(f):
            c[e[:4]] += 1
        print(os.path.basename(f), dict(c))
