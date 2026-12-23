"""Read the game's menu layouts (.ana, "@ANA" + "@ANT"), enough for the mouse inventory.

Format (worked out 2026-12-17 on Menu/camp_menu/camp_menu.ana):
  @ANA: u32 magic, u32 0x10, u32 ?, u32 ?, u32 ntex at +0x10, then from +0x20 ntex entries (u32 offset, u32 size,
        char[8] short name) of stub texture headers; the full names, in the same order, are in <name>_texturelist.txt.
  @ANT (found by its magic): u32 magic, u32 ntex, u32 nparts, u32 nframes, u32 ntracks, u32 parts_off,
        u32 frames_off, u32 tracks_off (offsets from @ANT).
  parts: 0x60 bytes each: u32 texture index, ..., +0x10 float u0 v0 u1 v1 (texels), +0x20 offset x y, +0x40 scale,
        +0x48 size (the same record the game keeps in memory: layout +0x14, see hooks.c RECOMP_VK3_NODE_DUMP).
  frames: nframes u32 offsets (from @ANT) to lists of part indices ending -1.
Use: python -I tools/vk3/ana.py <file.ana> [...]   (prints textures and how many parts each has)
"""
import os
import struct
import sys


def read_ana(path):
    b = open(path, 'rb').read()
    if b[:4] != b'@ANA':
        raise ValueError('not an @ANA file: ' + path)
    ntex = struct.unpack_from('<I', b, 0x10)[0]
    t = b.find(b'@ANT')
    if t < 0:
        raise ValueError('no @ANT section: ' + path)
    _, ntex2, nparts, nframes, ntracks, poff, foff, toff = struct.unpack_from('<8I', b, t)
    parts = []
    for i in range(nparts):
        o = t + poff + 0x60 * i
        tex = struct.unpack_from('<I', b, o)[0]
        uv = struct.unpack_from('<4f', b, o + 0x10)
        off = struct.unpack_from('<2f', b, o + 0x20)
        size = struct.unpack_from('<2f', b, o + 0x48)
        parts.append({'tex': tex, 'uv': uv, 'off': off, 'size': size})
    frames = []
    for i in range(nframes):
        o = t + struct.unpack_from('<I', b, t + foff + 4 * i)[0]
        lst = []
        while True:
            v = struct.unpack_from('<i', b, o)[0]
            if v < 0:
                break
            lst.append(v)
            o += 4
        frames.append(lst)
    names = []
    tl = path[:-4] + '_texturelist.txt'
    if os.path.exists(tl):
        names = [os.path.basename(x).split('.')[0] for x in open(tl, encoding='ascii', errors='replace').read().split()]
    if len(names) != ntex:
        names = [struct.unpack_from('8s', b, 0x20 + 16 * i + 8)[0].split(b'\0')[0].decode('ascii', 'replace')
                 for i in range(ntex)]
    return {'textures': names, 'parts': parts, 'frames': frames, 'ntracks': ntracks}


def main():
    for p in sys.argv[1:]:
        a = read_ana(p)
        cnt = {}
        for pt in a['parts']:
            cnt[pt['tex']] = cnt.get(pt['tex'], 0) + 1
        print(p, 'parts', len(a['parts']), 'frames', len(a['frames']), 'tracks', a['ntracks'])
        for i, n in enumerate(a['textures']):
            print('  tex %d %s: %d parts' % (i, n, cnt.get(i, 0)))


if __name__ == '__main__':
    main()
