/* Mines: open every square that has no mine. Each level has more of them. */
#include "../nk.h"

static const struct nk *nk;

enum { COLS = 10, ROWS = 12, CELL = 24, TOP = 32, MINE = 0x10, OPEN = 0x20, FLAG = 0x40,
       BAR = 0x2945, HID = 0x5BF1, HID2 = 0x4B4E, SEEN = 0xEF5C, SEEN2 = 0xE71B, WHITE = 0xFFFF, GOLD = 0xFE60,
       RED = 0xE8E4, PANEL = 0x2A6B };

static struct {
	uint8_t version, level, at, laid;
	uint8_t cell[ROWS * COLS];      /* neighbours with mines, and the bits above */
} s;

static const uint16_t inks[9] = { 0, 0x23BD, 0x2C48, 0xD8E4, 0x4012, 0x8800, 0x0451, 0x0000, 0x7BEF };

static uint32_t mines(void) { return 8 + 2 * s.level > 34 ? 34 : 8 + 2 * s.level; }

static void draw(uint32_t i)
{
	uint32_t c = s.cell[i], row = i / COLS, col = i % COLS, x = col * CELL, y = TOP + row * CELL;
	uint32_t odd = (row + col) & 1, back = c & OPEN ? odd ? SEEN : SEEN2 : odd ? HID : HID2;
	char t[2] = { 0, 0 };

	nk->box(x, y, CELL, CELL, 0, i == s.at ? GOLD : back, 0);
	if (i == s.at)
		nk->box(x + 3, y + 3, CELL - 6, CELL - 6, 3, back, GOLD);
	if (c & OPEN) {
		if (c & MINE) {
			nk->box(x + 5, y + 5, 14, 14, 7, 0, back);
		} else if (c & 15) {
			t[0] = '0' + (c & 15);
			nk->text(x + 7, y + 5, 2, t, inks[c & 15], back);
		}
	} else if (c & FLAG) {
		nk->box(x + 8, y + 5, 2, 14, 0, WHITE, 0);
		nk->box(x + 10, y + 5, 8, 7, 2, RED, back);
	}
}

static void bar(void)
{
	uint32_t i, flags = 0;

	for (i = 0; i < ROWS * COLS; i++)
		flags += !!(s.cell[i] & FLAG);
	nk->text(8, 9, 2, "LEVEL", WHITE, BAR);
	nk->number(74, 9, 2, s.level, 2, ' ', GOLD, BAR);
	nk->text(130, 9, 2, "LEFT", WHITE, BAR);
	nk->number(184, 9, 2, mines() > flags ? mines() - flags : 0, 2, ' ', GOLD, BAR);
}


static void open(uint32_t i)
{
	/* a list instead of calling itself: the stack is small */
	static uint8_t todo[ROWS * COLS];
	uint32_t n = 1;

	todo[0] = i;
	while (n) {
		int c = todo[--n], row = c / COLS, col = c % COLS, a, b;

		if (s.cell[c] & (OPEN | FLAG))
			continue;
		s.cell[c] |= OPEN;
		draw(c);
		if (s.cell[c] & 0x1F)
			continue;
		for (a = -1; a <= 1; a++)
			for (b = -1; b <= 1; b++) {
				int r = row + a, q = col + b, d = r * COLS + q;

				if (r >= 0 && r < ROWS && q >= 0 && q < COLS && !(s.cell[d] & (OPEN | FLAG)) &&
				    n < sizeof(todo)) {
					uint32_t j;

					for (j = 0; j < n && todo[j] != d; j++)
						;
					if (j == n)
						todo[n++] = d;
				}
			}
	}
}

static void around(uint32_t i, int how)
{
	int row = i / COLS, col = i % COLS, a, b;

	for (a = -1; a <= 1; a++)
		for (b = -1; b <= 1; b++) {
			int r = row + a, q = col + b;

			if (r >= 0 && r < ROWS && q >= 0 && q < COLS && (a || b)) {
				if (how)
					open(r * COLS + q);
				else
					s.cell[r * COLS + q]++;
			}
		}
}

/* The first square and those around it stay free of mines. */
static void lay(void)
{
	uint32_t n = mines();

	while (n) {
		uint32_t i = nk->random() & 127;
		int dr = (int)(i / COLS) - s.at / COLS, dc = (int)(i % COLS) - s.at % COLS;

		if (i >= ROWS * COLS || (s.cell[i] & MINE) || (dr * dr <= 1 && dc * dc <= 1))
			continue;
		s.cell[i] |= MINE;
		around(i, 0);
		n--;
	}
	s.laid = 1;
}

static void clear_field(void)
{
	uint32_t i;

	for (i = 0; i < ROWS * COLS; i++)
		s.cell[i] = 0;
	s.laid = 0;
	s.at = 5 * COLS + 5;
}

static void draw_all(void)
{
	uint32_t i;

	nk->box(0, 0, 240, TOP, 0, BAR, 0);
	bar();
	for (i = 0; i < ROWS * COLS; i++)
		draw(i);
}

static int message(const char *a, const char *b)
{
	int k;

	nk->box(20, 126, 200, 76, 12, PANEL, 0);
	nk->centred(138, 3, a, GOLD, PANEL);
	nk->centred(174, 2, b, WHITE, PANEL);
	nk->forget_keys();
	do
		k = nk->wait_key();
	while (k != K_OK && k != K_0 + 5 && k != K_END && k != K_BACK);
	return k == K_OK || k == K_0 + 5;
}

void app(const struct nk *n)
{
	uint32_t i, first = 1;
	int k;

	nk = n;
	if (!nk->load(&s, sizeof(s)) || s.version != 1 || !s.level || s.at >= ROWS * COLS) {
		s.version = s.level = 1;
		clear_field();
	}
	draw_all();
	if (!s.laid && s.level == 1) {
		nk->box(20, 206, 200, 62, 10, PANEL, HID);
		nk->centred(218, 2, "OK: OPEN", WHITE, PANEL);
		nk->centred(242, 2, "*: FLAG", WHITE, PANEL);
	} else {
		first = 0;
	}
	for (;;) {
		uint32_t at = s.at, left = 0, boom = 0;

		k = nk->wait_key();
		if (k == K_END || k == K_BACK)
			break;
		if (first) {
			first = 0;
			draw_all();
		}
		if (k == K_UP || k == K_0 + 2)
			s.at = at >= COLS ? at - COLS : at + (ROWS - 1) * COLS;
		if (k == K_DOWN || k == K_0 + 8)
			s.at = at + COLS < ROWS * COLS ? at + COLS : at - (ROWS - 1) * COLS;
		if (k == K_LEFT || k == K_0 + 4)
			s.at = at % COLS ? at - 1 : at + COLS - 1;
		if (k == K_RIGHT || k == K_0 + 6)
			s.at = at % COLS < COLS - 1 ? at + 1 : at - COLS + 1;
		if (k == K_STAR || k == K_HASH || k == K_0) {
			if (!(s.cell[at] & OPEN))
				s.cell[at] ^= FLAG;
			bar();
		}
		if ((k == K_OK || k == K_0 + 5) && !(s.cell[at] & FLAG)) {
			if (!s.laid)
				lay();
			open(at);
		}
		if (s.at != at)
			draw(at);
		draw(s.at);
		for (i = 0; i < ROWS * COLS; i++) {
			if ((s.cell[i] & (OPEN | MINE)) == (OPEN | MINE))
				boom = 1;
			if (!(s.cell[i] & (OPEN | MINE)))
				left++;
		}
		if (boom) {
			for (i = 0; i < ROWS * COLS; i++)
				if (s.cell[i] & MINE) {
					s.cell[i] = (s.cell[i] & ~FLAG) | OPEN;
					draw(i);
				}
			nk->wait(900);
			clear_field();
			nk->save(&s, sizeof(s));
			if (!message("BOOM", "OK: AGAIN"))
				return;
			draw_all();
		} else if (!left) {
			nk->wait(500);
			if (s.level < 99)
				s.level++;
			if (*nk->best < s.level)
				*nk->best = s.level;
			clear_field();
			nk->save(&s, sizeof(s));
			if (!message("CLEARED", "OK: NEXT LEVEL"))
				return;
			draw_all();
		}
	}
	nk->save(&s, sizeof(s));
}
