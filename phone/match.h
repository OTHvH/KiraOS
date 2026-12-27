/*
 * Turns speech into short word patterns and compares them. Whole numbers only.
 * Every 20 ms becomes K numbers: the shape of the sound (LPC cepstrum) and how
 * loud it is. A word is at most FRAMES such rows.
 */
#ifndef MATCH_H
#define MATCH_H
#include <stdint.h>

enum { HOP = 160, WINDOW = 240, ORDER = 10, CEPS = 12, K = CEPS + 1, FRAMES = 36, LONGEST = 50 };

struct word {                           /* one record in the save file */
	uint8_t used, n;
	char text[14];
	int8_t row[FRAMES][K];
};


/* moves the cepstrum to the ear's own scale, in 1/64 */
static const int8_t warp[CEPS][CEPS] = {
	{ 58, 36, 17, 7, 3, 1, 0, 0, 0, 0, 0, 0 },
	{ -18, 41, 43, 28, 15, 7, 3, 1, 1, 0, 0, 0 },
	{ 6, -29, 19, 41, 36, 24, 13, 7, 3, 1, 1, 0 },
	{ -2, 14, -30, -3, 28, 37, 31, 21, 12, 7, 3, 2 },
	{ 1, -6, 22, -23, -19, 11, 31, 34, 28, 19, 11, 6 },
	{ 0, 2, -12, 25, -9, -25, -7, 18, 31, 32, 25, 17 },
	{ 0, -1, 6, -18, 22, 6, -21, -19, 3, 23, 31, 29 },
	{ 0, 0, -3, 10, -21, 14, 17, -10, -23, -11, 9, 25 },
	{ 0, 0, 1, -5, 15, -21, 2, 21, 3, -19, -20, -4 },
	{ 0, 0, 0, 3, -9, 19, -16, -9, 17, 14, -8, -21 },
	{ 0, 0, 0, -1, 5, -14, 20, -7, -16, 7, 19, 4 },
	{ 0, 0, 0, 1, -3, 9, -17, 16, 3, -18, -4, 16 },
};

/* a / b. The chip has no division, and the compiler's own routine is much bigger. */
static __attribute__((noinline)) uint32_t divide(uint32_t a, uint32_t b)
{
	uint32_t rest = 0, i;

	for (i = 0; i < 32; i++) {
		rest = rest << 1 | a >> 31;
		a <<= 1;
		if (rest >= b) {
			rest -= b;
			a++;
		}
	}
	return a;
}

static int32_t limit(int32_t v, int32_t top)
{
	return v > top ? top : v < -top ? -top : v;
}

static int32_t share(int32_t v, uint32_t n)
{
	return v < 0 ? -(int32_t)divide(-v, n) : (int32_t)divide(v, n);
}

/* log2 in steps of 1/8 */
static uint32_t log8(uint32_t v)
{
	uint32_t n = 0;

	if (!v)
		return 0;
	while (v >> (n + 1))
		n++;
	return n * 8 + ((n >= 3 ? v >> (n - 3) : v << (3 - n)) & 7);
}

/* The window x holds WINDOW samples. Gives the loudness; the shape goes to c. */
static uint32_t analyse(const int16_t *x, int8_t *c)
{
	int32_t r[ORDER + 1], a[ORDER + 1], b[ORDER + 1], cep[CEPS + 1], top = 1, e;
	int32_t before;
	uint32_t i, j, shift = 0, loud;

	for (i = 1; i < WINDOW; i++) {
		int32_t v = x[i] - ((x[i - 1] * 15) >> 4);

		if (v < 0)
			v = -v;
		if (v > top)
			top = v;
	}
	while (top >> shift > 1023)
		shift++;
	for (j = 0; j <= ORDER; j++)
		r[j] = 0;
	{
		int32_t last[ORDER + 1];

		for (j = 0; j <= ORDER; j++)
			last[j] = 0;
		before = x[0];
		for (i = 1; i < WINDOW; i++) {
			int32_t v = (x[i] - ((before * 15) >> 4)) >> shift;
			uint32_t w = i < WINDOW / 2 ? i : WINDOW - i;   /* soft edges */

			before = x[i];
			if (w < 64)
				v = v * (int32_t)w >> 6;
			for (j = ORDER; j; j--)
				last[j] = last[j - 1];
			last[0] = v;
			for (j = 0; j <= ORDER; j++)
				r[j] += v * last[j];
		}
	}
	loud = log8(r[0] + 1) + 16 * shift;
	r[0] += (r[0] >> 8) + 64;
	shift = 0;
	while (r[0] << shift < 1 << 29)
		shift++;
	for (j = 0; j <= ORDER; j++) {
		r[j] <<= shift;
		a[j] = 0;
	}
	/* Levinson-Durbin, a in 1/2^24 */
	e = r[0];
	for (i = 1; i <= ORDER; i++) {
		int64_t s = (int64_t)r[i] << 24;
		int32_t k = 0;
		uint32_t u, bit;

		for (j = 1; j < i; j++)
			s -= (int64_t)a[j] * r[i - j];
		/* k = s / e in 1/2^24, bit by bit: the chip has no division */
		u = (uint32_t)((s < 0 ? -s : s) >> 24);
		if (u >= (uint32_t)e)
			u = e - 1;
		for (bit = 0; bit < 24; bit++) {
			u <<= 1;
			k <<= 1;
			if (u >= (uint32_t)e) {
				u -= e;
				k |= 1;
			}
		}
		if (s < 0)
			k = -k;
		for (j = 1; j < i; j++)
			b[j] = a[j] - (int32_t)(((int64_t)k * a[i - j]) >> 24);
		for (j = 1; j < i; j++)
			a[j] = b[j];
		a[i] = k;
		e -= (int32_t)(((((int64_t)k * k) >> 24) * e) >> 24);
		if (e < 1 << 8)
			e = 1 << 8;
	}
	for (i = 1; i <= CEPS; i++) {
		int64_t s = 0;

		for (j = i > ORDER ? i - ORDER : 1; j < i; j++)
			s += (int64_t)(int32_t)(j * (cep[j] >> 4)) * a[i - j];
		cep[i] = share((int32_t)(s >> 20), i) + (i <= ORDER ? a[i] : 0);
	}
	for (i = 1; i <= CEPS; i++) {
		int32_t v = 0;

		for (j = 1; j <= CEPS; j++)
			v += warp[i - 1][j - 1] * (cep[j] >> 10);
		/* the higher ones are smaller but matter as much */
		v = (v >> 6) * (int32_t)(i < 7 ? i + 1 : 14 - i) >> 9;
		c[i - 1] = limit(v, 127);
	}
	return loud;
}

/* Makes a finished pattern of n rows: evens out the voice and the loudness, and
 * shortens it to FRAMES rows. raw[][CEPS] holds the loudness as it came. */
static void finish(int8_t raw[][K], uint32_t n, struct word *w)
{
	uint32_t i, k, m = n > FRAMES ? FRAMES : n;
	int32_t top = 0;

	for (i = 0; i < n; i++)
		if ((uint8_t)raw[i][CEPS] > top)
			top = (uint8_t)raw[i][CEPS];
	for (k = 0; k < K; k++) {
		int32_t sum = 0;

		for (i = 0; i < n; i++)
			sum += raw[i][k];
		sum = share(sum, n);
		for (i = 0; i < m; i++) {
			const int8_t *r = raw[divide(i * n, m)];
			int32_t v = k < CEPS ? r[k] - sum : ((uint8_t)r[k] - top) / 2;

			w->row[i][k] = limit(v, 127);
		}
	}
	w->n = m;
}

/* How different two words are; smaller is closer. */
static uint32_t compare(const struct word *a, const struct word *b)
{
	enum { FAR = 0xFFFF, BIG = 0x3FFFFFFF };
	uint32_t line[FRAMES + 1], i, j, k, n = a->n, m = b->n, band = (n > m ? n : m) / 4 + 3;

	if (!n || !m || n > FRAMES || m > FRAMES || n > 2 * m + 2 || m > 2 * n + 2)
		return FAR;
	for (j = 0; j <= m; j++)
		line[j] = BIG;
	line[0] = 0;
	for (i = 0; i < n; i++) {
		uint32_t corner = line[0], left = BIG, mid = divide(i * m, n);
		const int8_t *p = a->row[i], *p0 = a->row[i > 1 ? i - 2 : 0], *p1 = a->row[i + 2 < n ? i + 2 : n - 1];

		line[0] = BIG;
		for (j = 0; j < m; j++) {
			uint32_t up = line[j + 1], best = BIG;

			if (j + band >= mid && j <= mid + band) {
				const int8_t *q = b->row[j], *q0 = b->row[j > 1 ? j - 2 : 0], *q1 = b->row[j + 2 < m ? j + 2 : m - 1];
				int32_t d = 0, v;

				for (k = 0; k < K; k++) {
					v = p[k] - q[k];
					d += (v < 0 ? -v : v) * 4;
					v = (p1[k] - p0[k]) - (q1[k] - q0[k]);
					d += (v < 0 ? -v : v) * 3;
				}
				best = corner + 2 * d;
				if (up + d < best)
					best = up + d;
				if (left + d < best)
					best = left + d;
			}
			corner = up;
			line[j + 1] = left = best;
		}
	}
	k = divide(line[m], n + m);
	return k > FAR ? FAR : k;
}
#endif
