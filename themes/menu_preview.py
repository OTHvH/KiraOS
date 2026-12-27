"""The drawn menus of all looks, read back from the files: previews/menu-<name>.png"""
import sys
from build_looks import *
ORDER = 'CALLS MESSAGES CONTACTS CAMERA GALLERY MUSIC RADIO VIDEO GAMES NOTES CALENDAR MANGA MANHWA BOOKS CALC TIMER CONVERT PAINT PHOTOS CLOCK FILES RECORDER SETTINGS PHONESET'.split()


def apps():
    all_ = [f for f, _ in ICONS + PHONE]
    return [(all_.index(f), dict(ICONS + PHONE)[f]) for f in ORDER] + [(None, 'My new app')]


def main(chosen=5):
    looks = [l for l in LOOKS if not l.get('spare')]
    f = ImageFont.truetype(str(HERE / 'fonts/Outfit.ttf'), 20)
    f.set_variation_by_axes([600])
    for w, (n, title) in enumerate(menu_part.MENUS):
        if len(sys.argv) > 1 and str(w) != sys.argv[1]:
            continue
        im = Image.new('RGB', (16 + 6 * 256, 4 * 360 + 8), (222, 220, 216))
        d = ImageDraw.Draw(im)
        for k in range(2 * len(looks)):
            l, m = looks[k // 2], k % 2 + 1
            x, y = 16 + k % 6 * 256, 6 + k // 6 * 360
            d.text((x, y), l['name'] + (', dark' if m == 1 else ', light'), (30, 30, 36), f)
            r = Reader(HERE / 'looks' / (l['file'] + '.LKS'), m)
            pick = chosen if k < 12 else (3 + 7 * k) % len(ORDER)
            im.paste(r.drawn_menu(w, apps(), pick), (x, y + 28))
        im.save(HERE / f'previews/menu-{n.lower()}.png')
        print(title, 'sectors read for one picture, without the background:', r.read)


main()
