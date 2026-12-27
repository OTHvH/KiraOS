"""Unpacks the main software of an MT6260 phone, so that it can be read and simulated.

    python3 unpack.py backup.bin OUTDIR

Give it a full backup of YOUR OWN phone (nothing of the phone's software is in this repository).
It writes into OUTDIR:

    fw.bin          the software without the phone's private part (IMEI, contacts, messages)
    alice_raw.bin   the big part that MediaTek packs with "ALICE", at 0x10251200
    zimage.bin      two LZMA parts that the phone unpacks into memory, at 0xF02650CC
    data.bin          and at 0xF025BCD4

How ALICE works, found by comparing the packed bits with what the processor sees: the code is cut into
blocks of 64 halfwords. A table gives the start of each block (low 24 bits). In a block, each halfword is
three bits n and then, for n = 0 to 6, a number of 4, 6, 7, 9, 10, 11 or 13 bits: the place in a dictionary
of the most common halfwords, the nearest first. n = 7 is a halfword as it is. The highest bit comes first.
The second half of a block starts at a whole byte, so that the chip can begin there.

The addresses are those of the software J072F (MT6260, JD9853). Other phones have others.
"""
import os
import struct
import sys

END = 0x367344                                  # the software ends here; private data can follow
PACKED, MAP, DICTIONARY, SIZE = 0x19F574, 0x3500E0, 0x3615A4, 0x229800
LZMA_PARTS = ((0x0C5758, 'zimage.bin'), (0x18E5C4, 'data.bin'))
KNOWN = 0x2297F4                                # so much of the ALICE code is their dictionary
BITS = (4, 6, 7, 9, 10, 11, 13)


def unalice(fw):
    first = [sum(1 << b for b in BITS[:n]) for n in range(7)]
    words = struct.unpack_from('<%dH' % min(first[6] + 8192, (len(fw) - DICTIONARY) // 2), fw, DICTIONARY)
    out = []
    for block in range(SIZE // 128):
        at = struct.unpack_from('<I', fw, MAP + 4 * block)[0] & 0xFFFFFF
        bits, left = int.from_bytes(fw[at:at + 160], 'big'), 160 * 8

        def take(n):
            nonlocal left
            left -= n
            return bits >> left & (1 << n) - 1

        for i in range(64):
            if i == 32:                         # the second half starts at a whole byte
                left -= left % 8
            n = take(3)
            out.append(take(16) if n == 7 else words[first[n] + take(BITS[n])])
    return struct.pack('<%dH' % len(out), *out)


def unlzma(fw, at, known):
    """An LZMA stream whose dictionary starts out filled with the code from ALICE (Python's own
    decoder can't begin like that, so here is a small one)."""
    kind, _, size = struct.unpack_from('<BIQ', fw, at)
    lc, lp, pb = kind % 9, kind // 9 % 5, kind // 45
    out = bytearray(known)
    start, at = len(out), at + 13
    code, wide = int.from_bytes(fw[at + 1:at + 5], 'big'), 0xFFFFFFFF
    at += 5
    chance = {}

    def bit(where):
        nonlocal code, wide, at
        p = chance.get(where, 1024)
        middle = (wide >> 11) * p
        if code < middle:
            wide = middle
            chance[where] = p + (2048 - p >> 5)
            b = 0
        else:
            wide -= middle
            code -= middle
            chance[where] = p - (p >> 5)
            b = 1
        if wide < 1 << 24:
            wide <<= 8
            code = code << 8 | fw[at]
            at += 1
        return b

    def tree(name, n):
        m = 1
        for _ in range(n):
            m = m << 1 | bit((name, m))
        return m - (1 << n)

    def low_first(name, n):
        m, v = 1, 0
        for i in range(n):
            b = bit((name, m))
            m = m << 1 | b
            v |= b << i
        return v

    def length(name, place):
        if not bit((name, 'a')):
            return 2 + tree((name, 'low', place), 3)
        if not bit((name, 'b')):
            return 10 + tree((name, 'middle', place), 3)
        return 18 + tree((name, 'high'), 8)

    state, last = 0, [1, 1, 1, 1]
    while len(out) - start < size:
        done = len(out) - start
        place = done & (1 << pb) - 1
        if not bit(('match', state, place)):
            before = out[-1] if done else 0
            name = ('letter', (done & (1 << lp) - 1) << lc | before >> 8 - lc)
            m = 1
            if state >= 7:
                other = out[-last[0]]
                while m < 256:
                    b = other >> 7
                    other = other << 1 & 255
                    c = bit((name, 1 + b, m))
                    m = m << 1 | c
                    if b != c:
                        break
            while m < 256:
                m = m << 1 | bit((name, 0, m))
            out.append(m & 255)
            state = 0 if state < 4 else state - 3 if state < 10 else state - 6
            continue
        if not bit(('again', state)):
            n = length('new', place)
            slot = tree(('slot', min(n - 2, 3)), 6)
            if slot < 4:
                far = slot
            else:
                k = (slot >> 1) - 1
                far = (2 | slot & 1) << k
                if slot < 14:
                    far += low_first(('far', slot), k)
                else:
                    for i in range(k - 1, 3, -1):
                        wide >>= 1
                        if code >= wide:
                            code -= wide
                            far += 1 << i
                        if wide < 1 << 24:
                            wide <<= 8
                            code = code << 8 | fw[at]
                            at += 1
                    far += low_first('near', 4)
            if far == 0xFFFFFFFF:
                break
            last = [far + 1] + last[:3]
            state = 7 if state < 7 else 10
        else:
            if not bit(('again 0', state)):
                if not bit(('short', state, place)):
                    out.append(out[-last[0]])
                    state = 9 if state < 7 else 11
                    continue
            else:
                k = 1 if not bit(('again 1', state)) else 2 + bit(('again 2', state))
                last.insert(0, last.pop(k))
            n = length('old', place)
            state = 8 if state < 7 else 11
        for _ in range(n):
            out.append(out[-last[0]])
    return bytes(out[start:start + size])


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    fw = open(sys.argv[1], 'rb').read()[:END]
    if len(fw) < END or b'J072F' not in fw[0x5000:0x6000]:
        sys.exit('This is not the software J072F: the addresses in this file would be wrong.')
    os.makedirs(sys.argv[2], exist_ok=True)

    def save(name, data):
        open(os.path.join(sys.argv[2], name), 'wb').write(data)
        print(name, len(data))

    save('fw.bin', fw)
    code = unalice(fw)
    save('alice_raw.bin', code)
    for at, name in LZMA_PARTS:
        save(name, unlzma(fw, at, code[:KNOWN]))
