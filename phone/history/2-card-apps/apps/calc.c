/* A calculator. Numbers are kept in thousandths, so it has three decimals. */
#include "../nk.h"

static const struct nk *nk;

enum { BACK = 0x0884, SHOW = 0x192B, KEY = 0x2A2E, SIGN = 0x3C5B, WHITE = 0xFFFF, PALE = 0x9D76, GOLD = 0xFE60 };
#define LIMIT 9999999999LL              /* 9,999,999.999: products fit in 64 bits */

static int64_t value, memory;
static int decimals, typing, error;
static char sign;

/* Writes a number at the end of a 14-letter line. */
static void show_number(uint32_t y, int64_t v, int places, uint32_t colour)
{
	char t[15];
	int i = 14, k, minus = v < 0;
	uint32_t whole, part;

	if (minus)
		v = -v;
	whole = v / 1000;
	part = v % 1000;
	t[14] = 0;
	if (places < 0) {               /* as many as needed */
		places = part % 10 ? 3 : part % 100 ? 2 : part ? 1 : 0;
	}
	for (k = 3; k; k--) {
		if (k <= places)
			t[--i] = '0' + part % 10;
		part /= 10;
	}
	if (places)
		t[--i] = '.';
	do {
		t[--i] = '0' + whole % 10;
		whole /= 10;
	} while (whole);
	if (minus)
		t[--i] = '-';
	while (i)
		t[--i] = ' ';
	nk->text(56, y, 2, t, colour, SHOW);
}

static void show(void)
{
	char s[2] = { ' ', 0 };

	s[0] = sign ? sign : ' ';
	nk->text(20, 26, 2, s, GOLD, SHOW);
	if (sign)
		show_number(26, memory, -1, PALE);
	else
		nk->box(56, 26, 166, 14, 0, SHOW, 0);
	if (error)
		nk->text(56, 56, 2, "     NOT VALID", 0xFB2C, SHOW);
	else
		show_number(56, value, typing ? decimals : -1, WHITE);
}

static void work_out(void)
{
	int64_t r = value;

	if (sign == '+')
		r = memory + value;
	if (sign == '-')
		r = memory - value;
	if (sign == '*')
		r = memory / 1000 * value + memory % 1000 * value / 1000;
	if (sign == '/') {
		if (!value)
			error = 1;
		else
			r = memory * 1000 / value;
	}
	if (r > LIMIT || r < -LIMIT)
		error = 1;
	value = r;
	sign = 0;
	typing = 0;
}

void app(const struct nk *n)
{
	static const char labels[] = "123456789.0C";
	uint32_t i;

	nk = n;
	nk->box(0, 0, 240, 320, 0, BACK, 0);
	nk->box(6, 10, 228, 76, 12, SHOW, BACK);
	for (i = 0; i < 12; i++) {
		uint32_t x = 8 + i % 3 * 56, y = 96 + i / 3 * 44, c = i == 11 ? 0xA9A6 : KEY;
		char t[2] = { labels[i], 0 };

		nk->box(x, y, 52, 40, 10, c, BACK);
		nk->text(x + 18, y + 9, 3, t, WHITE, c);
	}
	for (i = 0; i < 4; i++) {
		static const char signs[] = "+*-/", keys[] = "$>%<";
		char t[2] = { signs[i], 0 }, a[2] = { keys[i], 0 };

		nk->box(178, 96 + i * 44, 54, 40, 10, SIGN, BACK);
		nk->text(186, 109 + i * 44, 2, a, PALE, SIGN);
		nk->text(208, 105 + i * 44, 3, t, WHITE, SIGN);
	}
	nk->centred(278, 2, "OK: =   *: POINT", PALE, BACK);
	nk->centred(300, 2, "#: CLEAR  BACK: DEL", PALE, BACK);
	value = memory = 0;
	decimals = typing = error = 0;
	sign = 0;
	for (;;) {
		int k, digit;
		char next = 0;

		show();
		k = nk->wait_key();
		if (k == K_END)
			return;
		if (k == K_HASH || error) {
			value = memory = 0;
			decimals = typing = error = 0;
			sign = 0;
			if (k == K_HASH)
				continue;
		}
		digit = k - K_0;
		if ((digit >= 0 && digit <= 9) || k == K_STAR) {
			if (!typing) {
				value = 0;
				decimals = 0;
				typing = 1;
			}
			if (k == K_STAR) {
				if (!decimals)
					decimals = 4;   /* a point, no decimals yet */
			} else if (!decimals) {
				if (value < 1000000000LL)
					value = value * 10 + digit * 1000;
			} else if (decimals != 3) {
				decimals = decimals == 4 ? 1 : decimals + 1;
				value += digit * (decimals == 1 ? 100 : decimals == 2 ? 10 : 1);
			}
			if (decimals == 4) {
				show_number(56, value, 0, WHITE);
				nk->text(222, 56, 1, ".", GOLD, SHOW);
				do
					k = nk->wait_key();
				while (k == K_STAR);
				digit = k - K_0;
				if (k == K_END)
					return;
				if (digit >= 0 && digit <= 9) {
					decimals = 1;
					value += digit * 100;
					continue;
				}
				decimals = 0;
				if (k == K_BACK)
					continue;
			} else {
				continue;
			}
		}
		if (k == K_BACK && !typing)
			return;
		if (k == K_BACK) {
			if (decimals) {
				decimals--;
				value -= value % (decimals == 2 ? 10 : decimals == 1 ? 100 : 1000);
			} else {
				value = value / 10000 * 1000;
				typing = value != 0;
			}
			continue;
		}
		if (k == K_UP)
			next = '+';
		if (k == K_DOWN)
			next = '-';
		if (k == K_RIGHT)
			next = '*';
		if (k == K_LEFT)
			next = '/';
		if (k == K_HASH) {
			value = memory = 0;
			typing = 0;
			sign = 0;
		}
		if (next || k == K_OK || k == K_CALL) {
			if (sign && (typing || !next))
				work_out();
			if (next && !error) {
				if (!sign)
					memory = value;
				sign = next;
				typing = 0;
			}
		}
	}
}
