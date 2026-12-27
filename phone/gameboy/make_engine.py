"""make_engine.py code.bin memory out: puts the head (NKGE, size, memory, sum) in front."""
import struct, sys
code = open(sys.argv[1], 'rb').read()
code += b'\0' * (-len(code) % 4)
total = sum(struct.unpack('<%dI' % (len(code) // 4), code)) & 0xFFFFFFFF
open(sys.argv[3], 'wb').write(struct.pack('<4sIII', b'NKGE', len(code), (int(sys.argv[2], 0) + 3) & ~3, total).ljust(512, b'\0') + code)
