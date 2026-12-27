/* Shapes and the small built-in letters, the same as in the first program. */
/* Mixes two 5-6-5 colours; a = 0 gives p, a = 32 gives q. */
static uint32_t mix(uint32_t p, uint32_t q, uint32_t a)
{
	p = (p | p << 16) & 0x07E0F81Fu;
	q = (q | q << 16) & 0x07E0F81Fu;
	p = ((p * (32 - a) + q * a) >> 5) & 0x07E0F81Fu;
	return (p | p >> 16) & 0xFFFF;
}

/* How much of a pixel at squared distance d2 lies in a circle of radius r,
 * from 0 to 32. Distances are in half pixels. */
static uint32_t cover(int d2, int r)
{
	int over = (r + 1) * (r + 1) - d2;

	if (over <= 0)
		return 0;
	if (over >= 4 * r)
		return 32;
	return (uint32_t)over * (8192u / (uint32_t)r) >> 10;
}

static void round_box(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int r,
                      uint32_t colour, uint32_t back)
{
	uint32_t i, j;

	if (!fits(x, y, w, h))
		return;
	window(x, y, w, h);
	if (!r) {                               /* plain boxes go faster */
		uint16_t line[16];

		for (i = 0; i < 16; i++)
			line[i] = colour;
		for (j = w * h; j; j -= i) {
			i = j < 16 ? j : 16;
			row(line, i);
		}
		return;
	}
	for (j = 0; j < h; j++)
		for (i = 0; i < w; i++) {
			uint32_t ex = i < w - 1 - i ? i : w - 1 - i;
			uint32_t ey = j < h - 1 - j ? j : h - 1 - j;
			int dx = 2 * r - 1 - 2 * (int)ex, dy = 2 * r - 1 - 2 * (int)ey;

			pixel(dx > 0 && dy > 0 ?
			      mix(back, colour, cover(dx * dx + dy * dy, 2 * r)) : colour);
		}
}

/* 5x7 letters from ' ' to 'Z'; characters that are not needed stay empty.
 * '$' is an up arrow, '%' a down arrow, '<' and '>' are left and right. */
static const uint8_t font[59][7] = {
	['!' - 32] = { 4, 4, 4, 4, 4, 0, 4 },
	['#' - 32] = { 10, 10, 31, 10, 31, 10, 10 },
	['$' - 32] = { 4, 14, 31, 4, 4, 4, 4 },
	['%' - 32] = { 4, 4, 4, 4, 31, 14, 4 },
	['*' - 32] = { 0, 21, 14, 31, 14, 21, 0 },
	['+' - 32] = { 0, 4, 4, 31, 4, 4, 0 },
	['-' - 32] = { 0, 0, 0, 31, 0, 0, 0 },
	['.' - 32] = { 0, 0, 0, 0, 0, 4, 4 },
	['/' - 32] = { 1, 1, 2, 4, 8, 16, 16 },
	['0' - 32] = { 14, 17, 17, 17, 17, 17, 14 },
	['1' - 32] = { 4, 12, 4, 4, 4, 4, 14 },
	['2' - 32] = { 14, 17, 1, 2, 4, 8, 31 },
	['3' - 32] = { 14, 17, 1, 6, 1, 17, 14 },
	['4' - 32] = { 2, 6, 10, 18, 31, 2, 2 },
	['5' - 32] = { 31, 16, 30, 1, 1, 17, 14 },
	['6' - 32] = { 14, 16, 16, 30, 17, 17, 14 },
	['7' - 32] = { 31, 1, 2, 4, 8, 8, 8 },
	['8' - 32] = { 14, 17, 17, 14, 17, 17, 14 },
	['9' - 32] = { 14, 17, 17, 15, 1, 1, 14 },
	[':' - 32] = { 0, 4, 4, 0, 4, 4, 0 },
	['<' - 32] = { 0, 4, 12, 31, 12, 4, 0 },
	['=' - 32] = { 0, 0, 31, 0, 31, 0, 0 },
	['>' - 32] = { 0, 4, 6, 31, 6, 4, 0 },
	['A' - 32] = { 14, 17, 17, 31, 17, 17, 17 },
	['B' - 32] = { 30, 17, 17, 30, 17, 17, 30 },
	['C' - 32] = { 14, 17, 16, 16, 16, 17, 14 },
	['D' - 32] = { 30, 17, 17, 17, 17, 17, 30 },
	['E' - 32] = { 31, 16, 16, 30, 16, 16, 31 },
	['F' - 32] = { 31, 16, 16, 30, 16, 16, 16 },
	['G' - 32] = { 14, 17, 16, 23, 17, 17, 14 },
	['H' - 32] = { 17, 17, 17, 31, 17, 17, 17 },
	['I' - 32] = { 14, 4, 4, 4, 4, 4, 14 },
	['J' - 32] = { 1, 1, 1, 1, 1, 17, 14 },
	['K' - 32] = { 17, 18, 20, 24, 20, 18, 17 },
	['L' - 32] = { 16, 16, 16, 16, 16, 16, 31 },
	['M' - 32] = { 17, 27, 21, 21, 17, 17, 17 },
	['N' - 32] = { 17, 25, 21, 19, 17, 17, 17 },
	['O' - 32] = { 14, 17, 17, 17, 17, 17, 14 },
	['P' - 32] = { 30, 17, 17, 30, 16, 16, 16 },
	['Q' - 32] = { 14, 17, 17, 17, 21, 18, 13 },
	['R' - 32] = { 30, 17, 17, 30, 20, 18, 17 },
	['S' - 32] = { 15, 16, 16, 14, 1, 1, 30 },
	['T' - 32] = { 31, 4, 4, 4, 4, 4, 4 },
	['U' - 32] = { 17, 17, 17, 17, 17, 17, 14 },
	['V' - 32] = { 17, 17, 17, 17, 17, 10, 4 },
	['W' - 32] = { 17, 17, 17, 21, 21, 27, 17 },
	['X' - 32] = { 17, 17, 10, 4, 10, 17, 17 },
	['Y' - 32] = { 17, 17, 10, 4, 4, 4, 4 },
	['Z' - 32] = { 31, 1, 2, 4, 8, 16, 31 },
};

static int dot(const uint8_t *g, int r, int c)
{
	return r >= 0 && r < 7 && c >= 0 && c < 5 && (g[r] >> (4 - c) & 1);
}

/* One letter, s pixels per dot, with rounded corners and smooth diagonals. */
static void letter(uint32_t x, uint32_t y, int s, uint32_t ch, uint32_t colour, uint32_t back)
{
	const uint8_t *g;
	int r, c, i, j;

	if (!fits(x, y, 5 * s, 7 * s))
		return;
	if (ch >= 'a' && ch <= 'z')
		ch -= 32;
	g = font[ch >= ' ' && ch <= 'Z' ? ch - ' ' : 0];

	window(x, y, 5 * s, 7 * s);
	for (r = 0; r < 7; r++)
		for (i = 0; i < s; i++)
			for (c = 0; c < 5; c++)
				for (j = 0; j < s; j++) {
					int v = 2 * i < s ? -1 : 1, h = 2 * j < s ? -1 : 1;
					int k = (v < 0 ? i : s - 1 - i) + (h < 0 ? j : s - 1 - j);
					int on = dot(g, r, c), a = dot(g, r + v, c);
					int b = dot(g, r, c + h), d = dot(g, r + v, c + h);

					if (on && !a && !b && !d && 4 * k < s)
						on = 0;
					else if (!on && a && b && !d && 2 * k < s)
						on = 1;
					pixel(on ? colour : back);
				}
}

static void text(uint32_t x, uint32_t y, int s, const char *t, uint32_t n,
                 uint32_t colour, uint32_t back)
{
	for (; n--; x += 6 * s)
		letter(x, y, s, (uint8_t)*t++, colour, back);
}


/* Text in the middle of the main screen. */
static void centred(uint32_t y, int s, const char *t, uint32_t colour, uint32_t back)
{
	uint32_t n = length(t);

	text((240 - (6 * n - 1) * s) / 2, y, s, t, n, colour, back);
}

/* A number of a fixed width, padded with spaces. */
static void number(uint32_t x, uint32_t y, int s, uint32_t v, int digits, uint32_t pad,
                   uint32_t colour, uint32_t back)
{
	char t[5];
	int i;

	for (i = digits - 1; i >= 0; i--) {
		uint32_t q = v * 52429u >> 19;          /* v / 10 */

		t[i] = v || i == digits - 1 ? '0' + v - 10 * q : pad;
		v = q;
	}
	text(x, y, s, t, digits, colour, back);
}

