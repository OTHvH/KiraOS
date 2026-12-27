/* Settings: the look, dark or light, the back screen and the left key of the
 * start screen. */
#include "ui.h"

enum { LOOK, MODE, MENU, LEFT_KEY, BACK_SCREEN, ITEMS };

/* What the left key can open, in the order that the system knows */
static const char lefts[][11] = {
	"Notices", "Music", "Radio", "Messages", "Contacts", "Calls", "Gallery", "Video", "Files", "Clock",
	"Calendar", "Recorder", "Notes", "Books", "Manga", "Timer", "Calculator", "Photos", "Snake", "Pip",
	"Settings",
};
enum { LEFTS = sizeof(lefts) / 11, MUSIC = 1 };

static uint32_t left_now(void)
{
	uint32_t n = nk->home[H_LEFT];

	return n && n <= LEFTS ? n - 1 : MUSIC;
}

static char name[13], style[13], menu[13];
static uint8_t buf[512] __attribute__((aligned(4)));

static void copy12(char *to, const char *from)
{
	int i;

	for (i = 0; i < 12; i++)
		to[i] = from[i];
}

/* Loads the chosen look; past the last one the first follows. */
static void take_look(int step)
{
	uint32_t n = nk->home[H_LOOK], last;
	const char *t;

	if (step < 0 && !n) {
		for (last = 0; last < 64 && nk->set_look(last + 1); last++)
			;
		n = last;
	} else {
		n += step;
	}
	t = nk->set_look(n);
	if (!t && n)
		t = nk->set_look(n = 0);
	nk->home[H_LOOK] = n;
	copy12(name, t ? t : "None\0\0\0\0\0\0\0");
}

static uint32_t styles(void)
{
	return nk->look_parts[6] ? nk->look_parts[7] >> 16 : 0;
}

static void take_style(void)
{
	uint32_t n = nk->home[H_BACK];

	if (n > styles())
		nk->home[H_BACK] = n = 0;
	copy12(style, "Phone's own\0");
	if (n < styles() && nk->look_read(nk->look_parts[6], buf))
		copy12(style, (char *)buf + 16 + 16 * n);
}

/* The drawn menus are in the look; 0 is our own one */
static uint32_t menus(void)
{
	uint32_t other;

	if (!nk->look_read(0, buf))
		return 0;
	other = *(uint32_t *)(buf + 84);
	return other && nk->look_read(other, buf) && buf[0] == 'N' && buf[2] == 'M' ? *(uint16_t *)(buf + 4) : 0;
}

static void take_menu(void)
{
	uint32_t n = nk->home[H_MENU];

	if (n > menus())
		nk->home[H_MENU] = n = 0;
	copy12(menu, n ? (char *)buf + 16 + 32 * (n - 1) : "Classic\0\0\0\0");
}

/* The chosen back screen, with an example time, as large as it is on the back */
static int show_style(void)
{
	static uint8_t places[9 * 12] __attribute__((aligned(4)));
	static const uint8_t example[9] = { 0, 1, 0, 3, 8, 4, 2, 5, 11 };
	uint32_t i, j, n, w, h, sector, at;

	if (nk->home[H_BACK] >= styles() || !nk->look_read(nk->look_parts[6], buf))
		return 0;
	n = *(uint32_t *)(buf + 16 + 16 * nk->home[H_BACK] + 12);
	if (!nk->look_read(n, buf))
		return 0;
	for (i = 0; i < sizeof(places); i++)
		places[i] = buf[i];
	nk->box(40, 60, 160, 196, 14, PANEL, BACK);
	for (i = 0; i < 9; i++) {
		const uint8_t *p = places + 12 * i;

		w = p[2];
		h = p[3];
		sector = *(uint32_t *)(p + 8) + example[i] * *(uint16_t *)(p + 6);
		nk->window(56 + p[0], 74 + p[1], w, h);
		for (j = at = 0; j < w * h; j++, at++) {
			if (!(at & 255) && !nk->look_read(sector + (at >> 8), buf))
				return 1;
			nk->pixel(((uint16_t *)buf)[at & 255]);
		}
	}
	mid(1, 212, style, INK, PANEL);
	mid(1, 232, "<  >", QUIET, PANEL);
	return 1;
}

static void line(uint32_t n, const char *what, const char *value, uint32_t chosen)
{
	uint32_t y = 38 + n * 52, back = n == chosen ? ACCENT : PANEL;

	nk->box(8, y, 224, 49, 12, back, BACK);
	nk->put(1, 20, y + 5, what, n == chosen ? ON_ACC : QUIET, back);
	nk->put(1, 20, y + 25, value, n == chosen ? ON_ACC : INK, back);
	nk->put(1, 210, y + 15, ">", n == chosen ? ON_ACC : QUIET, back);
}

static void show_line(uint32_t n, uint32_t chosen)
{
	if (n == LOOK)
		line(n, "Look", name, chosen);
	if (n == MODE)
		line(n, "Dark or light", nk->home[H_MODE] == 1 ? "Dark" :
		     nk->home[H_MODE] == 2 ? "Light" : "Automatic (sunset)", chosen);
	if (n == MENU)
		line(n, "Menu style", menu, chosen);
	if (n == BACK_SCREEN)
		line(n, "Back screen", style, chosen);
	if (n == LEFT_KEY)
		line(n, "Left key, main screen", lefts[left_now()], chosen);
}

void app(const struct nk *n)
{
	uint32_t at = 0, i, count;
	int k, all = 1, step, preview = 0;

	nk = n;
	take_look(0);
	take_style();
	take_menu();
	for (;;) {
		if (all) {
			page("Settings", "OK: change");
			for (i = 0; i < ITEMS; i++)
				show_line(i, at);
		}
		all = 0;
		if (preview && show_style()) {
			/* The next key puts the page back; left and right go on to the next one */
			k = nk->wait_key();
			page("Settings", "OK: change");
			for (i = 0; i < ITEMS; i++)
				show_line(i, at);
			preview = 0;
			if (k == K_OK || k == K_BACK || k == K_END)
				continue;
			goto have_key;
		}
		preview = 0;
		k = nk->wait_key();
have_key:
		if (leaving(k))
			return;
		if (k == K_UP || k == K_0 + 2 || k == K_DOWN || k == K_0 + 8) {
			i = at;
			at = (at + (k == K_UP || k == K_0 + 2 ? ITEMS - 1 : 1)) % ITEMS;
			show_line(i, at);
			show_line(at, at);
		}
		step = k == K_OK || k == K_RIGHT || k == K_0 + 5 ? 1 : k == K_LEFT ? -1 : 0;
		if (!step)
			continue;
		if (at == LOOK) {
			take_look(step);
			take_style();
			all = 1;
		} else if (at == MODE) {
			nk->set(S_MODE, (nk->home[H_MODE] + 3 + step) % 3);
			take_look(0);
			all = 1;
		} else if (at == MENU) {
			count = menus() + 1;
			nk->home[H_MENU] = (nk->home[H_MENU] + count + step) % count;
			take_menu();
			show_line(at, at);
		} else if (at == BACK_SCREEN) {
			count = styles() + 1;           /* the last one is the phone's own */
			nk->set(S_BACK, (nk->home[H_BACK] + count + step) % count);
			take_style();
			show_line(at, at);
			preview = 1;
		} else if (at == LEFT_KEY) {
			nk->home[H_LEFT] = (left_now() + LEFTS + step) % LEFTS + 1;
			show_line(at, at);
		}
	}
}
