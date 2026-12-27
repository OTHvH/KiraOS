/* What Books, Manga and Manhwa share: the shelf with covers, contents, the options
 * menu, saved places and bookmarks. The files are described in FORMAT.txt. */
#include "ui.h"

enum { KEPT = 40, MARKS = 18, ROWS = 10 };

/* Kept on the card, 472 bytes. place is a letter of the text in Books, and
 * part * 65536 + page in Manga (highest bit: read from left to right), and
 * part * 65536 + row / 16 in Manhwa. */
static struct {
	uint8_t version, colours, size, spare;
	uint32_t last;
	struct { uint32_t id, place; } kept[KEPT], mark[MARKS];
} s;

static uint8_t buf[512] __attribute__((aligned(4)));
static uint16_t line[64];               /* dots on their way to the screen */
static struct nk_file file;             /* the open .NKB or .NKS file */

/* Division for the compiler, much smaller than its own one. The rest is in the high half. */
unsigned long long __aeabi_uidivmod(uint32_t a, uint32_t b)
{
	uint32_t r = 0, i;

	for (i = 0; i < 32; i++) {
		r = r << 1 | a >> 31;
		a <<= 1;
		if (r >= b) {
			r -= b;
			a++;
		}
	}
	return (unsigned long long)r << 32 | a;
}

uint32_t __aeabi_uidiv(uint32_t a, uint32_t b) { return __aeabi_uidivmod(a, b); }

struct head {
	char magic[4];
	uint16_t version, flags;
	uint32_t id, length, cover, title, contents, entries;
	struct { uint32_t pages, table; } size[3];
};
static struct head head;

static void copy(void *to, const void *from, uint32_t n)
{
	uint8_t *a = to;
	const uint8_t *b = from;

	while (n--)
		*a++ = *b++;
}

/* Reads one block of f, which itself stays at its start */
static int block(const struct nk_file *f, uint32_t n)
{
	struct nk_file g = *f;

	nk->skip(&g, n);
	return nk->read(&g, buf);
}

static int open_head(uint32_t index)
{
	return nk->find(&file, FOLDER, ENDING, index) && block(&file, 0) &&
	       (copy(&head, buf, sizeof(head)), 1) && *(uint32_t *)head.magic == MAGIC && head.version == 1;
}

static void keep(void) { nk->save(&s, sizeof(s)); }

/* The kept place of the open file, which moves to the front of the list */
static uint32_t *place(void)
{
	uint32_t i, p = 0;

	for (i = 0; i < KEPT - 1 && s.kept[i].id != head.id; i++)
		;
	if (s.kept[i].id == head.id)
		p = s.kept[i].place;
	for (; i; i--)
		s.kept[i] = s.kept[i - 1];
	s.kept[0].id = head.id;
	s.kept[0].place = p;
	return &s.kept[0].place;
}

/* A text picture (2 bits per dot) that starts at byte `at` of block n */
static void label(uint32_t n, uint32_t at, uint32_t x, uint32_t y, uint32_t w, uint32_t h,
                  uint32_t ink, uint32_t back)
{
	struct nk_file f = file;
	uint16_t shade[4];
	uint32_t i, j;

	for (i = 0; i < 4; i++)
		shade[i] = nk->mix(back, ink, i * 43 >> 2);
	nk->skip(&f, n);
	nk->read(&f, buf);
	nk->window(x, y, w, h);
	for (j = 0; j < h; j++) {
		for (i = 0; i < w; i++) {
			if (at == 512) {
				nk->read(&f, buf);
				at = 0;
			}
			line[i & 15] = shade[buf[at] >> (6 - 2 * (i & 3)) & 3];
			if ((i & 3) == 3)
				at++;
			if ((i & 15) == 15)
				nk->row(line, 16);
		}
	}
}

static void cover(uint32_t x, uint32_t y)
{
	struct nk_file f = file;
	uint32_t i, j;

	nk->skip(&f, head.cover);
	nk->window(x, y, 48, 64);
	for (j = 0; j < 64; j++) {
		for (i = 0; i < 48; i++) {
			uint32_t at = j * 24 + (i >> 1);

			if (!(at & 511) && !(i & 1))
				nk->read(&f, buf);
			line[i] = nk->mix(0, 0xFFFF, (buf[at & 511] >> (i & 1 ? 0 : 4) & 15) * 137 >> 6);
		}
		nk->row(line, 48);
	}
}

static char *add(char *t, const char *from)
{
	while (*from)
		*t++ = *from++;
	*t = 0;
	return t;
}

/* Text number i of a row of texts with a 0 after each */
static char *nth(char *t, const char *from, uint32_t i)
{
	while (i)
		if (!*from++)
			i--;
	return add(t, from);
}

/* The next key, with 2, 4, 5, 6 and 8 as arrows and OK */
static int arrow_key(void)
{
	int k = nk->wait_key();

	return k == K_0 + 2 ? K_UP : k == K_0 + 8 ? K_DOWN : k == K_0 + 4 ? K_LEFT : k == K_0 + 6 ? K_RIGHT :
	       k == K_0 + 5 ? K_OK : k;
}

/* "a / b" with the right edge at x */
static void two(uint32_t x, uint32_t y, uint32_t a, uint32_t b, uint32_t colour, uint32_t back)
{
	char t[24], *e = digits(t, a, 1);

	*e++ = ' '; *e++ = '/'; *e++ = ' ';
	digits(e, b, 1);
	nk->put(1, x - nk->width(1, t), y, t, colour, back);
}

static void shelf_row(uint32_t index, int on)
{
	uint32_t y = 40 + index % 3 * 84, back = on ? nk->look[L_CHOSEN] : BACK, i;

	nk->box(4, y, 232, 80, 10, back, BACK);
	if (on)
		nk->box(4, y + 16, 4, 48, 0, ACCENT, 0);
	if (!open_head(index)) {
		nk->put(1, 16, y + 30, "Can't read this file", INK, back);
		return;
	}
	cover(14, y + 8);
	label(head.title, 0, 70, y + 6, 160, 48, INK, back);
	for (i = 0; i < KEPT && s.kept[i].id != head.id; i++)
		;
	if (i == KEPT) {
		nk->put(1, 70, y + 56, "New", ACCENT, back);
	} else {
		char t[32];

		describe(t, s.kept[i].place);
		nk->put(1, 70, y + 56, t, QUIET, back);
#ifdef BAR
		nk->box(112, y + 63, 112, 4, 0, nk->mix(back, QUIET, 12), 0);
		i = progress(s.kept[i].place) * 112 / 100;
		if (i)
			nk->box(112, y + 63, i, 4, 0, ACCENT, 0);
#endif
	}
}

/* Lets the user choose from the contents. Gives its number, or -1 */
static int contents(uint32_t now)
{
	uint32_t i, top = ~0u, old = now;
	int k;

	clear(0, 320);
	mid(0, 4, "Contents", INK, BACK);
	for (;;) {
		for (i = now / ROWS * ROWS; i < now / ROWS * ROWS + ROWS; i++) {
			uint32_t y = 40 + i % ROWS * 26, back = i == now ? ACCENT : BACK;

			if (top == now / ROWS && i != now && i != old)
				continue;
			nk->box(6, y, 228, 25, i == now ? 7 : 0, back, BACK);
			if (i < head.entries)
				label(head.contents + 2 * i, 36, 16, y + 3, 208, 19, i == now ? ON_ACC : INK, back);
		}
		if (top != now / ROWS) {
			clear(302, 18);
			two(228, 300, now / ROWS + 1, (head.entries + ROWS - 1) / ROWS, QUIET, BACK);
		}
		top = now / ROWS;
		old = now;
		k = arrow_key();
		if (leaving(k))
			return -1;
		if (k == K_OK)
			return now;
		if ((k == K_UP) && now)
			now--;
		if ((k == K_DOWN) && now + 1 < head.entries)
			now++;
		if (k == K_LEFT)
			now = now > ROWS ? now - ROWS : 0;
		if (k == K_RIGHT)
			now = now + ROWS < head.entries ? now + ROWS : head.entries - 1;
	}
}

/* A list of short lines that say() writes. Gives the chosen one, or -1 */
static void say(uint32_t kind, uint32_t i, char *t);

static int choose(const char *title, uint32_t kind, uint32_t n, uint32_t now)
{
	uint32_t i;
	char t[32];
	int k;

	page(title, "OK");
	for (;;) {
		for (i = now & ~7u; i < (now | 7) + 1; i++) {
			uint32_t back = i == now ? ACCENT : PANEL;

			if (i >= n) {
				clear(42 + (i & 7) * 32, 29);
				continue;
			}
			say(kind, i, t);
			nk->box(8, 42 + (i & 7) * 32, 224, 29, 9, back, BACK);
			nk->put(1, 20, 47 + (i & 7) * 32, t, i == now ? ON_ACC : INK, back);
		}
		k = arrow_key();
		if (leaving(k))
			return -1;
		if (k == K_OK)
			return now;
		if (k == K_UP)
			now = now ? now - 1 : n - 1;
		if (k == K_DOWN)
			now = now + 1 < n ? now + 1 : 0;
	}
}

/* ---- Bookmarks: the newest first ---- */

static uint32_t mark_find(uint32_t p)
{
	uint32_t i;

	for (i = 0; i < MARKS && !(s.mark[i].id == head.id && same_page(s.mark[i].place, p)); i++)
		;
	return i;
}

static void mark_change(uint32_t p)
{
	uint32_t i = mark_find(p);

	if (i < MARKS) {
		for (; i < MARKS - 1; i++)
			s.mark[i] = s.mark[i + 1];
		s.mark[i].id = 0;
	} else {
		for (i = MARKS - 1; i; i--)
			s.mark[i] = s.mark[i - 1];
		s.mark[0].id = head.id;
		s.mark[0].place = p;
	}
}

/* Bookmark number n of the open file, or MARKS */
static uint32_t mark_number(uint32_t n)
{
	uint32_t i;

	for (i = 0; i < MARKS; i++)
		if (s.mark[i].id == head.id && !n--)
			break;
	return i;
}

/* Chooses a bookmark: gives its place in *p */
static int marks(uint32_t *p)
{
	uint32_t n = 0;
	int k;

	while (mark_number(n) < MARKS)
		n++;
	if (!n) {
		page("Bookmarks", "BACK");
		mid(1, 130, "No bookmarks yet.", INK, BACK);
		mid(1, 156, "Press * on a page.", QUIET, BACK);
		nk->wait_key();
		return 0;
	}
	k = choose("Bookmarks", 1, n, 0);
	if (k < 0)
		return 0;
	*p = s.mark[mark_number(k)].place;
	return 1;
}

/* ---- A series: its parts are files in a folder with the name of the series ---- */

#ifdef PART_ENDING
static struct nk_file part;             /* the open part */
static uint32_t folder, chapter;

static uint32_t chapter_in(uint32_t p) { return (p << 1) >> 17; }

static void describe(char *t, uint32_t p)
{
	t = digits(add(t, "Part "), chapter_in(p) + 1, 1);
	digits(add(t, ", page "), page_in(p), 1);
}

static int same(const char *a, const char *b)
{
	uint32_t i;

	for (i = 0; i < 8 && a[i] == b[i]; i++)
		;
	return i == 8;
}

/* The folder with this name inside `in`, 0 if it is not there */
static uint32_t find_folder(uint32_t in, const char *name)
{
	struct nk_file f;
	uint32_t i;

	for (i = 0; nk->list(&f, in, 0, i); i++)
		if (same(f.name, name))
			return f.cluster;
	return 0;
}

static void message(const char *a, const char *b)
{
	clear(0, 320);
	mid(1, 136, a, INK, BACK);
	mid(1, 162, b, QUIET, BACK);
	nk->wait_key();
}

static int open_chapter(uint32_t c)
{
	char name[8];
	uint32_t i;

	if (c >= head.entries || !block(&file, head.contents + 2 * c))
		return 0;
	i = ((uint32_t *)buf)[1];
	copy(name, buf + 8, 8);
	/* normally the files are in the folder in the order they were made */
	if (!nk->list(&part, folder, PART_ENDING, i) || !same(part.name, name))
		for (i = 0;; i++) {
			if (!nk->list(&part, folder, PART_ENDING, i))
				return 0;
			if (same(part.name, name))
				break;
		}
	chapter = c;
	return block(&part, 0) && *(uint32_t *)buf == PART_MAGIC;
}

/* Shows the name of the open part for a moment */
static void show_name(void)
{
	clear(0, 320);
	mid(1, 120, "Next:", QUIET, BACK);
	label(head.contents + 2 * chapter, 36, 16, 148, 208, 19, INK, BACK);
	nk->wait(700);
}
#endif

/* The shelf. read_it() gives 1 to leave the app. */
static int read_it(void);

static void shelf(const char *title, const char *none)
{
	uint32_t count = 0, now = 0, old, i;
	int k, all = 1;

	if (!nk->load(&s, sizeof(s)) || s.version != 1) {
		for (i = 0; i < sizeof(s); i++)
			((uint8_t *)&s)[i] = 0;
		s.version = 1;
		s.size = FIRST_SIZE;
	}
	while (count < 500 && nk->find(&file, FOLDER, ENDING, count)) {
		if (s.last && block(&file, 0) && ((struct head *)buf)->id == s.last)
			now = count;
		count++;
	}
	if (!count) {
		page(title, "BACK: menu");
		mid(1, 110, none, INK, BACK);
		mid(1, 140, "Make them on the PC with", QUIET, BACK);
		mid(1, 162, "Books and manga", ACCENT, BACK);
		nk->wait_key();
		return;
	}
	old = now;
	for (;;) {
		if (all) {
			clear(0, 320);
			nk->put(0, 12, 4, title, INK, BACK);
		}
		if (all || old != now)
			for (i = now / 3 * 3; i < now / 3 * 3 + 3; i++) {
				if (i >= count)
					clear(40 + i % 3 * 84, 84);
				else if (all || old / 3 != now / 3 || i == old || i == now)
					shelf_row(i, i == now);
			}
		if (all || old != now) {
			nk->box(130, 8, 110, 24, 0, BACK, 0);
			two(228, 10, now + 1, count, QUIET, BACK);
		}
		if (all)
			mid(1, 298, "OK: read", ACCENT, BACK);
		all = 0;
		old = now;
		k = arrow_key();
		if (leaving(k))
			return;
		if ((k == K_UP) && now)
			now--;
		if ((k == K_DOWN) && now + 1 < count)
			now++;
		if (k == K_LEFT)
			now = now > 3 ? now - 3 : 0;
		if (k == K_RIGHT)
			now = now + 3 < count ? now + 3 : count - 1;
		if ((k == K_OK) && open_head(now)) {
			s.last = head.id;
			i = read_it();
			keep();
			if (i)
				return;
			all = 1;
		}
	}
}
