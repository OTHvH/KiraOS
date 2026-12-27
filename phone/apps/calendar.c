/* A month at a time. OK marks a day; the marks are kept. */
#include "ui.h"

enum { MARKS = 100 };

static struct {
	uint8_t version, year, month, day;
	uint8_t mark[MARKS][3];
} s;

static const char months[12][10] = { "January", "February", "March", "April", "May", "June", "July",
                                     "August", "September", "October", "November", "December" };

static int days_in(int y, int m)        /* 2000 to 2099 */
{
	return m == 2 ? 28 + !(y & 3) : 30 + ((m + (m > 7)) & 1);
}

/* 0 = Monday. 1 January 2000 was a Saturday. */
static int weekday(int y, int m, int d)
{
	int days = y * 365 + (y + 3) / 4 + d - 1, i;

	for (i = 1; i < m; i++)
		days += days_in(y, i);
	return (days + 5) % 7;
}

static int find_mark(int d)
{
	int i;

	for (i = 0; i < MARKS; i++)
		if (s.mark[i][2] == d && s.mark[i][1] == s.month && s.mark[i][0] == s.year)
			return i;
	return -1;
}

static void draw_day(int d)
{
	int place = d - 1 + weekday(s.year, s.month, 1), x = 6 + place % 7 * 33, y = 84 + place / 7 * 35;
	int today = nk->date[0] == s.year && nk->date[1] == s.month && nk->date[2] == d;
	uint32_t back = d == s.day ? ACCENT : today ? nk->look[L_CHOSEN] : PANEL;
	uint32_t ink = d == s.day ? ON_ACC : INK;
	char t[4];

	digits(t, d, 1);
	nk->box(x, y, 30, 32, 8, back, BACK);
	nk->put(1, x + (30 - nk->width(1, t)) / 2, y + 3, t, ink, back);
	if (find_mark(d) >= 0)
		nk->box(x + 11, y + 23, 8, 6, 3, d == s.day ? ON_ACC : ACCENT, back);
}

static void draw(void)
{
	static const char names[7][3] = { "Mo", "Tu", "We", "Th", "Fr", "Sa", "Su" };
	char t[20], *p = t;
	const char *m = months[s.month - 1];
	int i;

	while (*m)
		*p++ = *m++;
	*p++ = ' ';
	digits(p, 2000 + s.year, 4);
	page("", "* < month > #    OK: mark");
	mid(0, 10, t, INK, BACK);
	for (i = 0; i < 7; i++)
		nk->put(1, 21 + i * 33 - nk->width(1, names[i]) / 2, 58, names[i], QUIET, BACK);
	for (i = 1; i <= days_in(s.year, s.month); i++)
		draw_day(i);
}

static void go_month(int by)
{
	int m = s.month + by;

	if ((m < 1 && !s.year) || (m > 12 && s.year == 99))
		return;
	s.year += m < 1 ? -1 : m > 12 ? 1 : 0;
	s.month = m < 1 ? 12 : m > 12 ? 1 : m;
	if (s.day > days_in(s.year, s.month))
		s.day = days_in(s.year, s.month);
}

void app(const struct nk *n)
{
	uint32_t i;
	int k;

	nk = n;
	if (!nk->load(&s, sizeof(s)) || s.version != 1) {
		for (i = 0; i < sizeof(s); i++)
			((char *)&s)[i] = 0;
		s.version = 1;
		s.year = 27;
		s.month = s.day = 1;
	}
	if (nk->date[1]) {
		s.year = nk->date[0];
		s.month = nk->date[1];
		s.day = nk->date[2];
	}
	draw();
	for (;;) {
		int day = s.day, month = s.month, by = 0;

		k = nk->wait_key();
		if (leaving(k))
			break;
		if (k == K_STAR || k == K_HASH)
			go_month(k == K_STAR ? -1 : 1);
		by = k == K_LEFT || k == K_0 + 4 ? -1 : k == K_RIGHT || k == K_0 + 6 ? 1 :
		     k == K_UP || k == K_0 + 2 ? -7 : k == K_DOWN || k == K_0 + 8 ? 7 : 0;
		if (by) {
			int d = s.day + by;

			if (d < 1) {
				go_month(-1);
				if (s.month != month)
					s.day = d + days_in(s.year, s.month);
			} else if (d > days_in(s.year, s.month)) {
				d -= days_in(s.year, s.month);
				go_month(1);
				if (s.month != month)
					s.day = d;
			} else {
				s.day = d;
			}
		}
		if (k == K_OK || k == K_0 + 5) {
			int m = find_mark(s.day);

			if (m >= 0) {
				s.mark[m][1] = 0;
			} else {
				for (i = 0; i < MARKS && s.mark[i][1]; i++)
					;
				if (i < MARKS) {
					s.mark[i][0] = s.year;
					s.mark[i][1] = s.month;
					s.mark[i][2] = s.day;
				}
			}
			draw_day(s.day);
		} else if (s.month != month) {
			draw();
		} else if (s.day != day) {
			draw_day(day);
			draw_day(s.day);
		}
	}
	nk->save(&s, sizeof(s));
}
