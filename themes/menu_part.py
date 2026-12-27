"""The four drawn menus as the phone needs them: a background, one-colour masks and a list of steps. See docs/formats/LOOK-FORMAT.md."""
import struct

from PIL import Image, ImageDraw

from back_screens import HERE, Pen, pad, rgb, to565
from menu_places import *

ICON, NAME, MARKER, CLOCK, BATTERY, SIGNAL, SHAPE = 1, 2, 3, 4, 5, 6, 7
#              width, height, from the title font, in the middle
NAMES = [(150, 32, 1, 0), (134, 42, 1, 0), (224, 36, 1, 1), (72, 20, 0, 1), (82, 30, 1, 1)]
ROOM = [150, 134, 224, 58, 74]                          # the letters stay inside this; the box is a bit wider
ROW, BIG, WIDE, LABEL, POPPED = range(3, 8)            # number of the set; 0 to 2 are the icons
TILE, ORNAMENT, BAR_, BAR_ORNAMENT, CHARGE, BARS = range(8, 14)
MOST = [22, 36, 32, 15, 25]                            # letter size, at most
KIND = {'DUSK': 'fill', 'TOWN': 'pixel', 'NEON': 'bold', 'SAKURA': 'fill', 'ZELLIGE': 'fill'}
FADE = {-2: 7, -1: 13, 1: 13, 2: 7}


def nibbles(im):
    """4 bits per dot, the left dot in the high half; an even number of dots per row"""
    assert im.width % 2 == 0
    v = [round(p / 17) for p in im.convert('L').tobytes()]
    return pad(bytes(v[i] << 4 | v[i + 1] for i in range(0, len(v), 2)))


def words(look, texts, which):
    w, h, title, middle = NAMES[which]
    hard, font = look['hard'], look['font'] if title else look.get('small_font', look['font'])
    weight = look['title'][1] if title else look['small'][1] and max(look['small'][1], 700)

    def pen(name, weight, most, these, wide):
        for size in range(most, 6, -1):
            p = Pen(name, weight, size, these, hard)
            if p.high <= h and p.wide(these) <= wide:
                return p, size
    most = MOST[which] + (5 if hard else 0)
    all_, usual = pen(font, weight, most, texts, 9999)
    out = []
    for t in texts:
        p = all_
        if p.wide([t]) > ROOM[which]:
            p, size = pen(font, weight, most, [t], ROOM[which])
            if size < usual * .72 and not hard:              # too small: a narrow font instead
                p, _ = pen('BarlowCondensed-Bold.ttf', None, most, [t], ROOM[which])
        out.append(p.mask(t, 0, (h - p.high) // 2, w, 'c' if middle else 'l', (w, h)))
    return out


def status():
    charge, bars = [], []
    for n in range(5):
        im = Image.new('L', (24, 13))
        d = ImageDraw.Draw(im)
        d.rectangle((0, 0, 20, 12), outline=255)
        d.rectangle((21, 4, 22, 8), fill=255)
        for i in range(n):
            d.rectangle((2 + 4 * i + i, 2, 4 + 5 * i, 10), fill=255)
        charge.append(im)
    for n in range(6):
        im = Image.new('L', (20, 13))
        d = ImageDraw.Draw(im)
        for i in range(4):
            d.rectangle((5 * i, 9 - 3 * i if i < n < 5 else 11, 5 * i + 3, 12), fill=255)
        if n == 5:
            d.line((5, 0, 13, 8), fill=255, width=2)
            d.line((13, 0, 5, 8), fill=255, width=2)
        bars.append(im)
    return charge, bars


def sets(look, apps, first):
    """The masks, shared by both modes. apps: (file, title) in the order of the look file; one empty icon is added at the end."""
    out, table = b'', []

    def add(masks, font=0, middle=0):
        nonlocal out
        w, h = masks[0].size
        size = (w // 2 * h + 511) // 512
        table.append(struct.pack('<4HI2BH', w, h, len(masks), size, first + len(out) // 512, font, middle, 0))
        for one in masks:
            out += nibbles(one)
    kind = KIND.get(look['file'], 'regular')
    for z in SIZES if kind != 'pixel' else (24, 48, 48):
        sheet = Image.open(HERE / f'art/menu/icons-{kind}-{z}.png').convert('L')
        assert sheet.width == z * len(apps)
        none = Image.new('L', (z, z))                          # app without a picture: a small open square
        ImageDraw.Draw(none).rounded_rectangle((z // 6, z // 6, z - 1 - z // 6, z - 1 - z // 6), 0 if look['hard'] else z // 6, outline=255, width=max(2, z // 14))
        add([sheet.crop((i * z, 0, i * z + z, z)) for i in range(len(apps))] + [none])
    for i, (_, _, title, middle) in enumerate(NAMES):
        add(words(look, [t for _, t in apps], i), 0 if title else 1, middle)
    for n in ('tile', 'ornament', 'bar', 'bar-ornament'):
        add([Image.open(HERE / f'art/menu/{look["file"]}-{n}.png').convert('L')])
    for masks in status():
        add(masks)
    return out, table


def steps(look, ink, on, accent, edge, line):
    """For each menu: the list that is always drawn, and for the grid one more list for each selected place."""
    z = (24, 48, 48) if look['hard'] else SIZES
    c = {k: struct.unpack('<H', to565([rgb(v)]))[0] for k, v in dict(ink=ink, on=on, accent=accent, edge=edge, line=line).items()}

    def icon(set_, place, x, y, colour='ink', strength=15):        # x, y = the middle
        return struct.pack('<BBbBHHHHHH', ICON, set_, place, strength, x - z[set_] // 2, y - z[set_] // 2, c[colour], 0, 0, 0)

    def name(set_, place, x, y, colour='ink'):
        return struct.pack('<BBbBHHHHHH', NAME, set_, place, 15, x, y, c[colour], 0, 0, 0)

    def always(n):
        x, y, w = LINE[n]
        long, high = (30, 5) if n == 0 else (14, 4)
        return [struct.pack('<BBbBHHHHHH', MARKER, 0, 0, 15, x, y, c['line'], long, high, w - long),
                struct.pack('<BBbBHHHHHH', CLOCK, 0, 0, 15, 8, 1, c['ink'], 0, 0, 0),
                struct.pack('<BBbBHHHHHH', SIGNAL, BARS, 0, 15, 182, 5, c['ink'], 0, 0, 0),
                struct.pack('<BBbBHHHHHH', BATTERY, CHARGE, 0, 15, 208, 5, c['ink'], 0, 0, 0)]
    stage = [icon(0, -2, 16, 184, strength=8), icon(1, -1, 48, 218, strength=14), icon(1, 1, 192, 218, strength=14), icon(0, 2, 224, 184, strength=8)]
    stage += [icon(2, 0, STAGE[0] + 44, STAGE[1] + 44, 'on'), name(WIDE, 0, 8, 262)]

    def shape(sets_, x, y):
        return [struct.pack('<BBbBHHHHHH', SHAPE, s, 0, 15, x, y, c[k], 0, 0, 0) for s, k in zip(sets_, ('accent', 'edge'))]
    rows, bars = [], []
    for i in range(6):
        y = ROW_AT + ROW_STEP * i + ROW_STEP // 2              # the middle of the row
        rows += [icon(0, i, 28, y), name(ROW, i, 50, y - 16)]
        bars.append(shape((BAR_, BAR_ORNAMENT), 0, y - 29) + [icon(1, i, 32, y, 'on'), name(BIG, i, 60, y - 21, 'on')])
    cells = []
    for i in range(9):
        x, y = cell(i)
        cells += [icon(1, i, x + 35, y + 33), name(LABEL, i, x - 1, y + 60)]
    chosen = []
    for i in range(9):
        x, y = pop(i)
        chosen.append(shape((TILE, ORNAMENT), x, y)
                      + [icon(2, i, x + 45, y + 38, 'on'), name(POPPED, i, x + 4, y + 69, 'on')])
    page = []
    for place, x, y, d in ((-2, 192, 52, 14), (-1, 194, 128, 11), (1, 53, 279, 13), (2, 172, 275, 14)):
        page += [icon(0, place, x, y), name(LABEL, place, x - 36, y + d)]
    page += [icon(2, 0, 46, 201, 'on'), name(BIG, 0, 80, 180, 'on')]
    return [[always(0) + stage], [always(1) + rows] + bars, [always(2) + cells] + chosen, [always(3) + page]]


def block(look, art, own, table, first):
    """own: colours of the drawn menus (source/menus.py). Head, backgrounds, steps."""
    out, menus, lists = b'', b'', steps(look, own['ink'], own['on'], own['ac'], own['edge'], own['line'])
    for (n, title), those in zip(MENUS, lists):
        im = Image.open(art / f'MENU-{n}.png').convert('RGB')
        assert im.size == (240, 320)
        at = first + 1 + len(out) // 512
        dots = to565(im)
        out += b''.join(dots[480 * y:480 * y + 480] + bytes(32) for y in range(320))
        for one in those:
            assert len(one) < 32
            out += pad(b''.join(one).ljust(512, b'\0'))
        cells = len(those) - 1
        menus += struct.pack('<12sII6H', title.encode(), at, at + 320, int(cells > 0), cells, 3 if n == 'GRID' else 1, len(those), 0, 0)
    assert len(menus) == 128 and len(table) <= 15
    return pad((struct.pack('<4sHH', b'NKMN', len(MENUS), len(table)).ljust(16, b'\0') + menus).ljust(256, b'\0') + b''.join(table)) + out
