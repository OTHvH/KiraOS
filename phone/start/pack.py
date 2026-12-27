# pack.py IN OUT: makes SYSTEM.BIN smaller, because only 15 KB fit into the memory it starts from.
# First the length (4 bytes), then bits, each taking as little room as it was likely (rANS, with
# likelihoods that learn). For each step a bit: 0 = one byte, its bits from the top down (chosen by
# whether its place is odd and by the two highest bits of the byte before); 1 = a copy: a bit 1 = as far back as the last one, else the distance as
# a number, then its length - 1 (or - 2 for a new distance) as a number. A number >= 1 is written as
# pairs "one more bit follows", bit, then an end sign; see number() in start.c for the way back.
import sys, struct, math
d = open(sys.argv[1], 'rb').read()
n = len(d)
FLAG, REP, DIST, LEN, LIT, ALL = 0, 4, 8, 72, 136, 136 + 8 * 256

def kind(at, before):                   # which likelihoods for this byte
    return LIT + ((at & 1) * 4 + (before >> 6)) * 256

def number(v, base):                    # the bits after the first one, lowest first
    k = 0
    while v > 1:
        yield base + 2 * k, 1
        yield base + 2 * k + 1, v & 1
        v >>= 1
        k += 1
    yield base + 2 * k, 0

def literal(at):
    c, node = d[at], 1
    for b in range(7, -1, -1):
        bit = c >> b & 1
        yield kind(at, d[at - 1] if at else 0) + node, bit
        node = node * 2 + bit

def steps(way):                         # way: list of (length, distance), distance 0 = a byte
    at, last, before = 0, 0, 0
    for m, o in way:
        f = FLAG + before * 2 + (at & 1)
        if not o:
            yield f, 0
            yield from literal(at)
            before = 0
        else:
            yield f, 1
            yield REP + (at & 1), int(o == last)
            if o == last:
                yield from number(m, LEN)
            else:
                yield from number(o, DIST)
                yield from number(m - 1, LEN + 32)
            last, before = o, 1
        at += m

def learn(p, bit):                      # p = likelihood of a 1, of 4096
    return p + (4096 - p >> 4) if bit else p - (p >> 4)

near = [{} for _ in range(n)]           # for each place: length -> nearest distance
seen = {}
for i in range(n - 1):
    k = d[i:i + 2]
    top = 1
    for j in reversed(seen.get(k, [])):
        m = 2
        while m < 255 and i + m < n and d[j + m] == d[i + m]:
            m += 1
        for q in range(top + 1, m + 1):
            near[i][q] = i - j
        top = max(top, m)
    seen.setdefault(k, []).append(i)

def bits_of(way):
    p = [2048] * ALL
    out = []
    use = [[1, 1] for _ in range(ALL)]
    for c, b in steps(way):
        out.append((b, p[c]))
        p[c] = learn(p[c], b)
        use[c][b] += 1
    price = [[-math.log2(u[b] / sum(u)) for b in (0, 1)] for u in use]
    return out, price, sum(-math.log2((q if b else 4096 - q) / 4096) for b, q in out)

price = [[1, 1]] * ALL
best = None
for turn in range(12):
    cost = lambda g: sum(price[c][b] for c, b in g)
    num = {}
    def nc(v, base):
        if (v, base) not in num:
            num[v, base] = cost(number(v, base))
        return num[v, base]
    # forward: for each place the cheapest way there, for "after a byte" and "after a copy"
    INF = 1e9
    at = [[(INF, None)] * 2 for _ in range(n + 1)]
    at[0][0] = (0, None, 0, 0, 0)       # cost, state before, length, distance, last distance
    for i in range(n):
        lit = cost(literal(i))
        for s in (0, 1):
            h = at[i][s]
            if h[0] >= INF:
                continue
            last, f = h[4], FLAG + 2 * s + (i & 1)
            c = h[0] + price[f][0] + lit
            if c < at[i + 1][0][0]:
                at[i + 1][0] = (c, s, 1, 0, last)
            base = h[0] + price[f][1]
            r = base + price[REP + (i & 1)][1]
            m = 0
            while last and m < 255 and i + m < n and d[i + m] == d[i + m - last]:
                m += 1
                c = r + nc(m, LEN)
                if c < at[i + m][1][0]:
                    at[i + m][1] = (c, s, m, last, last)
            r = base + price[REP + (i & 1)][0]
            for m, o in near[i].items():
                if o != last:
                    c = r + nc(o, DIST) + nc(m - 1, LEN + 32)
                    if c < at[i + m][1][0]:
                        at[i + m][1] = (c, s, m, o, o)
    i, s, way = n, min((0, 1), key=lambda s: at[n][s][0]), []
    while i:
        h = at[i][s]
        way.append((h[2], h[3]))
        i, s = i - h[2], h[1]
    way.reverse()
    out, price, size = bits_of(way)
    if not best or size < best[0]:
        best = size, out
x, code = 1 << 16, bytearray()
for b, p in reversed(best[1]):
    low, wide = (0, p) if b else (p, 4096 - p)
    while x >= wide << 12:              # keeps x below 1 << 24 after this step
        code.append(x & 255)
        x >>= 8
    x = (x // wide << 12) + x % wide + low
code += bytes([x & 255, x >> 8 & 255, x >> 16])
out = struct.pack('<I', n) + bytes(reversed(code))

# and back again
prob, src, x, t = [2048] * ALL, 4, 0, bytearray()
def bit(c):
    global x, src
    while x < 1 << 16:
        x = x << 8 | out[src]
        src += 1
    p, r = prob[c], x & 4095
    b = r < p
    x = p * (x >> 12) + r if b else (4096 - p) * (x >> 12) + r - p
    prob[c] = learn(p, b)
    return int(b)
def back(c):
    v = 0; k = 1
    while bit(c):
        v += bit(c + 1) * k
        k *= 2
        c += 2
    return v + k
last = before = 0
while len(t) < n:
    odd = len(t) & 1
    if bit(FLAG + before * 2 + odd):
        if bit(REP + odd):
            m = back(LEN)
        else:
            last = back(DIST)
            m = back(LEN + 32) + 1
        for _ in range(m):
            t.append(t[-last])
        before = 1
    else:
        c = 1
        k = kind(odd, t[-1] if t else 0)
        while c < 256:
            c = c * 2 + bit(k + c)
        t.append(c & 255)
        before = 0
assert t == d
open(sys.argv[2], 'wb').write(out + b'\0' * (-len(out) % 4))
print('system', n, 'packed', len(out))
