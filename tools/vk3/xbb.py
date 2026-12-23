"""VK3 XBB container (Data/Msg/Msg.xbb, Data/Parameter/*.xbb).

Header: "XBB\\x01", u32 count, zero padding to 0x20; then count entries of 16 bytes:
u32 data offset, u32 data size, u32 name offset (a C string), u32 hash of the name; then count pairs
(u32 hash, u32 entry index) sorted by hash; then the names; then the data, each entry aligned to 4, in entry order.
"""
import struct


def read(data):
    assert data[:4] == b"XBB\x01", "not an XBB file"
    n = struct.unpack_from("<I", data, 4)[0]
    out = []
    for i in range(n):
        off, size, name_off, h = struct.unpack_from("<IIII", data, 0x20 + 16 * i)
        name = data[name_off:data.index(b"\0", name_off)].decode("utf-8", "surrogateescape")
        out.append({"name": name, "hash": h, "data": data[off:off + size], "off": off, "name_off": name_off})
    return out


def _fields(d, o, size, words, strict):
    """Strings follow the field words in field order, each NUL-terminated and padded to 4: in strict mode a word is
    a string only if it is the offset where the next string must start (numbers in that range stay numbers)."""
    row, cur = [], 8 + 4 * len(words)
    for v in words:
        if (v == cur) if strict else (8 + 4 * len(words) <= v < size):
            e = d.index(b"\0", o + v)
            row.append(d[o + v:e].decode("utf-8", "surrogateescape"))
            cur = v + ((e - o - v + 1 + 3) & ~3)
        else:
            row.append(v)
    if strict and cur != size:
        return None
    return row


def papa_records(d, types=None):
    """A PAPA table (each Msg.xbb entry): "PAPA", u32 0, u32 12, u32 table bytes, u32 count, count record offsets.
    A record: u32 size, u32 field count, field words; a word inside the record past the field list is the offset
    of a C string (UTF-8), anything else a number. Message records: ["Msg", 960, text, label, ...]."""
    import struct
    n = struct.unpack_from("<I", d, 16)[0]
    offs = struct.unpack_from("<%dI" % n, d, 20)
    out = []
    for o in offs:
        size, nf = struct.unpack_from("<II", d, o) if o + 8 <= len(d) else (1 << 31, 0)
        if size == 0 and nf == 0:                       # the closing empty record (the last offset)
            out.append({"fields": [], "raw": d[o:o + 8], "off": o, "end": True})
            continue
        if o + size > len(d) or 8 + 4 * nf > size:     # a broken offset (seen in the wild)
            out.append({"fields": None, "raw": None, "off": o})
            continue
        words = struct.unpack_from("<%dI" % nf, d, o + 8)
        if types is not None and len(types) == nf:
            row = [d[o + v:d.index(b"\0", o + v)].decode("utf-8", "surrogateescape") if ty is str and 8 + 4 * nf <= v < size
                   else v for v, ty in zip(words, types)]
            out.append({"fields": row, "raw": d[o:o + size], "off": o})
            continue
        row = _fields(d, o, size, words, strict=True)
        if row is None:
            row = _fields(d, o, size, words, strict=False)
        out.append({"fields": row, "raw": d[o:o + size], "off": o})
    return out


def papa_build(records):
    """Rebuild a PAPA table from records (dicts with "raw"); the closing empty record is added here."""
    import struct
    raws = [r["raw"] for r in records if not r.get("end")] + [b"\0" * 8]
    n = len(raws)
    head = 20 + 4 * n
    offs, pos = [], head
    for r in raws:
        offs.append(pos)
        pos += len(r)
    return b"PAPA" + struct.pack("<IIII", 0, 12, 8 + 4 * n, n) + struct.pack("<%dI" % n, *offs) + b"".join(raws)


def build(entries, align=4):
    """Rebuild an XBB file: header, entry table, names, then the data (each aligned to `align`)."""
    import struct
    n = len(entries)
    names = b""
    name_offs = []
    base = 0x20 + 24 * n
    for e in entries:
        name_offs.append(base + len(names))
        names += e["name"].encode("utf-8") + b"\0"
    pos = base + len(names)
    pos = (pos + align - 1) // align * align
    body = bytearray()
    data_offs = []
    for e in entries:
        pad = (-(pos + len(body))) % align
        body += b"\0" * pad
        data_offs.append(pos + len(body))
        body += e["data"]
    out = bytearray(b"XBB\x01" + struct.pack("<I", n) + b"\0" * 24)
    for e, d, no in zip(entries, data_offs, name_offs):
        out += struct.pack("<IIII", d, len(e["data"]), no, e["hash"])
    for h, i in sorted((e["hash"], i) for i, e in enumerate(entries)):
        out += struct.pack("<II", h, i)
    out += names
    out += b"\0" * (pos - len(out))
    out += body
    return bytes(out)


def column_types(d):
    """The type of each column by majority over the table's records (for the commonest record width)."""
    import collections
    rs = [r for r in papa_records(d) if r["fields"] and not r.get("end")]
    if not rs:
        return None
    w = collections.Counter(len(r["fields"]) for r in rs).most_common(1)[0][0]
    cols = []
    for i in range(w):
        c = collections.Counter(type(r["fields"][i]) for r in rs if len(r["fields"]) == w)
        cols.append(c.most_common(1)[0][0])
    return cols


def label_of(r):
    """A message record's label; None: not a message."""
    f = r["fields"]
    return f[3] if f and len(f) > 3 and f[0] == "Msg" and isinstance(f[3], str) else None


def build_record(fields):
    """Inverse of papa_records for one record: strings after the field words, in field order, each padded to 4."""
    n = len(fields)
    words, blob = [], b""
    base = 8 + 4 * n
    for f in fields:
        if isinstance(f, str):
            words.append(base + len(blob))
            s = f.encode("utf-8", "surrogateescape") + b"\0"
            blob += s + b"\0" * (-len(s) % 4)
        else:
            words.append(f)
    return struct.pack("<II", base + len(blob), n) + struct.pack("<%dI" % n, *words) + blob
