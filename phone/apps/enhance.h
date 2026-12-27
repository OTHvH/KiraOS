/* Makes a photo of a simple camera better: less noise and colour spots, more light in
 * dark parts, more contrast and colour, sharper edges. Part of photos.c, which reads
 * the JPEG file and calls take_group() for each group of blocks and rows_done()
 * after each row of them. The work is done in strips, in memory of the phone's pool.
 *
 * look_at() needs one pass over the photo at a small size (WATCH); then PREVIEW shows it, or
 * NOISE and KEEP write a new file: the same steps at its full size. */

enum { DRAW, WATCH, NOISE, PREVIEW, KEEP };
enum { STRIP = 32, EDGE = 16, WINDOW = STRIP + 2 * EDGE, PAD = 8, GRID = 16, OUT = 0x4000, FULL = OUT - 0x600 };

struct work {
	uint32_t w, h, line;            /* the size of the result; bytes from row to row, for colours half of it */
	uint32_t strip;                 /* the next one starts here */
	uint8_t *a, *b, *c;             /* light: as it was, and two for the steps */
	uint8_t *u[2], *v[2];           /* colours, half the size */
	uint32_t dark[256], many;       /* how many dots of each light */
	uint32_t rough[2][256];         /* differences to the neighbours, 1 and 2 dots away */
	uint32_t sum[GRID][GRID], in[GRID][GRID];
	int32_t u_sum, v_sum;
	uint32_t grey, colour;
	int8_t near[3][512];            /* what a neighbour adds, for each step */
	int8_t near_colour[512];
	uint8_t tone[256], hue[2][256];
	uint16_t lift[256];
	uint8_t place[GRID + 2][GRID + 2];
	int32_t sharp, ink;
	uint8_t grey_of[256];           /* the few greys of a manga */
	/* the new file */
	uint32_t bits, have, fill, size, bad;
	int last[3];
	uint16_t code[4][256];
	uint8_t long_[4][256], quant[2][64];
	uint16_t part[2][64];
	uint8_t out[OUT];
};
static struct work *k_;
static uint32_t mode;                   /* DRAW and so on */

/* What it is made to: a clear photo, a drawing in colours, or one in greys as in a manga */
enum { CLEAR, DRAWN, MANGA, STYLES };
static uint32_t style;
static int far_;                        /* so many dots count as one on the phone's screen */

static int less(int a, int b) { return a < b ? a : b; }
static int most(int a, int b) { return a > b ? a : b; }

/* ---- Looking at it ------------------------------------------------------------- */

static void clean(void *p, uint32_t n)
{
	uint32_t *q = p;

	for (n /= 4; n; n--)
		*q++ = 0;
}

static void watch(const uint8_t *d, uint32_t x0, uint32_t y0, uint32_t w, uint32_t h)
{
	uint32_t x, y;

	for (y = 0; y < h; y++, d += 16)
		for (x = 0; x < w; x++) {
			if (mode == WATCH) {
				k_->dark[d[x]]++;
				k_->sum[(y0 + y) * GRID / k_->h][(x0 + x) * GRID / k_->w] += d[x];
				k_->in[(y0 + y) * GRID / k_->h][(x0 + x) * GRID / k_->w]++;
			}
			if (x >= 1 && x + 1 < w && d[x] > 8 && d[x] < 247) {
				int v = d[x - 1] - 2 * d[x] + d[x + 1];

				k_->rough[0][(v < 0 ? -v : v) & 255]++;
				if (x >= 2 && x + 2 < w) {
					v = d[x - 2] - 2 * d[x] + d[x + 2];
					k_->rough[1][(v < 0 ? -v : v) & 255]++;
				}
			}
		}
}

/* Where part/64 of all is below, in 1/16 */
static uint32_t below(const uint32_t *n, uint32_t part)
{
	uint32_t all = 0, i, want, sum = 0;

	for (i = 0; i < 256; i++)
		all += n[i];
	want = all / 64 * part + 1;
	for (i = 0; i < 255 && sum + n[i] < want; i++)
		sum += n[i];
	while (n[i] > 0xFFFFFF)                 /* never so many in one */
		return i * 16;
	return i * 16 + (n[i] ? (want - sum) * 16 / n[i] : 0);
}

/* A neighbour counts in full up to a difference of t (in 1/16), and not at all from 2 t on */
static void near_table(int8_t *to, int t)
{
	int i, d, v;

	for (i = -256; i < 256; i++) {
		d = i < 0 ? -i * 16 : i * 16;
		v = d <= t ? d : d < 2 * t ? 2 * t - d : 0;
		v = (v + 8) / 16;
		to[i + 256] = less(i < 0 ? -v : v, 127);
	}
}

static void noise_tables(void)
{
	int one = below(k_->rough[0], 19), two = below(k_->rough[1], 19);

	/* textures are no noise: not more than this */
	one = less(one, 9 * 16);
	two = less(two, 9 * 16);
	near_table(k_->near[0], less(one * 5 / 2, 24 * 16));
	near_table(k_->near[1], less(two * 7 / 4, 20 * 16));
	near_table(k_->near[2], less(two * 5 / 4, 14 * 16));
	near_table(k_->near_colour, 8 * 16 + less(two * 2, 10 * 16));
	k_->ink = 256 - less(most(one, two), 128);
	k_->sharp = 280 - less(most(one, two), 160);        /* noise that stayed must not come back */
}

static void tone_tables(void)
{
	uint32_t i, j, x, y, all = k_->many, low = 0, high_ = 255, sum;
	int v, mean, room, gain, u, w;

	for (sum = 0; low < 48 && (sum += k_->dark[low]) < all / 200; low++)
		;
	for (sum = 0; high_ > 160 && (sum += k_->dark[high_]) < all / 200; high_--)
		;
	low = low * 7 / 8;
	room = high_ - low;
	for (sum = i = 0, mean = 0; i < 256; i++) {     /* where the middle is after that */
		v = i <= low ? 0 : less((int)(i - low) * 255 / room, 255);
		sum += k_->dark[i] / 16;
		mean += v * (int)(k_->dark[i] / 16) / 64;
	}
	mean = mean / (int)(sum / 64 + 1);
	gain = less(most(118 - mean, -14), 44);         /* lighter or a little darker in the middle */
	for (i = 0; i < 256; i++) {
		v = i <= low ? 0 : less((int)(i - low) * 255 / room, 255);
		v += gain * v * (255 - v) / (128 * 128);        /* a bow, highest in the middle */
		u = v - 128;                                    /* and a soft S */
		v += u * (128 - (u < 0 ? -u : u)) / 640;
		k_->tone[i] = less(most(v, 0), 255);
		v = i < 88 ? 88 - i : 0;
		k_->lift[i] = 256 + v * v / 56;
	}
	for (i = 0; i < 256; i++)
		k_->grey_of[i] = i < 40 ? 12 : i < 64 ? 12 + (i - 40) * 3 : i < 112 ? 84 : i < 128 ? 84 + (i - 112) * 5 : i < 176 ? 164 : i < 192 ? 164 + (i - 176) * 5 : 246;
	/* the colour of the light: where all is almost grey it should be grey */
	u = w = 0;
	if (k_->grey > k_->colour / 10) {
		u = k_->u_sum / (int)k_->grey;
		w = k_->v_sum / (int)k_->grey;
	}
	u = less(most(u * 2 / 3, -7), 7);
	w = less(most(w * 2 / 3, -7), 7);
	for (i = 0; i < 256; i++) {
		v = style == CLEAR ? 6 : style == DRAWN ? 8 : 0;        /* in 1/4 */
		k_->hue[0][i] = less(most(128 + ((int)i - 128 - u) * v / 4, 0), 255);
		k_->hue[1][i] = less(most(128 + ((int)i - 128 - w) * v / 4, 0), 255);
	}
	/* the light around each place, softened */
	for (y = 0; y < GRID; y++)
		for (x = 0; x < GRID; x++)
			k_->place[y + 1][x + 1] = k_->in[y][x] ? k_->sum[y][x] / k_->in[y][x] : 128;
	for (j = 0; j < GRID + 2; j++) {
		k_->place[j][0] = k_->place[j][1];
		k_->place[j][GRID + 1] = k_->place[j][GRID];
	}
	for (j = 0; j < GRID + 2; j++) {
		k_->place[0][j] = k_->place[1][j];
		k_->place[GRID + 1][j] = k_->place[GRID][j];
	}
}

/* ---- The steps ------------------------------------------------------------------- */

static uint8_t *row_of(uint8_t *plane, int y, int h, uint32_t half)
{
	y = less(most(y, 0), h - 1);
	return plane + (y - ((int)k_->strip - EDGE) / (int)(1 + half)) * (int)(k_->line >> half) + PAD;
}

static void sides(uint8_t *p, uint32_t w)
{
	uint32_t i;

	for (i = 1; i <= PAD; i++)
		p[-(int)i] = p[0];
	for (i = 0; i < PAD; i++)
		p[w + i] = p[w - 1];
}

/* A dot that is lighter or darker than all eight around it is noise */
static int calm(int m, const uint8_t *up, const uint8_t *p, const uint8_t *down, int s)
{
	int low, high_, i;

	low = high_ = up[0];
	for (i = -s; i <= s; i += s) {
		low = less(low, less(up[i], down[i]));
		high_ = most(high_, most(up[i], down[i]));
	}
	low = less(low, less(p[-s], p[s]));
	high_ = most(high_, most(p[-s], p[s]));
	return m < low ? low : m > high_ ? high_ : m;
}

/* Each dot moves towards those neighbours, s away, that are almost like it */
static void soften(uint8_t *from, uint8_t *to, int s, int y0, int y1, int w, int h, uint32_t half, const int8_t *near_)
{
	int x, y, m;

	near_ += 256;
	for (y = most(y0, 0); y < less(y1, h); y++) {
		const uint8_t *p = row_of(from, y, h, half), *up = row_of(from, y - s, h, half), *down = row_of(from, y + s, h, half);
		uint8_t *q = row_of(to, y, h, half);

		for (x = 0; x < w; x++) {
			m = s < 4 ? calm(p[x], up + x, p + x, down + x, s) : p[x];
			q[x] = m + ((near_[up[x - s] - m] + near_[up[x + s] - m] + near_[down[x - s] - m] + near_[down[x + s] - m] +
			             2 * (near_[up[x] - m] + near_[down[x] - m] + near_[p[x - s] - m] + near_[p[x + s] - m]) + 8) >> 4);
		}
		sides(q, w);
	}
}

/* What is darker than its surroundings by more than a little becomes a line of ink, and
 * the light in between gets only a few steps */
static void draw_row(int y, uint8_t *q)
{
	const uint8_t *p[7];
	int i, x, v, near_, wide_, ink, f = far_, w = k_->w, size, n, edge;

	for (i = 0; i < 7; i++)
		p[i] = row_of(k_->b, y + (i - 3) * f, k_->h, 0);
	size = style == MANGA ? 64 : 43;
	for (x = 0; x < w; x++) {
#define AT(j, i) p[(j) + 3][less(most(x + (i) * f, 0), w - 1)]
		near_ = 4 * AT(0, 0) + 2 * (AT(-1, 0) + AT(1, 0) + AT(0, -1) + AT(0, 1)) + AT(-1, -1) + AT(-1, 1) + AT(1, -1) + AT(1, 1);
		wide_ = AT(-3, 0) + AT(3, 0) + AT(0, -3) + AT(0, 3) + AT(-3, -1) + AT(-3, 1) + AT(3, -1) + AT(3, 1) +
		        AT(-1, -3) + AT(1, -3) + AT(-1, 3) + AT(1, 3) + AT(-2, -2) + AT(-2, 2) + AT(2, -2) + AT(2, 2);
		v = k_->tone[near_ >> 4];
		ink = (wide_ - near_) * k_->ink >> 8;   /* 16 = one step of light */
		ink = less(most(ink - 32, 0) * (far_ == 1 ? 3 : 2), 256);
		/* steps with soft edges */
		n = v / size;
		edge = less(most((v - n * size - size / 2) * 5 + size / 2, 0), size);
		v = n * size + edge;
		if (style == MANGA)
			v = k_->grey_of[less(v, 255)];
		else
			v = less((v * 6 + k_->tone[near_ >> 4]) / 8 + 28, 255);
		q[x] = v - (v * ink >> 8);
	}
}

/* Light and sharpness of one row */
static void finish(int y)
{
	const uint8_t *p = row_of(k_->b, y, k_->h, 0), *up = row_of(k_->b, y - 1, k_->h, 0), *down = row_of(k_->b, y + 1, k_->h, 0);
	const uint8_t *up2 = row_of(k_->b, y - 2, k_->h, 0), *down2 = row_of(k_->b, y + 2, k_->h, 0);
	uint8_t *q = row_of(k_->c, y, k_->h, 0);
	uint32_t at = ((y * 2 + 1) * GRID * 128) / k_->h + 128, f = at & 255, x, step = (GRID * 65536) / k_->w, pos = 32768 + step / 2;
	const uint8_t *g = k_->place[at >> 8], *g2 = k_->place[(at >> 8) + 1];
	int m, v, d, limit;

	if (style != CLEAR) {
		draw_row(y, q);
		return;
	}
	for (x = 0; x < k_->w; x++, pos += step) {
		uint32_t i = pos >> 16, j = pos >> 8 & 255;

		m = ((g[i] * (256 - j) + g[i + 1] * j) * (256 - f) + (g2[i] * (256 - j) + g2[i + 1] * j) * f) >> 16;
		v = p[x];
		d = 12 * v - 2 * (up[x] + down[x] + p[(int)x - 1] + p[x + 1]) - (up2[x] + down2[x] + p[(int)x - 2] + p[x + 2]);
		d = d * k_->sharp >> 11;                /* what is finer than its surroundings */
		limit = 34;
		d = d > 1 ? d - 1 : d < -1 ? d + 1 : 0;
		d = d > limit ? limit : d < -limit ? -limit : d;
		v = (k_->tone[v] * k_->lift[m] >> 8) + ((v - m) * 56 >> 8) + d;
		q[x] = v < 0 ? 0 : v > 255 ? 255 : v;
	}
}

/* ---- The new file ------------------------------------------------------------------ */

static const uint8_t many_of[4][16] = {
	{ 0, 1, 5, 1, 1, 1, 1, 1, 1 }, { 0, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1 },
	{ 0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1, 0x7D }, { 0, 2, 1, 2, 4, 4, 3, 4, 7, 5, 4, 4, 0, 1, 2, 0x77 },
};
static const uint8_t values_light[] = {
	0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21, 0x31, 0x41, 0x06, 0x13, 0x51, 0x61, 0x07, 0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xA1, 0x08,
	0x23, 0x42, 0xB1, 0xC1, 0x15, 0x52, 0xD1, 0xF0, 0x24, 0x33, 0x62, 0x72, 0x82, 0x09, 0x0A, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x25, 0x26, 0x27, 0x28,
	0x29, 0x2A, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59,
	0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89,
	0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6,
	0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xE1, 0xE2,
	0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF1, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA,
};
static const uint8_t values_colour[] = {
	0x00, 0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41, 0x51, 0x07, 0x61, 0x71, 0x13, 0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91,
	0xA1, 0xB1, 0xC1, 0x09, 0x23, 0x33, 0x52, 0xF0, 0x15, 0x62, 0x72, 0xD1, 0x0A, 0x16, 0x24, 0x34, 0xE1, 0x25, 0xF1, 0x17, 0x18, 0x19, 0x1A, 0x26,
	0x27, 0x28, 0x29, 0x2A, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58,
	0x59, 0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87,
	0x88, 0x89, 0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4,
	0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA,
	0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA,
};
/* the usual tables, for quality 90 */
static const uint8_t steps_light[64] = {
	3, 2, 2, 3, 5, 8, 10, 12, 2, 2, 3, 4, 5, 12, 12, 11, 3, 3, 3, 5, 8, 11, 14, 11, 3, 3, 4, 6, 10, 17, 16, 12,
	4, 4, 7, 11, 14, 22, 21, 15, 5, 7, 11, 13, 16, 21, 23, 18, 10, 13, 16, 17, 21, 24, 24, 20, 14, 18, 19, 20, 22, 20, 21, 20,
};

static void store(void);

static void out(uint32_t c)
{
	if (k_->fill < OUT)
		k_->out[k_->fill++] = c;
}

static void out2(uint32_t c) { out(c >> 8); out(c & 255); }

static void out_bits(uint32_t v, uint32_t n)
{
	k_->bits = k_->bits << n | v;
	k_->have += n;
	while (k_->have >= 8) {
		uint32_t c = k_->bits >> (k_->have - 8) & 255;

		out(c);
		if (c == 255)
			out(0);
		k_->have -= 8;
	}
}

static uint32_t value_of(uint32_t t, uint32_t i) { return t < 2 ? i : t == 2 ? values_light[i] : values_colour[i]; }

static void file_head(uint32_t side)
{
	uint32_t t, i, j, n, c;

	k_->bits = k_->have = k_->fill = k_->size = k_->bad = 0;
	k_->last[0] = k_->last[1] = k_->last[2] = 0;
	out2(0xFFD8);
	if (side > 1) {                         /* which side is up, as in the first file */
		static const uint8_t exif[] = { 0xFF, 0xE1, 0, 34, 'E', 'x', 'i', 'f', 0, 0, 'M', 'M', 0, 42, 0, 0, 0, 8, 0, 1,
		                                0x01, 0x12, 0, 3, 0, 0, 0, 1, 0 };

		for (i = 0; i < sizeof(exif); i++)
			out(exif[i]);
		out(side);
		out2(0);
		out2(0);
		out2(0);
	}
	for (t = 0; t < 2; t++) {
		out2(0xFFDB);
		out2(67);
		out(t);
		for (i = 0; i < 64; i++) {
			j = zigzag[i];
			n = t ? less(20, most(3, (steps_light[j] * 5 + 2) / 4)) : steps_light[j];
			k_->quant[t][i] = n;
			k_->part[t][i] = (65536 + n / 2) / n;
			out(n);
		}
	}
	out2(0xFFC0);
	out2(17);
	out(8);
	out2(k_->h);
	out2(k_->w);
	out(3);
	out(1); out(0x22); out(0);
	out(2); out(0x11); out(1);
	out(3); out(0x11); out(1);
	for (t = 0; t < 4; t++) {               /* 0, 1: steps of the first number; 2, 3: the others */
		for (n = i = 0; i < 16; i++)
			n += many_of[t][i];
		out2(0xFFC4);
		out2(19 + n);
		out((t & 2) << 3 | (t & 1));
		for (i = 0; i < 16; i++)
			out(many_of[t][i]);
		for (i = 0; i < n; i++)
			out(value_of(t, i));
		for (c = n = i = 0; i < 16; i++, c <<= 1)
			for (j = 0; j < many_of[t][i]; j++, n++) {
				k_->code[t][value_of(t, n)] = c++;
				k_->long_[t][value_of(t, n)] = i + 1;
			}
	}
	out2(0xFFDA);
	out2(12);
	out(3);
	out(1); out(0x00);
	out(2); out(0x11);
	out(3); out(0x11);
	out(0); out(63); out(0);
}

static void number_out(uint32_t t, uint32_t zeros, int v)
{
	uint32_t n = 0, a = v < 0 ? -v : v;

	while (a >> n)
		n++;
	out_bits(k_->code[t][zeros << 4 | n], k_->long_[t][zeros << 4 | n]);
	if (n)
		out_bits((v < 0 ? v - 1 : v) & ((1 << n) - 1), n);
}

/* One block of 8 x 8, from the rows at d */
static void block_out(const uint8_t *const *rows, uint32_t x0, uint32_t w, uint32_t which)
{
	int32_t half[64], sum, v;
	uint32_t x, y, u, i, zeros = 0, t = which > 0;

	for (y = 0; y < 8; y++) {
		const uint8_t *d = rows[y];
		int32_t s[8];

		for (x = 0; x < 8; x++)
			s[x] = d[x0 + x < w ? x0 + x : w - 1] - 128;
		for (u = 0; u < 8; u++) {
			/* what is the same from both sides, and what is not */
			if (u & 1)
				sum = (s[0] - s[7]) * t8[u] + (s[1] - s[6]) * t8[8 + u] + (s[2] - s[5]) * t8[16 + u] + (s[3] - s[4]) * t8[24 + u];
			else
				sum = (s[0] + s[7]) * t8[u] + (s[1] + s[6]) * t8[8 + u] + (s[2] + s[5]) * t8[16 + u] + (s[3] + s[4]) * t8[24 + u];
			half[y * 8 + u] = sum >> 9;
		}
	}
	for (i = 0; i < 64; i++) {
		const int32_t *s = half + (zigzag[i] & 7);

		u = zigzag[i] >> 3;
		if (u & 1)
			sum = (s[0] - s[56]) * t8[u] + (s[8] - s[48]) * t8[8 + u] + (s[16] - s[40]) * t8[16 + u] + (s[24] - s[32]) * t8[24 + u];
		else
			sum = (s[0] + s[56]) * t8[u] + (s[8] + s[48]) * t8[8 + u] + (s[16] + s[40]) * t8[16 + u] + (s[24] + s[32]) * t8[24 + u];
		v = sum < 0 ? -sum : sum;
		v = ((uint32_t)(v >> 12) * k_->part[t][i] + (4u << 16)) >> 19;       /* 3 more bits than needed */
		if (sum < 0)
			v = -v;
		if (!i) {
			number_out(t, 0, v - k_->last[which]);
			k_->last[which] = v;
		} else if (!v) {
			zeros++;
		} else {
			for (; zeros > 15; zeros -= 16)
				out_bits(k_->code[2 + t][0xF0], k_->long_[2 + t][0xF0]);
			number_out(2 + t, zeros, v);
			zeros = 0;
		}
	}
	if (zeros)
		out_bits(k_->code[2 + t][0], k_->long_[2 + t][0]);
}

static void strip_out(uint32_t y0, uint32_t y1)
{
	const uint8_t *rows[16], *ur[8], *vr[8];
	uint32_t x, y, i, ch = (k_->h + 1) / 2, cw = (k_->w + 1) / 2;

	for (y = y0; y < y1; y += 16) {
		for (i = 0; i < 16; i++)
			rows[i] = row_of(k_->c, less(y + i, y1 - 1), k_->h, 0);
		for (i = 0; i < 8; i++) {
			ur[i] = row_of(k_->u[1], less(y / 2 + i, (y1 + 1) / 2 - 1), ch, 1);
			vr[i] = row_of(k_->v[1], less(y / 2 + i, (y1 + 1) / 2 - 1), ch, 1);
		}
		for (x = 0; x < k_->w; x += 16) {
			block_out(rows, x, k_->w, 0);
			block_out(rows, x + 8, k_->w, 0);
			block_out(rows + 8, x, k_->w, 0);
			block_out(rows + 8, x + 8, k_->w, 0);
			block_out(ur, x / 2, cw, 1);
			block_out(vr, x / 2, cw, 2);
			if (k_->fill > FULL)
				store();
		}
	}
}

/* ---- Strips ----------------------------------------------------------------------------- */

/* A group of blocks that was just read, its corner at x0, y0 of the photo in the size used */
static void take_group(uint32_t x0, uint32_t y0, uint32_t gw, uint32_t gh, uint32_t sh, uint32_t sv)
{
	uint32_t w = less(gw, k_->w - x0), h = less(gh, k_->h - y0), x, y, p, i, j;

	if (x0 >= k_->w || y0 >= k_->h)
		return;
	if (mode == WATCH || mode == NOISE) {
		watch(dots[0], x0, y0, w, h);
		k_->many += w * h;
	} else {
		for (y = 0; y < h; y++) {
			uint8_t *q = row_of(k_->a, y0 + y, k_->h, 0) + x0;

			for (x = 0; x < w; x++)
				q[x] = dots[0][y * 16 + x];
		}
	}
	if (mode == NOISE)
		return;
	for (y = 0; y < (h + 1) / 2; y++)
		for (x = 0; x < (w + 1) / 2; x++) {
			int c[2] = { 128, 128 };

			for (p = 1; p < parts; p++) {
				uint32_t sum = 2, hx = part[p].h, vx = part[p].v;

				for (j = 0; j < 2; j++)
					for (i = 0; i < 2; i++)
						sum += dots[p][((2 * y + j) * vx >> (sv - 3)) * 16 + ((2 * x + i) * hx >> (sh - 3))];
				c[p - 1] = sum >> 2;
			}
			if (mode == WATCH) {
				int u = c[0] - 128, v = c[1] - 128;

				k_->colour++;
				if ((u < 0 ? -u : u) + (v < 0 ? -v : v) < 20 && dots[0][2 * y * 16 + 2 * x] > 70) {
					k_->grey++;
					k_->u_sum += u;
					k_->v_sum += v;
				}
			} else {
				row_of(k_->u[0], y0 / 2 + y, (k_->h + 1) / 2, 1)[x0 / 2 + x] = c[0];
				row_of(k_->v[0], y0 / 2 + y, (k_->h + 1) / 2, 1)[x0 / 2 + x] = c[1];
			}
		}
}

static void show_strip(uint32_t y0, uint32_t y1);

static void do_strip(uint32_t y1)
{
	int y, n, i, y0 = k_->strip, w = k_->w, h = k_->h, cw = (w + 1) / 2, ch = (h + 1) / 2, c0 = y0 / 2, c1 = (y1 + 1) / 2;
	uint8_t *p, *q;

	soften(k_->a, k_->b, 1, y0 - 15, y1 + 15, w, h, 0, k_->near[0]);
	soften(k_->b, k_->c, 2, y0 - 13, y1 + 13, w, h, 0, k_->near[1]);
	soften(k_->c, k_->b, 4, y0 - 9, y1 + 9, w, h, 0, k_->near[2]);
	for (y = y0; y < (int)y1; y++)
		finish(y);
	for (i = 0; i < 2; i++) {
		uint8_t **c = i ? k_->v : k_->u;

		if (parts > 1) {
			soften(c[0], k_->b, 1, c0 - 6, c1 + 6, cw, ch, 1, k_->near_colour);
			soften(k_->b, c[1], 2, c0 - 4, c1 + 4, cw, ch, 1, k_->near_colour);
			soften(c[1], k_->b, 4, c0, c1, cw, ch, 1, k_->near_colour);
		}
		for (y = c0; y < c1; y++) {
			p = row_of(parts > 1 ? k_->b : c[0], y, ch, 1);
			q = row_of(c[1], y, ch, 1);
			for (n = 0; n < cw; n++)
				q[n] = k_->hue[i][p[n]];
		}
	}
	if (mode == KEEP)
		strip_out(y0, y1);
	else
		show_strip(y0, y1);
	/* what the next strip needs of this one */
	for (n = 0, p = k_->a, q = p + STRIP * k_->line; n < (int)(2 * EDGE * k_->line); n++)
		*p++ = *q++;
	for (i = 0; i < 2; i++)
		for (n = 0, p = i ? k_->v[0] : k_->u[0], q = p + STRIP / 2 * (k_->line / 2); n < (int)(EDGE * (k_->line / 2)); n++)
			*p++ = *q++;
	k_->strip = y1;
}

/* All rows above y are there now */
static void rows_done(uint32_t y, uint32_t gh)
{
	uint32_t i;

	if (mode != PREVIEW && mode != KEEP)
		return;
	y = less(y, k_->h);
	for (i = y > gh ? (y - 1) / gh * gh : 0; i < y; i++) {
		sides(row_of(k_->a, i, k_->h, 0), k_->w);
		sides(row_of(k_->u[0], i / 2, (k_->h + 1) / 2, 1), (k_->w + 1) / 2);
		sides(row_of(k_->v[0], i / 2, (k_->h + 1) / 2, 1), (k_->w + 1) / 2);
	}
	while (k_->strip < k_->h && (y == k_->h || y >= k_->strip + STRIP + EDGE)) {
		i = less(k_->strip + STRIP, k_->h);
		do_strip(i);
		k_->strip = i;
	}
}

/* Shares out the memory after the struct. How much it takes in all; 0 = only asks */
static uint32_t share(uint8_t *at, uint32_t w, uint32_t h)
{
	uint32_t line = ((w + 1) & ~1u) + 4 * PAD, big = line * WINDOW, small = line / 2 * (WINDOW / 2);
	uint32_t i;

	line = (line + 7) & ~7u;
	big = line * WINDOW;
	small = line / 2 * (WINDOW / 2);
	if (at) {
		k_->w = w;
		k_->h = h;
		k_->line = line;
		k_->strip = 0;
		at += sizeof(struct work);
		k_->a = at;
		k_->b = at + big;
		k_->c = at + 2 * big;
		at += 3 * big;
		for (i = 0; i < 2; i++, at += 2 * small) {
			k_->u[i] = at;
			k_->v[i] = at + small;
		}
	}
	return sizeof(struct work) + 3 * big + 4 * small;
}
