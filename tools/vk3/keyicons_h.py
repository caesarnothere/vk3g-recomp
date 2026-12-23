# keyicons_h.py: Xelu's keyboard and mouse prompts (CC0, https://thoseawesomeguys.com/prompts/, light variant) as a C header
# for packs/PCSG00307/keyicons.c -- each icon cropped to what it draws and stored as PNG bytes.
# Also made here, from the same pack's art: "Arrows" (the pack's blank key with its own four arrow glyphs in a cross),
# "Wheel_Up" / "Wheel_Down" (its mouse with the wheel lit and its arrow glyph on the body: the pack has no wheel icons).
# The controllers' buttons too, by the runtime's names for them (pad_bind.c): PS_south ... (PS5), XB_ (Xbox Series), NS_ (Switch),
# SD_ (Steam Deck), and dpad / lstick / rstick whole; each at the size of the pack's round buttons (82 px) or taller.
# Usage (from the project folder): python -I tools/vk3/keyicons_h.py <xelu folder> packs/PCSG00307/keyicons_xelu.h
import sys, os, io
from PIL import Image, ImageChops, ImageDraw

src, out = sys.argv[1], sys.argv[2]
KM = os.path.join(src, 'Keyboard & Mouse')

def png_bytes(im):
    b = io.BytesIO(); im.save(b, 'PNG', optimize=True); return b.getvalue()

def crop(im):
    return im.crop(im.getbbox())

def arrows_key():
    blank = Image.open(os.path.join(KM, 'Blanks', 'Blank_White_Normal.png')).convert('RGBA')
    up = Image.open(os.path.join(KM, 'Light', 'Arrow_Up_Key_Light.png')).convert('RGBA')
    diff = ImageChops.difference(up.convert('RGB'), blank.convert('RGB')).convert('L').point(lambda x: 255 if x > 40 else x * 6)
    glyph = up.copy(); glyph.putalpha(ImageChops.multiply(diff, up.getchannel('A'))); glyph = glyph.crop(diff.getbbox())
    k = crop(blank).resize((400, 400), Image.LANCZOS)
    gs = int(400 * 0.19); g = glyph.resize((gs, int(glyph.height * gs / glyph.width)), Image.LANCZOS)
    face_cy, r = int(400 * 0.45), int(400 * 0.205)
    for ang, dx, dy in ((0, 0, -1), (180, 0, 1), (90, -1, 0), (-90, 1, 0)):
        gg = g.rotate(ang, resample=Image.BICUBIC, expand=True)
        k.alpha_composite(gg, (200 + dx * r - gg.width // 2, face_cy + dy * r - gg.height // 2))
    return k.resize((100, 100), Image.LANCZOS)

def wheel_icon(down):
    """the mouse with its wheel lit (the pack's Mouse_Middle) and the pack's own arrow glyph, in the wheel's red, on its body:
    the wheel turned up or down (the pack has no such icon)"""
    blank = Image.open(os.path.join(KM, 'Blanks', 'Blank_White_Normal.png')).convert('RGBA')
    up = Image.open(os.path.join(KM, 'Light', 'Arrow_Up_Key_Light.png')).convert('RGBA')
    diff = ImageChops.difference(up.convert('RGB'), blank.convert('RGB')).convert('L').point(lambda x: 255 if x > 40 else x * 6)
    a = diff.crop(diff.getbbox())
    S = 4   # drawn 4x, then down to the pack's 100 px
    m = Image.open(os.path.join(KM, 'Light', 'Mouse_Middle_Key_Light.png')).convert('RGBA').resize((100 * S, 100 * S), Image.LANCZOS)
    h = 32 * S; a = a.resize((int(a.width * h / a.height), h), Image.LANCZOS)
    if down: a = a.rotate(180)
    g = Image.new('RGBA', a.size, (224, 39, 39, 255)); g.putalpha(a)
    m.alpha_composite(g, (round(49.875 * S - g.width / 2), 67 * S - g.height // 2))   # (on the wheel's axis: the body's middle, x 49.875)
    return m.resize((100, 100), Image.LANCZOS)

icons = {}
for f in sorted(os.listdir(os.path.join(KM, 'Light'))):
    if f.endswith('_Key_Light.png'):
        icons[f[:-len('_Key_Light.png')]] = crop(Image.open(os.path.join(KM, 'Light', f)).convert('RGBA'))
for n in ('Normal', 'Wide'):
    icons['Blank_' + n] = crop(Image.open(os.path.join(KM, 'Blanks', 'Blank_White_%s.png' % n)).convert('RGBA'))
icons['Arrows'] = crop(arrows_key())
icons['Wheel_Up'] = crop(wheel_icon(False))
icons['Wheel_Down'] = crop(wheel_icon(True))

# the letters on the keys, for a key the pack has no picture of (keyicons.c text_key): each glyph's coverage (the key
# against the blank key: the face 245 grey, the ink 65), cropped, with its top in the 72 px tall key
blank = Image.open(os.path.join(KM, 'Blanks', 'Blank_White_Normal.png')).convert('L')
KEY_TOP, KEY_H = blank.getbbox()[1], blank.getbbox()[3] - blank.getbbox()[1]
glyph_keys = {c: c for c in 'ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789'}
glyph_keys.update({'-': 'Minus', '+': 'Plus', '*': 'Asterisk', '\\': 'Slash', '?': 'Question', '<': 'Mark_Left', '>': 'Mark_Right',
                   ';': 'Semicolon', "'": 'Quote', '~': 'Tilda', '[': 'Bracket_Left', ']': 'Bracket_Right'})
glyphs = {}
for ch, n in glyph_keys.items():
    k = Image.open(os.path.join(KM, 'Light', n + '_Key_Light.png')).convert('L')
    cov = Image.eval(ImageChops.subtract(blank, k), lambda v: max(0, min(255, round(v * 255 / 180))))
    bb = cov.point(lambda v: 255 if v > 20 else 0).getbbox()
    glyphs[ch] = (cov.crop(bb), bb[1] - KEY_TOP)

ROUND = 82   # the pack's face buttons, their diameter: a flatter button keeps its size beside them
# the controllers' dark buttons are drawn for a light page: in the game they stand on black, 22 px tall. Their greys go up
# (the letters to white, the faces to a mid grey), the outlines and the colours stay
CURVE = ((0, 0), (35, 40), (77, 112), (105, 140), (125, 225), (160, 245), (255, 255))
def lift(v):
    for (x0, y0), (x1, y1) in zip(CURVE, CURVE[1:]):
        if v <= x1: return round(y0 + (y1 - y0) * (v - x0) / (x1 - x0))
def brighter(im):
    px = im.load()
    for y in range(im.height):
        for x in range(im.width):
            r, g, b, a = px[x, y]
            if max(r, g, b) - min(r, g, b) < 24: px[x, y] = (lift(r), lift(g), lift(b), a)
    return im
def shoulder(text, trigger, f=1.45):
    """a shoulder button: the pack's are too small in the letters for the game's 22 px, so its own letters large on a dark
    cap -- a bumper's flat, a trigger's rounded at the top"""
    S = 4; gl = [glyphs[c] for c in text]; gap = 5 * f / 1.45
    tw = sum(g.width for g, _ in gl) * f + gap * (len(gl) - 1); w = max(92, round(tw + 34)); h = ROUND if trigger else 70
    m = Image.new('RGBA', (w * S, ROUND * S)); d = ImageDraw.Draw(m); y0 = (ROUND - h) // 2
    def cap(i, col, r):
        box = (i * S, (y0 + i) * S, (w - i) * S - 1, (y0 + h - i) * S - 1)
        if trigger:   # round shoulders above, small corners below
            d.rounded_rectangle(box, (r + 14) * S, fill=col, corners=(True, True, False, False)); 
        else: d.rounded_rectangle(box, r * S, fill=col)
    cap(0, (40, 40, 40, 255), 18); cap(5, (112, 112, 112, 255), 14); cap(10, (84, 84, 84, 255), 10)
    m = m.resize((w, ROUND), Image.LANCZOS); x = (w - tw) / 2
    for g, _ in gl:
        gg = g.resize((round(g.width * f), round(g.height * f)), Image.LANCZOS); ink = Image.new('RGBA', gg.size, (250, 250, 250, 255)); ink.putalpha(gg)
        m.alpha_composite(ink, (round(x), round(ROUND / 2 + (2 if trigger else 0) - gg.height / 2))); x += g.width * f + gap
    return m
def pad_icon(folder, prefix, name):
    if folder == 'PS5' and name in ('Options', 'Share'): return shoulder(name.upper(), False, 0.85)   # (the pack's: a bare pill, lost at 22 px)
    if len(name) == 2 and name[0] in 'LR':
        label = {'LB': 'L', 'RB': 'R', 'LT': 'ZL', 'RT': 'ZR'}[name] if folder == 'Switch' else name
        return shoulder(label, name[1] in 'T2')
    im = crop(Image.open(os.path.join(src, folder, prefix + name + '.png')).convert('RGBA'))
    if not (folder == 'PS5' and 'Stick' not in name) and not (folder == 'Xbox Series' and name in 'ABXY'): im = brighter(im)   # (light or coloured already)
    if im.height >= ROUND: return im
    o = Image.new('RGBA', (im.width, ROUND)); o.paste(im, (0, (ROUND - im.height) // 2)); return o
STICKS = {'dpad': 'Dpad', 'dpad_up': 'Dpad_Up', 'dpad_down': 'Dpad_Down', 'dpad_left': 'Dpad_Left', 'dpad_right': 'Dpad_Right', 'lstick': 'Left_Stick',
          'rstick': 'Right_Stick', 'left_stick': 'Left_Stick_Click', 'right_stick': 'Right_Stick_Click'}
L12 = {'left_shoulder': 'L1', 'right_shoulder': 'R1', 'left_trigger': 'L2', 'right_trigger': 'R2'}
LBT = {'left_shoulder': 'LB', 'right_shoulder': 'RB', 'left_trigger': 'LT', 'right_trigger': 'RT'}
ABXY = {'south': 'A', 'east': 'B', 'west': 'X', 'north': 'Y'}
for fam, folder, prefix, names in (
        ('PS', 'PS5', 'PS5_', {'south': 'Cross', 'east': 'Circle', 'west': 'Square', 'north': 'Triangle', 'start': 'Options', 'back': 'Share', **L12}),
        ('XB', 'Xbox Series', 'XboxSeriesX_', {**ABXY, 'start': 'Menu', 'back': 'View', **LBT}),
        ('NS', 'Switch', 'Switch_', {'south': 'B', 'east': 'A', 'west': 'Y', 'north': 'X', 'start': 'Plus', 'back': 'Minus', 'guide': 'Home', **LBT}),
        ('SD', 'Steam Deck', 'SteamDeck_', {**ABXY, 'start': 'Menu', 'back': 'Inventory', 'guide': 'Steam', **L12})):
    for k, v in {**names, **STICKS}.items(): icons[fam + '_' + k] = pad_icon(folder, prefix, v)

with open(out, 'w', newline='\n') as o:
    o.write('/* Generated by tools/vk3/keyicons_h.py -- do not edit.\n'
            ' * Xelu\'s FREE Controllers & Keyboard Prompts, by Nicolae (Xelu) Berbece, updated by Paul Paun: CC0 (public domain),\n'
            ' * https://thoseawesomeguys.com/prompts/ -- the light keyboard and mouse keys and the controllers\' buttons (PS_ XB_ NS_ SD_),\n * each cropped to what it draws (PNG).\n'
            ' * "Arrows": the pack\'s blank key with the pack\'s own four arrow glyphs on it; "Wheel_Up"/"Wheel_Down": its mouse,\n'
            ' * the wheel lit, with its arrow glyph on the body. */\n#pragma once\n')
    names = sorted(icons)
    for n in names:
        b = png_bytes(icons[n])
        o.write('static const unsigned char xelu_%s[%d] = {' % (n, len(b)))
        for i, v in enumerate(b):
            if i % 32 == 0: o.write('\n\t')
            o.write('%d,' % v)
        o.write('\n};\n')
    o.write('static const struct { const char *name; const unsigned char *png; unsigned len; } xelu_icons[] = {\n')
    for n in names: o.write('\t{"%s", xelu_%s, sizeof xelu_%s},\n' % (n, n, n))
    o.write('};\n')
    o.write('#define XELU_KEY_H %d   /* the glyphs\' key: its height (px), the face 245 grey, the ink 65 */\n' % KEY_H)
    for i, (ch, (g, top)) in enumerate(sorted(glyphs.items())):
        b = png_bytes(g)
        o.write('static const unsigned char xelu_glyph_%d[%d] = {' % (i, len(b)))
        for j, v in enumerate(b):
            if j % 32 == 0: o.write('\n\t')
            o.write('%d,' % v)
        o.write('\n};\n')
    o.write('static const struct { char c; int top; const unsigned char *png; unsigned len; } xelu_glyphs[] = {\n')
    for i, (ch, (g, top)) in enumerate(sorted(glyphs.items())):
        o.write("\t{'%s', %d, xelu_glyph_%d, sizeof xelu_glyph_%d},\n" % (ch.replace('\\', '\\\\').replace("'", "\\'"), top, i, i))
    o.write('};\n')
print(len(icons), 'icons ->', out, os.path.getsize(out), 'bytes')
