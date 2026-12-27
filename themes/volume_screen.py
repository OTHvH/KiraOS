"""The volume display of every look: 128x128 for the back screen and a 208x84 card for the main screen.
One ready picture for each level, 0 (silent) to 7, so the phone only copies."""
import math
import struct

from PIL import Image, ImageChops, ImageDraw, ImageFilter

from back_screens import CROP, HERE, INK, Pen, pad, pixels, put, rgb, to565

LEVELS = 8
BIG = 8                                   # shapes are drawn 8 times larger, then made smaller
SHAPE = {'DUSK': 'round', 'TOWN': 'pixel',          'NEON': 'glow', 'SAKURA': 'petal', 'ZELLIGE': 'star'}
FONT = {'TOWN': ('Jersey10.ttf', None), 'NEON': ('Rajdhani-Bold.ttf', None), 'DUSK': ('Outfit.ttf', 700), }

HIGHER = {}          # the face stays above the bar


def shape(kind, w, h, i=0):
    """One step of the bar as a mask of w x h."""
    W, H = w * BIG, h * BIG
    m = Image.new('L', (W, H))
    d = ImageDraw.Draw(m)
    b = BIG
    if kind == 'pixel':
        d.rectangle((b * 2, 0, W - 2 * b - 1, H - 1), fill=255)
        d.rectangle((0, b * 2, W - 1, H - 2 * b - 1), fill=255)
    elif kind == 'card':
        d.polygon([(0, H * .08), (W * .92, 0), (W - 1, H * .92), (W * .08, H - 1)], fill=255)
    elif kind == 'cut':
        c = W * .28
        d.polygon([(c, 0), (W - c, 0), (W - 1, c), (W - 1, H - c), (W - c, H - 1), (c, H - 1), (0, H - c), (0, c)], fill=255)
    elif kind in ('square',):
        d.rectangle((0, 0, W - 1, H - 1), fill=255)
    elif kind in ('round', 'badge', 'glow'):
        d.rounded_rectangle((0, 0, W - 1, H - 1), W * .28, fill=255)
    elif kind == 'pill':
        d.rounded_rectangle((0, 0, W - 1, H - 1), W / 2, fill=255)
    else:
        n, r = (5, min(W, H) / 2) if kind == 'petal' else (8, min(W, H) / 2)
        if kind == 'petal':
            for k in range(5):
                a = k * 2 * math.pi / 5 - math.pi / 2
                x, y, q = W / 2 + r * .52 * math.cos(a), H / 2 + r * .52 * math.sin(a), r * .46
                d.ellipse((x - q, y - q, x + q, y + q), fill=255)
            d.ellipse((W / 2 - r * .4, H / 2 - r * .4, W / 2 + r * .4, H / 2 + r * .4), fill=255)
        else:
            d.polygon([(W / 2 + (r if k % 2 == 0 else r * .765) * math.sin(k * math.pi / 8),
                        H / 2 - (r if k % 2 == 0 else r * .765) * math.cos(k * math.pi / 8)) for k in range(16)], fill=255)
    return m.resize((w, h), Image.BOX if kind == 'pixel' else Image.LANCZOS)


def bar(im, kind, level, x, y, w, on, off, edge, base):
    """Seven steps from x over a width of w. on/off/edge = colours, base = where they stand (y of the lower side)."""
    gap = 3
    sw = (w - 6 * gap) // 7
    x += (w - 7 * sw - 6 * gap) // 2
    for i in range(7):
        sh = sw if kind in ('petal', 'star') else round((base - y) * (.40 + .10 * i))
        m = Image.new('L', im.size)
        m.paste(shape(kind, sw, sh, i), (x + i * (sw + gap), (y + base - sh) // 2 if kind in ('petal', 'star') else base - sh))
        colour = on if i < level else off
        if kind == 'glow' and i < level:
            im.paste(colour, (0, 0), m.filter(ImageFilter.GaussianBlur(2.2)).point([v * 2 // 3 for v in range(256)]))
        elif edge:
            im.paste(edge, (0, 0), m.filter(ImageFilter.MaxFilter(5)))
        im.paste(colour, (0, 0), m)
        if kind == 'sailor' and i < level:
            t = Image.new('L', im.size)
            q = ImageDraw.Draw(t)
            top = base - sh
            q.rectangle((0, top + 3, im.width, top + 4), fill=255)
            im.paste((29, 63, 148), (0, 0), ImageChops.multiply(t, m))
        if kind == 'badge' and i < level:
            t = Image.new('L', im.size)
            ImageDraw.Draw(t).rectangle((0, base - 4, im.width, base), fill=255)
            im.paste((217, 56, 30), (0, 0), ImageChops.multiply(t, m))


def blend(a, b, t):
    return tuple(round(a[i] + (b[i] - a[i]) * t) for i in range(3))


def sign(name, size, screen, x, y):
    m = Image.new('L', screen)
    m.paste(Image.open(HERE / 'art/marks' / (name + '.png')).convert('L').resize((size, size), Image.LANCZOS), (x, y))
    return m


def pen(look, high, wide, texts):
    name, weight = FONT.get(look['file'], ('BarlowCondensed-Bold.ttf', None))
    for size in range(60, 8, -1):
        p = Pen(name, weight, size, texts, look['hard'])
        if p.high <= high and p.wide(texts) <= wide:
            return p




def back(look, art, colours, mode, level):
    c = [rgb(h) for h in colours.split()]
    own = INK.get((look['file'], mode))
    ink, edge, accent = [rgb(h) for h in own] if own else (c[1], c[0], c[3])
    im = pixels(look, art, *HIGHER.get(look['file'], CROP[look['file']][0]))
    # a calm band behind the bar, in the colour of the theme
    band = Image.new('L', (128, 128))
    d = ImageDraw.Draw(band)
    for y in range(128):
        d.line((0, y, 127, y), fill=max(0, min(225, (y - 56) * 20)))
    if look['hard']:
        band = band.point([0 if v < 128 else 255 for v in range(256)])
    im.paste(c[0], (0, 0), band)
    texts = ['Volume', 'Silent']
    p = pen(look, 17, 70, texts)
    put(im, p.mask(texts[level == 0], 32, 77 - p.high // 2, 70, 'l', (128, 128)), ink, edge, 2)
    put(im, sign('speaker-slash' if level == 0 else 'speaker-high', 22, (128, 128), 6, 66), ink, edge, 2)
    n = pen(look, 17, 24, '01234567')
    if level:
        put(im, n.mask(str(level), 98, 77 - n.high // 2, 24, 'r', (128, 128)), ink, edge, 2)
    under = c[0]
    bar(im, SHAPE[look['file']], level, 6, 91, 116, accent, blend(under, ink, .28), None, 122)
    return im


def card(look, colours, level):
    """208x84, for the main screen"""
    c = [rgb(h) for h in colours.split()]
    size = (208, 84)
    im = Image.new('RGB', size, c[4])
    d = ImageDraw.Draw(im)
    d.rectangle((0, 0, 207, 83), outline=c[3], width=3)
    texts = ['Volume', 'Silent']
    p = pen(look, 20, 110, texts)
    im.paste(c[1], (0, 0), p.mask(texts[level == 0], 44, 22 - p.high // 2, 110, 'l', size))
    im.paste(c[1], (0, 0), sign('speaker-slash' if level == 0 else 'speaker-high', 26, size, 12, 9))
    n = pen(look, 20, 30, '01234567')
    if level:
        im.paste(c[1], (0, 0), n.mask(str(level), 166, 22 - n.high // 2, 30, 'r', size))
    bar(im, SHAPE[look['file']], level, 12, 40, 184, c[3], blend(c[4], c[1], .28), None, 74)
    return im


def block(look, art, colours, mode, first):
    """first = the sector where this block starts in the file."""
    small = [back(look, art, colours, mode, n) for n in range(LEVELS)]
    top = small[0].crop((0, 0, 128, 56))
    assert all(im.crop((0, 0, 128, 56)).tobytes() == top.tobytes() for im in small)
    head, data, start = b'', b'', first + 1
    for x, y, tiles in ((0, 0, [top]), (0, 56, [im.crop((0, 56, 128, 128)) for im in small]), (16, 118, [card(look, colours, n) for n in range(LEVELS)])):
        one = [pad(to565(t)) for t in tiles]
        head += struct.pack('<6HI', x, y, *tiles[0].size, len(one), len(one[0]) // 512, start + 1 + len(data) // 512)
        data += b''.join(one)
    return pad(struct.pack('<4sH10x12sI', b'NKVL', 1, b'Volume', start)) + pad(head) + data
