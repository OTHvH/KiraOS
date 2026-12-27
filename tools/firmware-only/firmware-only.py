"""Makes a copy of the phone backup that holds only the firmware part.

The phone's private area (IMEI, contacts, messages, photos) is left out.
The backup itself is opened read-only. No network, no contact with the phone.
"""
import hashlib
import struct
import sys
from pathlib import Path

LIMIT = 0x367344        # end of the firmware, from the report of this phone
HEADER = b'MMM\x01\x38\x00\x00\x00FILE_INFO'


def firmware_end(data):
    end, pos = 0, 0
    while (pos := data.find(HEADER, pos)) >= 0:
        if pos + 0x38 <= len(data):
            length = struct.unpack_from('<I', data, pos + 0x20)[0]
            if pos + length <= len(data):
                end = max(end, pos + length)
        pos += 8
    return end


def main():
    here = Path(__file__).resolve().parent
    if len(sys.argv) > 1:
        src = Path(sys.argv[1])
    else:
        folders = (here, here.parent, here.parent.parent)
        files = [f for d in folders for f in (d / 'phone-backup').glob('phone-*-copy1.bin')]
        if not files:
            sys.exit('No backup found. Drag the ...copy1.bin file onto firmware-only.cmd.')
        src = max(files, key=lambda f: f.stat().st_mtime)
    data = src.read_bytes()
    end = firmware_end(data)
    if end != LIMIT:
        sys.exit(f'Stopped, nothing was saved: the firmware ends at 0x{end:X}, expected 0x{LIMIT:X}.')
    out = src.parent.parent / 'firmware-only' / 'firmware-only.bin'
    out.parent.mkdir(exist_ok=True)
    out.write_bytes(data[:LIMIT])
    print(f'Read:   {src}')
    print(f'Saved:  {out}')
    print(f'Kept the first {LIMIT:,} bytes. Left out the last {len(data) - LIMIT:,} bytes (private area).')
    print('SHA256:', hashlib.sha256(data[:LIMIT]).hexdigest())


if __name__ == '__main__':
    main()
