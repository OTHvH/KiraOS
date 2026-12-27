/* Paint: 24 by 24 squares in 16 colours. The picture is kept. */
#include "ui.h"

enum { N = 24, CELL = 10, TOP = 34 };

static const uint16_t paints[16] = { 0xFFFF, 0x0000, 0xC618, 0x7BEF, 0xF9E7, 0xFC60, 0xFE60, 0x3DA6,
                                     0x9772, 0x05BF, 0x2B7F, 0x7A5F, 0xF33A, 0xFDB8, 0x9244, 0x0A2A };

static struct {
	uint8_t version, x, y, ink;
	uint8_t dots[N * N / 2];
} s;

static int down;                        /* the pen stays on the paper */

static uint32_t dot(uint32_t x, uint32_t y)
{
	uint32_t i = y * N + x;

	return s.dots[i >> 1] >> (i & 1 ? 0 : 4) & 15;
}

static void draw_dot(uint32_t x, uint32_t y)
{
	uint32_t c = paints[dot(x, y)];

	nk->box(x * CELL, TOP + y * CELL, CELL, CELL, 0, c, 0);
	if (x == s.x && y == s.y) {
		nk->box(x * CELL, TOP + y * CELL, CELL, CELL, 3, 0x0000, 0xFFFF);
		nk->box(x * CELL + 2, TOP + y * CELL + 2, CELL - 4, CELL - 4, 0, down ? paints[s.ink] : c, 0);
	}
}

static void set(uint32_t v)
{
	uint32_t i = s.y * N + s.x;

	s.dots[i >> 1] = i & 1 ? (s.dots[i >> 1] & 0xF0) | v : (s.dots[i >> 1] & 15) | v << 4;
}

static void show_inks(void)
{
	uint32_t i;

	for (i = 0; i < 16; i++) {
		nk->box(i * 15, 4, 15, 26, 4, i == s.ink ? ACCENT : BACK, BACK);
		nk->box(i * 15 + 2, 8, 11, 18, 3, paints[i], i == s.ink ? ACCENT : BACK);
	}
}

void app(const struct nk *n)
{
	uint32_t i;
	int k;

	nk = n;
	if (!nk->load(&s, sizeof(s)) || s.version != 1 || s.x >= N || s.y >= N) {
		for (i = 0; i < sizeof(s); i++)
			((char *)&s)[i] = 0;
		s.version = s.ink = 1;
		s.x = s.y = N / 2;
	}
	clear(0, 320);
	show_inks();
	for (i = 0; i < N * N; i++)
		draw_dot(i % N, i / N);
	nk->put(1, 4, 276, "OK dot   5 pen down", QUIET, BACK);
	nk->put(1, 4, 298, "* # colour   0 rub out", QUIET, BACK);
	for (;;) {
		uint32_t x = s.x, y = s.y;

		k = nk->wait_key();
		if (leaving(k))
			break;
		if (k == K_STAR || k == K_HASH) {
			s.ink = (s.ink + (k == K_STAR ? 15 : 1)) & 15;
			show_inks();
		}
		if (k == K_UP || k == K_0 + 2)
			s.y = y ? y - 1 : N - 1;
		if (k == K_DOWN || k == K_0 + 8)
			s.y = y + 1 < N ? y + 1 : 0;
		if (k == K_LEFT || k == K_0 + 4)
			s.x = x ? x - 1 : N - 1;
		if (k == K_RIGHT || k == K_0 + 6)
			s.x = x + 1 < N ? x + 1 : 0;
		if (k == K_0 + 5)
			down = !down;
		if (k == K_OK || down)
			set(s.ink);
		if (k == K_0)
			set(0);
		if (x != s.x || y != s.y)
			draw_dot(x, y);
		draw_dot(s.x, s.y);
	}
	nk->save(&s, sizeof(s));
}
