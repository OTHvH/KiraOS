/*
 * FILM.BIN: photos and films for WEB. Works like JPEG (blocks of 8 by 8, colours at half size, the
 * usual tables), without a file around it. Loaded from the card into memory that the phone lends,
 * and runs from any place there. The PC does the same sums (Film.cs), so it knows every dot that
 * the phone has. No variables of its own: 'work' has WORK bytes.
 *
 * in: which row of tiles (16 by 16 dots, 15 in a row), 4 bytes with a bit for each tile of this row and
 * the next one (the lowest bit first), then for each of these tiles six blocks: four of brightness, blue, red.
 */
#include <stdint.h>

enum { WIDE = 240, ACROSS = 15, MAP = 5, TILES = 30 };

static const uint8_t zigzag[64] = {
	0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28,
	35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63 };
/* The tables from the JPEG standard: how fine each number is, for brightness and colour, in zigzag order */
static const uint8_t fine[2][64] = { {
	16, 11, 12, 14, 12, 10, 16, 14, 13, 14, 18, 17, 16, 19, 24, 40, 26, 24, 22, 22, 24, 49, 35, 37, 29, 40, 58, 51, 61, 60, 57, 51,
	56, 55, 64, 72, 92, 78, 64, 68, 87, 69, 55, 56, 80, 109, 81, 87, 95, 98, 103, 104, 103, 62, 77, 113, 121, 112, 100, 120, 92, 101, 103, 99 }, {
	17, 18, 18, 24, 21, 24, 47, 26, 26, 47, 99, 66, 56, 66, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
	99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99 } };
/* How many codes have 1, 2, .. 16 bits, then what they stand for */
static const uint8_t dc[2][28] = {
	{ 0, 1, 5, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 },
	{ 0, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } };
static const uint8_t ac[2][178] = { {
#include "ac0.h"
}, {
#include "ac1.h"
} };

struct bits { const uint8_t *at, *end; uint32_t have; int32_t n, short_of; };
struct work { uint16_t step[2][64]; int32_t block[64]; uint8_t dots[6][64]; uint8_t clip[768]; };

static uint32_t peek(struct bits *b)            /* the next 16 bits */
{
	while (b->n < 16) {
		b->have <<= 8;
		if (b->at < b->end)
			b->have |= *b->at++;
		else
			b->short_of += 8;
		b->n += 8;
	}
	return b->have >> b->n - 16 & 0xFFFF;
}

static int32_t code(struct bits *b, const uint8_t *t)
{
	uint32_t v = peek(b), first = 0, i, k = 16;

	for (i = 1; i <= 16; i++) {
		uint32_t c = v >> 16 - i;

		first <<= 1;
		if (c < first + t[i - 1]) {
			b->n -= i;
			return t[k + c - first];
		}
		first += t[i - 1];
		k += t[i - 1];
	}
	return -1;
}

static int32_t number(struct bits *b, uint32_t n)
{
	int32_t v;

	if (!n)
		return 0;
	v = peek(b) >> 16 - n;
	b->n -= n;
	return v >> n - 1 ? v : v - (1 << n) + 1;
}

static uint32_t clamp(const struct work *w, int32_t v) { return v < 0 ? 0 : v > 767 ? 255 : w->clip[v]; }

#define F(x) ((int32_t)((x) * 2048 + .5))
/* One line of eight, after Loeffler, Ligtenberg and Moschytz. Numbers stay below 2 to the 31. */
static void line(int32_t *p, uint32_t s, int32_t round, uint32_t shift)
{
	int32_t a, b, c, d, e, f, g, h, t0, t1, t2, t3, z;

	z = (p[2 * s] + p[6 * s]) * F(.541196100);
	c = z - p[6 * s] * F(1.847759065);
	d = z + p[2 * s] * F(.765366865);
	a = (p[0] + p[4 * s]) << 11;
	b = (p[0] - p[4 * s]) << 11;
	t0 = a + d + round;
	t3 = a - d + round;
	t1 = b + c + round;
	t2 = b - c + round;
	a = p[7 * s];
	b = p[5 * s];
	c = p[3 * s];
	d = p[s];
	e = a + d;
	f = b + c;
	g = a + c;
	h = b + d;
	z = (g + h) * F(1.175875602);
	a = a * F(.298631336);
	b = b * F(2.053119869);
	c = c * F(3.072711026);
	d = d * F(1.501321110);
	e = -e * F(.899976223);
	f = -f * F(2.562915447);
	g = z - g * F(1.961570560);
	h = z - h * F(.390180644);
	a += e + g;
	b += f + h;
	c += f + g;
	d += e + h;
	p[0] = t0 + d >> shift;
	p[7 * s] = t0 - d >> shift;
	p[s] = t1 + c >> shift;
	p[6 * s] = t1 - c >> shift;
	p[2 * s] = t2 + b >> shift;
	p[5 * s] = t2 - b >> shift;
	p[3 * s] = t3 + a >> shift;
	p[4 * s] = t3 - a >> shift;
}

/* 1 = fine. q: 1 to 100, as with JPEG. */
__attribute__((section(".first"))) int film(const uint8_t *in, uint32_t n, uint32_t q, uint16_t *back, uint32_t rows, struct work *w)
{
	uint32_t i, j, k, tile, scale = q < 50 ? 5000 / (q ? q : 1) : 200 - 2 * (q > 100 ? 100 : q);
	int32_t last[3] = { 0, 0, 0 };
	struct bits b;

	if (n < MAP)
		return 0;
	b.at = in + MAP;
	b.end = in + n;
	b.have = 0;
	b.n = b.short_of = 0;
	for (i = 0; i < 2; i++)
		for (j = 0; j < 64; j++) {
			k = (fine[i][j] * scale + 50) / 100;
			w->step[i][j] = k < 1 ? 1 : k > 255 ? 255 : k;
		}
	for (i = 0; i < 768; i++)
		w->clip[i] = i < 256 ? 0 : i > 511 ? 255 : i - 256;
	for (tile = 0; tile < TILES && in[0] + tile / ACROSS < rows / 16; tile++) {
		uint16_t *to = back + (in[0] + tile / ACROSS) * 16 * WIDE + tile % ACROSS * 16;

		if (!(in[1 + tile / 8] >> tile % 8 & 1))
			continue;
		for (i = 0; i < 6; i++) {
			uint32_t which = i > 3, one = i < 4 ? 0 : i - 3, any = 0;
			int32_t *p = w->block, c;
			uint8_t *o = w->dots[i];

			for (j = 0; j < 64; j++)
				p[j] = 0;
			c = code(&b, dc[which]);
			if (c < 0 || c > 11 || b.short_of > 32)
				return 0;
			last[one] += number(&b, c);
			p[0] = last[one] * w->step[which][0];
			for (k = 1; k < 64; k++) {
				c = code(&b, ac[which]);
				if (c < 0)
					return 0;
				if (!(c & 15)) {
					if (c != 0xF0)
						break;
					k += 15;
					continue;
				}
				k += c >> 4;
				if (k > 63)
					return 0;
				p[zigzag[k]] = number(&b, c & 15) * w->step[which][k];
				any = 1;
			}
			if (!any) {
				uint32_t v = clamp(w, (p[0] + 4 >> 3) + 384);

				for (j = 0; j < 64; j++)
					o[j] = v;
				continue;
			}
			for (j = 0; j < 8; j++)
				line(p + j, 8, 1 << 8, 9);              /* leaves 2 bits more */
			for (j = 0; j < 8; j++)
				line(p + 8 * j, 1, 1 << 15, 16);
			for (j = 0; j < 64; j++)
				o[j] = clamp(w, p[j] + 384);
		}
		for (j = 0; j < 16; j++, to += WIDE)
			for (i = 0; i < 16; i += 2) {           /* two dots share their colour */
				const uint8_t *o = w->dots[(j >> 3) * 2 + (i >> 3)] + (j & 7) * 8 + (i & 7);
				int32_t at = (j >> 1) * 8 + (i >> 1), u = w->dots[4][at] - 128, v = w->dots[5][at] - 128;
				const uint8_t *cr = w->clip + 256 + (v * 359 + 128 >> 8), *cg = w->clip + 256 - (u * 88 + v * 183 + 128 >> 8);
				const uint8_t *cb = w->clip + 256 + (u * 454 + 128 >> 8);

				for (k = 0; k < 2; k++) {
					uint32_t y = o[k];

					to[i + k] = cr[y] * 249 + 1014 >> 11 << 11 | cg[y] * 253 + 505 >> 10 << 5 | cb[y] * 249 + 1014 >> 11;
				}
			}
	}
	return 1;
}
