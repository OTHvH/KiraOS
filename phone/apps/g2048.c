/* 2048: push the tiles together with the arrows. */
#include "../nk.h"

static const struct nk *nk;

enum { TILE = 52, GAP = 6, X0 = 7, Y0 = 82, BACK = 0xFFBD, BOARD = 0xBD74, EMPTY = 0xCE16,
       DARK = 0x736C, WHITE = 0xFFFF, RED = 0xF2E7 };

static const uint16_t colours[12] = { EMPTY, 0xEF3B, 0xEF19, 0xF58F, 0xF4AC, 0xF3EB, 0xF2E7,
                                      0xEE6E, 0xEE6C, 0xEE4A, 0xEE27, 0xEE05 };

static struct { uint32_t version, score, best, won; uint8_t cell[16]; } s;
static uint8_t old[16];
#define cell  s.cell
#define score s.score

static void draw_tile(int i, int inset)
{
	uint32_t n = cell[i], v = 1u << n, colour = colours[n < 12 ? n : 11];
	uint32_t x = X0 + GAP / 2 + (i & 3) * (TILE + GAP / 2 + 1), y = Y0 + GAP / 2 + (i >> 2) * (TILE + GAP / 2 + 1);
	int digits = v < 10 ? 1 : v < 100 ? 2 : v < 1000 ? 3 : v < 10000 ? 4 : 5;
	int s = digits < 3 ? 3 : digits < 5 ? 2 : 1;

	if (inset) {
		nk->box(x, y, TILE, TILE, 7, EMPTY, BOARD);
		nk->box(x + inset, y + inset, TILE - 2 * inset, TILE - 2 * inset, 6, colour, EMPTY);
	} else {
		nk->box(x, y, TILE, TILE, 7, colour, BOARD);
	}
	if (n)
		nk->number(x + (TILE - (6 * digits - 1) * s) / 2, y + (TILE - 7 * s) / 2, s, v, digits, ' ',
		           n < 3 ? DARK : WHITE, colour);
}

static void keep(void)
{
	s.version = 1;
	nk->save(&s, sizeof(s));
}

static void show_score(void)
{
	nk->number(20, 44, 2, score > 65535 ? 65535 : score, 5, ' ', WHITE, BOARD);
	nk->number(148, 44, 2, *nk->best, 5, ' ', WHITE, BOARD);
}

static void add_tile(void)
{
	int i;

	do
		i = nk->random() & 15;
	while (cell[i]);
	cell[i] = nk->random() % 10 ? 1 : 2;
	draw_tile(i, 14);
	nk->wait(30);
	draw_tile(i, 6);
	nk->wait(30);
	draw_tile(i, 0);
}

/* Pushes one line of four. first is its cell at the wall, step leads inwards. */
static void push(int first, int step)
{
	int to = first, i, last = 0;

	for (i = 0; i < 4; i++) {
		int c = first + i * step, v = cell[c];

		if (!v)
			continue;
		cell[c] = 0;
		if (v == last) {
			cell[to - step] = v + 1;
			score += 2u << v;
			last = 0;
		} else {
			cell[to] = v;
			to += step;
			last = v;
		}
	}
}

static int move(int d)
{
	static const int8_t first[4][2] = { { 0, 1 }, { 3, 4 }, { 12, 1 }, { 0, 4 } };
	static const int8_t step[4] = { 4, -1, -4, 1 };
	int i, changed = 0;

	for (i = 0; i < 16; i++)
		old[i] = cell[i];
	for (i = 0; i < 4; i++)
		push(first[d][0] + i * first[d][1], step[d]);
	for (i = 0; i < 16; i++)
		changed |= old[i] ^ cell[i];
	return changed;
}

static int can_move(void)
{
	int i;

	for (i = 0; i < 16; i++)
		if (!cell[i] || ((i & 3) < 3 && cell[i] == cell[i + 1]) || (i < 12 && cell[i] == cell[i + 4]))
			return 1;
	return 0;
}

void app(const struct nk *n)
{
	int i, k, d, going;

	nk = n;
	going = nk->load(&s, sizeof(s)) && s.version == 1;
	if (going && s.best > *nk->best)
		*nk->best = s.best;
	if (going && can_move())
		goto draw;
again:
	going = 0;
	score = 0;
	s.won = 0;
	for (i = 0; i < 16; i++)
		cell[i] = 0;
draw:
	nk->box(0, 0, 240, 320, 0, BACK, 0);
	nk->text(20, 8, 2, "2048", DARK, BACK);
	nk->box(10, 26, 100, 40, 8, BOARD, BACK);
	nk->box(130, 26, 100, 40, 8, BOARD, BACK);
	nk->text(46, 31, 1, "SCORE", WHITE, BOARD);
	nk->text(168, 31, 1, "BEST", WHITE, BOARD);
	nk->box(X0 - 3, Y0 - 3, 232, 232, 9, BOARD, BACK);
	show_score();
	nk->text(110, 8, 2, "#: NEW", DARK, BACK);
	for (i = 0; i < 16; i++)
		draw_tile(i, 0);
	if (!going) {
		add_tile();
		add_tile();
	}
	while (can_move()) {
		k = nk->wait_key();
		if (k == K_END || k == K_BACK) {
			s.best = *nk->best;
			keep();
			return;
		}
		if (k == K_HASH)
			goto again;
		d = k == K_UP || k == K_0 + 2 ? 0 : k == K_RIGHT || k == K_0 + 6 ? 1 :
		    k == K_DOWN || k == K_0 + 8 ? 2 : k == K_LEFT || k == K_0 + 4 ? 3 : -1;
		if (d < 0 || !move(d))
			continue;
		if (score > *nk->best)
			*nk->best = score > 65535 ? 65535 : score;
		for (i = 0; i < 16; i++)
			if (old[i] != cell[i])
				draw_tile(i, 0);
		show_score();
		for (i = 0; i < 16; i++)
			if (cell[i] == 11 && !s.won) {
				s.won = 1;
				nk->centred(68, 1, "2048! WELL DONE, KEEP GOING", RED, BACK);
			}
		add_tile();
	}
	s.best = *nk->best;
	keep();
	nk->wait(600);
	nk->box(20, 142, 200, 104, 0, BOARD, 0);
	nk->box(24, 146, 192, 96, 12, DARK, BOARD);
	nk->centred(162, 3, "GAME OVER", WHITE, DARK);
	nk->centred(196, 2, "OK: AGAIN", WHITE, DARK);
	nk->centred(218, 2, "RED KEY: MENU", WHITE, DARK);
	nk->forget_keys();
	while ((k = nk->wait_key()) != K_OK && k != K_0 + 5)
		if (k == K_END || k == K_BACK)
			return;
	goto again;
}
