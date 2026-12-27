"""Builds the look files in looks/ from the pictures in art/ and checks them. Format: docs/formats/LOOK-FORMAT.md

    python build_looks.py          needs Pillow 10 or newer and numpy

Swap a picture in art/<look>, keep its file name, and run it again:
    WELCOME.png  240x320       SNAKE.png and the others  48x48
    python build_looks.py NEON     builds only that one

All looks except Dusk and Pixel town have two 64x64 pictures per icon: SNAKE.png and SNAKE-chosen.png.
Fonts are in fonts/. The results are in looks/ and previews/.
"""
import json
import struct
import sys
import back_screens
import menu_part
import start_screen
import volume_screen
import numpy as np
from pathlib import Path
from PIL import Image, ImageDraw, ImageEnhance, ImageFont

HERE = Path(__file__).resolve().parent
ICONS = [('GAMES', 'Games'), ('SNAKE', 'Snake'), ('BRICKS', 'Bricks'), ('2048', '2048'), ('MINES', 'Mines'), ('PIP', 'Pip'),
         ('CALC', 'Calculator'), ('NOTES', 'Notes'), ('TIMER', 'Timer'),
         ('CALENDAR', 'Calendar'), ('CONVERT', 'Converter'), ('PAINT', 'Paint'), ('PHOTOS', 'Photos'),
         ('SETTINGS', 'Settings'), ('BOOKS', 'Books'), ('MANGA', 'Manga'), ('MANHWA', 'Manhwa'),
         ('GOOGLE', 'Google'), ('WHATSAPP', 'WhatsApp'), ('IPHONE', 'iPhone'), ('YOUTUBE', 'YouTube'), ('GMAIL', 'Gmail'), ('INSTAGRM', 'Instagram'),
         ('PIN', 'PIN lock')]
# the phone's own apps, a list of its own in the file (offsets 66 to 72 of the head)
PHONE = [('CALLS', 'Calls'), ('CONTACTS', 'Contacts'), ('MESSAGES', 'Messages'), ('CAMERA', 'Camera'), ('GALLERY', 'Gallery'),
         ('VIDEO', 'Video'), ('MUSIC', 'Music'), ('RADIO', 'Radio'), ('CLOCK', 'Clock'), ('FILES', 'Files'), ('RECORDER', 'Recorder'),
         ('QRCODE', 'QR code'), ('BROWSER', 'Browser'), ('EMAIL', 'Email'), ('STORE', 'Store'), ('NEWS', 'News'),
         ('WEATHER', 'Weather'), ('PHONESET', 'Phone settings'), ('MYAPPS', 'My apps')]
# colours: background, text, quiet text, accent, panel, text on accent, selected panel, warning
LOOKS = [
    dict(file='DUSK', name='Dusk', clock=('Outfit.ttf', 700), art='dusk', font='Outfit.ttf', title=(25, 600, 32), small=(14, 500, 18), hard=False,
         colours='120B18 FFF3EA D9B9C6 FF8A3D 2C1B33 120B18 5B2F52 FF6B6B'),
    dict(file='TOWN', name='Pixel town', clock=('Jersey10.ttf', None), art='town', font='Jersey10.ttf', title=(30, None, 32), small=(20, None, 20), hard=True,
         colours='091422 FAF7D6 C4F0B2 FFD65C 0F243A 091422 183E52 FF708C'),
    dict(file='NEON', name='Neon', clock=('Rajdhani-Bold.ttf', None), art='neon', font='Audiowide-Regular.ttf', small_font='Rajdhani-Bold.ttf', title=(23, None, 32), small=(17, None, 20), hard=False, pair=True,
         colours='0B0620 F4F0FF A99FD0 28E0FF 1E1242 0B0620 4A1F7A FF5A6E'),
    dict(file='SAKURA', name='Sakura', clock=('RobotoSerif.ttf', (50, 30, 800, 0)), weight=2.5, art='sakura', font='Philosopher-Bold.ttf', title=(26, None, 32), small=(16, None, 20), hard=False, pair=True,
         colours='FFF3F4 2A3A66 6B5A78 B02A50 FFFFFF FFFFFF FBC9D4 B3261E'),
    dict(file='ZELLIGE', name='Zellige', clock=('ReemKufi.ttf', 700), art='zellige', font='ReemKufi.ttf', title=(24, 600, 32), small=(15, 500, 20), hard=False, pair=True,
         colours='0C2F33 FFF6DF BFD6C8 F2B84A 15454A 0C2F33 2A6A6C FF8A70'),
]
# the other mode of each look: art/<look>-dark or -light with these colours
OTHER = {
    'DUSK': ('light', 'FFF0E4 2C1B33 7A5064 A83C10 FFFFFF FFF0E4 F6CDB4 B3201C'),
    'TOWN': ('light', 'F7F4D8 0F243A 2F5F5A B53D26 E1EBCF FFFDF0 BFD9C2 A3142E'),
                            'NEON': ('light', 'FBEFFC 2A0F55 6A4C92 C2157A FFFFFF FFFFFF F3C6E6 B3261E'),
    'SAKURA': ('dark', '171B38 FFF1F3 B9BBDD FF9DB8 262C52 171B38 46508A FF8A80'),
    'ZELLIGE': ('light', 'FBF3E0 123A3E 4C6B66 9E4A2A FFFFFF FFF6DF EAD6A8 A3231C'),
}
# back screen, style with the plain clock: which part of the picture is shown (left, top, right, bottom; 2 wide to 1 high)
BACK = {'DUSK': (30, 90, 222, 186), 'TOWN': (30, 100, 222, 196),                 'NEON': (20, 62, 224, 164), 'SAKURA': (48, 40, 240, 136), 'ZELLIGE': (30, 22, 210, 112)}
CELLS_X, CELLS_Y = (11, 81, 151), (67, 141, 215)


def rgb(h):
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


def to565(c):
    return round(c[0] * 31 / 255) << 11 | round(c[1] * 63 / 255) << 5 | round(c[2] * 31 / 255)


def from565(v):
    return (v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31


def mix(a, b, t):
    return tuple(round(p + (q - p) * t) for p, q in zip(a, b))


def nibbles(dots, width):
    out = bytearray()
    for y in range(0, len(dots), width):
        row = list(dots[y:y + width]) + [0] * (width & 1)
        out += bytes(row[i] << 4 | row[i + 1] for i in range(0, len(row), 2))
    return bytes(out)


def pad(data, sectors):
    assert len(data) <= sectors * 512, 'too big'
    return bytes(data).ljust(sectors * 512, b'\0')


def font_part(look, which):
    size, weight, height = look[which]
    font = ImageFont.truetype(str(HERE / 'fonts' / look.get(which + '_font', look['font'])), size)
    if weight:
        font.set_variation_by_axes([weight])
    chars = [chr(c) for c in range(32, 127)]
    top = min(font.getbbox(c)[1] for c in chars if c != ' ')
    low = max(font.getbbox(c)[3] for c in chars if c != ' ')
    assert low - top <= height, (look['name'], which, low - top)
    shift = (height - (low - top)) // 2 - top
    digit = max(round(font.getlength(c)) for c in '0123456789')
    widths, letters = [], []
    for c in chars:
        x0, _, x1, _ = font.getbbox(c)
        advance = round(font.getlength(c))
        w = digit if c.isdigit() else max(advance, x1 - min(0, x0), 1)
        im = Image.new('L', (w, height))
        d = ImageDraw.Draw(im)
        if look['hard']:
            d.fontmode = '1'
        d.text(((w - advance) // 2 - min(0, x0), shift), c, 255, font)
        widths.append(w)
        letters.append(pad(nibbles([round(v / 17) for v in im.tobytes()], w), 1))
    return pad(bytes([height, 95, 0, 0] + widths), 1) + b''.join(letters)


def reduce(im, n):
    q = im.quantize(n, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    p = q.getpalette()
    return list(q.tobytes()), [tuple(p[i * 3:i * 3 + 3]) for i in range(min(n, len(p) // 3))]


def dusk_icon(im, back, accent):
    """The picture with 10 colours, and an accent ring with 5 steps that only shows when selected."""
    cell = Image.new('RGB', (64, 64), back)
    cell.paste(im, (8, 8))
    dots, pal = reduce(cell, 10)
    pal += [back] * (10 - len(pal))
    big = Image.new('L', (512, 512))
    d = ImageDraw.Draw(big)
    d.rounded_rectangle([0, 0, 511, 511], 160, 255)
    d.rounded_rectangle([24, 24, 487, 487], 136, 0)
    ring = big.resize((64, 64), Image.BOX).tobytes()
    steps = [.2, .4, .6, .8, 1]
    normal = pal + [back] * 6
    selected = pal + [mix(back, accent, s) for s in steps] + [back]
    for i, a in enumerate(ring):
        if a >= 26:
            dots[i] = 9 + max(1, round(a / 51))
    return dots, normal, selected


def town_icon(im, tile, accent, ink):
    """One ink on a tile. The dots are how much ink; index 15 is the edge under the selected tile."""
    far = max(((sum(abs(a - b) for a, b in zip(p, tile)), p) for _, p in im.getcolors(9999)))[1]
    length = sum((a - b) ** 2 for a, b in zip(far, tile))
    dots = [0] * 4096
    for y in range(48):
        for x in range(48):
            p = im.getpixel((x, y))
            t = sum((a - b) * (c - b) for a, b, c in zip(p, tile, far)) / length
            dots[(y + 6) * 64 + x + 8] = round(min(1, max(0, t)) * 14)
    for i in range(60 * 64, 4096):
        dots[i] = 15
    normal = [mix(tile, far, i / 14) for i in range(15)] + [tile]
    selected = [mix(accent, ink, i / 14) for i in range(15)] + [mix(accent, (150, 80, 20), .5)]
    return dots, normal, selected


def pair_icon(a, b, weight=1):
    """Two pictures with the same dots and two sets of 16 colours: groups the dots by both colours at once."""
    p = np.concatenate([np.asarray(a, float).reshape(-1, 3), np.asarray(b, float).reshape(-1, 3)], 1)
    p[:, :3] *= weight                             # more than 1: the normal picture counts more
    kinds, back, count = np.unique(p, axis=0, return_inverse=True, return_counts=True)
    back = back.reshape(-1)
    c = [kinds[count.argmax()]]
    while len(c) < min(16, len(kinds)):            # start: far from the others and not rare
        d = np.min([((kinds - m) ** 2).sum(1) for m in c], 0)
        c.append(kinds[(d * np.sqrt(count)).argmax()])
    c = np.array(c)
    for _ in range(40):
        near = ((kinds[:, None] - c[None]) ** 2).sum(2).argmin(1)
        for i in range(len(c)):
            if (near == i).any():
                c[i] = np.average(kinds[near == i], axis=0, weights=count[near == i])
    for i in range(len(c)):                        # flat areas keep their exact colour in each picture
        for half in (slice(0, 3), slice(3, 6)):
            v, at = np.unique(kinds[near == i][:, half], axis=0, return_inverse=True)
            if len(v):
                share = np.bincount(at.reshape(-1), count[near == i])
                if share.max() > share.sum() * .45:
                    c[i, half] = v[share.argmax()]
            if abs(c[i, half] - kinds[count.argmax()][half]).max() < 14:
                c[i, half] = kinds[count.argmax()][half]    # no faint shadow of the other picture
    c[:, :3] /= weight
    c = np.vstack([c, np.repeat(c[:1], 16 - len(c), 0)]).round().astype(int).tolist()
    return near[back].tolist(), [tuple(v[:3]) for v in c], [tuple(v[3:]) for v in c]


def icon_part(look, art, colours, apps):
    col = [rgb(h) for h in colours.split()]
    out = b''
    for f, _ in apps:
        im = Image.open(art / (f + '.png')).convert('RGB')
        if look.get('pair'):
            dots, a, b = pair_icon(im, Image.open(art / (f + '-chosen.png')).convert('RGB'), look.get('weight', 1))
        else:
            if im.size != (48, 48):
                im = im.resize((48, 48), Image.LANCZOS)
            dots, a, b = dusk_icon(im, col[0], col[3]) if not look['hard'] else town_icon(im, col[4], col[3], col[5])
        out += pad(struct.pack('<32H', *map(to565, a + b)), 1) + pad(nibbles(dots, 64), 4)
    return out


def names_part(apps):
    assert len(apps) <= 32
    return pad(b''.join(f.ljust(8).encode() + bytes(8) for f, _ in apps), 1) + pad(b''.join(t.encode().ljust(32, b'\0') for _, t in apps), 2)


def menu_colours(look, which):
    """Colours of the drawn menus, kept beside their pictures. which: 0 own mode, 1 the other one"""
    return json.loads((HERE / 'art/menu/colours.json').read_text())[look['file']][which]


def whole_picture(file):
    im = Image.open(file).convert('RGB')
    if im.size != (240, 320):
        im = im.resize((240, 320), Image.LANCZOS)
    raw = im.tobytes()
    return pad(struct.pack('<76800H', *(to565(raw[i:i + 3]) for i in range(0, len(raw), 3))), 300)


def one_mode(look, art, colours, mode, first, table, which):
    """Icons, welcome picture, icons of the phone's own apps, back screens. first = the sector where this starts."""
    out = icon_part(look, art, colours, ICONS)
    out += whole_picture(art / 'WELCOME.png')
    out += icon_part(look, art, colours, PHONE)
    back = first + len(out) // 512
    out += back_screens.block(dict(look, back=BACK.get(look['file'], (20, 60, 220, 160))), art, colours, mode, back)
    start = first + len(out) // 512
    out += start_screen.block(look, art, colours, mode, start)
    volume = first + len(out) // 512
    out += volume_screen.block(look, art, colours, mode, volume)
    menus = first + len(out) // 512
    out += menu_part.block(look, art, menu_colours(look, which), table, menus)
    lock = first + len(out) // 512
    return out + whole_picture(art / 'LOCK.png'), (start, volume, menus, lock)


def build(look):
    """Head, names, two fonts, icons, welcome picture. Then a second head with the icons and welcome picture
    of the other mode; the fonts and names are shared. Offset 52: sector of the other head, 56: 1 dark, 2 light,
    60: sector of the back screens of this mode, see back_screens.py, 64: how many styles there are,
    66: how many icons for the phone's own apps, 68: sector of their names, 72: sector of their icons,
    76: sector of the start screen of this mode, see start_screen.py, 80: of its volume display, see volume_screen.py, 84: of its drawn menus, see menu_part.py,
    88: of the picture for the locked phone, 300 sectors like the welcome picture."""
    n = len(ICONS)
    title, small, phone, icons = 4, 100, 196, 199
    other = OTHER.get(look['file'])
    mine = {'dark': 2, 'light': 1}[other[0]] if other else 0

    masks, table = menu_part.sets(look, ICONS + PHONE, icons)
    icons += len(masks) // 512
    first_part, start = one_mode(look, HERE / 'art' / look['art'], look['colours'], mine or 1, icons, table, 0)
    second = icons + len(first_part) // 512

    def head(colours, first, link, mode, start):
        col = [to565(rgb(h)) for h in colours.split()]
        extra = first + 5 * n + 300
        return pad(struct.pack('<4sHH12s8H5IHHIHHIIIIII', b'NKLK', 1, n, look['name'].encode(), *col, title, small, first, first + 5 * n, link, mode, 0, extra + 5 * len(PHONE), len(back_screens.STYLES), len(PHONE), phone, extra, *start), 1)
    out = head(look['colours'], icons, second if other else 0, mine, start)
    out += names_part(ICONS)
    out += font_part(look, 'title') + font_part(look, 'small') + names_part(PHONE) + masks
    out += first_part
    assert len(out) == second * 512
    if other:
        second_part, start = one_mode(look, HERE / 'art' / (look['art'] + '-' + other[0]), other[1], 3 - mine, second + 1, table, 1)
        out += head(other[1], second + 1, 0, 3 - mine, start) + second_part
    return out


class Reader:
    """Reads a look file back, the way the phone does. The previews use only this."""

    def __init__(self, path, mode=0, phone=False):          # phone=True: the icons of the phone's own apps
        self.b = Path(path).read_bytes()
        assert self.b[:4] == b'NKLK' and len(self.b) % 512 == 0
        self.version, self.n = struct.unpack_from('<HH', self.b, 4)
        link, self.mode = struct.unpack_from('<IH', self.b, 52)
        at = 0
        if link and mode and mode != self.mode:
            at = link * 512
            assert self.b[at:at + 4] == b'NKLK'
            self.mode = struct.unpack_from('<H', self.b, at + 56)[0]
        self.head = at
        self.colours = [from565(v) for v in struct.unpack_from('<8H', self.b, at + 20)]
        self.title, self.small, self.icons, self.welcome = struct.unpack_from('<4I', self.b, at + 36)
        self.outer, = struct.unpack_from('<I', self.b, at + 60)
        names = 512
        if phone:
            self.n, names, self.icons = struct.unpack_from('<HII', self.b, at + 66)
            names *= 512
        self.files = [self.b[names + 16 * i:names + 8 + 16 * i].decode() for i in range(self.n)]
        self.names = [self.b[names + 512 + 32 * i:names + 528 + 32 * i].rstrip(b'\0').decode() for i in range(self.n)]

    def width(self, font, t):
        h = self.b[font * 512:font * 512 + 512]
        return sum(h[4 + ord(c) - 32] + h[2] for c in t) - h[2]

    def text(self, im, font, x, y, t, ink, back):
        h = self.b[font * 512:font * 512 + 512]
        for c in t:
            w, at = h[4 + ord(c) - 32], (font + 1 + ord(c) - 32) * 512
            for q in range(h[0]):
                for p in range(w):
                    v = self.b[at + q * ((w + 1) // 2) + p // 2] >> (0 if p & 1 else 4) & 15
                    im.putpixel((x + p, y + q), mix(back, ink, v / 15))
            x += w + h[2]

    def centred(self, im, font, y, t, ink, back, middle=120):
        self.text(im, font, middle - self.width(font, t) // 2, y, t, ink, back)

    def icon(self, im, i, x, y, chosen):
        at = (self.icons + 5 * i) * 512
        pal = [from565(v) for v in struct.unpack_from('<16H', self.b, at + 32 * chosen)]
        for q in range(4096):
            im.putpixel((x + q % 64, y + q // 64), pal[self.b[at + 512 + q // 2] >> (0 if q & 1 else 4) & 15])

    def picture(self):
        v = struct.unpack_from('<76800H', self.b, self.welcome * 512)
        im = Image.new('RGB', (240, 320))
        im.putdata([from565(p) for p in v])
        return im

    def styles(self):
        d = self.b[self.outer * 512:][:512]
        assert d[:4] == b'NKBK'
        return [(d[16 + 16 * i:28 + 16 * i].rstrip(b'\0').decode(), struct.unpack_from('<I', d, 28 + 16 * i)[0]) for i in range(d[4])]

    def back(self, style, clock='20:34', weekday=4, day=25, month=11, signs=True):
        """The back screen: only rectangles copied from the file. weekday 0 = Monday, month 0 = January."""
        out = Image.new('RGB', (128, 128))
        head = self.styles()[style][1] * 512
        want = [0, int(clock[0]), int(clock[1]), int(clock[3]), int(clock[4]), weekday, day // 10, day % 10, month, 0, 0]
        for i, tile in enumerate(want):
            x, y, w, h, count, size, first = struct.unpack_from('<4BHHI', self.b, head + 12 * i)
            assert tile < count and x + w <= 128 and y + h <= 128 and size == (w * h * 2 + 511) // 512
            if i >= 9 and not signs:
                continue
            im = Image.new('RGB', (w, h))
            im.putdata([from565(v) for v in struct.unpack_from(f'<{w * h}H', self.b, (first + tile * size) * 512)])
            out.paste(im, (x, y))
        return out

    def start(self, clock='20:34', weekday=4, day=25, month=11, signal=4, battery=3, left='MUSIC', signs=()):
        """The start screen: only rectangles copied from the file. signs: any of 11 message, 12 missed call, 13 silent."""
        at = struct.unpack_from('<I', self.b, self.head + 76)[0] * 512
        assert self.b[at:at + 4] == b'NKHM'
        at = struct.unpack_from('<I', self.b, at + 28)[0] * 512
        names = [self.b[at + 256 + 8 * i:at + 264 + 8 * i].decode().strip() for i in range(struct.unpack_from('<H', self.b, at + 500)[0])]
        out = Image.new('RGB', (240, 320))
        want = [0, int(clock[0]), int(clock[1]), int(clock[3]), int(clock[4]), weekday, day // 10, day % 10, month, signal, battery, 0, 0, 0, names.index(left)]
        for i, tile in enumerate(want):
            x, y, w, h, count, size, first = struct.unpack_from('<6HI', self.b, at + 16 * i)
            assert tile < count and x + w <= 240 and y + h <= 320 and size == (w * h * 2 + 511) // 512
            if i in (11, 12, 13) and i not in signs:
                continue
            im = Image.new('RGB', (w, h))
            im.putdata([from565(v) for v in struct.unpack_from(f'<{w * h}H', self.b, (first + tile * size) * 512)])
            out.paste(im, (x, y))
        return out

    def volume(self, level):
        """The volume display: the back screen and the card for the main screen."""
        at = struct.unpack_from('<I', self.b, self.head + 80)[0] * 512
        assert self.b[at:at + 4] == b'NKVL'
        at = struct.unpack_from('<I', self.b, at + 28)[0] * 512
        out = []
        for i in range(3):
            x, y, w, h, count, size, first = struct.unpack_from('<6HI', self.b, at + 16 * i)
            tile = min(level, count - 1)
            assert size == (w * h * 2 + 511) // 512
            im = Image.new('RGB', (w, h))
            im.putdata([from565(v) for v in struct.unpack_from(f'<{w * h}H', self.b, (first + tile * size) * 512)])
            out.append(im)
        back = Image.new('RGB', (128, 128))
        back.paste(out[0], (0, 0))
        back.paste(out[1], (0, 56))
        return back, out[2]

    def menus(self):
        at = struct.unpack_from('<I', self.b, self.head + 84)[0] * 512
        assert self.b[at:at + 4] == b'NKMN'
        n, sets = struct.unpack_from('<HH', self.b, at + 4)
        return ([struct.unpack_from('<12sII4H', self.b, at + 16 + 32 * i) for i in range(n)],
                [struct.unpack_from('<4HI2B', self.b, at + 256 + 16 * i) for i in range(sets)])

    def drawn_menu(self, which, apps, chosen, clock='20:34', battery=3, signal=4):
        """One of the drawn menus. apps: the menu's own order, as (number, title); number = place in the file's list of icons
        (ICONS first, then the phone's own), None = no picture: the empty icon, and the title with the look's font."""
        menus, sets = self.menus()
        _, ground, first, paged, cells, _, lists = menus[which]
        im = Image.new('RGB', (240, 320))
        dots = im.load()
        for y in range(320):
            for x, v in enumerate(struct.unpack_from('<240H', self.b, (ground + y) * 512)):
                dots[x, y] = from565(v)
        self.read = 0

        def mix_in(x, y, w, h, value, colour, strength=15):
            assert x >= 0 and y >= 0 and x + w <= 240 and y + h <= 320, (which, x, y, w, h)
            for q in range(h):
                for p in range(w):
                    v = value(p, q) * strength // 15
                    if v:
                        dots[x + p, y + q] = mix(dots[x + p, y + q], colour, v / 15)

        def mask(set_, tile, x, y, colour, strength):
            w, h, count, size, at, _, _ = sets[set_]
            assert tile < count
            at = (at + tile * size) * 512
            self.read += size
            mix_in(x, y, w, h, lambda p, q: self.b[at + q * (w // 2) + p // 2] >> (0 if p & 1 else 4) & 15, colour, strength)

        def write(font, x, y, t, colour):
            h = self.b[font * 512:font * 512 + 512]
            for c in t:
                w, at = h[4 + ord(c) - 32], (font + 1 + ord(c) - 32) * 512
                mix_in(x, y, w, h[0], lambda p, q: self.b[at + q * ((w + 1) // 2) + p // 2] >> (0 if p & 1 else 4) & 15, colour)
                x += w + h[2]
        for one in [first] + ([first + 1 + chosen % cells] if paged else []):
            for i in range(32):
                kind, set_, place, strength, x, y, colour, w, h, far = struct.unpack_from('<BBbB6H', self.b, one * 512 + 16 * i)
                colour = from565(colour)
                if not kind:
                    break
                if kind in (1, 2):
                    n = chosen // cells * cells + place if paged else (chosen + place) % len(apps)
                    if n >= len(apps) or paged and one == first and n == chosen:
                        continue
                    number, title = apps[n]
                    if kind == 1:
                        mask(set_, sets[set_][2] - 1 if number is None else number, x, y, colour, strength)
                    elif number is not None:
                        mask(set_, number, x, y, colour, strength)
                    else:
                        w, h, _, _, _, small, middle = sets[set_]
                        font = self.small if small else self.title
                        while self.width(font, title) > w:
                            if font == self.small:
                                title = title[:-1]
                            font = self.small
                        write(font, x + (w - self.width(font, title)) // 2 * middle, y + (h - self.b[font * 512]) // 2, title, colour)
                elif kind == 3:
                    mix_in(x + far * chosen // max(1, len(apps) - 1), y, w, h, lambda p, q: 15, colour)
                elif kind == 4:
                    write(self.small, x, y, clock, colour)
                else:
                    mask(set_, {5: battery, 6: signal, 7: 0}[kind], x, y, colour, strength)
        return im

    def menu(self, page, chosen, clock='20:30'):
        c = self.colours
        im = Image.new('RGB', (240, 320), c[0])
        self.centred(im, self.small, 6, clock, c[1], c[0])
        self.centred(im, self.title, 28, self.names[chosen], c[1], c[0])
        for i in range(page * 9, min(self.n, page * 9 + 9)):
            self.icon(im, i, CELLS_X[i % 9 % 3], CELLS_Y[i % 9 // 3], i == chosen)
        for i in range((self.n + 8) // 9):
            ImageDraw.Draw(im).rectangle([226, 168 + i * 12, 230, 172 + i * 12], c[1] if i == page else c[6])
        self.centred(im, self.small, 298, 'Select', c[3], c[0])
        return im


def main():
    (HERE / 'looks').mkdir(exist_ok=True)
    (HERE / 'previews').mkdir(exist_ok=True)
    for look in LOOKS:
        if look['file'] not in sys.argv[1:] and (len(sys.argv) > 1 or look.get('spare')):
            continue
        path = HERE / 'looks' / (look['file'] + '.LKS')
        path.write_bytes(build(look))
        sheet = Image.new('RGB', (1636, 640), (128, 128, 128))
        for m in (1, 2):                      # dark, light
            r = Reader(path, m)
            assert r.files == [f.ljust(8) for f, _ in ICONS] and r.names == [t for _, t in ICONS]
            assert r.mode == m or look['file'] not in OTHER
            own = Reader(path, m, True)
            assert own.files == [f.ljust(8) for f, _ in PHONE] and own.names == [t for _, t in PHONE]
            assert max(own.width(own.title, t) for t in own.names) <= 236
            for font in (r.title, r.small):
                assert len({r.b[font * 512 + 4 + ord(d) - 32] for d in '0123456789'}) == 1
            assert max(r.width(r.title, t) for t in r.names) <= 236
            for i, im in enumerate((r.picture(), r.menu(0, 6), r.menu(1, 12))):
                sheet.paste(im, (62 + (i + 3 * m - 3) * 252, 0))
            sheet.paste(r.back(0).resize((256, 256), Image.NEAREST), (120 + 756 * (m - 1), 352))
        sheet.save(HERE / 'previews' / (look['file'] + '.png'))
        print(path.name, len(path.read_bytes()), 'bytes')


if __name__ == '__main__':
    main()
