"""The back screen (128x128) of every look, in four styles. Everything is drawn here, so the phone only copies
rectangles from the look file to the screen. build_looks.py puts the result in the look files.

To move a picture, change its numbers in CROP: size (screen dots per picture dot), then which dot of the
240x320 picture lands in the top left corner. PLAIN.png in art/<look> is the welcome picture without text."""
import struct
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageEnhance, ImageFilter, ImageFont

HERE = Path(__file__).resolve().parent
STYLES = [('below', 'Time below'), ('side', 'Two lines'), ('top', 'Time on top'), ('split', 'Plain clock')]
DAYS = 'Mon Tue Wed Thu Fri Sat Sun'.split()
MONTHS = 'Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec'.split()
#                 below               side                top
CROP = {
    'DUSK':    ((.534, 0, 82),    (.75, 0, 75),       (.534, 0, 12)),
    'TOWN':    ((.534, 0, 76),    (.75, 0, 60),       (.534, 0, 10)),
                            'NEON':    ((.534, 0, 62),    (.75, 0, 55),       (.534, 0, 0)),
    'SAKURA':  ((.534, 0, 25),    (.60, 27, 10),      (.534, 0, 0)),
    'ZELLIGE': ((.534, 0, 15),    (.65, 0, 30),       (.534, 0, 0)),
}
BOLD = ('BarlowCondensed-Bold.ttf', None)
DATE = {'SAKURA': BOLD, 'ZELLIGE': BOLD, 'DUSK': ('Outfit.ttf', 700), }      # clearer letters for the date
RIGHT = ()                    # two lines on the right side instead of the left
INK = {       }  # (look, mode) or (look, mode, style): time, outline, signs


def rgb(h):
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


def to565(px):
    a = np.asarray(px).astype(np.uint32)
    return ((((a[..., 0] * 31 + 127) // 255) << 11) | (((a[..., 1] * 63 + 127) // 255) << 5) | ((a[..., 2] * 31 + 127) // 255)).astype('<u2').tobytes()


def pad(b):
    return b + bytes(-len(b) % 512)


def pixels(look, art, size, x, y, w=128, h=128):
    """The part of the picture that shows on the screen, made of 2x2 dots in few colours."""
    im = Image.open(art / 'PLAIN.png').convert('RGB')
    a = np.pad(np.asarray(im), ((160, 160), (160, 160), (0, 0)), mode='edge')
    x, y, across, down = x + 160, y + 160, round(w / size), round(h / size)
    im = Image.fromarray(a[y:y + down, x:x + across])
    im = ImageEnhance.Contrast(im.resize((w // 2, h // 2), Image.BOX)).enhance(1.1)
    im = im.quantize(28, method=Image.Quantize.MAXCOVERAGE, kmeans=3, dither=Image.Dither.NONE).convert('RGB')
    return im.resize((w, h), Image.NEAREST)


class Pen:
    """Letters of one size. box = the space the ink takes, over all the texts it is used for."""

    def __init__(self, name, weight, size, texts, hard):
        self.f = ImageFont.truetype(str(HERE / 'fonts' / name), size)
        if weight:
            self.f.set_variation_by_axes(list(weight) if isinstance(weight, tuple) else [weight])
        self.hard = hard
        b = [self.f.getbbox(t) for t in texts]
        self.top, self.high = min(v[1] for v in b), max(v[3] for v in b) - min(v[1] for v in b)

    def wide(self, texts):
        return max(self.f.getbbox(t)[2] - self.f.getbbox(t)[0] for t in texts)

    def mask(self, t, x, y, w, align, screen=(128, 128)):
        b = self.f.getbbox(t)
        x += {'l': 0, 'c': (w - (b[2] - b[0])) // 2, 'r': w - (b[2] - b[0])}[align]
        m = Image.new('L', screen)
        d = ImageDraw.Draw(m)
        if self.hard:
            d.fontmode = '1'
        d.text((x - b[0], y - self.top), t, 255, self.f)
        return m


def put(im, m, ink, edge, wide):
    im.paste(edge, (0, 0), m.filter(ImageFilter.MaxFilter(2 * wide + 1)))
    im.paste(ink, (0, 0), m)


def draw(look, art, colours, mode, style):
    """Returns the picture and the places: (x, y, w, h, tiles)."""
    c = [rgb(h) for h in colours.split()]
    own = INK.get((look['file'], mode, style), INK.get((look['file'], mode)))
    ink, edge, sign = [rgb(h) for h in own] if own else (c[1], c[0], c[3])
    if style == 'split':
        ink, edge, sign = c[1], c[0], c[3]
        im = Image.new('RGB', (128, 128), c[0])
        l, t, r, b = look['back']
        im.paste(pixels(look, art, 128 / (r - l), l, t, 128, 64), (0, 0))
    else:
        im = pixels(look, art, *CROP[look['file']][('below', 'side', 'top').index(style)])
    places = []

    def place(texts, pen, x, y, w, align='c', left=1, right=1, colour=None):
        """w = room for the ink; the outline gets left and right dots beside it."""
        box = (x - left, y - 2, x + w + right, y + pen.high + 2)
        assert box[0] >= 0 and box[1] >= 0 and box[2] <= 128 and box[3] <= 128, (look['file'], style, box)
        tiles = []
        for t in texts:
            one = im.copy()
            if t:
                put(one, pen.mask(t, x, y, w, align), colour or ink, edge, 2)
            tiles.append(one.crop(box))
        places.append((box[0], box[1], box[2] - box[0], box[3] - box[1], tiles))

    # the time
    name, weight = look['clock']
    digits, two = '0123456789', style == 'side'
    most_h, most_w = (39, 46) if two else (35, 112) if style == 'split' else (33, 112)
    for size in range(90, 10, -1):
        pen = Pen(name, weight, size, digits, look['hard'])
        w, colon = pen.wide(digits), pen.wide(':')
        total = 2 * w + 2 if two else 4 * w + colon + 10
        if pen.high <= most_h and total <= most_w:
            break
    if two:
        x = 128 - 4 - total if look['file'] in RIGHT else 4
        y = 7
        spots = [(x, y), (x + w + 2, y), (x, y + pen.high + 6), (x + w + 2, y + pen.high + 6)]
    else:
        x = 64 - total // 2
        y = {'below': 71, 'top': 6, 'split': 67}[style] + (most_h - pen.high) // 2
        put(im, pen.mask(':', x + 2 * w + 5, y, colon, 'c'), ink, edge, 2)
        spots = [(x, y), (x + w + 2, y), (x + 2 * w + colon + 8, y), (x + 3 * w + colon + 10, y)]
    for i, ((x, y), n) in enumerate(zip(spots, (3, 10, 6, 10))):
        place(digits[:n], pen, x, y, w, left=1 if i % 2 else 2, right=2 if i % 2 else 1)

    # the date
    name, weight = look.get('small_font', look['font']), look['small'][1]
    name, weight = DATE.get(look['file'], (name, weight))
    texts = DAYS + MONTHS + list(digits)
    for size in range(24, 8, -1):
        pen = Pen(name, weight, size, texts, look['hard'])
        a, d, m = pen.wide(DAYS), pen.wide(digits), pen.wide(MONTHS)
        total = a + 5 + 2 * d + 1 + 5 + m
        if pen.high <= 17 and total <= 86:
            break
    right = two and look['file'] in RIGHT
    x, y = 124 - total if right else 4, 125 - pen.high
    quiet = c[2] if style == 'split' else None
    place(DAYS, pen, x, y, a, 'r', 2, 2, quiet)
    place(['', '1', '2', '3'], pen, x + a + 5, y, d, 'r', 2, 0, quiet)
    place(digits, pen, x + a + 6 + d, y, d, 'c', 1, 2, quiet)
    place(MONTHS, pen, x + a + 11 + 2 * d, y, m, 'l', 2, 2, quiet)

    # the two signs
    for n, x in (('envelope-simple', 3 if right else 93), ('phone-x', 20 if right else 110)):
        m = Image.new('L', (128, 128))
        m.paste(Image.open(HERE / 'art/marks' / (n + '.png')).convert('L'), (x, 109))
        one = im.copy()
        put(one, m, sign, edge, 1)
        places.append((x - 1, 108, 17 if x == 110 else 17, 18, [one.crop((x - 1, 108, x + 16, 126))]))
    for i, p in enumerate(places):
        for q in places[:i]:
            assert p[0] >= q[0] + q[2] or q[0] >= p[0] + p[2] or p[1] >= q[1] + q[3] or q[1] >= p[1] + p[3], (look['file'], style, p[:4], q[:4])
    return im, places


def block(look, art, colours, mode, first):
    """All styles of one mode; first = the sector where this block starts in the file."""
    out, heads = b'', []
    for key, name in STYLES:
        im, places = draw(look, art, colours, mode, key)
        head, data, start = b'', b'', first + 1 + len(out) // 512
        for x, y, w, h, tiles in [(0, 0, 128, 128, [im])] + places:
            one = [pad(to565(t)) for t in tiles]
            head += struct.pack('<4BHHI', x, y, w, h, len(one), len(one[0]) // 512, start + 1 + len(data) // 512)
            data += b''.join(one)
        heads.append(struct.pack('<12sI', name.encode(), start))
        out += pad(head) + data
    return pad(struct.pack('<4sH10x', b'NKBK', len(heads)) + b''.join(heads)) + out
