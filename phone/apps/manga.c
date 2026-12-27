/* Manga: reads the series in APPS\MANGA. Each page is on the card in up to three
 * sizes, cut in tiles of one block, so any part of it can be shown at once. */
#include <stdint.h>
#define FOLDER "MANGA"
#define ENDING "NKS"
#define MAGIC  0x534D4B4E                /* NKMS */

#define FIRST_SIZE 0
#define PART_ENDING "NKM"
#define PART_MAGIC 0x474D4B4E            /* NKMG */
#define LEFT_TO_RIGHT (1u << 31)

static uint32_t page_in(uint32_t place) { return (place & 65535) + 1; }

static void describe(char *t, uint32_t place);
static int same_page(uint32_t a, uint32_t b);
#include "shelf.h"

enum { STEP = 80 };

struct leaf {
	struct { uint16_t w, h; uint32_t block; } size[3];
	uint16_t palette[16];
	uint8_t spare[8];
};

static struct leaf leaf;
static uint32_t now, pages, zoom, turned, wide, high, across, down;
static int x, y;                        /* what is shown of the page */
static uint32_t *kept;

static int same_page(uint32_t a, uint32_t b) { return !((a ^ b) & ~LEFT_TO_RIGHT); }

static int rtl(void) { return !(*kept & LEFT_TO_RIGHT); }

/* Chooses the size. The screen moves over a big page in steps, like reading it. */
static void set_zoom(uint32_t z)
{
	while (z && !leaf.size[z].w)
		z--;
	zoom = z;
	wide = leaf.size[z].w;
	high = leaf.size[z].h;
	across = wide <= 240 ? 1 : (wide - 1) / 240 + 1;
	down = high <= 320 ? 1 : (high - 1) / 320 + 1;
}

static void go_step(int n)
{
	uint32_t c;

	if (n < 0)
		n = across * down - 1;
	c = (uint32_t)n % across;
	if (rtl())
		c = across - 1 - c;
	x = across > 1 ? c * (wide - 240) / (across - 1) : 0;
	y = down > 1 ? (uint32_t)n / across * (high - 320) / (down - 1) : 0;
}

/* The step nearest to what is shown, or -1 if there is no step `by` further */
static int other_step(int by)
{
	uint32_t c = across > 1 ? (x * (across - 1) + (wide - 240) / 2) / (wide - 240) : 0;
	uint32_t r = down > 1 ? (y * (down - 1) + (high - 320) / 2) / (high - 320) : 0;
	int n = r * across + (rtl() ? across - 1 - c : c) + by;

	return n < (int)(across * down) ? n : -1;
}

static void limit(void)
{
	int w = wide - 240, h = high - 320;

	x = x > w ? w : x;
	x = x < 0 ? 0 : x;
	y = y > h ? h : y;
	y = y < 0 ? 0 : y;
}

static void show(void)
{
	uint32_t w = wide, h = high, tiles = (w + 63) / 64;
	uint32_t left = w < 240 ? (240 - w) / 2 : 0, top = h < 320 ? (320 - h) / 2 : 0;
	uint32_t vw = w < 240 ? w : 240, vh = h < 320 ? h : 320;
	uint32_t c0 = x / 64, c1 = (x + vw - 1) / 64, r, c, i, j;
	struct nk_file f = part;

	if (left) {
		nk->box(0, 0, left, 320, 0, 0, 0);
		nk->box(left + w, 0, 240 - left - w, 320, 0, 0, 0);
	}
	if (top) {
		nk->box(0, 0, 240, top, 0, 0, 0);
		nk->box(0, top + h, 240, 320 - top - h, 0, 0, 0);
	}
	nk->skip(&f, leaf.size[zoom].block + y / 16 * tiles + c0);
	for (r = y / 16; r <= (y + vh - 1) / 16; r++) {
		uint32_t y0 = r * 16 < (uint32_t)y ? y & 15 : 0;
		uint32_t y1 = r * 16 + 16 > y + vh ? y + vh - r * 16 : 16;

		for (c = c0; c <= c1; c++) {
			uint32_t x0 = c == c0 ? x & 63 : 0, x1 = c == c1 ? x + vw - c * 64 : 64;

			if (!nk->read(&f, buf))
				return;
			nk->window(left + c * 64 + x0 - x, top + r * 16 + y0 - y, x1 - x0, y1 - y0);
			for (j = y0; j < y1; j++) {
				for (i = x0; i < x1; i++)
					line[i] = leaf.palette[buf[j * 32 + (i >> 1)] >> (i & 1 ? 0 : 4) & 15];
				nk->row(line + x0, x1 - x0);
			}
		}
		nk->skip(&f, tiles - (c1 - c0 + 1));
		if ((r & 3) == 3)
			nk->wait(1);
	}
	/* how far in the chapter: a thin line at the bottom, from the side where reading starts */
	i = pages > 1 ? now * 240 / (pages - 1) : 240;
	if (i)
		nk->box(rtl() ? 240 - i : 0, 318, i, 2, 0, ACCENT, 0);
	if (mark_find(*kept) < MARKS)
		nk->box(222, 0, 10, 18, 0, ACCENT, 0);
}

/* step: 0 = start reading at the top, -1 = at the end of the page */
static int open_page(uint32_t n, int step)
{
	if (n >= pages)
		n = pages - 1;
	if (!block(&part, 1 + n / 8))
		return 0;
	copy(&leaf, buf + (n & 7) * 64, 64);
	now = n;
	*kept = (*kept & LEFT_TO_RIGHT) | chapter << 16 | n;
	set_zoom(s.size > 2 ? 0 : s.size);
	go_step(step);
	if (++turned % 16 == 0)
		keep();                 /* in case the battery runs out */
	return 1;
}

static int open_pages(uint32_t c)
{
	if (!open_chapter(c))
		return 0;
	pages = ((uint32_t *)buf)[2];
	return pages != 0;
}

/* Opens a chapter and shows its name for a moment. 0 = it doesn't open */
static int start(uint32_t c, uint32_t n)
{
	if (!open_pages(c))
		return 0;
	if (!n && head.entries > 1)
		show_name();
	return open_page(n, 0);
}

static void say(uint32_t kind, uint32_t i, char *t)
{
	static const char what[] = "Contents\0Bookmarks\0Bookmark: * key\0Page \0Read from the \0Keys";

	if (kind) {
		describe(t, s.mark[mark_number(i)].place);
		return;
	}
	t = nth(t, what, i);
	if (i == 3)
		digits(add(digits(t, now + 1, 1), " / "), pages, 1);
	if (i == 4)
		add(t, rtl() ? "right" : "left");
}

static void keys(void)
{
	static const char what[] = "OK: go on reading\0volume up: go back\0arrows: move, turn page\0" "1, 3: smaller, bigger\0"
	                           "4, 6: other page\0*: bookmark\0" "0, menu: options\0back: all manga";
	uint32_t i;
	char t[32];

	page("Keys", "OK");
	for (i = 0; i < 8; i++) {
		nth(t, what, i);
		nk->put(1, 12, 48 + i * 29, t, INK, BACK);
	}
	nk->wait_key();
}

/* Asks for a page of this chapter */
static uint32_t go_to(void)
{
	int v = now, k;

	page("Page", "OK");
	mid(1, 190, "left, right: 1", QUIET, BACK);
	mid(1, 214, "up, down: 10", QUIET, BACK);
	for (;;) {
		clear(110, 40);
		two(160, 120, v + 1, pages, ACCENT, BACK);
		k = arrow_key();
		if (leaving(k))
			return now;
		if (k == K_OK)
			return v;
		v += k == K_LEFT ? -1 : k == K_RIGHT ? 1 : k == K_UP ? 10 : k == K_DOWN ? -10 : 0;
		v = v < 0 ? 0 : v >= (int)pages ? (int)pages - 1 : v;
	}
}

/* 0 = something could not be opened */
static int options(void)
{
	int k = 0, c;
	uint32_t p;

	for (;;) {
		k = choose("Options", 0, 6, k);
		if (k < 0)
			return 1;
		if (k == 0) {
			c = contents(chapter);
			if (c >= 0)
				return start(c, 0);
		} else if (k == 1) {
			if (marks(&p))
				return start(chapter_in(p), p & 65535);
		} else if (k == 2) {
			mark_change(*kept);
			return 1;
		} else if (k == 3) {
			return open_page(go_to(), 0);
		} else if (k == 4) {
			*kept ^= LEFT_TO_RIGHT;
			go_step(0);
		} else {
			keys();
		}
	}
}

/* One page or chapter on (by = 1) or back (by = -1), at its step `step` */
static int turn(int by, int step)
{
	if (by > 0 ? now + 1 < pages : now > 0)
		return open_page(now + by, step);
	if (by > 0 ? chapter + 1 >= head.entries : !chapter) {
		if (by > 0)
			message("This is the end.", "Press a key");
		return 1;
	}
	if (by > 0)
		return start(chapter + 1, 0);
	return open_pages(chapter - 1) && open_page(pages - 1, step);
}

static int read_it(void)
{
	int k, good, n, old_x, old_y;

	kept = place();
	folder = find_folder(find_folder(0, "MANGA   "), file.name);
	good = folder && start(chapter_in(*kept), *kept & 65535);
	for (;;) {
		if (!good) {
			message("Can't open this part.", "Copy it again from the PC");
			return 0;
		}
		show();
again:
		k = nk->wait_key();
		n = 1;                          /* 1 = there is something new to draw */
		if (leaving(k))
			return k == K_END;
		if (k == K_OK || k == K_VOLDOWN || k == K_0 + 5) {
			n = other_step(1);
			if (n < 0)
				good = turn(1, 0);
			else
				go_step(n);
		} else if (k == K_VOLUP) {
			n = other_step(-1);
			if (n < 0)
				good = turn(-1, -1);
			else
				go_step(n);
		} else if (k == K_0 + 4 || k == K_0 + 6) {
			good = turn((k == K_0 + 4) == rtl() ? 1 : -1, 0);
		} else if (k <= K_LEFT) {
			if (!zoom) {
				good = turn(k == K_DOWN || k == (rtl() ? K_LEFT : K_RIGHT) ? 1 : -1, 0);
			} else {
				old_x = x;
				old_y = y;
				x += k == K_LEFT ? -STEP : k == K_RIGHT ? STEP : 0;
				y += k == K_UP ? -STEP : k == K_DOWN ? STEP : 0;
				limit();
				if (x == old_x && y == old_y)
					goto again;
			}
		} else if (k == K_0 + 1 || k == K_0 + 3 || k == K_RSOFT) {
			uint32_t old = zoom, w = wide, z = k == K_0 + 1 ? old - !!old : old + 1;

			if (z > 2 || !leaf.size[z].w)
				z = k == K_RSOFT ? 0 : old;
			if (z == old)
				goto again;
			set_zoom(s.size = z);
			if (old) {              /* keep the middle where it is */
				x = (uint32_t)(x + 120) * wide / w - 120;
				y = (uint32_t)(y + 160) * wide / w - 160;
				limit();
			} else {
				go_step(0);
			}
		} else if (k == K_STAR) {
			mark_change(*kept);
		} else if (k == K_0 || k == K_MENU || k == K_LSOFT) {
			good = options();
		} else {
			goto again;
		}
	}
}

__attribute__((section(".text.app"))) void app(const struct nk *n)
{
	nk = n;
	shelf("Manga", "No manga on the card.");
}
