/* Battery: how much is left, and if the phone really sleeps while nobody uses it. The
 * phone's own software counts how many times it went to sleep; what it is at now is
 * kept, and compared the next time. Only looks: it changes nothing in the phone. */
#include "ui.h"

#define SLEEPS     (*(volatile uint32_t *)0x7000A408)   /* since the phone started */
#define AWAKE_FOR  ((volatile uint32_t *)0x7000A418)    /* a bit for each part that keeps it awake now */
#define SECONDS    (*(volatile uint32_t *)0xA0180104 >> 15)     /* also counts while it sleeps */
#define BRIGHTNESS (((volatile uint8_t *)*(volatile uint32_t *)0xF008D50C)[5])
#define bluetooth  ((int (*)(void))0x10389341)
#define radio      ((int (*)(void))0x1039E585)

static struct { uint32_t sleeps, seconds, minutes, level; } then;

/* Minutes since 2000, or 0 when the clock isn't known */
static uint32_t minutes_now(void)
{
	static const uint8_t length[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
	uint32_t y = nk->date[0], m = nk->date[1], d = nk->date[2], i;
	int t = nk->minutes();

	if (t < 0 || !m || m > 12 || !d)
		return 0;
	d += y * 365 + (y + 3) / 4;
	for (i = 1; i < m; i++)
		d += length[i - 1] + (i == 2 && !(y & 3));
	return d * 1440 + t;
}

static char *add(char *p, const char *t)
{
	while ((*p = *t++))
		p++;
	return p;
}

static void panel(uint32_t y, const char *what, const char *a, const char *b)
{
	nk->box(8, y, 224, b ? 68 : 49, 12, PANEL, BACK);
	nk->put(1, 20, y + 5, what, QUIET, PANEL);
	nk->put(1, 20, y + 25, a, INK, PANEL);
	if (b)
		nk->put(1, 20, y + 44, b, INK, PANEL);
}

static void start_again(void)
{
	then.sleeps = SLEEPS;
	then.seconds = SECONDS;
	then.minutes = minutes_now();
	then.level = nk->phone(S_BATTERY) + 1;
	nk->save(&then, sizeof(then));
}

static void show(void)
{
	uint32_t level = nk->phone(S_BATTERY) + 1, went, slept, i;
	char a[40], b[40], *p;

	page("Battery", "OK: count from now");
	nk->box(8, 38, 224, 49, 12, PANEL, BACK);
	nk->put(1, 20, 43, "Left now", QUIET, PANEL);
	for (i = 0; i < 4; i++)
		nk->box(20 + 51 * i, 65, 47, 14, 5, i + 1 < level ? ACCENT : BACK, PANEL);

	/* after a restart the phone counts from 0 again, so what was kept says nothing */
	if (SLEEPS < then.sleeps || SECONDS < then.seconds || !then.level)
		start_again();
	went = then.minutes && minutes_now() >= then.minutes ? minutes_now() - then.minutes : (SECONDS - then.seconds) / 60;
	slept = SLEEPS - then.sleeps;
	p = a;
	if (went >= 60)
		p = add(digits(p, went / 60, 1), " h ");
	add(digits(p, went % 60, 1), " min");
	p = add(b, "Bars: ");
	p = add(digits(p, then.level - 1, 1), " then, ");
	add(digits(p, level - 1, 1), " now");
	panel(92, "Counted for", a, b);

	add(digits(a, slept, 1), slept == 1 ? " time" : " times");
	panel(165, "The phone slept", a, slept ? "The phone can rest." : went < 10 ? "Close it for 10 minutes." : "Something keeps it awake.");

	p = add(a, bluetooth() == 1 ? "Bluetooth, " : "");
	p = add(p, radio() ? "radio, " : "");
	add(digits(add(p, "light "), BRIGHTNESS, 1), " of 5");
	p = add(b, "Code ");
	for (i = 0; i < 2; i++) {
		uint32_t v = AWAKE_FOR[i], n = 32;

		while (n > 4 && !(v >> (n - 4)))
			n -= 4;
		while (n) {
			n -= 4;
			*p++ = "0123456789ABCDEF"[v >> n & 15];
		}
		*p++ = i ? 0 : '-';
	}
	*p = 0;
	panel(238 - 0, "On now", a, 0);
	nk->put(1, 222 - nk->width(1, b), 243, b, QUIET, PANEL);
}

void app(const struct nk *n)
{
	int k;

	nk = n;
	if (!nk->load(&then, sizeof(then)))
		then.level = 0;
	for (;;) {
		show();
		k = nk->wait_key();
		if (leaving(k))
			return;
		if (k == K_OK)
			start_again();
	}
}
