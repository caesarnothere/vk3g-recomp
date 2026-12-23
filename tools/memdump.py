"""Read a Nativ RECOMP_DUMP_MEM file (blocks of [u32 addr][u32 size][bytes]) and look at guest memory.
usage: memdump.py <dump> words <addr> <count>     32-bit words from addr
       memdump.py <dump> str <addr>               the C string at addr
       memdump.py <dump> deref <addr> [+off ...]  follow pointers: *addr, then *(that+off) ...
Addresses are guest addresses (0x81000000 = eboot base). Run with `python -I`."""
import struct, sys

def load(path):
    blocks, data = [], open(path, "rb").read()
    i = 0
    while i + 8 <= len(data):
        a, n = struct.unpack_from("<II", data, i); i += 8
        blocks.append((a, n, i)); i += n
    return data, blocks

def rd(mem, addr, n=4):
    data, blocks = mem
    for a, sz, off in blocks:
        if a <= addr and addr + n <= a + sz:
            return data[off + addr - a: off + addr - a + n]
    return None

def u32(mem, addr):
    b = rd(mem, addr)
    return None if b is None else struct.unpack("<I", b)[0]

def cstr(mem, addr, limit=256):
    out = bytearray()
    while len(out) < limit:
        b = rd(mem, addr + len(out), 1)
        if not b or b == b"\0": break
        out += b
    return out.decode("latin-1")

if __name__ == "__main__":
    mem, cmd = load(sys.argv[1]), sys.argv[2]
    if cmd == "words":
        base, cnt = int(sys.argv[3], 0), int(sys.argv[4], 0)
        for k in range(cnt):
            v = u32(mem, base + 4 * k)
            print(f"{base + 4 * k:#010x} +{4 * k:#05x}: {'??' if v is None else f'{v:#010x}'}")
    elif cmd == "str":
        print(repr(cstr(mem, int(sys.argv[3], 0))))
    elif cmd == "deref":
        a = u32(mem, int(sys.argv[3], 0)); print(f"* -> {a:#010x}" if a is not None else "unmapped")
        for off in sys.argv[4:]:
            a = u32(mem, a + int(off, 0)); print(f"*(+{off}) -> {a:#010x}" if a is not None else "unmapped")
