"""make_app.py code.bin memory picture.png NAME slot out.APP - puts an app file together."""
import struct, sys
from PIL import Image

code, memory, picture, name, slot, out = sys.argv[1:]
code = open(code, 'rb').read()
assert len(code) % 4 == 0 and len(name) <= 8
im = Image.open(picture).convert('RGB').resize((48, 48)).quantize(16, dither=Image.Dither.NONE)
rgb = (im.getpalette() + [0] * 48)[:48]
palette = [(rgb[i] >> 3) << 11 | (rgb[i + 1] >> 2) << 5 | rgb[i + 2] >> 3 for i in range(0, 48, 3)]
dots = im.tobytes()
head = struct.pack('<4sHHIII12s16H', b'NKAP', 1, int(slot), len(code), int(memory, 0),
                   sum(struct.unpack('<%dI' % (len(code) // 4), code)) & 0xFFFFFFFF, name.encode(), *palette)
bits = bytes(dots[i] << 4 | dots[i + 1] for i in range(0, len(dots), 2))
open(out, 'wb').write(head.ljust(512, b'\0') + bits.ljust(1536, b'\0') + code)
