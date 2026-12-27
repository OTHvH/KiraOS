/* Converts lengths, weights, temperatures and money. The money rate is typed in. */
#include "ui.h"

enum { KINDS = 8, MONEY = 7 };

static const char names[KINDS][2][10] = {
	{ "km", "miles" }, { "metres", "feet" }, { "cm", "inches" }, { "kg", "pounds" },
	{ "litres", "gallons" }, { "Celsius", "Fahr." }, { "km/h", "mph" }, { "euro", "other" } };
/* how much of the second is one of the first, in millionths */
static const uint32_t rates[KINDS] = { 621371, 3280840, 393701, 2204623, 264172, 1800000, 621371, 0 };

static struct {
	uint8_t version, kind, back, point;
	uint32_t rate;                  /* money, in thousandths */
	int64_t value;                  /* thousandths */
} s;

static int asking;                      /* typing the money rate */

static char *number(char *p, int64_t v, int point)
{
	uint32_t part;
	int places;

	if (v < 0) {
		*p++ = '-';
		v = -v;
	}
	p = digits(p, v / 1000, 1);
	part = v % 1000;
	places = point < 0 ? (part % 10 ? 3 : part % 100 ? 2 : part ? 1 : 0) : point - 1;
	if (places > 0 || point == 1)
		*p++ = '.';
	if (places > 0) {
		digits(p, part, 3);
		p += places;
	}
	*p = 0;
	return p;
}

static int64_t convert(void)
{
	int64_t v = s.value, r = s.kind == MONEY ? (int64_t)s.rate * 1000 : rates[s.kind];

	if (s.kind == 5)
		return s.back ? (v - 32000) * 5 / 9 : v * 9 / 5 + 32000;
	if (!r)
		return 0;
	return s.back ? (v * 1000000 + r / 2) / r : (v * r + 500000) / 1000000;
}

static void field(uint32_t y, const char *unit, int64_t v, int point, int typing)
{
	char t[24];
	uint32_t w;

	number(t, v, point);
	nk->box(8, y, 224, 64, 12, PANEL, BACK);
	nk->put(1, 20, y + 6, unit, QUIET, PANEL);
	w = nk->width(0, t);
	nk->put(0, w < 200 ? 220 - w : 14, y + 27, t, typing ? INK : ACCENT, PANEL);
}

static void draw(void)
{
	if (asking) {
		field(60, "1 euro is how many?", s.value, s.point, 1);
		return;
	}
	field(60, names[s.kind][s.back], s.value, s.point, 1);
	field(140, names[s.kind][!s.back], convert(), -1, 0);
}

static void frame(void)
{
	page(asking ? "Money rate" : "Converter", asking ? "OK: keep" : "< > other units");
	if (!asking) {
		mid(1, 214, "UP, DOWN: swap", QUIET, BACK);
		mid(1, 236, "*: point   #: clear", QUIET, BACK);
		if (s.kind == MONEY)
			mid(1, 258, "OK: set the rate", QUIET, BACK);
	}
	draw();
}

void app(const struct nk *n)
{
	int k, digit;

	nk = n;
	if (!nk->load(&s, sizeof(s)) || s.version != 1 || s.kind >= KINDS) {
		s.version = 1;
		s.kind = s.back = s.point = 0;
		s.rate = 1000;
		s.value = 1000;
	}
	frame();
	for (;;) {
		k = nk->wait_key();
		digit = k - K_0;
		if (k == K_END)
			break;
		if (digit >= 0 && digit <= 9) {
			if (!s.point) {
				if (s.value < 100000000LL)
					s.value = s.value * 10 + digit * 1000;
			} else if (s.point < 4) {
				s.value += digit * (s.point == 1 ? 100 : s.point == 2 ? 10 : 1);
				s.point++;
			}
		} else if (k == K_STAR) {
			if (!s.point)
				s.point = 1;
		} else if (k == K_HASH || (k == K_BACK && s.value)) {
			s.value = s.point = 0;
		} else if (k == K_BACK && !asking) {
			break;
		} else if (asking && (k == K_OK || k == K_BACK)) {
			if (k == K_OK && s.value)
				s.rate = s.value;
			asking = 0;
			s.value = 1000;
			s.point = 0;
			frame();
			continue;
		} else if (asking) {
			continue;
		} else if (k == K_LSOFT || k == K_RSOFT) {      /* copy the result */
			number(nk->clip, convert(), -1);
			clear(214, 20);
			mid(1, 214, "Copied for Notes", ACCENT, BACK);
			nk->wait(700);
			frame();
			continue;
		} else if (k == K_LEFT || k == K_RIGHT) {
			s.kind = (s.kind + (k == K_LEFT ? KINDS - 1 : 1)) % KINDS;
			frame();
			continue;
		} else if (k == K_UP || k == K_DOWN) {
			s.back ^= 1;
		} else if (k == K_OK && s.kind == MONEY) {
			asking = 1;
			s.value = s.point = 0;
			frame();
			continue;
		}
		draw();
	}
	if (!asking)
		nk->save(&s, sizeof(s));
}
