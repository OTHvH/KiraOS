/* Bricks: hit all of them with the ball. Positions are in 1/16 pixel. */
#include "../nk.h"

static const struct nk *nk;

enum { COLS = 8, ROWS = 7, BW = 28, BH = 14, LEFT = 8, TOP = 50, FLOOR = 300,
       BALL = 10, PAD_H = 8, PAD_Y = 288, WALL = 4,
       NIGHT = 0x0863, HUD = 0x114A, WHITE = 0xFFFF, GOLD = 0xFE60, PANEL = 0x2A6B };

static const uint16_t colours[ROWS] = { 0xE8E4, 0xFC60, 0xFE60, 0x3DA6, 0x2D9F, 0x43BD, 0xA2D9 };

static uint8_t brick[ROWS][COLS];               /* hits that are left */
static int bx, by, dx, dy, pad, pad_w, left;
static uint32_t score, lives, level;

static void bar(void)
{
	uint32_t i;

	nk->number(8, 9, 2, score, 5, '0', GOLD, HUD);
	nk->text(92, 9, 2, "LV", WHITE, HUD);
	nk->number(120, 9, 2, level, 2, ' ', WHITE, HUD);
	for (i = 0; i < 5; i++)
		nk->box(168 + 14 * i, 11, 10, 10, 5, i < lives ? 0xE8E4 : HUD, HUD);
}

static void draw_brick(int r, int c)
{
	uint32_t n = brick[r][c], colour = colours[r];

	if (n == 2)
		colour = nk->mix(colour, WHITE, 14);
	nk->box(LEFT + c * BW + 1, TOP + r * (BH + 4), BW - 2, BH, 4, n ? colour : NIGHT, NIGHT);
}

static void start_level(void)
{
	int r, c;

	left = 0;
	for (r = 0; r < ROWS; r++)
		for (c = 0; c < COLS; c++) {
			int n = 1;

			if (level % 3 == 2)
				n = (r + c) & 1 ? 1 : level > 3 ? 2 : 0;
			if (level % 3 == 0)
				n = c >= ROWS - 1 - r - 3 && c <= r + 4 ? 1 + (r == 6) : 0;
			if (level > 1 && r == 0 && n)
				n = 2;
			if (level == 1 && r > 4)
				n = 0;
			brick[r][c] = n;
			left += n;
		}
	nk->box(0, 0, 240, 32, 0, HUD, 0);
	nk->box(0, 32, 240, 288, 0, NIGHT, 0);
	for (r = 0; r < ROWS; r++)
		for (c = 0; c < COLS; c++)
			if (brick[r][c])
				draw_brick(r, c);
	bar();
}

static void draw_pad(int from)
{
	/* clear what the paddle has left, then draw it */
	if (from < pad)
		nk->box(from, PAD_Y, pad - from, PAD_H, 0, NIGHT, 0);
	if (from > pad)
		nk->box(pad + pad_w, PAD_Y, from - pad, PAD_H, 0, NIGHT, 0);
	nk->box(pad, PAD_Y, pad_w, PAD_H, 4, 0x9E9F, NIGHT);
}

static void draw_ball(int ox, int oy)
{
	int x = bx >> 4, y = by >> 4;

	/* one box around the old and the new place, so that nothing flickers */
	int x0 = x < ox ? x : ox, y0 = y < oy ? y : oy;
	int x1 = (x > ox ? x : ox) + BALL, y1 = (y > oy ? y : oy) + BALL, i, j;

	nk->window(x0, y0, x1 - x0, y1 - y0);
	for (j = y0; j < y1; j++)
		for (i = x0; i < x1; i++) {
			int a = 2 * (i - x) - BALL + 1, b = 2 * (j - y) - BALL + 1;

			nk->pixel(nk->mix(NIGHT, a + b < -6 ? WHITE : 0xDEFB, nk->cover(a * a + b * b, BALL)));
		}
}

static void rest_on_pad(void)
{
	bx = (pad + pad_w / 2 - BALL / 2) << 4;
	by = (PAD_Y - BALL) << 4;
	dx = nk->random() & 1 ? 18 : -18;
	dy = -(34 + 3 * (int)(level > 6 ? 6 : level));
}

/* The brick at a point, or -1 */
static int hit(int x, int y)
{
	int c = x - LEFT, r = y - TOP;

	if (c < 0 || r < 0)
		return -1;
	c /= BW;
	if (r % (BH + 4) >= BH)
		return -1;
	r /= BH + 4;
	if (c >= COLS || r >= ROWS || !brick[r][c])
		return -1;
	brick[r][c]--;
	left--;
	score += 10;
	draw_brick(r, c);
	bar();
	return 1;
}

static int message(const char *title, const char *line)
{
	int k;

	nk->box(20, 196, 200, 74, 12, PANEL, NIGHT);
	nk->centred(208, 3, title, GOLD, PANEL);
	nk->centred(242, 2, line, WHITE, PANEL);
	nk->forget_keys();
	do
		k = nk->wait_key();
	while (k != K_OK && k != K_END && k != K_BACK && k != K_0 + 5 && k != K_CALL);
	nk->box(20, 196, 200, 74, 0, NIGHT, 0);
	return k != K_END && k != K_BACK;
}

void app(const struct nk *n)
{
	nk = n;
new_game:
	score = 0;
	lives = 3;
	level = 1;
next_level:
	pad_w = level > 4 ? 40 : 52 - 2 * (int)level;
	pad = (240 - pad_w) / 2;
	start_level();
	for (;;) {
		int waiting = 1, ox, oy;

		draw_pad(pad);
		rest_on_pad();
		draw_ball(bx >> 4, by >> 4);
		nk->centred(230, 2, "< > MOVE   OK GO", 0x9D76, NIGHT);
		nk->forget_keys();
		for (;;) {
			uint32_t held = nk->held();
			int old = pad, k = nk->key(), step = 5, x, y;

			if (k == K_END || k == K_BACK)
				return;
			if (k == K_0 || k == K_MENU)
				if (!message("PAUSE", "OK: GO ON"))
					return;
			if (held & (1u << K_LEFT | 1u << (K_0 + 4)))
				pad -= step;
			if (held & (1u << K_RIGHT | 1u << (K_0 + 6)))
				pad += step;
			pad = pad < WALL ? WALL : pad > 240 - WALL - pad_w ? 240 - WALL - pad_w : pad;
			ox = bx >> 4;
			oy = by >> 4;
			if (waiting) {
				bx = (pad + pad_w / 2 - BALL / 2) << 4;
				if (k == K_OK || k == K_0 + 5 || k == K_UP || k == K_0 + 2) {
					waiting = 0;
					nk->box(20, 230, 200, 14, 0, NIGHT, 0);
				}
			} else {
				/* sideways, then up or down: tells which side was hit */
				bx += dx;
				x = bx >> 4;
				if (x < WALL || x > 240 - WALL - BALL) {
					dx = -dx;
					bx += 2 * dx;
				} else if (hit(dx > 0 ? x + BALL - 1 : x, oy + BALL / 2) > 0) {
					dx = -dx;
					bx += dx;
				}
				by += dy;
				y = by >> 4;
				x = bx >> 4;
				if (y < 34) {
					dy = -dy;
					by += 2 * dy;
				} else if (hit(x + BALL / 2, dy > 0 ? y + BALL - 1 : y) > 0) {
					dy = -dy;
					by += dy;
				}
				if (dy > 0 && y + BALL >= PAD_Y && y < PAD_Y + 4 &&
				    x + BALL > pad && x < pad + pad_w) {
					by = (PAD_Y - BALL) << 4;
					dy = -dy;
					/* the further from the middle, the flatter */
					dx = (x + BALL / 2 - pad - pad_w / 2) * 2;
					if (dx > -6 && dx < 6)
						dx = dx < 0 ? -6 : 6;
				}
				if (y > FLOOR)
					break;
			}
			if (pad != old)
				draw_pad(old);
			draw_ball(ox, oy);
			if (by >> 4 > PAD_Y - BALL)
				draw_pad(pad);
			if (score > *nk->best)
				*nk->best = score;
			if (!left) {
				level++;
				nk->wait(400);
				if (!message("LEVEL DONE", "OK: NEXT"))
					return;
				goto next_level;
			}
			nk->wait(14);
		}
		nk->box(bx >> 4, by >> 4, BALL, BALL, 0, NIGHT, 0);
		ox = pad;
		pad = (240 - pad_w) / 2;
		nk->box(ox, PAD_Y, pad_w, PAD_H, 0, NIGHT, 0);
		lives--;
		bar();
		nk->wait(400);
		if (!lives) {
			nk->text(60, 170, 2, "BEST", WHITE, NIGHT);
			nk->number(120, 170, 2, *nk->best, 5, ' ', GOLD, NIGHT);
			if (!message("GAME OVER", "OK: AGAIN"))
				return;
			goto new_game;
		}
	}
}
