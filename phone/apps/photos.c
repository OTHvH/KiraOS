/* The pictures on the card, in a grid: all .JPG files in the outer folder, in the
 * folders there and one folder deeper. OK shows one on the whole screen. Reads
 * ordinary JPEG files; of the progressive kind only the coarse first pass.
 *
 * The left key opens the options: Enhance (enhance.c, from the file
 * APPS\PHOTOS\ENHANCE.BIN), turn, delete, details. */
#include "ui.h"
#ifndef HOST
#include "phone_part.h"
#endif

enum { MOST = 240, NAMES = 24, TILE = 72, TALL = 84 };

#include "photo_file.h"

static struct photo photos[MOST];
static uint32_t count, chosen;

#include "photo_path.h"

static int open_photo(uint32_t n, uint32_t from) { return open_file(photos + n, from); }


/* ---- The grid ------------------------------------------------------------------ */

static void corner(uint32_t n, uint32_t *x, uint32_t *y)
{
	*x = 6 + n % 3 * 78;
	*y = 32 + n % 9 / 3 * 88;
}

static void frame(uint32_t n, uint32_t colour)
{
	uint32_t x, y;

	corner(n, &x, &y);
	nk->box(x - 3, y - 3, TILE + 6, 3, 0, colour, 0);
	nk->box(x - 3, y + TALL, TILE + 6, 3, 0, colour, 0);
	nk->box(x - 3, y, 3, TALL, 0, colour, 0);
	nk->box(x + TILE, y, 3, TALL, 0, colour, 0);
}

static int draw_tile(uint32_t n)
{
	uint32_t x, y;
	int r;

	corner(n, &x, &y);
	small_one = turned = 0;
	r = open_photo(n, 0) ? jpeg(x, y, TILE, TALL, 0, -1, 0) : 0;
	if (r == 3 && open_photo(n, small_one))
		r = jpeg(x, y, TILE, TALL, upright(turned), 0, 1);
	photos[n].turn = upright(turned);
	if (!r)
		nk->put(1, x + 30, y + 32, "?", QUIET, PANEL);
	return r;
}

static void title(void)
{
	char t[16], *p;

	clear(0, 28);
	nk->put(0, 8, 2, "Photos", INK, BACK);
	p = digits(t, chosen + 1, 1);
	*p++ = '/';
	digits(p, count, 1);
	nk->put(1, 232 - nk->width(1, t), 6, t, QUIET, BACK);
}

static void add_folder(uint32_t folder, uint32_t deep)
{
	static const char ext[] = "JPG";
	struct nk_file f;
	uint32_t i, j;

	for (i = 0; nk->list(&f, folder, ext, i); i++) {
		if (count == MOST)              /* the newest ones are at the end: the oldest go */
			for (count--, j = 0; j < count; j++)
				photos[j] = photos[j + 1];
		for (j = 0; j < 8; j++)
			photos[count].name[j] = f.name[j];
		photos[count].cluster = f.cluster;
		photos[count].turn = 0;
		photos[count++].size = f.size;
	}
	if (deep)
		for (i = 0; i < NAMES && nk->list(&f, folder, 0, i); i++)
			if (f.name[0] != 'A' || f.name[1] != 'P' || f.name[2] != 'P' || f.name[3] != 'S' || f.name[4] != ' ')
				add_folder(f.cluster, deep - 1);
}

/* ---- The better one ------------------------------------------------------------------ */

/* One that stayed behind when a call ended this app */
static void give_back_old(void)
{
	uint32_t *b, *next, n;

	for (n = 0, b = PHONE_LIST; b && b[0] == PHONE_MARK && n < 200; n++, b = next) {
		next = (uint32_t *)b[1];
		if (b[8] == OURS_1 && b[9] == OURS_2)
			phone_free(b + 8);
	}
}

/* The phone may take the memory back between turns, and the code in it is gone then */
static uint32_t *loaded;
static void *back[5];
static const struct nk *menu;

static void check(void)
{
	if (!is_there(loaded))
		__builtin_longjmp(back, 1);
}

static void wait_checked(uint32_t ms)
{
	menu->wait(ms);
	check();
}

static int wait_key_checked(void)
{
	int k = menu->wait_key();

	check();
	return k;
}

/* As enhance(); -1 also when there is no file or no memory for it */
static int better_one(struct photo *p, uint32_t turn)
{
	struct { char magic[4]; uint32_t size, memory, sum; } head;
	static struct nk ours;
	struct nk_file f;
	uint8_t *to;
	uint32_t i, j, now = 0;
	int r;

	if (!nk->find(&f, "PHOTOS", "BIN", 0) || nk->read(&f, s) != 512)
		return -1;
	for (i = 0; i < sizeof(head); i++)
		((uint8_t *)&head)[i] = s[i];
	if (head.magic[0] != 'N' || head.magic[3] != 'E' || head.memory < head.size ||
	    phone_largest() < head.memory + KEEP_FREE)
		return -1;
	loaded = phone_alloc(head.memory + OURS * 4 + 32, 0, PHONE_NOTHING);
	if (!loaded)
		return -1;
	loaded[0] = OURS_1;
	loaded[1] = OURS_2;
	to = (uint8_t *)(((uint32_t)(loaded + OURS) + 31) & ~31u);
	for (i = 0; i < head.memory; i++)
		to[i] = 0;
	for (i = 0; i < head.size && nk->read(&f, s) > 0; i += 512)
		for (j = 0; j < 512 && i + j < head.size; j += 4)
			now += *(uint32_t *)(to + i + j) = *(uint32_t *)(s + j);
	r = -1;
	if (now == head.sum && i >= head.size) {
		*(volatile uint32_t *)0xA0530004u = 0x13;       /* the cache must see the new code */
		menu = nk;
		for (i = 0; i < sizeof(ours) / 4; i++)
			((uint32_t *)&ours)[i] = ((const uint32_t *)nk)[i];
		ours.wait = wait_checked;
		ours.wait_key = wait_key_checked;
		if (__builtin_setjmp(back))
			r = -1;
		else
			r = ((int (*)(const struct nk *, struct photo *, uint32_t))(to + 1))(&ours, p, turn);
	}
	give_back_old();
	return r;
}

/* What the left and the right key do, over the photo */
static void keys(const char *left_, const char *ok, const char *right_)
{
	nk->box(0, 298, 240, 22, 0, PANEL, 0);
	nk->put(1, 6, 300, left_, ACCENT, PANEL);
	mid(1, 300, ok, INK, PANEL);
	nk->put(1, 234 - nk->width(1, right_), 300, right_, ACCENT, PANEL);
}

/* ---- Options ------------------------------------------------------------------- */

enum { DO_NOTHING = -1, DO_ENHANCE, DO_TURN, DO_DELETE, DO_DETAILS, DOS };

static void say(uint32_t y, const char *t) { mid(1, y, t, INK, BACK); }

static void one_line(uint32_t i, uint32_t on)
{
	static const char what[DOS][8] = { "Enhance", "Turn", "Delete", "Details" };

	nk->box(8, 40 + 38 * i, 224, 34, 8, on ? ACCENT : PANEL, BACK);
	nk->put(1, 20, 48 + 38 * i, what[i], on ? ON_ACC : INK, on ? ACCENT : PANEL);
}

/* Gives one of the DO_, or -1; the red key is kept in pressed */
static int choose(void)
{
	int i, now = 0, k;

	page("Options", "");
	keys("", "OK", "Back");
	for (i = 0; i < DOS; i++)
		one_line(i, i == now);
	for (;;) {
		pressed = k = nk->wait_key();
		if (leaving(k) || k == K_RSOFT)
			return DO_NOTHING;
		if (k == K_OK || k == K_LSOFT)
			return now;
		if (k > K_0 && k <= K_0 + DOS)
			return k - K_0 - 1;
		if (k == K_UP || k == K_DOWN) {
			one_line(now, 0);
			now = (now + (k == K_DOWN ? 1 : DOS - 1)) % DOS;
			one_line(now, 1);
		}
	}
}

static char *name_of(char *t)
{
	uint32_t i;

	for (i = 0; i < 8 && photos[chosen].name[i] != ' '; i++)
		*t++ = photos[chosen].name[i];
	*t = 0;
	return t;
}

static void details(void)
{
	char t[24], *p;
	uint32_t kb = (photos[chosen].size + 1023) / 1024;

	small_one = turned = wide = high = 0;
	if (open_photo(chosen, 0))
		jpeg(0, 0, 1, 1, 0, 1, 0);
	page("Details", "OK");
	name_of(t);
	say(110, t);
	p = digits(t, wide, 1);
	*p++ = ' ';
	*p++ = 'x';
	*p++ = ' ';
	digits(p, high, 1);
	say(140, t);
	p = digits(t, kb, 1);
	*p++ = ' ';
	*p++ = 'K';
	*p++ = 'B';
	*p = 0;
	say(170, t);
	pressed = nk->wait_key();
}

/* 1 = the photo is gone. OK alone does not delete, so that nobody does it by accident. */
static int ask_delete(void)
{
	char t[12];
	uint32_t i;
	int k;

	page("Delete?", "");
	keys("Delete", "", "No");
	name_of(t);
	say(130, t);
	say(156, "It can't be brought back.");
	do
		pressed = k = nk->wait_key();
	while (k != K_LSOFT && k != K_RSOFT && !leaving(k));
	if (k != K_LSOFT)
		return 0;
	if (!delete_photo(photos + chosen)) {
		page("Delete", "OK: go on");
		say(140, "This one can't be deleted.");
		pressed = nk->wait_key();
		return 0;
	}
	for (count--, i = chosen; i < count; i++)
		photos[i] = photos[i + 1];
	if (chosen >= count)
		chosen = count ? count - 1 : 0;
	return 1;
}

static void enhanced(uint32_t extra)
{
	static struct photo made;
	uint32_t i;
	int k;

	made = photos[chosen];
	k = better_one(&made, (made.turn + extra) & 3);
	pressed = k == 2 ? K_END : -1;
	if (k == 3) {                   /* the first one is still there: this one comes before it */
		if (count == MOST)
			count--;
		for (i = count++; i > chosen; i--)
			photos[i] = photos[i - 1];
	}
	if (k == 1 || k == 3)
		photos[chosen] = made;
	if (k == 3 || k < 0) {
		page("Enhance", "OK: go on");
		say(120, k < 0 ? "That did not work." : "The new photo is saved.");
		say(146, k < 0 ? "Your photo is unchanged." : "The first one stays too.");
		pressed = nk->wait_key();
	}
}

/* One photo on the whole screen. Gives the key that ended it. */
static int show(void)
{
	uint32_t extra = 0;
	int k = -1;

	for (;;) {
		nk->box(0, 0, 240, 320, 0, 0, 0);
		small_one = turned = 0;
		if (!open_photo(chosen, 0)) {
			k = 0;
		} else {
			/* the first look at the file tells which side is up */
			k = jpeg(0, 0, 240, 320, (photos[chosen].turn + extra) & 3, 1, 0);
			if (k != 2 && upright(turned) != photos[chosen].turn) {
				photos[chosen].turn = upright(turned);
				continue;
			}
		}
		if (!k)
			nk->centred(150, 2, "NOT READABLE", 0xFFFF, 0);
		if (k != 2)
			keys("Options", "OK: turn", "Back");
		k = k == 2 ? pressed : nk->wait_key();
		if (leaving(k) || k == K_RSOFT)
			return k;
		if (k == K_LSOFT) {
			k = choose();
			if (k == DO_ENHANCE)
				enhanced(extra);
			if (k == DO_DELETE)
				ask_delete();
			if (k == DO_DETAILS)
				details();
			if (pressed == K_END || !count)
				return pressed;
			extra = k == DO_TURN ? extra + 1 : k == DO_ENHANCE || k == DO_DELETE ? 0 : extra;
			continue;
		}
		if (k == K_OK || k == K_0 + 5) {
			extra++;                /* turned by a quarter */
		} else if (k == K_RIGHT || k == K_DOWN || k == K_0 + 6) {
			chosen = chosen + 1 < count ? chosen + 1 : 0;
			extra = 0;
		} else if (k == K_LEFT || k == K_UP || k == K_0 + 4) {
			chosen = chosen ? chosen - 1 : count - 1;
			extra = 0;
		}
	}
}

void app(const struct nk *n)
{
	uint32_t i, x, y, page_now = ~0u, done = 0, old;
	int k;

	nk = n;
	give_back_old();
	page("Photos", "");
	mid(1, 150, "Looking for photos...", QUIET, BACK);
	add_folder(1, 2);
	for (i = 0; i < count / 2; i++) {       /* the newest first */
		struct photo p = photos[i];

		photos[i] = photos[count - 1 - i];
		photos[count - 1 - i] = p;
	}
	for (;;) {
		if (!count) {
			page("Photos", "BACK: menu");
			mid(1, 130, "No photos on the card yet.", INK, BACK);
			mid(1, 156, "Photos are .JPG files.", QUIET, BACK);
			nk->wait_key();
			return;
		}
		if (chosen / 9 != page_now) {
			page_now = chosen / 9;
			page("", "");
			keys("Delete", "OK: open", "Back");
			title();
			for (i = page_now * 9; i < page_now * 9 + 9 && i < count; i++) {
				corner(i, &x, &y);
				nk->box(x, y, TILE, TALL, 0, PANEL, 0);
			}
			frame(chosen, ACCENT);
			done = 0;
		}
		k = -1;
		if (done < 9 && page_now * 9 + done < count) {
			nk->wait(1);
			k = nk->key();
			if (k < 0) {
				if (draw_tile(page_now * 9 + done) == 2)
					k = pressed;
				else
					done++;
			}
			if (k < 0)
				continue;
		} else {
			k = nk->wait_key();
		}
		if (leaving(k) || k == K_RSOFT)
			return;
		if (k == K_LSOFT) {
			ask_delete();
			if (pressed == K_END)
				return;
			page_now = ~0u;
			continue;
		}
		old = chosen;
		if (k == K_RIGHT)
			chosen = chosen + 1 < count ? chosen + 1 : 0;
		if (k == K_LEFT)
			chosen = chosen ? chosen - 1 : count - 1;
		if (k == K_DOWN)
			chosen = chosen + 3 < count ? chosen + 3 : chosen / 3 < (count - 1) / 3 ? count - 1 : 0;
		if (k == K_UP)
			chosen = chosen >= 3 ? chosen - 3 : count - 1;
		if (k > K_0 && k <= K_9 && page_now * 9 + k - K_0 - 1 < count) {
			chosen = page_now * 9 + k - K_0 - 1;
			k = K_OK;
		}
		if (k == K_OK) {
			if (show() == K_END)
				return;
			page_now = ~0u;
			continue;
		}
		if (old != chosen && chosen / 9 == page_now) {
			frame(old, BACK);
			frame(chosen, ACCENT);
			title();
		}
	}
}
