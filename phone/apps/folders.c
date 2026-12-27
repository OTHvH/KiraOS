/* Music folders, opened from the options of the phone's music player: which songs it
 * plays, all of them or those in one folder. The player itself stays the phone's own;
 * it only gets another place to look for songs. */
#include "ui.h"

typedef uint16_t wchar;

/* The phone's own functions for folders. e gets the 32 bytes that the card has about a
 * file, name its long name; both give less than 0 at the end. */
#define fs_first ((int (*)(const wchar *, uint32_t, uint32_t, void *, wchar *, uint32_t, void *))0xF0260071)
#define fs_next  ((int (*)(int, void *, wchar *, uint32_t, void *))0xF0260211)
#define fs_end   ((int (*)(int))0xF0261037)

/* 1 = the player looks for songs again when it opens */
#define LOOK_AGAIN (*(volatile uint8_t *)0xF00F02A4)

enum { MOST = 120, NAME = 24, DEEP = 6, ROWS = 6, HIGH = 43, FIRST = 34 };

/* All folders, each one followed by those inside it. 0 is the whole card. */
static struct { uint8_t in, deep; uint16_t songs; char file[11], name[NAME + 1]; } dir[MOST];
static uint32_t count, shown;
static uint8_t row[MOST];                       /* the folders with songs in them */

static int same(const char *a, const char *b, uint32_t n)
{
	while (n--)
		if (*a++ != *b++)
			return 0;
	return 1;
}

/* The place of folder n on the card, without E:\ */
static wchar *path_of(wchar *p, uint32_t n)
{
	uint32_t i;

	if (!n)
		return p;
	p = path_of(p, dir[n].in);
	for (i = 0; i < 11 && (i < 8 || dir[n].file[i] != ' '); i++) {
		if (i == 8)
			*p++ = '.';
		if (dir[n].file[i] != ' ')
			*p++ = (uint8_t)dir[n].file[i];
	}
	*p++ = '\\';
	return p;
}

static int is_song(const char *ext)
{
	static const char kinds[] = "MP3AMRAACWAVMIDIMY";
	uint32_t i;

	for (i = 0; i < sizeof(kinds) - 1; i += 3)
		if (same(ext, kinds + i, 3))
			return 1;
	return 0;
}

static void add(uint32_t in, uint32_t at, const char *file, const wchar *name)
{
	uint32_t i, plain = 1;

	/* the ones behind it move up, from the last byte on */
	for (i = count++ * sizeof(dir[0]); i > at * sizeof(dir[0]); i--)
		((volatile uint8_t *)dir)[i - 1 + sizeof(dir[0])] = ((uint8_t *)dir)[i - 1];
	dir[at].in = in;
	dir[at].deep = dir[in].deep + 1;
	dir[at].songs = 0;
	for (i = 0; i < 11; i++)
		dir[at].file[i] = file[i];
	for (i = 0; i < NAME && name[i]; i++) {
		dir[at].name[i] = name[i];
		if (name[i] < ' ' || name[i] > '~')
			plain = 0;
	}
	if (!plain || !i)                       /* our letters are only the plain ones */
		for (i = 0; i < 8 && file[i] != ' '; i++)
			dir[at].name[i] = file[i] >= ' ' && file[i] <= '~' ? file[i] : '_';
	dir[at].name[i] = 0;
}

/* Counts the songs in folder n and puts the folders in it behind it. */
static void look_in(uint32_t n)
{
	static wchar path[128], name[48];
	static char e[64] __attribute__((aligned(4)));
	uint32_t at = n + 1, songs = 0, i;
	wchar *p = path;
	int h, r;

	*p++ = 'E'; *p++ = ':'; *p++ = '\\';
	p = path_of(p, n);
	*p++ = '*'; *p = 0;
	h = r = fs_first(path, 0, 0, e, name, sizeof(name), 0);
	for (; r >= 0; r = fs_next(h, e, name, sizeof(name), 0)) {
		if ((e[11] & 0x0A) || e[0] == '.')
			continue;
		if (!(e[11] & 0x10))
			songs += is_song(e + 8);
		else if (count < MOST && dir[n].deep < DEEP && e[0] != '@' && (n || !same(e, "APPS       ", 11)))
			add(n, at++, e, name);
	}
	if (h >= 0)
		fs_end(h);
	for (i = n; ; i = dir[i].in) {
		dir[i].songs += songs;
		if (!i)
			break;
	}
}

static void show_row(uint32_t i, uint32_t chosen)
{
	uint32_t n = row[i], y = FIRST + i % ROWS * HIGH, x = 20, ink, back = i == chosen ? ACCENT : PANEL;
	char t[24], *p, *q;

	ink = i == chosen ? ON_ACC : INK;
	nk->box(8, y, 224, HIGH - 4, 10, back, BACK);
	if (n)
		x += (dir[n].deep - 1) * 10;
	nk->put(1, x, y + 1, dir[n].name, ink, back);
	p = digits(t, dir[n].songs, 1);
	for (q = " songs"; *q; )
		*p++ = *q++;
	*p = 0;
	if (dir[n].songs == 1)
		p[-1] = 0;
	nk->put(1, x, y + 19, t, i == chosen ? ON_ACC : QUIET, back);
}

static void show_all(uint32_t chosen)
{
	uint32_t i = chosen - chosen % ROWS, end = i + ROWS;
	char t[16], *p;

	clear(FIRST - 2, 298 - FIRST);
	for (; i < end && i < shown; i++)
		show_row(i, chosen);
	clear(298, 22);
	mid(1, 298, "OK: play", ACCENT, BACK);
	if (shown > ROWS) {
		p = digits(t, chosen / ROWS + 1, 1);
		*p++ = '/';
		digits(p, (shown + ROWS - 1) / ROWS, 1);
		nk->put(1, 206, 298, t, QUIET, BACK);
	}
}

void app(const struct nk *n)
{
	static wchar path[128];
	uint32_t i, j, at = 0, old;
	uint16_t *now;
	wchar *p;
	int k;

	nk = n;
	now = nk->home + H_FOLDER;
	page("Music folders", "Looking for songs");
	nk->wait(1);
	count = 1;
	for (i = 0; "All songs"[i]; i++)
		dir[0].name[i] = "All songs"[i];
	for (i = 0; i < count; i++) {
		look_in(i);
		nk->wait(1);                    /* the phone gets a moment too */
		k = nk->key();
		if (leaving(k))
			return;
	}
	for (i = 0; i < count; i++) {
		if (i && !dir[i].songs)
			continue;
		p = path_of(path, i);
		*p = 0;
		if (i && p - path >= FOLDER_MAX)        /* the player could not get its name */
			continue;
		for (j = 0; path[j] && path[j] == now[j]; j++)
			;
		if (path[j] == now[j])
			at = shown;             /* what it plays now */
		row[shown++] = i;
	}
	show_all(at);
	for (;;) {
		k = nk->wait_key();
		if (leaving(k))
			return;
		old = at;
		if (k == K_UP)
			at = at ? at - 1 : shown - 1;
		if (k == K_DOWN)
			at = at + 1 < shown ? at + 1 : 0;
		if (k == K_RIGHT)
			at = at + ROWS < shown ? at + ROWS : shown - 1;
		if (k == K_LEFT)
			at = at >= ROWS ? at - ROWS : 0;
		if (at / ROWS != old / ROWS) {
			show_all(at);
		} else if (at != old) {
			show_row(old, at);
			show_row(at, at);
		}
		if (k != K_OK && k != K_LSOFT && k != K_RSOFT)
			continue;
		p = path_of(path, row[at]);
		*p = 0;
		for (i = j = 0; i < FOLDER_MAX; i++) {
			if (now[i] != path[i])
				j = 1;
			now[i] = path[i];
			if (!path[i])
				break;
		}
		if (j)
			LOOK_AGAIN = 1;
		nk->home[H_GO] = 1;
		return;
	}
}
