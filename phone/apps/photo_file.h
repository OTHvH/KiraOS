/* Reads ordinary JPEG files and draws them, for photos.c; with ENHANCE also for
 * enhance.c. Of the progressive kind only the coarse first pass. */
struct photo { char name[8]; uint32_t cluster, size : 30, turn : 2; };

/* ---- Reading ---------------------------------------------------------------- */

static struct nk_file file;
static uint8_t s[512] __attribute__((aligned(4)));
static uint32_t at, over;               /* place in s; over = bytes asked for after the end */

static uint32_t byte(void)
{
	if (at == 512) {
		if (over || nk->read(&file, s) <= 0) {
			over++;
			return 0;
		}
		at = 0;
	}
	return s[at++];
}

static uint32_t two(void) { uint32_t a = byte() << 8; return a | byte(); }

static void pass(uint32_t n)
{
	uint32_t rest = 512 - at;

	if (n > rest) {
		n -= rest;
		nk->skip(&file, n >> 9);
		at = 512;
		n &= 511;
		if (!n)
			return;
		byte();
		n--;
	}
	at += n;
}

/* ---- JPEG --------------------------------------------------------------------- */

static uint16_t quant[4][64];
static struct { uint16_t fast[256]; int32_t most[18]; int16_t first[17]; uint8_t value[256]; } huff[4];
static struct { uint8_t id, h, v, q, dc, ac; int last; } part[3];
static uint32_t parts, wide, high, progressive, every, turned;
static uint32_t bits, have, marker;

static const uint8_t zigzag[64] = {
	0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28,
	35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63
};
static const int16_t t2[4] = { 1448, 1448, 1448, -1448 };
static const int16_t t4[16] = { 1448, 1892, 1448, 784, 1448, 784, -1448, -1892, 1448, -784, -1448, 1892, 1448, -1892, 1448, -784 };
static const int16_t t8[64] = { 1448, 2009, 1892, 1703, 1448, 1138, 784, 400, 1448, 1703, 784, -400, -1448, -2009, -1892, -1138, 1448, 1138, -784, -2009, -1448, 400, 1892, 1703, 1448, 400, -1892, -1138, 1448, 1703, -784, -2009, 1448, -400, -1892, 1138, 1448, -1703, -784, 2009, 1448, -1138, -784, 2009, -1448, -400, 1892, -1703, 1448, -1703, 784, 400, -1448, 2009, -1892, 1138, 1448, -2009, 1892, -1703, 1448, -1138, 784, -400 };

static void fill(void)
{
	while (have <= 24) {
		uint32_t b = 0;

		if (!marker) {
			b = byte();
			if (b == 0xFF) {
				uint32_t m = byte();

				while (m == 0xFF)
					m = byte();
				if (m) {
					marker = m;
					b = 0;
				}
			}
		}
		bits |= b << (24 - have);
		have += 8;
	}
}

static uint32_t take(uint32_t n)
{
	uint32_t v;

	if (!n)
		return 0;
	if (have < n)
		fill();
	v = bits >> (32 - n);
	bits <<= n;
	have -= n;
	return v;
}

static int signed_bits(uint32_t n)
{
	int v = take(n);

	return n && v < 1 << (n - 1) ? v - (1 << n) + 1 : v;
}

static uint32_t symbol(uint32_t t)
{
	uint32_t f, n, c;

	if (have < 16)
		fill();
	f = huff[t].fast[bits >> 24];
	if (f) {
		bits <<= f >> 8;
		have -= f >> 8;
		return f & 255;
	}
	for (n = 9; n <= 16; n++) {
		c = bits >> (32 - n);
		if ((int32_t)c < huff[t].most[n]) {
			bits <<= n;
			have -= n;
			return huff[t].value[(c + huff[t].first[n]) & 255];
		}
	}
	over = 1;                               /* not a JPEG code */
	return 0;
}

static void read_huffman(int left)
{
	while (left > 17) {
		uint32_t t = byte(), code = 0, k = 0, n, i, j;
		uint8_t many[17];

		t = (t >> 4 & 1) << 1 | (t & 1);
		left -= 17;
		for (n = 1; n <= 16; n++)
			left -= many[n] = byte();
		for (i = 0; i < 256; i++)
			huff[t].fast[i] = 0;
		for (n = 1; n <= 16; n++, code <<= 1) {
			huff[t].first[n] = (int16_t)(k - code);
			for (i = 0; i < many[n]; i++, code++, k++) {
				huff[t].value[k & 255] = byte();
				if (n <= 8)
					for (j = 0; j < 1u << (8 - n); j++)
						huff[t].fast[(code << (8 - n) | j) & 255] = n << 8 | huff[t].value[k & 255];
			}
			huff[t].most[n] = many[n] ? (int32_t)code : -1;
		}
	}
	pass(left > 0 ? left : 0);
}

/* Where the picture goes: u, v are dots from the corner of its full size there */
static struct {
	uint32_t x, y, w, h;            /* the place on the screen */
	uint32_t cut_x, cut_y;          /* what falls off at the left and the top */
	uint32_t ow, oh, step_x, step_y, turn;
} to;

static void place(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t turn, int whole)
{
	uint32_t dw, dh;

	to.turn = turn;
	to.ow = turn & 1 ? high : wide;
	to.oh = turn & 1 ? wide : high;
	dw = w;
	dh = (to.oh * w + to.ow / 2) / to.ow;
	if (whole ? dh > h : dh < h) {
		dh = h;
		dw = (to.ow * h + to.oh / 2) / to.oh;
	}
	if (whole && dw > to.ow * 2) {          /* small ones only twice as large */
		dw = to.ow * 2;
		dh = to.oh * 2;
	}
	dw += !dw;
	dh += !dh;
	to.step_x = (to.ow << 16) / dw;
	to.step_y = (to.oh << 16) / dh;
	to.w = dw < w ? dw : w;
	to.h = dh < h ? dh : h;
	to.x = x + (w - to.w) / 2;
	to.y = y + (h - to.h) / 2;
	to.cut_x = (dw - to.w) / 2;
	to.cut_y = (dh - to.h) / 2;
}

static uint32_t first_dot(uint32_t a, uint32_t step, uint32_t cut, uint32_t most)
{
	uint32_t u = ((a << 16) + step - 1) / step;

	u = u > cut ? u - cut : 0;
	return u < most ? u : most;
}

static uint32_t scale;                  /* 1, 2, 4 or 8 dots for the 8 of a block */
static int16_t block[64];
static uint8_t dots[3][16 * 16];        /* one group of blocks, for each part */

static uint32_t clip(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

static void unblock(uint8_t *d, uint32_t last)
{
	const int16_t *t = scale == 8 ? t8 : scale == 4 ? t4 : t2;
	uint32_t n = scale, x, y, u, lines = 0;
	int32_t half[8][8], sum;

	if (n == 1 || !last) {
		sum = clip(((block[0] + 4) >> 3) + 128);
		for (y = 0; y < n; y++)
			for (x = 0; x < n; x++)
				d[y * 16 + x] = sum;
		return;
	}
	for (u = 0; u < n; u++)                 /* rows that hold something */
		for (x = 0; x < n; x++)
			if (block[u * 8 + x]) {
				lines = u + 1;
				break;
			}
	for (y = 0; y < lines; y++)
		for (x = 0; x < n; x++) {
			for (sum = u = 0; u < n; u++)
				sum += block[y * 8 + u] * t[x * n + u];
			half[y][x] = sum >> 10;
		}
	for (y = 0; y < n; y++)
		for (x = 0; x < n; x++) {
			for (sum = u = 0; u < lines; u++)
				sum += half[u][x] * t[y * n + u];
			d[y * 16 + x] = clip(((sum + (1 << 13)) >> 14) + 128);
		}
}

static void read_block(uint32_t p, uint8_t *d, uint32_t low)
{
	const uint16_t *q = quant[part[p].q];
	uint32_t i, k, r, last = 0;
	int v;

	for (i = 0; i < 64; i++)
		block[i] = 0;
	part[p].last += signed_bits(symbol(part[p].dc) & 15);
	block[0] = (part[p].last << low) * q[0];
	for (k = 1; k < 64 && !progressive; k++) {
		r = symbol(2 | part[p].ac);
		if (r == 0xF0) {
			k += 15;
			continue;
		}
		if (!(r & 15))
			break;
		k += r >> 4;
		v = signed_bits(r & 15);
		if (k < 64) {
			block[zigzag[k]] = v * q[k];
			last = k;
		}
	}
	if (d)
		unblock(d, last);
}

#ifdef ENHANCE
static void draw_group(uint32_t x0, uint32_t y0, uint32_t gw, uint32_t gh, uint32_t sh, uint32_t sv);
#include "enhance.h"
#else
enum { DRAW, WATCH, mode = DRAW };
#endif

static const uint8_t pattern[16] = { 0, 4, 1, 5, 6, 2, 7, 3, 1, 5, 0, 4, 7, 3, 6, 2 };

static uint32_t more(uint32_t v, uint32_t d) { return v + d > 255 ? 255 : v + d; }

/* One group of blocks to the screen; x0, y0 is its corner in the picture */
static void draw_group(uint32_t x0, uint32_t y0, uint32_t gw, uint32_t gh, uint32_t sh, uint32_t sv)
{
	uint32_t x1 = x0 + gw < wide ? x0 + gw : wide, y1 = y0 + gh < high ? y0 + gh : high;
	uint32_t a0, a1, b0, b1, u, v, u1, v1, ox, oy, x, y, p, d;
	int c[3], r, g, b;

	if (to.turn == 0) { a0 = x0; a1 = x1; b0 = y0; b1 = y1; }
	else if (to.turn == 1) { a0 = high - y1; a1 = high - y0; b0 = x0; b1 = x1; }
	else if (to.turn == 2) { a0 = wide - x1; a1 = wide - x0; b0 = high - y1; b1 = high - y0; }
	else { a0 = y0; a1 = y1; b0 = wide - x1; b1 = wide - x0; }
	u = first_dot(a0, to.step_x, to.cut_x, to.w);
	u1 = first_dot(a1, to.step_x, to.cut_x, to.w);
	v = first_dot(b0, to.step_y, to.cut_y, to.h);
	v1 = first_dot(b1, to.step_y, to.cut_y, to.h);
	if (u >= u1 || v >= v1)
		return;
	nk->window(to.x + u, to.y + v, u1 - u, v1 - v);
	a0 = u;
	for (; v < v1; v++) {
		oy = ((v + to.cut_y) * to.step_y) >> 16;
		for (u = a0; u < u1; u++) {
			ox = ((u + to.cut_x) * to.step_x) >> 16;
			x = to.turn == 0 ? ox : to.turn == 1 ? oy : to.turn == 2 ? wide - 1 - ox : wide - 1 - oy;
			y = to.turn == 0 ? oy : to.turn == 1 ? high - 1 - ox : to.turn == 2 ? high - 1 - oy : ox;
			x -= x0;
			y -= y0;
			c[1] = c[2] = 0;
#ifdef ENHANCE
			if (mode == PREVIEW) {
				x = (x + x0) * scale >> 3;
				y = (y + y0) * scale >> 3;
				c[0] = row_of(k_->c, y, k_->h, 0)[x];
				c[1] = row_of(k_->u[1], y / 2, (k_->h + 1) / 2, 1)[x / 2] - 128;
				c[2] = row_of(k_->v[1], y / 2, (k_->h + 1) / 2, 1)[x / 2] - 128;
			}
#endif
			for (p = 0; p < parts && mode <= WATCH; p++)
				c[p] = dots[p][((y * part[p].v * scale >> sv) & 15) * 16 + ((x * part[p].h * scale >> sh) & 15)] - (p ? 128 : 0);
			r = c[0] + (c[2] * 359 >> 8);
			g = c[0] - ((c[1] * 88 + c[2] * 183) >> 8);
			b = c[0] + (c[1] * 454 >> 8);
			d = pattern[(v & 3) * 4 + (u & 3)];
			nk->pixel((more(clip(r), d) & 0xF8) << 8 | (more(clip(g), d / 2) & 0xFC) << 3 | more(clip(b), d) >> 3);
		}
	}
}

#ifdef ENHANCE
static void show_strip(uint32_t y0, uint32_t y1)
{
	y0 = y0 * 8 / scale;
	draw_group(0, y0, wide, (y1 == k_->h ? high : y1 * 8 / scale) - y0, 0, 0);
}

#endif

static uint32_t rested;
static int pressed;                     /* the key that stopped the drawing, or -1 */

/* From the start of a JPEG file, or of the small one inside it. shape: 0 = only its
 * size and where the small one is. Gives 1 = good, 0 = not one, 2 = a key stopped it */
static uint32_t small_one;              /* its place in the file, 0 = none */

#ifdef ENHANCE
static int begin(void), still_ours(void);
static void progress(uint32_t y);
#endif

static int jpeg(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t turn, int whole, int inside)
{
	uint32_t m, i, j, gw, gh, sh, sv, bx, by, p, left, low, place_now = 2, seen = 0;
	int n;

	every = marker = have = bits = parts = progressive = 0;
	for (;;) {
		do {
			if (over)
				return 0;
			m = byte();
			place_now++;
		} while (m != 0xFF);
		do {
			m = byte();
			place_now++;
		} while (m == 0xFF);
		if (!m || (m >= 0xD0 && m <= 0xD8) || m == 1)
			continue;
		if (m == 0xD9)
			return 0;
		n = two() - 2;
		place_now += 2 + n;
		if (n < 0)
			return 0;
		if (m == 0xE1 && !inside) {     /* photos: which side is up, and a small one of it */
			uint32_t a = 0, b = 0, c;

			for (i = 0; i < (uint32_t)n && !over; i++) {
				c = byte();
				a = a << 8 | b >> 24;
				b = b << 8 | c;
				if (i < 400 && !turned) {
					if (a == 0x01120003 && b >> 16 == 0) {
						c = two();      /* count, low half */
						c = two();
						i += 4;
						turned = c;
						b = 0;
					} else if (a == 0x12010300 && b == 0x01000000) {
						turned = byte();
						i++;
						b = 0;
					}
				}
				if (i > 60 && !small_one && (b & 0xFFFFFF) == 0xFFD8FF)
					small_one = place_now - n + i - 2;
			}
			if (small_one && whole < 0)
				return 3;
		} else if (m == 0xDB) {
			while (n > 64) {
				j = byte();
				n--;
				for (i = 0; i < 64; i++, n -= 1 + !!(j >> 4))
					quant[j & 3][i] = j >> 4 ? two() : byte();
			}
		} else if (m == 0xC4) {
			read_huffman(n);
		} else if (m == 0xDD) {
			every = two();
		} else if (m == 0xC0 || m == 0xC1 || m == 0xC2) {
			progressive = m == 0xC2;
			if (byte() != 8)
				return 0;
			high = two();
			wide = two();
			parts = byte();
			if ((parts != 1 && parts != 3) || !wide || !high || wide > 16000 || high > 16000)
				return 0;
			for (i = 0; i < parts; i++) {
				part[i].id = byte();
				j = byte();
				part[i].h = j >> 4;
				part[i].v = j & 15;
				part[i].q = byte() & 3;
			}
			seen = 1;
		} else if (m == 0xDA) {
			break;
		} else if (m >= 0xC3 && m <= 0xCF && m != 0xC8 && m != 0xCC) {
			return 0;
		} else {
			pass(n);
		}
	}
	if (!seen)
		return 0;
	j = byte();
	for (i = 0; i < j; i++) {
		m = byte();
		low = byte();
		for (p = 0; p < parts; p++)
			if (part[p].id == m) {
				part[p].dc = low >> 4 & 1;
				part[p].ac = low & 1;
			}
	}
	two();
	low = byte() & 15;
	if (!progressive)
		low = 0;
	if (j == 1)
		parts = 1;
	else if (j != parts)
		return 0;
	if (parts == 1)
		part[0].h = part[0].v = 1;
	gw = part[0].h;
	gh = part[0].v;
	for (i = 1; i < parts; i++)
		if (!part[i].h || !part[i].v || part[i].h > gw || part[i].v > gh)
			return 0;
	if ((gw != 1 && gw != 2) || (gh != 1 && gh != 2))
		return 0;
	sh = gw + 2;                            /* 8 or 16 dots: 3 or 4 */
	sv = gh + 2;
	gw *= 8;
	gh *= 8;
	place(x, y, w, h, turn, whole > 0);
	/* as few dots as are still enough for the screen */
	for (scale = 1; scale < 8 && !progressive && to.step_x * scale < 8 << 16; scale *= 2)
		;
#ifdef ENHANCE
	if (mode != DRAW && !begin())
		return 0;
#endif
	left = every;
	for (p = 0; p < 3; p++)
		part[p].last = 0;
	for (by = 0; by < high; by += gh) {
		if (nk->ms() - rested > 60) {   /* the phone gets its turn, and the screen what is done */
			nk->wait(1);
			rested = nk->ms();
			pressed = nk->key();
#ifdef ENHANCE
			if (mode != DRAW && !still_ours())
				return 0;
			if (mode == KEEP || mode == NOISE) {
				progress(by);
				if (!leaving(pressed))
					pressed = -1;
			}
#endif
			if (pressed >= 0)
				return 2;
		}
#ifdef ENHANCE
		if (mode == NOISE && by > high / 2)
			return 1;
#endif
		for (bx = 0; bx < wide; bx += gw) {
			if (every && !left) {
				if (!marker)
					fill();
				for (i = 0; !marker && i < 64; i++) {
					have = bits = 0;
					fill();
				}
				marker = have = bits = 0;
				for (p = 0; p < 3; p++)
					part[p].last = 0;
				left = every;
			}
			left--;
			for (p = 0; p < parts; p++)
				for (j = 0; j < part[p].v; j++)
					for (i = 0; i < part[p].h; i++)
						read_block(p, dots[p] + (j * 16 + i) * scale, low);
#ifdef ENHANCE
			if (mode != DRAW)
				take_group(bx * scale >> 3, by * scale >> 3, gw * scale >> 3, gh * scale >> 3, sh, sv);
			else
#endif
				draw_group(bx, by, gw, gh, sh, sv);
			if (over && mode != DRAW)
				return 0;       /* damaged: nothing to make better */
			if (over)
				return by > 0;
		}
#ifdef ENHANCE
		if (mode != DRAW)
			rows_done((by + gh) * scale >> 3, gh * scale >> 3);
#endif
	}
	return 1;
}

static int open_file(const struct photo *p, uint32_t from)
{
	uint32_t i;

	for (i = 0; i < 8; i++)
		file.name[i] = p->name[i];
	file.name[8] = 0;
	file.cluster = p->cluster;
	file.size = file.left = p->size;
	file.sector = 0;
	at = 512;
	over = 0;
	pass(from);
	return byte() == 0xFF && byte() == 0xD8;
}

static uint32_t upright(uint32_t t) { return t == 6 ? 1 : t == 3 ? 2 : t == 8 ? 3 : 0; }
