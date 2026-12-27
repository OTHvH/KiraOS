"""Shows what is inside a backup of a MediaTek keypad phone.

Runs only on this PC: it opens the backup read-only, uses no network, and never
talks to the phone. It reads only the firmware part of the backup. The phone's
own data area (IMEI, contacts, messages, photos) is skipped, and long numbers
are hidden in everything it prints or saves.

Usage: python look-inside.py [backup.bin] [output folder]
"""
import hashlib
import lzma
import re
import struct
import sys
import zlib
from pathlib import Path

LCD_NAMES = (r'ILI9\d{3}[A-Z]?|ST77\d{2}[A-Z]{0,2}\d?|GC9[13]\d{2}[A-Z]?|NV30\d{2}[A-Z]?|'
             r'R61\d{3}[A-Z]?|HX83\d{2}[A-Z]?|S6D\w{4,5}|SPFD\d{4}[A-Z]?|RM68\d{3}')
APP_MARKS = {
    'Java (J2ME)': [b'MIDlet-', b'MIDP-2', b'MIDP-1', b'javax/microedition', b'application/java'],
    'MRE apps (.vxp)': [b'.vxp', b'.VXP', b'vm_main', b'MRE_', b'mre\\'],
    'Mythroad apps (.mrp)': [b'mythroad', b'.mrp', b'dsm_gm', b'MRPG'],
    'NES games': [b'NES\x1a', b'.nes'],
    'Snake': [b'Snake', b'SNAKE', b'snake'],
    'Tetris': [b'Tetris', b'TETRIS', b'tetris'],
    'Other games': [b'Sokoban', b'Puzzle', b'PUZZLE', b'Racing', b'Game Center'],
    'Opera Mini': [b'Opera Mini', b'operamini'],
    'WAP / data accounts': [b'Data account', b'Data Account', b'GPRS'],
    'Themes': [b'Theme', b'.thm'],
    'E-book': [b'Ebook', b'E-book', b'EBook'],
}


def hide(text):
    """Replace every long number, also when split by spaces or punctuation."""
    return re.sub(r'\d(?:[ .:/\-]?\d){6,}', '<number hidden>', text)


def hide_mail(text):
    return re.sub(r'[\w.+-]+@[\w-]+\.[\w.]+', '<address hidden>', text)


def clean(text):
    return hide(hide_mail(text))


def true_size(data):
    size = len(data)
    while size >= 2 << 20 and size % 2 == 0 and data[:size // 2] == data[size // 2:size]:
        size //= 2
    return size


def mtk_images(data):
    """MediaTek image headers: magic MMM\\1, header size 0x38, type 0, FILE_INFO."""
    found, pos = [], 0
    while (pos := data.find(b'MMM\x01\x38\x00\x00\x00FILE_INFO', pos)) >= 0:
        if pos + 0x38 <= len(data):
            load, length = struct.unpack_from('<II', data, pos + 0x1c)
            found.append((pos, load, length, pos + length <= len(data) and length > 0x38))
        pos += 8
    return found


def fat_starts(data):
    """Start of FAT file systems, which is where private data begins."""
    out = []
    for m in re.finditer(rb'\x55\xaa', data):
        s = m.start() - 510
        if s < 0 or data[s] not in (0xEB, 0xE9):
            continue
        sector, cluster, reserved, fats = struct.unpack_from('<HBHB', data, s + 11)
        if sector in (512, 1024, 2048, 4096) and cluster and not cluster & (cluster - 1) and reserved and fats in (1, 2):
            out.append(s)
    return out


def firmware_end(data):
    """Where the firmware stops. Returns (offset, sure)."""
    ends = [p + length for p, _, length, ok in mtk_images(data) if ok]
    fats = fat_starts(data)
    if not ends:
        return 0, False
    end = max(ends)
    if fats and min(fats) < end:
        end = min(fats)
    return end, True


def unpacked_blocks(fw):
    """LZMA blocks that really decompress."""
    blocks, pos, tries = [], 0, 0
    while (pos := fw.find(b'\x5d\x00\x00', pos)) >= 0 and tries < 3000:
        size = struct.unpack_from('<I', fw, pos + 1)[0] if pos + 13 <= len(fw) else 0
        if size and size & (size - 1) == 0 and 0x1000 <= size <= 1 << 26:
            tries += 1
            try:
                d = lzma.LZMADecompressor(format=lzma.FORMAT_ALONE, memlimit=1 << 28)
                out = d.decompress(fw[pos:pos + (8 << 20)], max_length=32 << 20)
                if len(out) >= 4096:
                    blocks.append((pos, out))
            except lzma.LZMAError:
                pass
        pos += 1
    return blocks


def find_pictures(d):
    for m in re.finditer(rb'BM(....)\x00\x00\x00\x00(....)(....)(....)(....)\x01\x00', d, re.S):
        size, _, dib, w, h = (struct.unpack('<I', g)[0] for g in m.groups())
        if dib == 40 and 0 < w <= 1024 and 0 < h <= 1024 and 54 < size <= len(d) - m.start():
            yield m.start(), 'bmp', d[m.start():m.start() + size]
    for m in re.finditer(rb'\x89PNG\r\n\x1a\n', d):
        p = m.end()
        while p + 12 <= len(d):
            n = struct.unpack_from('>I', d, p)[0]
            kind = d[p + 4:p + 8]
            if n > 4 << 20 or p + 12 + n > len(d) or zlib.crc32(d[p + 4:p + 8 + n]) != struct.unpack_from('>I', d, p + 8 + n)[0]:
                break
            p += 12 + n
            if kind == b'IEND':
                yield m.start(), 'png', d[m.start():p]
                break
    for m in re.finditer(rb'GIF8[79]a', d):
        end = gif_end(d, m.start())
        if end:
            yield m.start(), 'gif', d[m.start():end]
    for m in re.finditer(rb'\xff\xd8\xff[\xdb\xe0\xe1\xc0\xc4]', d):
        end = jpeg_end(d, m.start())
        if end:
            yield m.start(), 'jpg', d[m.start():end]


def gif_end(d, s):
    def blocks(p):
        while d[p]:
            p += d[p] + 1
        return p + 1
    try:
        w, h, flags = struct.unpack_from('<HHB', d, s + 6)
        if not (0 < w <= 1024 and 0 < h <= 1024):
            return 0
        p, images = s + 13 + (3 << ((flags & 7) + 1) if flags & 0x80 else 0), 0
        while True:
            if d[p] == 0x3B:
                return p + 1 if images else 0
            if d[p] == 0x21:
                p = blocks(p + 2)
            elif d[p] == 0x2C:
                local = d[p + 9]
                p = blocks(p + 11 + (3 << ((local & 7) + 1) if local & 0x80 else 0))
                images += 1
            else:
                return 0
    except (IndexError, struct.error):
        return 0


def jpeg_end(d, s):
    try:
        p, frame = s + 2, False
        while d[p] == 0xFF:
            kind, n = d[p + 1], struct.unpack_from('>H', d, p + 2)[0]
            if n < 2:
                return 0
            frame |= kind in (0xC0, 0xC1, 0xC2)
            p += 2 + n
            if kind == 0xDA:
                end = d.find(b'\xff\xd9', p, p + (2 << 20))
                return end + 2 if frame and end > 0 else 0
    except (IndexError, struct.error):
        pass
    return 0


def find_sounds(d):
    for m in re.finditer(rb'MThd\x00\x00\x00\x06', d):
        try:
            tracks = struct.unpack_from('>H', d, m.start() + 10)[0]
            p = m.start() + 14
            for _ in range(tracks):
                if d[p:p + 4] != b'MTrk':
                    break
                p += 8 + struct.unpack_from('>I', d, p + 4)[0]
            else:
                if 0 < tracks and p <= len(d):
                    yield m.start(), 'mid', d[m.start():p]
        except struct.error:
            pass
    for m in re.finditer(rb'RIFF(....)WAVEfmt ', d, re.S):
        n = struct.unpack('<I', m.group(1))[0] + 8
        if 44 < n <= len(d) - m.start():
            yield m.start(), 'wav', d[m.start():m.start() + n]
    for m in re.finditer(rb'MMMD(....)CNTI', d, re.S):
        n = struct.unpack('>I', m.group(1))[0] + 8
        if n <= len(d) - m.start():
            yield m.start(), 'mmf', d[m.start():m.start() + n]
    sizes = (13, 14, 16, 18, 20, 21, 27, 32, 6)
    for m in re.finditer(rb'#!AMR\n', d):
        p, frames = m.end(), 0
        while p < len(d) and d[p] & 0x83 == 0 and (d[p] >> 3 & 15) < 9:
            p += sizes[d[p] >> 3 & 15]
            frames += 1
        if frames >= 10 and p <= len(d):
            yield m.start(), 'amr', d[m.start():p]


def strings(d):
    for m in re.finditer(rb'[\x20-\x7e]{5,}', d):
        yield m.group().decode('ascii')
    for m in re.finditer(rb'(?:[\x20-\x7e]\x00){4,}', d):
        yield m.group().decode('utf-16-le')


def pick_backup():
    if len(sys.argv) > 1:
        return Path(sys.argv[1])
    here = Path(__file__).resolve().parent
    files = []
    for folder in (here, here.parent, here.parent.parent, Path.home()):
        for f in (folder / 'phone-backup').glob('phone-*-copy1.bin'):
            files.append(f)
    if not files:
        sys.exit('No backup found. Drag the ...copy1.bin file onto look-inside.cmd.')
    return max(files, key=lambda f: f.stat().st_mtime)


def main():
    src = pick_backup()
    if not src.is_file():
        sys.exit(f'File not found: {src}')
    data = src.read_bytes()
    out = Path(sys.argv[2]) if len(sys.argv) > 2 else src.parent / f'inside-{src.stem}'
    out.mkdir(parents=True, exist_ok=True)
    lines = []

    def say(text=''):
        print(text)
        lines.append(text)

    size = true_size(data)
    full, data = len(data), data[:size]
    say('PHONE BACKUP REPORT (safe to share: no IMEI, contacts or messages)')
    say(f'File size {full / 2**20:g} MB, real flash size {size / 2**20:g} MB')
    twin = src.with_name(src.name.replace('copy1', 'copy2'))
    if twin != src and twin.is_file():
        same = hashlib.sha256(twin.read_bytes()).digest() == hashlib.sha256(src.read_bytes()).digest()
        say('Copy 1 and copy 2 are identical' if same else 'WARNING: copy 1 and copy 2 differ')
    if len(set(data[:65536])) <= 2:
        say('WARNING: the start of the backup is blank. It probably did not read correctly.')

    images = mtk_images(data)
    end, sure = firmware_end(data)
    say()
    say(f'MediaTek firmware parts found: {len(images)}')
    for pos, load, length, ok in images[:12]:
        say(f'  at 0x{pos:06X}, {length / 1024:.0f} KB, loads at 0x{load:08X}' + ('' if ok else ' (size looks wrong)'))
    if sure:
        say(f'Firmware ends at 0x{end:06X}. Everything after that was skipped as private.')
        if end < 1 << 20:
            say('That is short for a whole phone system, so some firmware was probably skipped too.')
    else:
        say('Could not tell where private data starts, so only fixed names were searched and nothing was saved.')
    fw = data[:end] if sure else b''
    blocks = unpacked_blocks(fw)
    for tag in (b'ALICE_1', b'ALICE_2'):
        if tag in data:
            say(f'Compressed part of type {tag.decode()} at 0x{data.find(tag):06X} (not unpacked yet)')
    say(f'Unpacked LZMA parts: {len(blocks)}, {sum(len(b) for _, b in blocks) / 2**20:.1f} MB')

    areas = [('flash', fw)] + [(f'part{p:06X}', b) for p, b in blocks]
    # Only counts of fixed names come from the whole flash, never its text.
    searched = [data] + [b for _, b in blocks]

    texts = set()
    for _, b in areas:
        texts.update(clean(s.strip()) for s in strings(b))
    say()
    say('Firmware version lines:')
    version = sorted(t for t in texts if len(t) < 90 and
                     re.search(r'MT62\d\d|_PCB\d|MAUI[._]|\d\dB?\.W\d\d|S\d\d\.[A-Z]', t))
    for t in version[:15] or ['none found']:
        say('  ' + t)
    lcd = sorted({m.upper() for t in texts for m in re.findall(LCD_NAMES, t, re.I)})
    say('Screen chip names: ' + (', '.join(lcd) or 'none found'))

    say()
    say('Apps and features (how often each name appears):')
    for name, marks in APP_MARKS.items():
        n = sum(b.count(m) + b.count(m.decode('latin-1').encode('utf-16-le')) for b in searched for m in marks)
        say(f'  {name}: {n or "not found"}')
    codes = sorted({m for t in texts for m in re.findall(r'[*#]{1,2}[0-9*#]{2,14}#', t) if re.search(r'\d{2}', m)})
    say('Secret codes in the firmware (do NOT dial them, some can lock or reset the phone):')
    say('  ' + ('  '.join(codes[:60]) or 'none found'))

    say()
    saved = 0
    for folder, finder in (('pictures', find_pictures), ('sounds', find_sounds)):
        seen, kinds = set(), {}
        for label, b in areas:
            for pos, ext, blob in finder(b):
                key = hashlib.sha1(blob).digest()
                if key in seen:
                    continue
                seen.add(key)
                kinds[ext] = kinds.get(ext, 0) + 1
                (out / folder).mkdir(exist_ok=True)
                (out / folder / f'{label}-{pos:06X}.{ext}').write_bytes(blob)
                saved += 1
        say(f'{folder.capitalize()} saved: ' + (', '.join(f'{n} {k}' for k, n in sorted(kinds.items())) or 'none found'))
    (out / 'text.txt').write_text('\n'.join(sorted(t for t in texts if t)), encoding='utf-8')
    (out / 'report.txt').write_text('\n'.join(lines) + '\n', encoding='utf-8')
    print(f'\nSaved in: {out}\nSend back report.txt. Keep the backup .bin files private.')


if __name__ == '__main__':
    main()
