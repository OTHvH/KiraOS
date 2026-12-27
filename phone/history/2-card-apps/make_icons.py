"""Draws the 48x48 pictures of the apps and the sample photos (needs Pillow)."""
import math, random, sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter

out = Path(sys.argv[1])
Z = 8                                   # drawn larger, then made smaller


def back(top, bottom):
    im = Image.new('RGB', (48 * Z, 48 * Z))
    d = ImageDraw.Draw(im)
    for y in range(48 * Z):
        t = y / (48 * Z - 1)
        d.line([(0, y), (48 * Z, y)], tuple(round(a + (b - a) * t) for a, b in zip(top, bottom)))
    return im, d


def box(d, x0, y0, x1, y1, r, c):
    d.rounded_rectangle([x0 * Z, y0 * Z, x1 * Z - 1, y1 * Z - 1], r * Z, c)


def dot(d, x, y, r, c):
    d.ellipse([(x - r) * Z, (y - r) * Z, (x + r) * Z, (y + r) * Z], c)


def snake():
    im, d = back((126, 217, 87), (56, 158, 66))
    pts = [(10, 36), (24, 36), (30, 36), (36, 31), (30, 25), (18, 25), (12, 19), (18, 13), (30, 13)]
    for w, c in ((11, (30, 74, 170)), (7, (80, 140, 245))):
        d.line([(x * Z, y * Z) for x, y in pts], c, w * Z, 'curve')
        for x, y in pts:
            dot(d, x, y, w / 2, c)
    dot(d, 32, 13, 7, (30, 74, 170)); dot(d, 32, 13, 5.4, (110, 165, 255))
    for y in (10.6, 15.4):
        dot(d, 34, y, 2, (255, 255, 255)); dot(d, 34.8, y, 1, (0, 0, 0))
    dot(d, 41, 37, 3.6, (225, 50, 45))
    return im


def bricks():
    im, d = back((52, 60, 120), (18, 20, 52))
    for r, c in enumerate([(232, 72, 72), (250, 176, 56), (70, 190, 110)]):
        for i in range(3):
            box(d, 6 + i * 12.4, 7 + r * 6.6, 17 + i * 12.4, 12 + r * 6.6, 1.4, c)
    dot(d, 29, 33, 3.4, (255, 255, 255))
    box(d, 13, 39.5, 33, 43, 1.7, (140, 210, 255))
    return im


def g2048():
    im, d = back((200, 180, 160), (170, 150, 132))
    for i, c in enumerate([(238, 228, 218), (242, 177, 121), (246, 94, 59), (237, 197, 63)]):
        x, y = 6 + (i % 2) * 19, 6 + (i // 2) * 19
        box(d, x, y, x + 17, y + 17, 3, c)
    ink = (255, 255, 255)
    font = {'2': ['11110', '00001', '00001', '01110', '10000', '10000', '11111'],
            '0': ['01110', '10001', '10001', '10001', '10001', '10001', '01110'],
            '4': ['10010', '10010', '10010', '11111', '00010', '00010', '00010'],
            '8': ['01110', '10001', '10001', '01110', '10001', '10001', '01110']}
    for i, ch in enumerate('2048'):
        x, y = 6 + (i % 2) * 19 + 4, 6 + (i // 2) * 19 + 2.4
        for r, row in enumerate(font[ch]):
            for k, v in enumerate(row):
                if v == '1':
                    box(d, x + k * 1.8, y + r * 1.75, x + k * 1.8 + 1.9, y + r * 1.75 + 1.85, .3, ink if i else (110, 100, 90))
    return im


def calc():
    im, d = back((250, 250, 252), (206, 212, 224))
    box(d, 6, 6, 42, 16, 3, (40, 52, 84))
    box(d, 30, 9.5, 38, 12.5, 1, (120, 230, 190))
    for r in range(3):
        for c in range(4):
            box(d, 6 + c * 9.4, 19.5 + r * 8, 13.8 + c * 9.4, 25.5 + r * 8, 2,
                (255, 150, 50) if c == 3 else (92, 106, 144))
    return im


def photos():
    im, d = back((94, 178, 250), (196, 230, 255))
    dot(d, 35, 13, 5.2, (255, 214, 70))
    d.polygon([(-2 * Z, 48 * Z), (17 * Z, 19 * Z), (36 * Z, 48 * Z)], (58, 120, 96))
    d.polygon([(17 * Z, 48 * Z), (34 * Z, 27 * Z), (54 * Z, 48 * Z)], (86, 160, 104))
    d.polygon([(17 * Z, 19 * Z), (12.4 * Z, 26 * Z), (17 * Z, 24.6 * Z), (21.6 * Z, 26 * Z)], (255, 255, 255))
    return im


for f in (snake, bricks, g2048, calc, photos):
    f().resize((48, 48), Image.LANCZOS).save(out / f'{f.__name__}.png')


# Sample photos: 240x320, 24 bits per dot, as the app wants them
def landscape(seed, sky0, sky1, sun, hills):
    rnd = random.Random(seed)
    im = Image.new('RGB', (480, 640))
    d = ImageDraw.Draw(im)
    for y in range(640):
        t = min(1, y / 430)
        d.line([(0, y), (480, y)], tuple(round(a + (b - a) * t) for a, b in zip(sky0, sky1)))
    x, y, r, c = sun
    glow = Image.new('L', im.size)
    ImageDraw.Draw(glow).ellipse([x - 2 * r, y - 2 * r, x + 2 * r, y + 2 * r], 130)
    im.paste(Image.new('RGB', im.size, c), (0, 0), glow.filter(ImageFilter.GaussianBlur(r * .7)))
    d.ellipse([x - r, y - r, x + r, y + r], c)
    for i, c in enumerate(hills):
        base, a, b, p = 380 + i * 75, 46 - i * 7, 17, rnd.random() * 6
        pts = [(q, base + a * math.sin(q / 85 + p) + b * math.sin(q / 31 + 2 * p)) for q in range(-4, 488, 4)]
        d.polygon(pts + [(488, 640), (-4, 640)], c)
    return im.resize((240, 320), Image.LANCZOS)


landscape(3, (24, 26, 74), (250, 140, 96), (330, 330, 46, (255, 226, 150)),
          [(120, 70, 110), (82, 48, 92), (48, 30, 66), (24, 16, 40)]).save(out / 'SUNSET.BMP')
landscape(8, (70, 150, 236), (206, 234, 252), (120, 130, 40, (255, 246, 200)),
          [(120, 176, 190), (92, 160, 132), (62, 134, 86), (36, 100, 60)]).save(out / 'MORNING.BMP')
landscape(5, (6, 10, 36), (40, 60, 120), (350, 110, 34, (238, 240, 252)),
          [(34, 48, 96), (24, 36, 76), (14, 24, 54), (6, 12, 32)]).save(out / 'NIGHT.BMP')
