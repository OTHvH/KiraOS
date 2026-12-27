/* Pip: our own small rolling-ball game. Original name, art and levels.
 * Integer maths only, no operating system calls, about 2 KB of variables
 * besides the 240x320 RGB565 picture that the caller provides.
 *   pip_init(level block, number, lanterns lit); then 30 times a second: pip_step(keys); pip_draw(pixels);
 */
#include <stdint.h>
#include "pip.h"

#define T 20                    /* tile size */
#define ROWS 14
#define SWING 36                /* how far a burr swings */
#define MAXW 64
#define TOP 40                  /* score bar */
#define R 8                     /* half the size of Pip */
#define RGB(r, g, b) (uint16_t)(((r) >> 3) << 11 | ((g) >> 2) << 5 | (b) >> 3)

/* A level is one block of 512 bytes, made by make_levels.py: 'P', width,
 * 2 spare bytes, then 12 rows of 4-bit tiles. The top and bottom rows are all
 * ground and are not stored. Tiles, in the order of their numbers:
 * space, # ground, ^ thorns, o lantern, M mushroom (high jump), G gate,
 * S start, X burr that swings from side to side */

static struct {
	int32_t x, y, vx, vy;       /* position and speed, 8 bits of fraction */
	int32_t cam, turn, start_x, start_y;
	int width, level, left, total, falls, state, timer, ground, frame;
	uint8_t lit;                /* one bit per lantern, in reading order */
	char map[ROWS - 2][MAXW];
} g;

static const int8_t wave[16] = { 0, 24, 45, 59, 64, 59, 45, 24, 0, -24, -45, -59, -64, -59, -45, -24 };

static char tile_at(int r, int c)
{
	return r <= 0 || r >= ROWS - 1 || c < 0 || c >= g.width ? '#' : g.map[r - 1][c];
}

static void respawn(void)
{
	g.x = g.start_x;
	g.y = g.start_y;
	g.vx = g.vy = 0;
}

/* lit: the lanterns that are already lit, from an earlier pip_lit() */
int pip_init(const uint8_t *block, int level, int lit)
{
	int r, c, n;

	if (block[0] != 'P' || block[1] < 12 || block[1] > MAXW)
		return 0;
	g.level = level;
	g.width = block[1];
	g.left = g.total = g.falls = g.state = g.timer = g.cam = g.turn = g.ground = 0;
	g.lit = 0;
	for (r = n = 0; r < ROWS - 2; r++)
		for (c = 0; c < g.width; c++, n++) {
			char t = " #^oMGSX"[block[4 + n / 2] >> (n & 1) * 4 & 7];

			if (t == 'S') {
				g.start_x = (c * T + T / 2) << 8;
				g.start_y = ((r + 1) * T + T / 2) << 8;
				t = ' ';
			} else if (t == 'o') {
				if (lit >> g.total & 1) {
					g.lit |= 1 << g.total;
					t = 'l';
				} else {
					g.left++;
				}
				g.total++;
			}
			g.map[r][c] = t;
		}
	respawn();
	return 1;
}

static char at(int px, int py)
{
	return px < 0 || py < 0 ? '#' : tile_at(py / T, px / T);
}

static int burr_x(int c)            /* middle of the burr that belongs to column c */
{
	return c * T + T / 2 + wave[(g.frame / 4 + c * 3) & 15] * SWING / 64;
}

static int solid(int x, int y)      /* does Pip's box touch ground here? */
{
	return at(x - R, y - R) == '#' || at(x + R - 1, y - R) == '#' ||
	       at(x - R, y + R - 1) == '#' || at(x + R - 1, y + R - 1) == '#';
}

static void touch(int px, int py)
{
	int r = py / T, c = px / T, i, n;
	char *t, *m = (char *)g.map;

	if (px < 0 || r < 1 || c >= g.width || r >= ROWS - 1)
		return;
	t = &g.map[r - 1][c];
	if (*t == 'o') {
		/* which lantern is it, in reading order? */
		for (i = n = 0; m + i < t; i++)
			n += i % MAXW < g.width && (m[i] == 'o' || m[i] == 'l');
		g.lit |= 1 << n;
		*t = 'l';
		g.left--;
	} else if (*t == '^' && py % T >= 8) {
		g.state = PIP_FELL;
		g.timer = 20;
	} else if (*t == 'M' && g.vy > 0 && py % T >= 8) {
		g.vy = -3300;
	} else if (*t == 'G' && !g.left) {
		g.state = PIP_WON;
	}
}

int pip_step(int keys)
{
	int n, s, x, y;

	g.frame++;
	if (g.state == PIP_FELL) {
		if (!--g.timer) {
			g.state = PIP_PLAYING;
			g.falls++;
			respawn();
		}
		return g.state;
	}
	if (g.state == PIP_WON)
		return g.state;
	if (keys & PIP_LEFT)
		g.vx -= 110;
	if (keys & PIP_RIGHT)
		g.vx += 110;
	if (!(keys & (PIP_LEFT | PIP_RIGHT)))
		g.vx -= g.vx / 6;
	if (g.vx > 1100)
		g.vx = 1100;
	if (g.vx < -1100)
		g.vx = -1100;
	if ((keys & PIP_JUMP) && g.ground)
		g.vy = -2500;
	g.vy += 170;
	if (g.vy > 2300)
		g.vy = 2300;
	g.ground = 0;

	/* One pixel at a time, so Pip never passes through a wall. */
	x = g.x >> 8;
	g.x += g.vx;
	n = (g.x >> 8) - x;
	s = n < 0 ? -1 : 1;
	for (; n; n -= s) {
		if (solid(x + s, g.y >> 8)) {
			g.x = x << 8;
			g.vx = -g.vx / 3;
			break;
		}
		x += s;
		g.turn += s;
	}
	y = g.y >> 8;
	g.y += g.vy;
	n = (g.y >> 8) - y;
	s = n < 0 ? -1 : 1;
	for (; n; n -= s) {
		if (solid(x, y + s)) {
			g.y = y << 8;
			if (s > 0) {
				g.ground = 1;
				g.vy = g.vy > 900 ? -g.vy / 4 : 0;
			} else {
				g.vy = 0;
			}
			break;
		}
		y += s;
	}
	if (solid(x, y + 1))
		g.ground = 1;
	for (s = 0; s < ROWS - 2; s++)
		for (n = x / T - 3; n <= x / T + 3; n++)
			if (n >= 0 && n < g.width && g.map[s][n] == 'X') {
				int a = burr_x(n) - x, b = (s + 1) * T + T / 2 - y;

				if (a * a + b * b < 15 * 15) {
					g.state = PIP_FELL;
					g.timer = 20;
				}
			}
	if (g.state == PIP_PLAYING)
		touch(x - R + 2, y);
	if (g.state == PIP_PLAYING)
		touch(x + R - 3, y);
	if (g.state == PIP_PLAYING)
		touch(x, y - R + 2);
	if (g.state == PIP_PLAYING)
		touch(x, y + R - 1);
	return g.state;
}

/* ---- Drawing ---------------------------------------------------------- */

static uint16_t *screen;       /* rows first..first + rows - 1 of the picture */
static int first, rows;

static void box(int x, int y, int w, int h, uint16_t c)
{
	int i;

	if (x < 0) { w += x; x = 0; }
	y -= first;
	if (y < 0) { h += y; y = 0; }
	if (x + w > 240) w = 240 - x;
	if (y + h > rows) h = rows - y;
	for (; h > 0; h--, y++)
		for (i = 0; i < w; i++)
			screen[y * 240 + x + i] = c;
}

static void disc(int cx, int cy, int r, uint16_t c)
{
	int y, w = 0;

	if (cy + r < first || cy - r >= first + rows)
		return;
	for (y = -r; y <= r; y++) {
		while (w * w + y * y <= r * r + r / 2)
			w++;
		while (w > 0 && w * w + y * y > r * r + r / 2)
			w--;
		box(cx - w, cy + y, 2 * w + 1, 1, c);
	}
}

static void tile(char t, int r, int c, int x, int y)
{
	int i, up;

	switch (t) {
	case '#':
		up = r && tile_at(r - 1, c) != '#';
		box(x, y, T, T, RGB(58, 44, 84));
		box(x + (r * 7 + c * 5) % 13 + 2, y + 9, 4, 3, RGB(82, 64, 112));
		box(x + (r * 3 + c * 11) % 11 + 4, y + 15, 3, 2, RGB(44, 33, 66));
		if (up) {
			box(x, y, T, 5, RGB(64, 176, 128));
			box(x, y, T, 2, RGB(142, 226, 160));
			for (i = 1; i < T; i += 6)
				box(x + i, y + 5, 3, 2 + (c + i) % 3, RGB(64, 176, 128));
		}
		break;
	case '^':
		box(x, y + 17, T, 3, RGB(44, 33, 66));
		for (i = 0; i < 10; i++) {
			box(x + 5 - i / 3, y + 7 + i, 1 + i / 3 * 2, 1, RGB(255, 120, 148));
			box(x + 14 - i / 3, y + 7 + i, 1 + i / 3 * 2, 1, RGB(214, 76, 122));
		}
		break;
	case 'o':
		up = wave[(g.frame / 2 + c * 3) & 15] / 32;
		disc(x + 10, y + 10 + up, 7, RGB(116, 92, 66));
		disc(x + 10, y + 10 + up, 5, RGB(255, 196, 84));
		disc(x + 10, y + 10 + up, 2, RGB(255, 246, 200));
		box(x + 7, y + 1 + up, 7, 2, RGB(214, 134, 74));
		break;
	case 'l':                       /* lit: only a glow is left */
		disc(x + 10, y + 11, 2, RGB(96, 84, 92));
		break;
	case 'X':
		x = burr_x(c) - g.cam;
		for (i = 0; i < 16; i += 2)
			disc(x + wave[(i + g.frame / 4) & 15] * 9 / 64, y + 10 + wave[(i + 4 + g.frame / 4) & 15] * 9 / 64, 2, RGB(255, 120, 148));
		disc(x, y + 10, 7, RGB(150, 52, 98));
		box(x - 4, y + 8, 3, 3, RGB(255, 232, 160));
		box(x + 2, y + 8, 3, 3, RGB(255, 232, 160));
		break;
	case 'M':
		box(x + 7, y + 11, 6, 9, RGB(240, 224, 206));
		disc(x + 10, y + 11, 8, RGB(150, 104, 230));
		box(x + 1, y + 13, 18, 7, RGB(24, 26, 62));
		box(x + 7, y + 13, 6, 7, RGB(240, 224, 206));
		disc(x + 7, y + 8, 1, RGB(230, 210, 255));
		disc(x + 13, y + 9, 1, RGB(230, 210, 255));
		break;
	case 'G':
		disc(x + 10, y + 2, 11, RGB(120, 130, 170));
		box(x - 1, y + 2, 23, 18, RGB(120, 130, 170));
		disc(x + 10, y + 3, 8, g.left ? RGB(40, 42, 78) : RGB(255, 214, 120));
		box(x + 2, y + 3, 17, 17, g.left ? RGB(40, 42, 78) : RGB(255, 214, 120));
		if (g.left)
			for (i = 3; i < 19; i += 5)
				box(x + i, y - 4, 2, 24, RGB(120, 130, 170));
		break;
	}
}

static void pip(int x, int y)
{
	int a = (g.turn / 3) & 15, i;

	if (g.state == PIP_FELL) {
		for (i = 0; i < 16; i += 2)
			disc(x + wave[i] * (24 - g.timer) / 64, y + wave[(i + 4) & 15] * (24 - g.timer) / 64, 2, RGB(120, 236, 226));
		return;
	}
	disc(x, y, R, RGB(20, 92, 120));
	disc(x, y, R - 1, RGB(48, 190, 200));
	disc(x - 2, y - 3, 3, RGB(140, 240, 232));
	/* a two-leaf sprout that turns as Pip rolls */
	disc(x + wave[a] * 10 / 64, y - wave[(a + 4) & 15] * 10 / 64, 2, RGB(176, 236, 96));
	disc(x + wave[(a + 1) & 15] * 12 / 64, y - wave[(a + 5) & 15] * 12 / 64, 2, RGB(112, 200, 80));
	i = g.vx > 200 ? 2 : g.vx < -200 ? -2 : 0;
	box(x - 3 + i, y - 1, 2, 4, RGB(16, 24, 48));
	box(x + 2 + i, y - 1, 2, 4, RGB(16, 24, 48));
}

/* 3 x 5 dots for each digit, three bits per row from the top */
static const uint16_t digits[10] = { 075557, 026227, 071747, 071717, 055711, 074717, 074757, 071111, 075757, 075717 };

static void digit(int x, int n)
{
	int i;

	for (i = 0; i < 15; i++)
		if (digits[n] >> (14 - i) & 1)
			box(x + i % 3 * 3, 12 + i / 3 * 3, 3, 3, RGB(142, 226, 160));
}

/* Draws n rows of the picture from row y0. Start each picture at row 0. */
void pip_draw_rows(uint16_t *pixels, int y0, int n)
{
	int i, r, c, x = g.x >> 8, y = (g.y >> 8) + TOP, max = g.width * T - 240;

	screen = pixels;
	first = y0;
	rows = n;
	if (!y0)
		g.cam += (x - 120 - g.cam) / 5;
	if (g.cam > max)
		g.cam = max;
	if (g.cam < 0)
		g.cam = 0;
	for (i = 0; i < 14; i++)
		box(0, TOP + i * T, 240, T, RGB(18 + i * 2, 18 + i * 4, 56 + i * 5));
	disc(190 - g.cam / 16, TOP + 62, 18, RGB(250, 240, 208));
	disc(183 - g.cam / 16, TOP + 57, 16, RGB(26, 34, 76));
	for (i = 0; i < 24; i++)
		box((i * 53 + 11) % 240, TOP + 24 + (i * 37) % 120, 1 + i % 2, 1 + i % 2, RGB(190, 200, 240));
	for (i = 0; i < 9; i++)
		disc(i * 62 - g.cam / 4 % 62 - 20, 306 + i % 2 * 8, 62, RGB(34, 60, 98));
	for (r = 0; r < ROWS; r++) {
		/* the gate and the grass reach outside their own tile */
		if (TOP + r * T - 10 >= y0 + n || TOP + r * T + T + 1 <= y0)
			continue;
		/* two columns more on each side, for burrs that swing into view */
		for (c = g.cam / T - 2; c <= (g.cam + 239) / T + 2; c++)
			tile(tile_at(r, c), r, c, c * T - g.cam, r * T + TOP);
	}
	pip(x - g.cam, y);
	box(0, 0, 240, TOP, RGB(14, 14, 38));
	box(0, TOP - 2, 240, 2, RGB(64, 176, 128));
	for (i = 0; i < g.total; i++) {
		disc(18 + i * 22, 19, 7, RGB(70, 60, 80));
		if (i < g.total - g.left)
			disc(18 + i * 22, 19, 6, RGB(255, 196, 84));
	}
	digit(214, (g.level + 1) / 10);
	digit(226, (g.level + 1) % 10);
}

void pip_draw(uint16_t *pixels) { pip_draw_rows(pixels, 0, 320); }
int pip_lit(void) { return g.lit; }
int pip_lanterns_left(void) { return g.left; }
int pip_x(void) { return g.x >> 8; }
int pip_y(void) { return g.y >> 8; }
void *pip_state(int *size) { *size = sizeof g; return &g; }
