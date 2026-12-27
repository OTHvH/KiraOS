/* A stopwatch and a kitchen timer. */
#include "ui.h"

static struct { uint8_t version, tab, minutes, spare; } s;

static uint32_t run, from, kept, laps, shown;    /* times in ms */
static uint32_t left;

static void big_time(uint32_t ms, int tenths)
{
	char t[10], *p;
	uint32_t sec = ms / 1000, now = tenths ? ms / 100 : sec;

	if (now + 1 == shown)
		return;
	shown = now + 1;
	p = digits(t, sec / 60, 2);
	*p++ = ':';
	p = digits(p, sec % 60, 2);
	nk->text(tenths ? 14 : 32, 110, 6, t, INK, BACK);
	if (tenths) {
		t[0] = '.';
		t[1] = '0' + ms / 100 % 10;
		t[2] = 0;
		nk->text(188, 124, 4, t, QUIET, BACK);
	}
}

static void draw(void)
{
	page(s.tab ? "Timer" : "Stopwatch", run ? "OK: stop" : "OK: start");
	nk->put(1, 10, 10, "<", QUIET, BACK);
	nk->put(1, 222, 10, ">", QUIET, BACK);
	mid(1, 236, s.tab ? "2 up, 8 down: minutes" : "1: note the time", QUIET, BACK);
	mid(1, 260, "#: back to the start", QUIET, BACK);
	shown = 0;
	laps = 0;
}

static void ring(void)
{
	uint32_t i;

	for (i = 0; i < 60 && nk->key() < 0; i++) {
		uint32_t c = i & 1 ? BACK : ACCENT;

	
		nk->box(0, 40, 240, 250, 0, c, 0);
		mid(0, 140, "Time is up", i & 1 ? INK : ON_ACC, c);
		nk->wait(400);
	}
	nk->forget_keys();
}

void app(const struct nk *n)
{
	int k;

	nk = n;
	if (!nk->load(&s, sizeof(s)) || s.version != 1 || !s.minutes || s.minutes > 99) {
		s.version = 1;
		s.tab = 0;
		s.minutes = 5;
	}
	left = s.minutes * 60000;
	draw();
	for (;;) {
		uint32_t t = kept + (run ? nk->ms() - from : 0);

		if (s.tab && t >= left) {
			run = kept = 0;
			ring();
			draw();
			continue;
		}
		big_time(s.tab ? left - t + (run ? 999 : 0) : t, !s.tab);
		k = nk->key();
		if (k < 0) {
			nk->tick();
			nk->wait(10);
			continue;
		}
		if (leaving(k))
			break;
		if (k == K_OK || k == K_0 + 5 || k == K_CALL) {
			if (run)
				kept = t;
			else
				from = nk->ms();
			run = !run;
			clear(298, 22);
			mid(1, 298, run ? "OK: stop" : "OK: start", ACCENT, BACK);
		} else if (k == K_LEFT || k == K_RIGHT) {
			s.tab ^= 1;
			run = kept = 0;
			draw();
		} else if (k == K_HASH) {
			run = kept = 0;
			draw();
		} else if (s.tab && !run && (k == K_UP || k == K_0 + 2 || k == K_DOWN || k == K_0 + 8)) {
			s.minutes += k == K_UP || k == K_0 + 2 ? 1 : -1;
			if (!s.minutes)
				s.minutes = 1;
			if (s.minutes > 99)
				s.minutes = 99;
			left = s.minutes * 60000;
			kept = shown = 0;
		} else if (!s.tab && k == K_0 + 1) {
			char line[16], *p = digits(line, laps % 9 + 1, 1);

			*p++ = ' ';
			*p++ = ' ';
			p = digits(p, t / 60000, 2);
			*p++ = ':';
			p = digits(p, t / 1000 % 60, 2);
			*p++ = '.';
			digits(p, t / 100 % 10, 1);
			clear(182, 20);
			mid(1, 182, line, ACCENT, BACK);
			laps++;
		}
	}
	nk->save(&s, sizeof(s));
}
