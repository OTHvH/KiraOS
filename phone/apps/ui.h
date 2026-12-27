/* Small helpers for apps that follow the chosen look. */
#include "../nk.h"

static const struct nk *nk;

#define BACK     (nk->look[L_BACK])
#define INK      (nk->look[L_TEXT])
#define QUIET    (nk->look[L_QUIET])
#define ACCENT   (nk->look[L_ACCENT])
#define PANEL    (nk->look[L_PANEL])
#define ON_ACC   (nk->look[L_ON_ACCENT])

static inline void mid(uint32_t font, uint32_t y, const char *t, uint32_t colour, uint32_t back)
{
	nk->put(font, (240 - nk->width(font, t)) / 2, y, t, colour, back);
}

static inline void clear(uint32_t y, uint32_t h) { nk->box(0, y, 240, h, 0, BACK, 0); }

/* An empty screen with a title, and what the keys do at the bottom */
static inline void page(const char *title, const char *keys)
{
	clear(0, 320);
	mid(0, 4, title, INK, BACK);
	mid(1, 298, keys, ACCENT, BACK);
}

static inline int leaving(int k) { return k == K_END || k == K_BACK; }

/* Digits of v, at least n of them. Returns the place after them. */
static inline char *digits(char *t, uint32_t v, int n)
{
	char d[10];
	int i = 0;

	do {
		d[i++] = '0' + v % 10;
		v /= 10;
	} while (v);
	while (i < n)
		d[i++] = '0';
	while (i)
		*t++ = d[--i];
	*t = 0;
	return t;
}
