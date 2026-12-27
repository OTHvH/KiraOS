"""The start screen (240x320) of every look: picture, time, date, signal, battery and three labels.
Like the back screen, everything is drawn here, so the phone only copies rectangles."""
import struct

from PIL import Image, ImageDraw

from back_screens import DAYS, HERE, INK, MONTHS, Pen, pad, put, rgb, to565

SCREEN = (240, 320)
# what the left key can open: name in the file, label
LEFT = [('NOTICES', 'Notices'), ('MUSIC', 'Music'), ('RADIO', 'Radio'), ('MESSAGES', 'Messages'), ('CONTACTS', 'Contacts'), ('CALLS', 'Calls'),
        ('GALLERY', 'Gallery'), ('VIDEO', 'Video'), ('FILES', 'Files'), ('CLOCK', 'Clock'), ('CALENDAR', 'Calendar'), ('RECORDER', 'Recorder'),
        ('NOTES', 'Notes'), ('BOOKS', 'Books'), ('MANGA', 'Manga'), ('TIMER', 'Timer'), ('CALC', 'Calculator'), ('PHOTOS', 'Photos'),
        ('SNAKE', 'Snake'), ('PIP', 'Pip'), ('SETTINGS', 'Settings')]
# where the time goes: align, x, y, room (width, height); the date is always under it
SPOT = {        'ZELLIGE': ('c', 50, 222, 140, 46)}
COLOURS = {('SAKURA', 2): ('FFFFFF', '22386A', 'FFFFFF'), ('SAKURA', 1): ('FFF1F3', '171B38', 'FFD3DE'), ('ZELLIGE', 1): ('FFF6DF', '0C2F33', 'FFF6DF'),
           ('ZELLIGE', 2): ('FFF6DF', '6E2F18', 'FFF6DF'), }
BELOW = ('c', 20, 217, 200, 46)
SMALL = {'TOWN': ('Jersey10.ttf', None), 'NEON': ('Rajdhani-Bold.ttf', None), 'DUSK': ('Outfit.ttf', 700), }
FONT = ('BarlowCondensed-Bold.ttf', None)


def fit(name, weight, texts, most_w, most_h, hard, gap=0, start=100):
    for size in range(start, 8, -1):
        pen = Pen(name, weight, size, texts, hard)
        if pen.high <= most_h and pen.wide(texts) <= most_w:
            return pen


def picture(look, art):
    im = Image.open(art / 'PLAIN.png').convert('RGB')
    if look['file'] == 'L':                       # the big L makes room for the battery
        mark, bg = im.crop((168, 0, 240, 82)), im.getpixel((160, 5))
        im.paste(bg, (168, 0, 240, 82))
        im.paste(mark, (168, 13))
    return im


def draw(look, art, colours, mode):
    """Returns the picture, the places (x, y, w, h, tiles) and the two colours for texts the phone writes itself."""
    c = [rgb(h) for h in colours.split()]
    own = COLOURS.get((look['file'], mode), INK.get((look['file'], mode)))
    ink, edge, sign = [rgb(h) for h in own] if own else (c[1], c[0], c[3])
    im, hard, places = picture(look, art), look['hard'], []

    def place(tiles, box):
        """tiles = masks or None (nothing there) with a colour and the width of the outline"""
        x0, y0, x1, y1 = box
        assert 0 <= x0 < x1 <= 240 and 0 <= y0 < y1 <= 320, (look['file'], box)
        done = []
        for m, colour, wide in tiles:
            one = im.copy()
            if m:
                put(one, m, colour, edge, wide)
                f = m.getbbox()
                assert f is None or (f[0] >= x0 and f[1] >= y0 and f[2] <= x1 and f[3] <= y1), (look['file'], box, f)
            done.append(one.crop(box))
        places.append((x0, y0, x1 - x0, y1 - y0, done))

    align, x, y, w, h = SPOT.get(look['file'], BELOW)
    name, weight = look['clock']
    digits = '0123456789'
    for size in range(110, 10, -1):
        pen = Pen(name, weight, size, digits, hard)
        dw, colon = pen.wide(digits), pen.wide(':')
        total = 4 * dw + colon + 4 * 3
        if pen.high <= h and total <= w:
            break
    small, sw = SMALL.get(look['file'], FONT)
    key = fit(small, sw, [t for _, t in LEFT] + ['Menu', 'Camera'], 76, 19, hard, start=30 if hard else 18)
    date = fit(small, sw, DAYS + MONTHS + list(digits), 60, 20, hard, start=32 if hard else 19)

    # always there: the colon and two labels
    p = x + (w - total) // 2 if align == 'c' else x
    put(im, pen.mask(':', p + 2 * dw + 6, y, colon, 'c', SCREEN), ink, edge, 2)
    ky = 315 - key.high
    put(im, key.mask('Menu', 84, ky, 72, 'c', SCREEN), sign, edge, 2)
    put(im, key.mask('Camera', 156, ky, 76, 'r', SCREEN), sign, edge, 2)

    # time
    for i, n in enumerate((3, 10, 6, 10)):
        q = p + i * (dw + 3) + (colon + 3 if i > 1 else 0)
        l, r = 2 if i in (0, 2) else 1, 2 if i in (1, 3) else 2
        place([(pen.mask(t, q, y, dw, 'c', SCREEN), ink, 2) for t in digits[:n]], (q - l, y - 2, q + dw + r, y + pen.high + 2))
    # date
    a, d, m = date.wide(DAYS), date.wide(digits), date.wide(MONTHS)
    all_ = a + 2 * d + m + 13
    q, dy = x + (w - all_) // 2 if align == 'c' else x, y + pen.high + 8
    for texts, at, wide, side, l, r in ((DAYS, q, a, 'r', 2, 2), (['', '1', '2', '3'], q + a + 6, d, 'r', 2, 0),
                                        (digits, q + a + 7 + d, d, 'c', 1, 2), (MONTHS, q + a + 13 + 2 * d, m, 'l', 2, 2)):
        place([(date.mask(t, at, dy, wide, side, SCREEN) if t else None, ink, 2) for t in texts], (at - l, dy - 2, at + wide + r, dy + date.high + 2))
    # signal: 0 to 4 bars, then no SIM
    signal = []
    for n in range(6):
        mask = Image.new('L', SCREEN)
        t = ImageDraw.Draw(mask)
        for i in range(4):
            t.rectangle((8 + 5 * i, 14 - 3 * i if i < n < 5 else 16, 11 + 5 * i, 17), fill=255)
        if n == 5:
            t.line((13, 5, 21, 13), fill=255, width=2)
            t.line((21, 5, 13, 13), fill=255, width=2)
        signal.append((mask, ink, 1))
    place(signal, (6, 2, 30, 20))
    battery = []
    for n in range(5):
        mask = Image.new('L', SCREEN)
        t = ImageDraw.Draw(mask)
        t.rectangle((208, 5, 228, 17), outline=255)
        t.rectangle((229, 9, 230, 13), fill=255)
        for i in range(n):
            t.rectangle((210 + 4 * i + i // 3 * 0, 7, 212 + 4 * i, 15), fill=255)
        battery.append((mask, ink, 1))
    place(battery, (206, 2, 234, 20))
    for i, n in enumerate(('envelope-simple', 'phone-x', 'bell-slash')):
        mask = Image.new('L', SCREEN)
        mask.paste(Image.open(HERE / 'art/marks' / (n + '.png')).convert('L'), (36 + 20 * i, 3))
        place([(mask, ink, 1)], (35 + 20 * i, 2, 54 + 20 * i, 20))
    place([(key.mask(t, 8, ky, 74, 'l', SCREEN), sign, 2) for _, t in LEFT], (6, ky - 2, 84, ky + key.high + 2))
    for i, u in enumerate(places):
        for v in places[:i]:
            assert u[0] >= v[0] + v[2] or v[0] >= u[0] + u[2] or u[1] >= v[1] + v[3] or v[1] >= u[1] + u[3], (look['file'], u[:4], v[:4])
    return im, places, sign, edge


def block(look, art, colours, mode, first):
    """first = the sector where this block starts in the file."""
    im, places, sign, edge = draw(look, art, colours, mode)
    head, data, start = b'', b'', first + 1
    for x, y, w, h, tiles in [(0, 0, 240, 320, [im])] + places:
        one = [pad(to565(t)) for t in tiles]
        head += struct.pack('<6HI', x, y, w, h, len(one), len(one[0]) // 512, start + 1 + len(data) // 512)
        data += b''.join(one)
    names = b''.join(f.ljust(8).encode() for f, _ in LEFT)
    assert len(head) <= 256 and len(names) <= 240
    head = head.ljust(256, b'\0') + names.ljust(240, b'\0') + to565([sign, edge]) + struct.pack('<H', len(LEFT))
    return pad(struct.pack('<4sH10x12sI', b'NKHM', 1, b'Start', start)) + pad(head) + data
