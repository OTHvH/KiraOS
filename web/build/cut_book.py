"""cut_book.py IN.NKB OUT.NKB entries - keeps the first entries of the contents of a book, so
that the sample on the web page loads fast. The format is in docs/formats/BOOKS.txt."""
import struct, sys

d = open(sys.argv[1], 'rb').read()
keep = int(sys.argv[3])
cover, title, contents = struct.unpack('<III', d[16:28])
place = lambda k: struct.unpack_from('<I', d, (contents + 2 * k) * 512)[0]
end = place(keep)
out = bytearray(d[:(contents + 2 * keep) * 512])
sizes = []
for s in range(3):
    pages, table = struct.unpack_from('<II', d, 32 + 8 * s)
    rows = [struct.unpack_from('<II', d, table * 512 + 8 * i) for i in range(pages)]
    last = rows[-1][0]
    mine = [i for i in range(pages) if rows[i][1] < end]
    new_table = len(out) // 512
    out += bytes((len(mine) + 63) // 64 * 512)
    for n, i in enumerate(mine):
        struct.pack_into('<II', out, new_table * 512 + 8 * n, len(out) // 512, rows[i][1])
        stop = rows[i + 1][0] if i + 1 < pages else last + 1
        out += d[rows[i][0] * 512:stop * 512]
    sizes.append((len(mine), new_table))
struct.pack_into('<I', out, 12, end)
struct.pack_into('<I', out, 28, keep)
for s, x in enumerate(sizes):
    struct.pack_into('<II', out, 32 + 8 * s, *x)
open(sys.argv[2], 'wb').write(out)
print(sizes, len(out))
