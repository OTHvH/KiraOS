/* A calculator. Numbers are kept in thousandths, so it has three decimals. */
#include "ui.h"

#define LIMIT 9999999999LL              /* 9,999,999.999: products fit in 64 bits */

enum { START, FIRST, WAIT, SECOND, DONE };      /* what is on the screen */

static struct {
	uint8_t version, state;
	char sign;
	uint8_t point;                  /* 0 = no point, 1 = point, 2.. = decimals + 1 */
	int32_t spare;
	int64_t a, b;
} s;

static int error;
static char t[40];

static char *write_number(char *p, int64_t v, int point)
{
	uint32_t whole, part;
	int places;

	if (v < 0) {
		*p++ = '-';
		v = -v;
	}
	whole = v / 1000;
	part = v % 1000;
	p = digits(p, whole, 1);
	if (point < 0)
		places = part % 10 ? 3 : part % 100 ? 2 : part ? 1 : 0;
	else
		places = point - 1;
	if (places > 0 || point == 1)
		*p++ = '.';
	if (places > 0) {
		digits(p, part, 3);
		p += places;
	}
	*p = 0;
	return p;
}

/* Text that ends at the right side of the display */
static void line(uint32_t font, uint32_t y, uint32_t h, const char *text, uint32_t colour)
{
	uint32_t w = nk->width(font, text);

	nk->box(14, y, 212, h, 0, PANEL, 0);
	nk->put(font, w < 208 ? 222 - w : 14, y, text, colour, PANEL);
}

static void show(void)
{
	char *p = t;

	*p = 0;
	if (s.state >= WAIT) {
		p = write_number(p, s.a, -1);
		*p++ = ' ';
		*p++ = s.sign == '*' ? 'x' : s.sign;
		*p = 0;
	}
	line(1, 44, 20, s.state == DONE ? "=" : t, QUIET);
	p = t;
	*p = 0;
	if (error)
		line(1, 72, 32, "Not possible", nk->look[L_WARNING]);
	else {
		if (s.state != WAIT)
			write_number(t, s.b, s.state == DONE ? -1 : s.point);
		else            /* nothing typed yet: a line to type on */
			t[0] = '_', t[1] = 0;
		line(0, 70, 32, t, s.state == WAIT ? QUIET : INK);
	}
}

static void work_out(void)
{
	int64_t r = s.b;

	if (s.sign == '+')
		r = s.a + s.b;
	if (s.sign == '-')
		r = s.a - s.b;
	if (s.sign == '*')
		r = s.a / 1000 * s.b + s.a % 1000 * s.b / 1000;
	if (s.sign == '/') {
		if (!s.b)
			error = 1;
		else
			r = s.a * 1000 / s.b;
	}
	if (r > LIMIT || r < -LIMIT)
		error = 1;
	s.b = r;
	s.state = DONE;
}

static void empty(void)
{
	s.version = 1;
	s.state = START;
	s.sign = s.point = 0;
	s.a = s.b = 0;
	error = 0;
}

static void draw_keys(void)
{
	static const char labels[] = "123456789.0C", signs[] = "+x-/", keys[] = "$>%<";
	uint32_t i;

	page("Calculator", "OK: =   BACK: delete");
	nk->box(6, 38, 228, 70, 12, PANEL, BACK);
	for (i = 0; i < 16; i++) {
		int sign = i > 11;
		uint32_t x = sign ? 182 : 6 + i % 3 * 58, y = 114 + (sign ? i - 12 : i / 3) * 45;
		uint32_t c = sign ? ACCENT : i == 11 ? nk->look[L_CHOSEN] : PANEL, ink = sign ? ON_ACC : INK;
		char l[2] = { sign ? signs[i - 12] : labels[i], 0 };

		nk->box(x, y, 52, 40, 10, c, BACK);
		if (sign) {
			char a[2] = { keys[i - 12], 0 };

			nk->text(x + 8, y + 13, 2, a, ink, c);
			nk->put(0, x + 28, y + 4, l, ink, c);
		} else {
			nk->put(0, x + (52 - nk->width(0, l)) / 2, y + 4, l, ink, c);
		}
	}
}

void app(const struct nk *n)
{
	nk = n;
	if (!nk->load(&s, sizeof(s)) || s.version != 1)
		empty();
	draw_keys();
	for (;;) {
		int k, digit, typing;
		char sign = 0;

		show();
		k = nk->wait_key();
		if (k == K_END || (k == K_BACK && (s.state == START || s.state == DONE)))
			break;
		if (error || k == K_HASH) {
			empty();
			continue;
		}
		if (k == K_LSOFT || k == K_RSOFT) {     /* copy the number */
			write_number(nk->clip, s.state == WAIT ? s.a : s.b, -1);
			line(1, 44, 20, "Copied for Notes", ACCENT);
			nk->wait(700);
			continue;
		}
		digit = k - K_0;
		typing = s.state == FIRST || s.state == SECOND;
		if ((digit >= 0 && digit <= 9) || k == K_STAR) {
			if (!typing) {
				s.state = s.state == WAIT ? SECOND : FIRST;
				s.b = 0;
				s.point = 0;
			}
			if (k == K_STAR) {
				if (!s.point)
					s.point = 1;
			} else if (!s.point) {
				if (s.b < 1000000000LL)
					s.b = s.b * 10 + digit * 1000;
			} else if (s.point < 4) {
				s.b += digit * (s.point == 1 ? 100 : s.point == 2 ? 10 : 1);
				s.point++;
			}
			continue;
		}
		if (k == K_BACK) {
			if (s.state == WAIT) {          /* take the sign back */
				s.state = FIRST;
				s.b = s.a;
				s.point = s.b % 10 ? 4 : s.b % 100 ? 3 : s.b % 1000 ? 2 : 0;
			} else if (s.point > 1) {
				s.point--;
				s.b -= s.b % (s.point == 3 ? 10 : s.point == 2 ? 100 : 1000);
			} else if (s.point) {
				s.point = 0;
			} else {
				s.b = s.b / 10000 * 1000;
				if (!s.b)
					s.state = s.state == SECOND ? WAIT : START;
			}
			continue;
		}
		if (k == K_UP)
			sign = '+';
		if (k == K_DOWN)
			sign = '-';
		if (k == K_RIGHT)
			sign = '*';
		if (k == K_LEFT)
			sign = '/';
		/* OK without a second number waits for it. */
		if (s.state == SECOND && (sign || k == K_OK || k == K_CALL))
			work_out();
		if (sign && !error) {
			if (s.state != WAIT)
				s.a = s.b;
			s.sign = sign;
			s.state = WAIT;
			s.b = 0;
			s.point = 0;
		}
	}
	if (!error)
		nk->save(&s, sizeof(s));
}
