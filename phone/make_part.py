"""make_part.py code.bin memory out - a part of an app that is loaded by the app itself: 16 bytes
(NKPE, size, memory, sum) in a sector of its own, then the code."""
import struct, sys
code, memory, out = sys.argv[1:]
code = open(code, 'rb').read()
assert len(code) % 4 == 0
open(out, 'wb').write(struct.pack('<4sIII', b'NKPE', len(code), int(memory, 0), sum(struct.unpack('<%dI' % (len(code) // 4), code)) & 0xFFFFFFFF).ljust(512, b'\0') + code)
