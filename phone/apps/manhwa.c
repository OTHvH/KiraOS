/* Manhwa: reads the series in APPS\MANHWA. A part is one long picture that is as
 * wide as the screen, or half as wide again, and is scrolled from top to bottom. */
#include <stdint.h>
#define FOLDER "MANHWA"
#define ENDING "NKS"
#define MAGIC  0x534D4B4E                /* NKMS */
#define FIRST_SIZE 0
#define PART_ENDING "NKW"
#define PART_MAGIC 0x54574B4E            /* NKWT */

/* The place of a series is part * 65536 + row / 16, in rows of the small size. */
static uint32_t page_in(uint32_t place) { return (place & 65535) / 20 + 1; }
static void describe(char *t, uint32_t place);
static int same_page(uint32_t a, uint32_t b) { return a >> 16 == b >> 16 && a - b + 5 < 11; }
#include "shelf.h"

/* The picture takes VIEW dots of the width; the rest shows how far the reader is. */
enum { BAND = 64, TAP = 96, SCREEN = 280, VIEW = 236 };

static struct { uint32_t w, h, block; } size[2];
static uint32_t zoom, moved;
static int x, y;
static uint32_t *kept;
static uint16_t palette[256], dots[VIEW];
static struct nk_file near;             /* the open part at the start of band near_band */
static uint32_t near_band;

static uint32_t to_place(void) { return chapter << 16 | ((uint32_t)y * size[0].w / size[zoom].w + 8) / 16; }

static void limit(void)
{
	int w = size[zoom].w - VIEW, h = size[zoom].h - 320;

	x = x > w ? w : x;
	x = x < 0 ? 0 : x;
	y = y > h ? h : y;
	y = y < 0 ? 0 : y;
}

/* Draws n rows from row `top` of the screen on */
static void draw(uint32_t top, uint32_t n)
{
	uint32_t w = size[zoom].w, h = size[zoom].h, row = y + top, last = row + n, end = last < h ? last : h;
	uint32_t band = row / BAND, per = 1 + w * BAND / 512, at, i, left;
	struct nk_file f;

	if (band < near_band) {
		near = part;
		nk->skip(&near, size[zoom].block);
		near_band = 0;
	}
	nk->skip(&near, (band - near_band) * per);
	near_band = band;
	f = near;
	nk->window(0, top, VIEW, n);
	at = (row - band * BAND) * w;                   /* dots to pass over in the first band */
	while (row < end) {
		if (!nk->read(&f, palette))
			break;
		nk->skip(&f, at / 512);
		left = per - 1 - at / 512;
		at &= 511;
		if (at) {
			nk->read(&f, buf);
			left--;
		}
		do {
			for (i = 0; i < w; i++) {
				if (!(at & 511)) {
					at = 0;
					if (left) {
						nk->read(&f, buf);
						left--;
					}
				}
				if (i - x < VIEW)
					dots[i - x] = palette[buf[at]];
				at++;
			}
			nk->row(dots, VIEW);
			row++;
		} while (row % BAND && row < end);
		at = 0;
	}
	for (i = 0; i < VIEW; i++)
		dots[i] = 0;
	for (; row < last; row++)
		nk->row(dots, VIEW);
}

/* The narrow strip at the right side: how far in this part, and a bookmark */
static void side(void)
{
	uint32_t h = size[zoom].h, i = h > 320 ? (uint32_t)y / 16 * 296 / ((h - 320) / 16 + 1) : 0;

	nk->box(VIEW, 0, 240 - VIEW, 320, 0, 0, 0);
	nk->box(VIEW + 1, i, 3, 24, 0, ACCENT, 0);
	if (mark_find(to_place()) < MARKS)
		nk->box(224, 0, 16, 18, 0, ACCENT, 0);
}

static void show(void)
{
	near_band = ~0u;
	draw(0, 320);
	side();
}

/* Scrolls by n rows, a few at a time so that it looks smooth. 0 = it can't go on */
static int scroll(int n)
{
	int from = y, to, step, flag = mark_find(to_place()) < MARKS;

	y += n;
	limit();
	to = y;
	if (to == from)
		return 0;
	y = from;
	while (y != to) {
		step = to - y;
		if (nk->version >= 5) {
			step = step > 32 ? 32 : step < -32 ? -32 : step;
			nk->scroll(0, 320, step);
		}
		y += step;
		if (nk->version < 5 || flag)
			draw(0, 320);           /* the flag must not move along */
		else if (step > 0)
			draw(320 - step, step);
		else
			draw(0, -step);
		side();
		flag = mark_find(to_place()) < MARKS;
		nk->wait(1);
	}
	return 1;
}

static void set_zoom(uint32_t z)
{
	uint32_t old = size[zoom].w;

	if (z > 1 || !size[z].w)
		z = 0;
	y = ((uint32_t)y + 160) * size[z].w / old - 160;
	zoom = z;
	x = (size[z].w - VIEW) / 2;
	limit();
}

/* Opens a part. row: in the small size; ~0 = its end */
static int start(uint32_t c, uint32_t row)
{
	if (!open_chapter(c))
		return 0;
	copy(size, buf + 8, sizeof(size));
	if (size[0].w != 240 || !size[0].h)
		return 0;
	if (!row && head.entries > 1)
		show_name();
	zoom = 0;
	y = row < size[0].h ? row : size[0].h;
	limit();
	set_zoom(s.size);
	if (!row)
		y = 0;
	if (row == ~0u)
		y = size[zoom].h;
	limit();
	*kept = to_place();
	return 1;
}

static void say(uint32_t kind, uint32_t i, char *t)
{
	static const char what[] = "Contents\0Bookmarks\0Bookmark: * key\0Size: \0Back to the top\0Keys";

	if (kind) {
		describe(t, s.mark[mark_number(i)].place);
		return;
	}
	t = nth(t, what, i);
	if (i == 3)
		add(t, zoom ? "big" : "whole width");
}

static void keys(void)
{
	static const char what[] = "down, up: scroll\0hold them: scroll on\0OK: one screen down\0volume up: back\0"
	                           "1, 3: smaller, bigger\0left, right: move, or part\0*: bookmark\0" "0, menu: options";
	uint32_t i;
	char t[32];

	page("Keys", "OK");
	for (i = 0; i < 8; i++) {
		nth(t, what, i);
		nk->put(1, 12, 48 + i * 29, t, INK, BACK);
	}
	nk->wait_key();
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
				return start(chapter_in(p), (p & 65535) * 16);
		} else if (k == 2) {
			mark_change(to_place());
			return 1;
		} else if (k == 3) {
			set_zoom(s.size = !zoom);
		} else if (k == 4) {
			y = 0;
			return 1;
		} else {
			keys();
		}
	}
}

static int next_part(void)
{
	if (chapter + 1 < head.entries)
		return start(chapter + 1, 0);
	message("This is the end.", "Press a key");
	return 1;
}

static int read_it(void)
{
	int k, good, old_x, by, redraw = 1, rolling = 0;

	kept = place();
	folder = find_folder(find_folder(0, "MANHWA  "), file.name);
	good = folder && start(chapter_in(*kept), (*kept & 65535) * 16);
	for (;;) {
		if (!good) {
			message("Can't open this part.", "Copy it again from the PC");
			return 0;
		}
		if (redraw)
			show();
		redraw = 1;
		*kept = to_place();
		if (++moved % 64 == 0)
			keep();                 /* in case the battery runs out */
again:
		k = nk->key();
		if (k < 0) {
			/* a key that is held down scrolls on; a short press doesn't */
			for (k = rolling ? 1 : 12; k && nk->held() & (1u << K_DOWN | 1u << K_UP); k--)
				nk->wait(20);
			rolling = !!(nk->held() & (1u << K_DOWN | 1u << K_UP));
			k = !rolling ? nk->wait_key() : nk->held() & 1u << K_DOWN ? K_DOWN : K_UP;
		} else {
			rolling = 0;
		}
		by = 0;
		if (leaving(k))
			return k == K_END;
		if (k == K_DOWN || k == K_0 + 8)
			by = TAP;
		else if (k == K_UP || k == K_0 + 2)
			by = -TAP;
		else if (k == K_OK || k == K_VOLDOWN || k == K_0 + 5)
			by = SCREEN;
		else if (k == K_VOLUP)
			by = -SCREEN;
		if (by) {
			if (scroll(by)) {
				redraw = 0;
			} else {
				/* at the end of a part: only a new press goes on, not a held key */
				nk->wait(250);
				nk->forget_keys();
				while (nk->held() & (1u << K_DOWN | 1u << K_UP))
					nk->wait(20);
				if (by > 0)
					good = next_part();
				else if (chapter)
					good = start(chapter - 1, ~0u);
				else
					goto again;
			}
		} else if (k == K_LEFT || k == K_RIGHT || k == K_0 + 4 || k == K_0 + 6) {
			int right = k == K_RIGHT || k == K_0 + 6;

			if (zoom && k < K_0) {
				old_x = x;
				x += right ? 60 : -60;
				limit();
				if (x == old_x)
					goto again;
			} else if (right) {
				good = next_part();
			} else if (chapter) {
				good = start(chapter - 1, 0);
			} else {
				goto again;
			}
		} else if ((k == K_0 + 1 && zoom) || (k == K_0 + 3 && !zoom && size[1].w) || (k == K_RSOFT && size[1].w)) {
			set_zoom(s.size = !zoom);
		} else if (k == K_STAR) {
			mark_change(to_place());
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
	shelf("Manhwa", "No manhwa on the card.");
}
