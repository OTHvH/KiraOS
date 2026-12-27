/* The PIN of the phone: four digits that the lock asks for. The system opens this
 * app when the phone is locked (H_UNLOCK is 2 then); opened from the menu it sets the
 * PIN, changes it, turns it off, or chooses after how many minutes the phone asks.
 *
 * On the card: 4 bytes, the low half from the PIN, the high half the minutes; 8 bytes
 * when there is no PIN. The system reads only the minutes. (Version 9.0 kept 4 bytes
 * that all came from the PIN, and always 30 minutes.) */
#include "ui.h"

enum { DOT = 24, GAP = 44, DOTS_Y = 126, TRIES = 5, REST = 30 };
enum { SHEET = 184, STEP = 17 };        /* the sheet that comes up over the picture */
enum { ENDED = -1 };
enum { MINUTES = 30 };

static uint32_t mixed(uint32_t pin) { return (pin + 0x51ED) * 0x9E3779B1u; }

/* ---- The pictures of the look ------------------------------------------------ */

static uint32_t locked_picture;         /* sectors in the look file; 0 = none */
static uint16_t some[256];

static uint32_t word(uint32_t at) { return some[at / 2] | (uint32_t)some[at / 2 + 1] << 16; }

static void find_picture(void)
{
	uint32_t other;

	locked_picture = 0;
	if (!nk->look_read(0, some))
		return;
	other = word(52);
	if (other && some[28] != nk->phone(S_MODE) && !nk->look_read(other, some))
		return;
	locked_picture = word(88);
}

/* The rows y to y + h - 1 of a picture */
static void rows(uint32_t first, uint32_t y, uint32_t h)
{
	uint32_t p = y * 240, left = h * 240, n;

	if (!first) {
		clear(y, h);
		return;
	}
	nk->window(0, y, 240, h);
	first += p >> 8;
	p &= 255;
	while (left) {
		n = 256 - p < left ? 256 - p : left;
		if (!nk->look_read(first++, some))
			return;
		nk->row(some + p, n);
		left -= n;
		p = 0;
	}
}

/* ---- The four dots ----------------------------------------------------------- */

static uint32_t dots_y, dots_back;
static int dots_aside;

static void dot(uint32_t i, uint32_t full, uint32_t size)
{
	uint32_t x = 120 - (3 * GAP + DOT) / 2 + i * GAP + dots_aside, less = (DOT - size) / 2, a;
	int u, v;

	nk->box(x, dots_y, DOT, DOT, 0, dots_back, 0);
	if (full) {
		nk->box(x + less, dots_y + less, size, size, size / 2, ACCENT, dots_back);
		return;
	}
	nk->window(x, dots_y, DOT, DOT);
	for (v = 1 - DOT; v < DOT; v += 2)
		for (u = 1 - DOT; u < DOT; u += 2) {
			a = nk->cover(u * u + v * v, DOT);
			nk->pixel(nk->mix(dots_back, QUIET, a - nk->cover(u * u + v * v, DOT - 4)));
		}
}

static void all_dots(uint32_t full)
{
	uint32_t i;

	for (i = 0; i < 4; i++)
		dot(i, full, DOT);
}

/* The wrong ones shake their heads */
static void shake(void)
{
	static const int8_t way[] = { -8, 8, -6, 6, -3, 0 };
	uint32_t i;

	for (i = 0; i < sizeof(way); i++) {
		nk->box(20, dots_y, 200, DOT, 0, dots_back, 0);
		dots_aside = way[i];
		all_dots(i < sizeof(way) - 1);
		nk->wait(40);
	}
}

/* Four digits, or ENDED. The dots are there already. */
static int four(void)
{
	uint32_t n = 0, pin = 0;
	int k;

	for (;;) {
		k = nk->wait_key();
		if (k == K_END)
			return ENDED;
		if (k == K_BACK || k == K_RSOFT) {
			if (!n)
				return ENDED;
			dot(--n, 0, DOT);
			pin /= 10;
		} else if (k >= K_0 && k <= K_9) {
			pin = pin * 10 + k - K_0;
			dot(n, 1, DOT / 2);
			nk->wait(25);
			dot(n++, 1, DOT);
			if (n == 4) {
				nk->wait(150);          /* the last dot is seen too */
				return pin;
			}
		}
	}
}

/* ---- The lock ---------------------------------------------------------------- */

static void sheet_line(uint32_t y, const char *t, uint32_t colour)
{
	nk->box(0, y, 240, 22, 0, PANEL, 0);
	mid(1, y, t, colour, PANEL);
}

static void sheet_up(void)
{
	uint32_t y;

	for (y = 320 - STEP; y >= SHEET; y -= STEP) {
		nk->box(0, y, 240, 3, 0, ACCENT, 0);
		nk->box(0, y + 3, 240, y + 3 + STEP < 320 ? STEP : 317 - y, 0, PANEL, 0);
		nk->wait(16);
	}
}

/* Goes down again, and the picture comes from the top */
static void sheet_down(uint32_t picture)
{
	uint32_t y;

	if (picture != locked_picture)
		for (y = 0; y < SHEET; y += 23) {
			rows(picture, y, 23);
			nk->wait(8);
		}
	for (y = SHEET; y < 320; y += STEP) {
		if (y + STEP < 320) {
			nk->box(0, y + STEP, 240, 3, 0, ACCENT, 0);
			rows(picture, y, STEP);
		} else {
			rows(picture, y, 320 - y);
		}
		nk->wait(16);
	}
}

/* After some wrong ones it takes a break. 0 = left */
static int rest(void)
{
	uint32_t since = nk->ms(), left;
	static const char next[] = "Next try in ";
	char t[24], *p;
	int k;

	for (k = 0; k < 12; k++)
		t[k] = next[k];
	nk->box(0, SHEET + 3, 240, 317 - SHEET, 0, PANEL, 0);
	sheet_line(SHEET + 30, "Too many wrong PINs", INK);
	sheet_line(292, "BACK: lock screen", QUIET);
	while ((left = (nk->ms() - since) / 1000) < REST) {
		p = digits(t + 12, REST - left, 1);
		*p++ = ' ';
		*p++ = 's';
		*p = 0;
		sheet_line(SHEET + 62, t, ACCENT);
		k = nk->phone(S_WAIT);
		if (leaving(k))
			return 0;
	}
	nk->home[H_WRONG] = 0;
	nk->box(0, SHEET + 3, 240, 317 - SHEET, 0, PANEL, 0);
	return 1;
}

static int same_pin(uint32_t pin, uint32_t kept) { return !((mixed(pin) ^ kept) & 0xFFFF); }

/* The lock picture, and over it the question. 1 = the right PIN was typed */
static int unlock(uint32_t kept)
{
	const char *what = "Type your PIN";
	uint32_t colour = INK;
	int pin, right = 0;

	find_picture();
	rows(locked_picture, 0, 320);
	nk->wait(1);
	sheet_up();
	dots_back = PANEL;
	dots_y = SHEET + 56;
	for (;;) {
		if (nk->home[H_WRONG] >= TRIES && !rest())
			break;
		sheet_line(SHEET + 20, what, colour);
		sheet_line(292, "BACK: delete", QUIET);
		all_dots(0);
		pin = four();
		if (pin == ENDED)
			break;
		if (same_pin(pin, kept)) {
			nk->home[H_WRONG] = 0;
			nk->home[H_TYPED] = 1;
			right = 1;
			break;
		}
		nk->home[H_WRONG]++;
		what = "Wrong PIN. Try again.";
		colour = ACCENT;
		sheet_line(SHEET + 20, what, colour);
		shake();
	}
	sheet_down(right ? nk->look_parts[3] : locked_picture);
	return right;
}

/* ---- In the menu ------------------------------------------------------------- */

static void say(uint32_t y, const char *t, uint32_t colour)
{
	clear(y, 24);
	mid(1, y, t, colour, BACK);
}

static int ask(const char *title, const char *what, const char *more)
{
	page(title, "0-9: type   BACK: delete");
	nk->box(20, 96, 200, 84, 18, PANEL, BACK);
	dots_y = DOTS_Y;
	dots_back = PANEL;
	all_dots(0);
	say(58, what, INK);
	say(200, more, ACCENT);
	return four();
}

static int old_one(uint32_t kept)
{
	const char *more = "";
	int pin;

	for (;;) {
		if (nk->home[H_WRONG] >= TRIES)
			return 0;               /* the break is taken at the lock */
		pin = ask("PIN lock", "Type the old PIN", more);
		if (pin == ENDED)
			return 0;
		if (same_pin(pin, kept)) {
			nk->home[H_WRONG] = 0;
			nk->home[H_TYPED] = 1;
			return 1;
		}
		nk->home[H_WRONG]++;
		shake();
		more = "Wrong PIN. Try again.";
	}
}

static int keep(uint32_t v)
{
	if (!nk->save(&v, 4))
		return -1;
	nk->home[H_PIN] = v >> 16;
	return 1;
}

/* The new PIN, twice. 1 = kept */
static int new_one(uint32_t minutes)
{
	const char *more = "";
	int a, b;

	for (;;) {
		a = ask("New PIN", "Choose 4 digits", more);
		if (a == ENDED)
			return 0;
		b = ask("New PIN", "Type it once more", "");
		if (b == ENDED)
			return 0;
		if (a == b)
			break;
		shake();
		more = "Not the same. Again.";
	}
	nk->home[H_TYPED] = 1;
	return keep((mixed(a) & 0xFFFF) | minutes << 16);
}

static void line(uint32_t y, uint32_t h, const char *t, int chosen)
{
	uint32_t back = chosen ? ACCENT : PANEL;

	nk->box(12, y, 216, h, 12, back, BACK);
	mid(1, y + (h - 18) / 2, t, chosen ? ON_ACC : INK, back);
}

static char *add(char *p, const char *t)
{
	while (*t)
		*p++ = *t++;
	*p = 0;
	return p;
}

static void after(char *p, uint32_t minutes)
{
	add(digits(add(p, "After "), minutes, 1), " minutes");
}

enum { TIMES = 6, ROW = 40 };           /* 5, 10 .. 30 minutes */

static void time_line(uint32_t i, int chosen)
{
	char t[24];

	after(t, 5 * i + 5);
	line(48 + i * ROW, ROW - 4, t, chosen);
}

/* How long the phone must be left alone before it asks. 0 = as it was */
static uint32_t choose_time(uint32_t now)
{
	uint32_t i, at = now / 5 - 1;
	int k;

	if (at >= TIMES)
		at = TIMES - 1;
	page("Ask when not used", "OK: choose");
	for (i = 0; i < TIMES; i++)
		time_line(i, i == at);
	for (;;) {
		k = nk->wait_key();
		if (leaving(k) || k == K_RSOFT)
			return 0;
		if (k == K_OK || k == K_LSOFT || k == K_0 + 5)
			return 5 * at + 5;
		i = at;
		if (k == K_DOWN || k == K_0 + 8)
			at = at == TIMES - 1 ? 0 : at + 1;
		else if (k == K_UP || k == K_0 + 2)
			at = at ? at - 1 : TIMES - 1;
		if (i != at) {
			time_line(i, 0);
			time_line(at, 1);
		}
	}
}

enum { NEW, TIME, OFF };

static void menu_line(uint32_t i, int set, uint32_t minutes, int chosen)
{
	char t[24];

	if (i == TIME)
		after(t, minutes);
	line(122 + i * 46, 40, i == NEW ? set ? "Change the PIN" : "Set a PIN" : i == TIME ? t : "Turn the PIN off", chosen);
}

/* A record of version 9.0 gets its minutes */
static uint32_t repaired(uint32_t kept)
{
	uint32_t i, m = kept >> 16;

	if (m && m <= MINUTES && !(m % 5))
		return kept;                    /* one of the times: of this version */
	for (i = 0; i < 10000; i++)
		if (mixed(i) == kept) {
			kept = (kept & 0xFFFF) | MINUTES << 16;
			keep(kept);
			break;
		}
	return kept;
}

void app(const struct nk *n)
{
	uint32_t kept = 0, at = 0, off[2] = { 0, 0 }, i, v;
	const char *news = "";
	int k, set, r;

	nk = n;
	dots_aside = 0;
	set = nk->load(&kept, 4);
	if (set)
		kept = repaired(kept);
	if (nk->home[H_UNLOCK] == 2) {
		/* a card without the PIN: then there is nothing to ask for */
		if (!set)
			nk->home[H_PIN] = 0;
		if (!set || unlock(kept))
			nk->home[H_UNLOCK] = 1;
		return;
	}
	for (;;) {
		page("PIN lock", "OK: choose");
		mid(1, 44, set ? "The PIN is on." : "The PIN is off.", ACCENT, BACK);
		mid(1, 74, "Asked after Lock, and when", QUIET, BACK);
		mid(1, 94, set ? "you don't use the phone:" : "you don't use the phone.", QUIET, BACK);
		for (i = 0; i <= (set ? OFF : NEW); i++)
			menu_line(i, set, kept >> 16, i == at);
		say(266, news, ACCENT);
		news = "";
		k = nk->wait_key();
		if (leaving(k) || k == K_RSOFT)
			return;
		if (set && (k == K_DOWN || k == K_0 + 8))
			at = at == OFF ? 0 : at + 1;
		if (set && (k == K_UP || k == K_0 + 2))
			at = at ? at - 1 : OFF;
		if (k != K_OK && k != K_LSOFT && k != K_0 + 5)
			continue;
		if (at == TIME) {
			v = choose_time(kept >> 16);
			if (v)
				news = keep((kept & 0xFFFF) | v << 16) > 0 ? "Your new time works now." : "The card did not keep it.";
			nk->load(&kept, 4);
			continue;
		}
		/* Forgotten? A new start of the phone comes without the lock, and until the PIN was
		 * typed once after it, this page doesn't ask for it either. */
		if (set && nk->home[H_TYPED] && !old_one(kept))
			continue;
		if (at) {
			r = nk->save(off, 8);
			if (r)
				nk->home[H_PIN] = nk->home[H_TYPED] = 0;
			news = r ? "" : "The card did not keep it.";
			at = 0;
		} else {
			r = new_one(set ? kept >> 16 : MINUTES);
			news = r > 0 ? "Your new PIN works now." : r ? "The card did not keep it." : "";
		}
		set = nk->load(&kept, 4);
	}
}
