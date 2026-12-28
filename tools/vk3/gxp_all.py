# Every shader program (GXP) in the game's files, each once, for tools\vk3\gxp_check.c: gxp_all.py <out dir> <file or folder>...
# Out: <hash>.gxp and list.tsv (hash, how many times, first place). Work files from the game: keep them under work\ only.
import sys, os, glob, hashlib, struct, zlib
from concurrent.futures import ProcessPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import gdat
def find(x, where, out):
    i = x.find(b"GXP\0")
    while i >= 0:
        n = struct.unpack_from("<I", x, i + 8)[0] if i + 12 <= len(x) else 0
        if 0x60 <= n <= 1 << 20 and i + n <= len(x):
            b = x[i:i + n]; h = hashlib.sha1(b).hexdigest()[:12]
            if h in out: out[h][1] += 1
            else: out[h] = [b, 1, where]
        i = x.find(b"GXP\0", i + 4)
def one(p):
    out = {}; bad = 0
    if p.lower().endswith(".dat") and open(p, "rb").read(4) == b"GDAT":
        for k, e in gdat.entries(p):
            m, _, raw = gdat.unpack(e)
            if raw is None: bad += 1; continue
            find(raw, "%s #%d %s" % (os.path.basename(p), k, m[::-1].decode("latin1").strip("\0")), out)
    else:
        x = open(p, "rb").read(); find(x, os.path.basename(p), out)
        j = x.find(b"BILZ")   # (loose files are packed the same way: GxFilter.spk)
        while j >= 0:
            raw, n = struct.unpack_from(">II", x, j + 4) if j + 16 <= len(x) else (0, 0)
            try: find(zlib.decompress(x[j + 16:j + 16 + n]), os.path.basename(p), out)
            except zlib.error: bad += 1
            j = x.find(b"BILZ", j + 4)
    return out, bad
if __name__ == "__main__":
    files = []
    for a in sys.argv[2:]: files += [a] if os.path.isfile(a) else [os.path.join(d, f) for d, _, fs in os.walk(a) for f in fs if not f.lower().endswith((".mp4", ".at9", ".gtd", ".ged", ".png"))]
    al = {}; bad = 0
    with ProcessPoolExecutor(8) as ex:
        for o, b in ex.map(one, files, chunksize=4):
            bad += b
            for h, v in o.items():
                if h in al: al[h][1] += v[1]
                else: al[h] = v
    os.makedirs(sys.argv[1], exist_ok=True)
    for h, (b, n, w) in al.items(): open(os.path.join(sys.argv[1], h + ".gxp"), "wb").write(b)
    open(os.path.join(sys.argv[1], "list.tsv"), "w").write("".join("%s\t%d\t%s\n" % (h, v[1], v[2]) for h, v in al.items()))
    print(len(files), "files,", len(al), "different programs,", bad, "entries not unpacked")
