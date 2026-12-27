/* Books: reads the .NKB files in APPS\BOOKS. The PC has already made the pages
 * in three text sizes, so every kind of writing works, Arabic too. */
#include <stdint.h>
#define FOLDER "BOOKS"
#define ENDING "NKB"
#define MAGIC  0x4B424B4E                /* NKBK */

#define FIRST_SIZE 1
#define BAR

static uint32_t progress(uint32_t place);
static void describe(char *t, uint32_t place);
static int same_page(uint32_t a, uint32_t b);
#include "shelf.h"

static uint32_t now, pages, next_place; /* page, number of pages, first letter after the page */
static uint8_t ring[1024];
static struct nk_file run;
static uint32_t at;

static const uint16_t paper[4] = { 0xFFBB, 0xFFFF, 0xE6D5, 0x0000 };
static const uint16_t ink[4]   = { 0x18E3, 0x0000, 0x3943, 0xBDD6 };

/* In percent */
static uint32_t progress(uint32_t p)
{
	return head.length > 20000000 ? p / (head.length / 100) : p * 100 / (head.length + !head.length);
}

static void describe(char *t, uint32_t p) { add(digits(t, progress(p), 1), "%"); }

/* Block of page n; its first letter goes to *p */
static uint32_t page_at(uint32_t n, uint32_t *p)
{
	uint32_t *e = (uint32_t *)buf + (n & 63) * 2;

	if (n >= pages) {
		*p = ~0u;
		return 0;
	}
	block(&file, head.size[s.size].table + (n >> 6));
	*p = e[1];
	return e[0];
}

static uint32_t page_of(uint32_t p)
{
	uint32_t a = 0, b = pages, q;

	while (b - a > 1) {
		uint32_t m = (a + b) / 2;

		page_at(m, &q);
		if (q <= p)
			a = m;
		else
			b = m;
	}
	return a;
}

static uint32_t next_byte(void)
{
	if (at == 512) {
		nk->read(&run, buf);
		at = 0;
	}
	return buf[at++];
}

static int same_page(uint32_t a, uint32_t b)
{
	return a >= b && a < next_place;        /* b is the first letter of the page */
}

static void show(uint32_t p)
{
	uint32_t c = 0, bits = 0, from = 0, left = 0, out = 0, i, x = 0, v;
	uint32_t back = paper[s.colours & 3], front = ink[s.colours & 3], quiet;
	uint16_t shade[4];
	char t[8];

	for (i = 0; i < 4; i++)
		shade[i] = nk->mix(back, front, i * 43 >> 2);
	quiet = shade[2];
	for (i = 0; i < sizeof(ring); i++)
		ring[i] = 0;
	run = file;
	nk->skip(&run, page_at(now, &v));
	at = 512;
	nk->window(0, 0, 240, 296);
	while (out < 60 * 296) {
		if (left) {
			left--;
			v = ring[(out - from) & 1023];
		} else {
			if (!bits) {
				c = next_byte();
				bits = 8;
			}
			bits--;
			v = next_byte();
			if (!(c & 1)) {
				uint32_t b = next_byte();

				from = (v | (b & 7) << 8) + 1;
				left = (b >> 3) + 2;
				v = ring[(out - from) & 1023];
			}
			c >>= 1;
		}
		ring[out++ & 1023] = v;
		for (i = 6; i < 8; i -= 2)
			line[x++] = shade[v >> i & 3];
		if (x == 16) {
			nk->row(line, 16);
			x = 0;
			if (!(out & 2047))
				nk->wait(1);
		}
	}
	nk->box(0, 296, 240, 24, 0, back, 0);
	i = pages > 1 ? now * 240 / (pages - 1) : 240;
	nk->box(0, 296, 240, 2, 0, shade[1], 0);
	if (i)
		nk->box(0, 296, i, 2, 0, quiet, 0);
	describe(t, now + 1 == pages ? head.length : p);
	nk->put(1, 9, 299, t, quiet, back);
	two(231, 299, now + 1, pages, quiet, back);
	page_at(now + 1, &next_place);
	if (mark_find(p) < MARKS)
		nk->box(222, 0, 10, 18, 0, ACCENT, 0);
}

static const char size_name[3][8] = { "small", "medium", "large" };
static const char colour_name[4][8] = { "paper", "white", "sepia", "night" };

static void say(uint32_t kind, uint32_t i, char *t)
{
	static const char what[] = "Contents\0Bookmarks\0Bookmark: * key\0Text size: \0Colours: \0Go to ...\0Keys";

	if (kind) {
		describe(t, s.mark[mark_number(i)].place);
		return;
	}
	t = nth(t, what, i);
	if (i == 3)
		add(t, size_name[s.size]);
	if (i == 4)
		add(t, colour_name[s.colours & 3]);
}

static void set_size(uint32_t n, uint32_t p)
{
	s.size = n;
	pages = head.size[n].pages;
	now = page_of(p);
}

static uint32_t chapter_of(uint32_t p)
{
	uint32_t i = 0;

	while (i + 1 < head.entries && block(&file, head.contents + 2 * (i + 1)) && *(uint32_t *)buf <= p)
		i++;
	return i;
}

/* Gives a place to go to, or p */
static uint32_t go_to(uint32_t p)
{
	int v = progress(p), k;
	char t[8];

	page("Go to", "OK");
	mid(1, 190, "left, right: 1", QUIET, BACK);
	mid(1, 214, "up, down: 10", QUIET, BACK);
	for (;;) {
		clear(110, 40);
		add(digits(t, v, 1), "%");
		mid(0, 114, t, ACCENT, BACK);
		k = arrow_key();
		if (leaving(k))
			return p;
		if (k == K_OK)
			return head.length / 100 * v;
		v += k == K_LEFT ? -1 : k == K_RIGHT ? 1 : k == K_UP ? 10 : k == K_DOWN ? -10 : 0;
		v = v < 0 ? 0 : v > 100 ? 100 : v;
	}
}

static void keys(void)
{
	static const char what[] = "OK, down: next page\0up: page before\0" "1, 3: text size\0" "7: colours\0"
	                           "*: bookmark\0" "0, menu: options\0back: all books";
	uint32_t i;
	char t[32];

	page("Keys", "OK");
	for (i = 0; i < 7; i++) {
		nth(t, what, i);
		nk->put(1, 20, 50 + i * 30, t, INK, BACK);
	}
	nk->wait_key();
}

static void options(uint32_t p)
{
	int k = 0, c;
	uint32_t q = p;

	for (;;) {
		k = choose("Options", 0, 7, k);
		if (k < 0)
			return;
		if (k == 0) {
			c = contents(chapter_of(p));
			if (c < 0)
				continue;
			block(&file, head.contents + 2 * c);
			q = *(uint32_t *)buf;
		} else if (k == 1) {
			if (!marks(&q))
				continue;
		} else if (k == 2) {
			mark_change(p);
			return;
		} else if (k == 3) {
			set_size(s.size == 2 ? 0 : s.size + 1, p);
			continue;
		} else if (k == 4) {
			s.colours = (s.colours + 1) & 3;
			continue;
		} else if (k == 5) {
			q = go_to(p);
		} else {
			keys();
			continue;
		}
		now = page_of(q);
		return;
	}
}

static int read_it(void)
{
	uint32_t *kept = place(), p, turned = 0;
	int k;

	set_size(s.size > 2 ? 1 : s.size, *kept);
	for (;;) {
		page_at(now, &p);
		/* after a new text size the place stays exactly where it was */
		if (*kept < p || page_of(*kept) != now)
			*kept = p;
		show(p);
		if (++turned % 16 == 0)
			keep();         /* in case the battery runs out */
again:
		k = nk->wait_key();
		if (head.flags & 1)
			k = k == K_LEFT ? K_RIGHT : k == K_RIGHT ? K_LEFT : k;
		if (leaving(k))
			return k == K_END;
		if (k == K_OK || k == K_RIGHT || k == K_DOWN || k == K_VOLDOWN || k == K_0 + 5 || k == K_0 + 6 || k == K_0 + 8) {
			if (now + 1 >= pages)
				goto again;
			now++;
		} else if (k == K_LEFT || k == K_UP || k == K_VOLUP || k == K_0 + 4 || k == K_0 + 2) {
			if (!now)
				goto again;
			now--;
		} else if (k == K_0 + 1 && s.size) {
			set_size(s.size - 1, *kept);
		} else if (k == K_0 + 3 && s.size < 2) {
			set_size(s.size + 1, *kept);
		} else if (k == K_0 + 7) {
			s.colours = (s.colours + 1) & 3;
		} else if (k == K_STAR) {
			mark_change(p);
		} else if (k == K_0 || k == K_MENU || k == K_LSOFT) {
			options(p);
		} else {
			goto again;
		}
	}
}

__attribute__((section(".text.app"))) void app(const struct nk *n)
{
	nk = n;
	shelf("Books", "No books on the card.");
}
