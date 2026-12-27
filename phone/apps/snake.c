/* Snake. The numbers for the picture are distances from the snake's middle line. */
#include "../nk.h"

static const struct nk *nk;

enum { PAUSE = 32 };

enum { COLS = 15, ROWS = 18, CELL = 16, TOP = 32, STEPS = 8, NONE = 0xFFFF };

enum { LAWN1 = 0xAEAA, LAWN2 = 0xA689, BAR = 0x4BA5, PANEL = 0x2A45,
       BODY = 0x43BD, LIGHT = 0x751F, DARK = 0x2A36, WHITE = 0xFFFF, BLACK = 0x0000,
       APPLE = 0xE8E4, STEM = 0x71E3, LEAF = 0x3DA6, GOLD = 0xFE60 };

enum { WALL = 0x40, STONE = 0x8410, STONE2 = 0xB596, NEED = 8 };

/* Body squares: 0x80 | direction to the next piece << 2 | direction to the one before */
static uint8_t grid[ROWS * COLS];
static uint32_t old_head, head, old_tail, tail;   /* squares */
static uint32_t heading, step, growing, moving;
static struct { uint32_t version, best, level, score; uint8_t speed, spare[3]; } s;
static uint32_t food, bonus, bonus_left;

static const int8_t dir_x[4] = { 0, 1, 0, -1 }, dir_y[4] = { -1, 0, 1, 0 };

/* Is there a wall on this square in this level? The snake starts in row 9,
 * columns 2 to 6, looking right; row 9 stays free up to column 11. */
static int wall(uint32_t level, int x, int y)
{
	switch (level > 12 ? 2 + (level - 1) % 11 : level) {
	case 1: return 0;
	case 2: return y == 4 && x > 3 && x < 11;
	case 3: return (y == 4 || y == 13) && x > 3 && x < 11;
	case 4: return (x == 0 || x == 14 || y == 0 || y == 17) && x != 7 && y != 9;
	case 5: return (x == 4 || x == 10) && (y < 7 || y > 11) && y > 1 && y < 16;
	case 6: return (x == 3 || x == 11) && (y == 3 || y == 6 || y == 12 || y == 15);
	case 7: return (y == 5 && x < 10) || (y == 13 && x > 4);
	case 8: return x == 0 || x == 14 || y == 0 || y == 17;
	case 9: return (x == y - 1 || x == 15 - y) && y < 8 && y > 1;
	case 10: return (y == 3 || y == 6 || y == 12 || y == 15) && x % 5 != 2;
	case 11: return (x == 7 && (y < 7 || y > 11)) || (y == 14 && x > 2 && x < 12);
	default: return (x == 0 || x == 14 || y == 0 || y == 17) || ((y == 5 || y == 13) && x > 3 && x < 11);
	}
}

static uint32_t square_at(uint32_t c, uint32_t d)
{
	int y = 0, x = c;

	while (x >= COLS) {
		x -= COLS;
		y++;
	}
	x += dir_x[d];
	y += dir_y[d];
	x = x < 0 ? COLS - 1 : x == COLS ? 0 : x;
	y = y < 0 ? ROWS - 1 : y == ROWS ? 0 : y;
	return y * COLS + x;
}

static int sq(int v) { return v * v; }

/* Squared distance from (x, y) to the line from a to b along direction d. */
static int line_distance(int x, int y, uint32_t d, int a, int b)
{
	int along = x * dir_x[d] + y * dir_y[d], side = x * dir_y[d] - y * dir_x[d];

	along = along < a ? along - a : along > b ? along - b : 0;
	return along * along + side * side;
}

/* Draws one square. All distances are in half pixels from its middle, so a
 * square reaches from -16 to 16 and the next one's middle is 32 away. */
static void draw_square(uint32_t c)
{
	uint32_t row = 0, col = c, g = grid[c], lawn;
	int d0 = -1, d1 = -1, a0 = 0, b0 = 32, a1 = 0, b1 = 32, hx = 99, hy = 99;
	int x, y, s = 4 * step;

	while (col >= COLS) {
		col -= COLS;
		row++;
	}
	lawn = (row + col) & 1 ? LAWN1 : LAWN2;
	if (g == WALL) {
		nk->box(col * CELL, TOP + row * CELL, CELL, CELL, 4, STONE, lawn);
		nk->box(col * CELL + 2, TOP + row * CELL + 2, CELL - 5, CELL - 6, 3, STONE2, STONE);
		return;
	}
	if (g) {
		d0 = g & 3;                             /* towards the tail */
		d1 = g >> 2 & 3;                        /* towards the head */
		if (c == head) {
			d1 = -1;
			a0 = 32 - s;
			hx = dir_x[d0] * a0;
			hy = dir_y[d0] * a0;
		} else if (c == old_head) {
			b1 = s;
			hx = dir_x[d1] * s;
			hy = dir_y[d1] * s;
		}
		if (c == old_tail && moving) {
			d0 = -1;
			a1 = s;
		} else if (c == tail) {
			if (moving)
				b0 = 32 - s;
			else
				d0 = -1;
		}
	}
	nk->window(col * CELL, TOP + row * CELL, CELL, CELL);
	for (y = -15; y < 16; y += 2)
		for (x = -15; x < 16; x += 2) {
			uint32_t p = lawn;

			if (g) {
				int d = 9999, e;

				if (d0 >= 0)
					d = line_distance(x, y, d0, a0, b0);
				if (d1 >= 0 && (e = line_distance(x, y, d1, a1, b1)) < d)
					d = e;
				if (d < 169) {
					uint32_t skin = d > 110 ? DARK : d > 60 ? BODY : nk->mix(LIGHT, BODY, d >> 1);

					if (d < 60 && sq(x) + sq(y) < 26)
						skin = BODY;            /* a spot on every piece */
					p = nk->mix(p, skin, nk->cover(d, 12));
				}
				d = sq(x - hx) + sq(y - hy);
				if (d < 225) {
					int fx = dir_x[heading], fy = dir_y[heading];
					int fwd = (x - hx) * fx + (y - hy) * fy;
					int side = (x - hx) * fy - (y - hy) * fx;

					p = nk->mix(p, d > 150 ? DARK : d > 90 ? BODY : LIGHT, nk->cover(d, 14));
					side = side < 0 ? -side : side;
					e = sq(fwd - 3) + sq(side - 7);
					p = nk->mix(p, WHITE, nk->cover(e, 5));
					e = sq(fwd - 5) + sq(side - 7);
					if (e < 8)
						p = BLACK;
				}
			} else if (c == food) {
				p = nk->mix(p, nk->mix(APPLE, BLACK, (x + y + 28) >> 3), nk->cover(sq(x) + sq(y - 3), 12));
				if (sq(x + 5) + sq(y + 1) < 8)
					p = nk->mix(APPLE, WHITE, 22);
				if (x >= -1 && x <= 1 && y < -6)
					p = STEM;
				if (sq(x - 6) + 3 * sq(y + 12) < 28)
					p = LEAF;
			} else if (c == bonus) {
				int d = sq(x) + sq(y), size = bonus_left & 1 ? 13 : 11;

				p = nk->mix(p, d < 40 ? 0xFFF6 : GOLD, nk->cover(d, size));
				if (d > sq(size - 4) && d < sq(size - 2))
					p = 0xC460;
			}
			nk->pixel(p);
		}
}

static void draw_field(void)
{
	uint32_t c;

	for (c = 0; c < ROWS * COLS; c++)
		draw_square(c);
}

static uint32_t free_square(void)
{
	uint32_t c;

	do {
		c = nk->random() & 511;
	} while (c >= ROWS * COLS || grid[c] || c == food || c == bonus);
	return c;
}

/* A resting snake of n pieces that ends in square c and looks to the right. */
static void place_snake(uint32_t c, uint32_t n)
{
	uint32_t i;

	for (i = 0; i < ROWS * COLS; i++)
		grid[i] = s.level && wall(s.level, i % COLS, i / COLS) ? WALL : 0;
	for (i = 0; i < n; i++)
		grid[c - i] = 0x80 | K_RIGHT << 2 | K_LEFT;
	old_head = c - 1;
	head = c;
	old_tail = tail = c - n + 1;
	heading = K_RIGHT;
	step = STEPS;
	moving = 0;
}

static void show_bar(void)
{
	nk->number(28, 9, 2, s.score, 4, ' ', WHITE, BAR);
	nk->number(124, 9, 2, s.level, 2, ' ', GOLD, BAR);
	nk->number(188, 9, 2, *nk->best, 4, ' ', WHITE, BAR);
}

static void keep(void)
{
	s.version = 1;
	s.best = *nk->best;
	nk->save(&s, sizeof(s));
}

/* The next key, with the number keys as arrows. BACK is the same as END. */
static int arrows(int k)
{
	switch (k) {
	case K_0 + 2: return K_UP;
	case K_0 + 4: return K_LEFT;
	case K_0 + 6: return K_RIGHT;
	case K_0 + 8: return K_DOWN;
	case K_0 + 5: case K_CALL: return K_OK;
	case K_0: case K_MENU: return PAUSE;
	case K_BACK: return K_END;
	}
	return k;
}

static int wait_key(void) { return arrows(nk->wait_key()); }

static void panel(const char *title, uint32_t colour)
{
	nk->box(20, 104, 200, 130, 12, PANEL, LAWN2);
	nk->centred(118, 3, title, colour, PANEL);
}

/* 0 = the player wants to leave */
static int ask(const char *title, uint32_t colour, const char *line)
{
	int k;

	panel(title, colour);
	nk->text(44, 152, 2, "LEVEL", LAWN1, PANEL);
	nk->number(164, 152, 2, s.level, 2, ' ', GOLD, PANEL);
	nk->text(44, 176, 2, "SCORE", LAWN1, PANEL);
	nk->number(140, 176, 2, s.score, 4, ' ', GOLD, PANEL);
	nk->centred(208, 2, line, WHITE, PANEL);
	nk->wait(300);
	nk->forget_keys();
	do {
		k = wait_key();
		if (k == K_END)
			return 0;
		if (k == K_HASH && s.level > 1) {
			s.level = 1;
			s.score = 0;
			return 1;
		}
	} while (k != K_OK);
	return 1;
}

void app(const struct nk *n)
{
	uint32_t apples, i, speed;
	int k;

	nk = n;
	if (!nk->load(&s, sizeof(s)) || s.version != 1 || !s.level) {
		s.level = 1;
		s.score = s.best = 0;
	}
	if (s.best > *nk->best)
		*nk->best = s.best;
	for (;;) {
		food = bonus = NONE;
		bonus_left = 0;
		place_snake(9 * COLS + 5, 4);
		nk->box(0, 0, 240, TOP, 0, BAR, 0);
		nk->box(8, 9, 14, 14, 7, APPLE, BAR);
		nk->text(96, 9, 2, "LV", WHITE, BAR);
		nk->text(162, 9, 2, "HI", WHITE, BAR);
		show_bar();
		draw_field();
		if (!ask("SNAKE", GOLD, s.level > 1 ? "OK   #: LEVEL 1" : "OK: PLAY"))
			break;
new_level:
		apples = growing = 0;
		bonus = food = NONE;
		bonus_left = 0;
		place_snake(9 * COLS + 5, 4);
		food = free_square();
		nk->box(0, 29, 240, 3, 0, BAR, 0);
		show_bar();
		draw_field();
		nk->forget_keys();
		nk->wait(500);
		speed = 3 + (s.level > 12 ? 6 : s.level / 2);

		for (;;) {
			uint32_t next, t0, ate = 0;

			k = arrows(nk->key());
			if (k == K_END) {
				keep();
				return;
			}
			if (k == PAUSE) {
				nk->centred(300, 2, "PAUSE", BLACK, LAWN1);
				k = wait_key();
				if (k == K_END) {
					keep();
					return;
				}
				for (i = 16 * COLS; i < ROWS * COLS; i++)
					draw_square(i);
			}
			if (k >= K_UP && k <= K_LEFT && (uint32_t)k != (heading ^ 2))
				heading = k;

			next = square_at(head, heading);
			if (grid[next])
				break;
			/* The old head becomes body, and the snake moves on. */
			grid[head] = 0x80 | heading << 2 | (grid[head] & 3);
			grid[next] = 0x80 | heading << 2 | (heading ^ 2);
			old_head = head;
			head = next;
			moving = !growing;
			t0 = tail;
			old_tail = tail;
			if (moving)
				tail = square_at(tail, grid[tail] >> 2 & 3);
			growing = 0;
			if (next == food) {
				ate = 1;
				food = NONE;
			} else if (next == bonus) {
				ate = 5;
				bonus = NONE;
				bonus_left = 0;
			}

			for (step = 1; step <= STEPS; step++) {
				draw_square(old_head);
				draw_square(head);
				if (moving) {
					draw_square(t0);
					draw_square(tail);
				}
				nk->wait(26 - 2 * speed - (speed > 5 ? speed - 5 : 0));
			}
			step = STEPS;
			if (moving) {
				grid[t0] = 0;
				old_tail = tail;
				moving = 0;
				draw_square(t0);
				draw_square(tail);
			}

			if (ate) {
				growing = 1;
				s.score += ate;
				if (s.score > 9999)
					s.score = 9999;
				if (s.score > *nk->best)
					*nk->best = s.score;
				show_bar();
				if (ate == 1) {
					if (++apples == NEED) {
						s.level += s.level < 99;
						keep();
						if (!ask("LEVEL DONE", GOLD, "OK: NEXT"))
							return;
						goto new_level;
					}
					food = free_square();
					draw_square(food);
					if (apples == 4) {
						bonus = free_square();
						bonus_left = 40;
					}
				}
				/* the line on top: apples of this level */
				nk->box(0, 29, apples * (240 / NEED), 3, 0, GOLD, 0);
			}
			/* The golden coin stays for 40 moves. */
			if (bonus_left) {
				next = bonus;
				if (!--bonus_left)
					bonus = NONE;
				draw_square(next);
			}
		}
		for (i = 0; i < 6; i++) {
			nk->box(0, 29, 240, 3, 0, i & 1 ? BAR : APPLE, 0);
			nk->wait(120);
		}
		/* The level stays; the points of the whole game start again. */
		keep();
		if (!ask("GAME OVER", WHITE, "OK: TRY AGAIN"))
			break;
		s.score = 0;
		goto new_level;
	}
	keep();
}
