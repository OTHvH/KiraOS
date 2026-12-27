"""make_saves.py out: an empty SAVES.GBS. The phone writes only inside this file, and only
in a place that already has its own mark and number."""
import struct, sys
GAMES, COPIES, SECTORS = 32, 2, 104
with open(sys.argv[1], 'wb') as f:
    for i in range(GAMES * COPIES):
        f.write(struct.pack('<4sI', b'NKGB', i).ljust(SECTORS * 512, b'\0'))
