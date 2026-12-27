"""Pictures of all looks, read back from the files: previews/all-looks.png and previews/back-screens.png"""
from build_looks import *


def phone_apps(looks, f):
    """The icons of the phone's own apps: previews/phone-apps.png"""
    im = Image.new('RGB', (160 + 66 * len(PHONE), 60 + 140 * len(looks)), (222, 220, 216))
    d = ImageDraw.Draw(im)
    for i, l in enumerate(looks):
        d.text((16, 60 + 140 * i + 50), l['name'], (30, 30, 36), f)
        for m in (1, 2):
            r = Reader(HERE / 'looks' / (l['file'] + '.LKS'), m, True)
            for q in range(r.n):
                r.icon(im, q, 160 + 66 * q, 60 + 140 * i + 66 * (m - 1), q % 5 == 2)
    im.save(HERE / 'previews/phone-apps.png')


def start_screens(looks, f):
    """previews/start-screens.png; every second one with other values"""
    im = Image.new('RGB', (16 + 6 * 256, 4 * 364 + 8), (222, 220, 216))
    d = ImageDraw.Draw(im)
    for k in range(2 * len(looks)):
        l, m = looks[k // 2], k % 2 + 1
        x, y = 16 + k % 6 * 256, 10 + k // 6 * 364
        d.text((x, y), l['name'] + (', dark' if m == 1 else ', light'), (30, 30, 36), f)
        r = Reader(HERE / 'looks' / (l['file'] + '.LKS'), m)
        im.paste(r.start() if m == 1 else r.start('08:59', 2, 6, 4, 2, 1, 'CONTACTS', (11, 12, 13)), (x, y + 30))
    im.save(HERE / 'previews/start-screens.png')


def volumes(looks, f):
    """previews/volume.png"""
    im = Image.new('RGB', (130 + 2 * 704, 50 + 208 * len(looks)), (222, 220, 216))
    d = ImageDraw.Draw(im)
    for i, l in enumerate(looks):
        d.text((14, 130 + 208 * i), l['name'], (30, 30, 36), f)
        for m in (1, 2):
            r = Reader(HERE / 'looks' / (l['file'] + '.LKS'), m)
            x, y = 130 + 704 * (m - 1), 50 + 208 * i
            if not i:
                d.text((x, 14), ('Dark' if m == 1 else 'Light') + ': back screen, then the card on the main screen', (30, 30, 36), f)
            for k, level in enumerate((5, 0) if i % 2 else (7, 2)):
                b, c = r.volume(level)
                im.paste(b.resize((192, 192), Image.NEAREST), (x + 204 * k, y))
                im.paste(c, (x + 420, y + 8 + 92 * k))
    im.save(HERE / 'previews/volume.png')


def main():
    looks = [l for l in LOOKS if not l.get('spare')]
    f = ImageFont.truetype(str(HERE / 'fonts/Outfit.ttf'), 22)
    f.set_variation_by_axes([600])
    phone_apps(looks, f)
    start_screens(looks, f)
    volumes(looks, f)
    ink, paper = (30, 30, 36), (222, 220, 216)
    a = Image.new('RGB', (2120, 24 + 374 * ((len(looks) + 1) // 2)), paper)
    b = Image.new('RGB', (150 + 8 * 204, 90 + 208 * len(looks)), paper)
    da, db = ImageDraw.Draw(a), ImageDraw.Draw(b)
    for i, l in enumerate(looks):
        x, y = 24 + i % 2 * 1048, 16 + i // 2 * 374
        db.text((16, 90 + 208 * i + 80), l['name'], ink, f)
        for m in (1, 2):
            r = Reader(HERE / 'looks' / (l['file'] + '.LKS'), m)
            q = x + (m - 1) * 512
            da.text((q, y), l['name'] + (', dark' if m == 1 else ', light'), ink, f)
            a.paste(r.picture(), (q, y + 32))
            a.paste(r.menu(0, 6), (q + 248, y + 32))
            for s, (name, _) in enumerate(r.styles()):
                p = 150 + 204 * (2 * s + m - 1)
                if not i:
                    db.text((p, 14), name if m == 1 else '', ink, f)
                    db.text((p, 48), 'dark' if m == 1 else 'light', (100, 100, 106), f)
                b.paste(r.back(s).resize((192, 192), Image.NEAREST), (p, 90 + 208 * i))
    a.save(HERE / 'previews/all-looks.png')
    b.save(HERE / 'previews/back-screens.png')


main()
