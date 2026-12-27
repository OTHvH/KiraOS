/* The menu: the phone's own apps and ours in one list. The pictures come from
 * the look file; an app that is not in it gets the picture from its own file. */
#include "ui.h"
#include "music_part.h"

enum { MOST = 60, PHONE_APPS = 24, OWN_PICTURE = 0 };

static uint8_t buf[512] __attribute__((aligned(4)));
static uint16_t colours[32];
static uint8_t head[512] __attribute__((aligned(4)));      /* what take_menu() reads */
static char names[MOST][8];             /* our files, as they are in the folder */
static struct {
	uint8_t file, phone;            /* number + 1 of one of these */
	uint8_t title;                  /* its name in the look */
	uint8_t theirs;                 /* 1 = name and picture of an app of the phone */
	uint16_t picture;               /* its block in the look */
} item[MOST];
static uint32_t count, chosen;
static struct { uint8_t version, look, no_welcome, mode, back, left, plain, menu; } kept;

/* The order of the menu. What is not here comes after it. */
static const char order[][9] = {
	"CALLS   ", "CONTACTS", "MESSAGES", "CAMERA  ", "GALLERY ", "VIDEO   ", "MUSIC   ", "RADIO   ", "CLOCK   ",
	"NOTES   ", "CALENDAR", "CALC    ", "BOOKS   ", "MANGA   ", "MANHWA  ", "TIMER   ", "FILES   ", "SETTINGS",
	"PHOTOS  ", "GAMES   ", "WEB     ", "GOOGLE  ", "WHATSAPP", "YOUTUBE ", "GMAIL   ", "INSTAGRM", "IPHONE  ", "PIN     ", "RECORDER", "PAINT   ", "CONVERT ", "PHONESET", "QRCODE  ",
};
static const char games[][9] = { "SNAKE   ", "BRICKS  ", "2048    ", "MINES   ", "PIP     ", "GAMEBOY " };
enum { GAMES_AT = 19, GAMES = sizeof(games) / 9, IN_GAMES = 100, PLAYER = 7 };
static uint32_t in_games, in_recent;
static const char last[][9] = { "BROWSER ", "EMAIL   ", "STORE   " };     /* its News and Weather have nothing to show */

static int equal(const char *a, const char *b)
{
	int i;

	for (i = 0; i < 8; i++)
		if (a[i] != b[i])
			return 0;
	return 1;
}

/* Adds the app with this name, wherever it is. buf holds the names of our
 * pictures, own those of the phone's apps that are not in the list yet. */
static char own[PHONE_APPS][8];
static uint32_t pictures, own_pictures, browser;        /* browser: number + 1 of the phone's own, when ours is there */
static const char web[] = "WEB     ";

static void add(const char *from)
{
	uint32_t i, j;
	char name[8];                   /* from can be in names, which changes here */

	for (i = 0; i < 8; i++)
		name[i] = from[i];

	if (count == MOST || !name[0])
		return;
	for (i = 0; i < own_pictures; i++)
		if (equal(name, own[i])) {
			own[i][0] = 0;          /* each one once */
			item[count].phone = i + 1;
			item[count].file = 0;
			item[count].theirs = 1;
			item[count].title = i;
			item[count++].picture = nk->look_parts[5] + 5 * i;
			return;
		}
	for (j = 0; j < MOST; j++)
		if (names[j][0] && equal(name, names[j])) {
			names[j][0] = 0;
			item[count].file = j + 1;
			item[count].phone = 0;
			item[count].picture = OWN_PICTURE;
			item[count].theirs = 0;
			for (i = 0; i < pictures; i++)
				if (equal(name, (char *)buf + 16 * i)) {
					item[count].title = i;
					item[count].picture = nk->look_parts[2] + 5 * i;
				}
			if (browser && equal(name, web)) {
				item[count].theirs = 1;
				item[count].title = browser - 1;
				item[count].picture = nk->look_parts[5] + 5 * (browser - 1);
			}
			count++;
			return;
		}
}

/* The entry that opens the games: neither a file nor an app of the phone */
static void add_games(void)
{
	uint32_t i;

	for (i = 0; i < pictures; i++)
		if (equal(order[GAMES_AT], (char *)buf + 16 * i)) {
			item[count].file = item[count].phone = item[count].theirs = 0;
			item[count].title = i;
			item[count++].picture = nk->look_parts[2] + 5 * i;
		}
}

static void find_apps(void)
{
	static const char self[] = "HOME    ", all[] = "MYAPPS  ", songs[] = "FOLDERS ";
	struct nk_file f;
	uint32_t files = 0, i, j;

	for (i = 0; i < MOST; i++)
		names[i][0] = 0;
	while (files < MOST && nk->find(&f, 0, "APP", files)) {
		for (i = 0; i < 8; i++)
			names[files][i] = f.name[i];
		files++;
	}
	for (j = 0; j < files; j++)             /* that one opens from the music player */
		if (equal(names[j], songs))
			names[j][0] = 0;
	own_pictures = nk->look_parts[4] && nk->look_parts[5] ? nk->look_parts[7] & 0xFFFF : 0;
	if (own_pictures > PHONE_APPS || !nk->look_read(nk->look_parts[4], buf))
		own_pictures = 0;
	for (i = 0; i < own_pictures; i++)
		for (j = 0; j < 8; j++)
			own[i][j] = equal((char *)buf + 16 * i, all) ? 0 : buf[16 * i + j];
	for (j = 0; j < files; j++)             /* ours goes online through the PC, the phone's never could */
		if (equal(names[j], web))
			for (i = 0; i < own_pictures; i++)
				if (equal(own[i], last[0])) {
					own[i][0] = 0;
					browser = i + 1;
				}
	pictures = 0;
	if (nk->look_read(0, buf))
		pictures = buf[6];
	if (pictures > 32 || !nk->look_read(1, buf))
		pictures = 0;
	count = 0;
	if (in_recent) {
		/* the last used ones first, then all the others */
		const uint16_t *h = nk->home + H_LAST;

		for (i = 0; i < LASTS; i++)
			if (h[i] > 256 && h[i] - 257u < own_pictures)
				add(own[h[i] - 257]);
			else if (h[i] && h[i] <= files)
				add(names[h[i] - 1]);
	}
	if (in_games && !in_recent) {
		for (i = 0; i < GAMES; i++)
			add(games[i]);
		return;
	}
	for (i = 0; i < sizeof(order) / 9; i++) {
		add(order[i]);
		if (i == GAMES_AT && in_recent) {
			for (j = 0; j < GAMES; j++)
				add(games[j]);
		} else if (i == GAMES_AT) {
			j = count;
			add_games();
			if (count > j)          /* they are behind that entry now */
				for (i = 0; i < GAMES; i++)
					for (j = 0; j < files; j++)
						if (equal(names[j], games[i]))
							names[j][0] = 0;
			i = GAMES_AT;
		}
	}
	for (j = 0; j < files; j++)
		if (names[j][0] && !equal(names[j], self)) {
			char t[8];

			for (i = 0; i < 8; i++)
				t[i] = names[j][i];
			add(t);
		}
	for (i = 0; i < sizeof(last) / 9; i++)
		add(last[i]);
}

/* How different two colours are */
static uint32_t apart(uint32_t a, uint32_t b)
{
	int r = (a >> 11) - (b >> 11), g = (a >> 6 & 31) - (b >> 6 & 31), l = (a & 31) - (b & 31);

	return (r < 0 ? -r : r) + (g < 0 ? -g : g) + (l < 0 ? -l : l);
}

/* The one of 16 colours that is most different from this one */
static uint32_t far(const uint16_t *of, uint32_t from)
{
	uint32_t i, best = from;

	for (i = 0; i < 16; i++)
		if (apart(of[i], from) > apart(best, from))
			best = of[i];
	return best;
}

static void draw_cell(uint32_t n)
{
	uint32_t place = n % 9, x = 11 + place % 3 * 70, y = 67 + place / 3 * 74, i, j;
	uint32_t dots, back = BACK, ink, at = item[n].picture, most, first;
	struct nk_file f;
	uint16_t line[64], mark[16];

	if (at != OWN_PICTURE) {
		if (!nk->look_read(at, buf))
			return;
		for (i = 0; i < 16; i++)
			colours[i] = ((uint16_t *)buf)[i + (n == chosen ? 16 : 0)];
		nk->window(x, y, 64, 64);
		for (i = 0; i < 64 * 64; i += 64) {
			if (!(i & 1023))
				nk->look_read(at + 1 + (i >> 10), buf);
			for (j = 0; j < 64; j++)
				line[j] = colours[buf[((i & 1023) + j) >> 1] >> (j & 1 ? 0 : 4) & 15];
			nk->row(line, 64);
		}
		return;
	}
	/* the colours that the look has for its own pictures; around the chosen one comes the
	 * mark that the look draws around its first picture */
	at = nk->look_parts[2];
	if (!nk->look_read(at, buf))
		return;
	for (i = 0; i < 16; i++)
		mark[i] = ((uint16_t *)buf)[i + (n == chosen ? 16 : 0)];
	if (n == chosen && nk->look_read(at + 1, head))
		back = mark[head[(8 * 64 + 8) >> 1] >> 4];
	ink = far(mark, back);
	if (!nk->find(&f, 0, "APP", item[n].file - 1) || !nk->read(&f, buf) || buf[0] != 'N' || buf[1] != 'K') {
		nk->box(x, y, 64, 64, 0, back, back);
		nk->text(x + 27, y + 25, 2, "?", ink, back);
		return;
	}
	/* in the look's own colours, as all the others: the corner is the ground */
	for (i = 0; i < 16; i++)
		colours[i] = ((uint16_t *)buf)[16 + i];
	nk->read(&f, buf);
	first = colours[buf[0] >> 4];
	most = apart(far(colours, first), first);
	for (i = 0; i < 16; i++)
		colours[i] = nk->mix(back, ink, most ? apart(colours[i], first) * 32 / most : 0);
	nk->window(x, y, 64, 64);
	for (i = dots = 0; i < 64 * 64; i += 64) {
		if (!(i & 1023))                /* head is free: this is the classic menu */
			nk->look_read(at + 1 + (i >> 10), head);
		for (j = 0; j < 64; j++) {
			if (i >= 8 * 64 && i < 56 * 64 && j >= 8 && j < 56) {
				if (dots && !(dots & 1023))
					nk->read(&f, buf);
				line[j] = colours[buf[(dots & 1023) >> 1] >> (dots & 1 ? 0 : 4) & 15];
				dots++;
			} else {
				line[j] = n == chosen ? mark[head[((i & 1023) + j) >> 1] >> (j & 1 ? 0 : 4) & 15] : back;
			}
		}
		nk->row(line, 64);
	}
}

/* The name of an app, 32 bytes at most; it stays in buf or in the file's record */
static const char *title_of(uint32_t n)
{
	static struct nk_file f;
	uint32_t i = item[n].title, block = item[n].theirs ? nk->look_parts[4] + 1 : 2;

	if (item[n].picture != OWN_PICTURE)
		return nk->look_read(block + (i >> 4), buf) ? (char *)buf + 32 * (i & 15) : "";
	if (!nk->find(&f, 0, "APP", item[n].file - 1))
		return "";
	if (equal(f.name, games[GAMES - 1]))
		return "Game Boy";
	if (equal(f.name, order[GAMES_AT + 2]))
		return "iPhone";
	f.name[8] = 0;
	for (i = 7; i && f.name[i] == ' '; i--)
		f.name[i] = 0;
	for (i = 1; i < 8; i++)
		if (f.name[i] >= 'A' && f.name[i] <= 'Z')
			f.name[i] += 32;
	return f.name;
}

static void show_name(void)
{
	clear(28, 32);
	mid(0, 28, title_of(chosen), INK, BACK);
}

static void draw_classic(void)
{
	uint32_t first = chosen - chosen % 9, i, pages = (count + 8) / 9;

	clear(24, 296);
	if (!count) {
		mid(1, 150, "No apps on the card", INK, BACK);
		return;
	}
	mid(1, 298, "Select", ACCENT, BACK);
	for (i = 0; pages > 1 && i < pages; i++)
		nk->box(226, 176 - pages * 6 + i * 12, 5, 5, 0, i == chosen / 9 ? INK : nk->look[L_CHOSEN], 0);
	show_name();
	for (i = first; i < first + 9 && i < count; i++)
		draw_cell(i);
}

/* The drawn menus of the look (Stage, Big list, Picture grid, Manga page): a
 * background, one-colour masks and a list of steps, see LOOK-FORMAT.md. They are put
 * together in the phone's own picture, which is shown when we wait for a key. */
#define PICTURE (*(uint16_t **)(0xF00CA968 + 36))

struct step { uint8_t what, set; int8_t place; uint8_t strength; uint16_t x, y, colour, w, h, range; };
struct set { uint16_t w, h, count, sectors; uint32_t first; uint8_t small, middle, none[2]; };
struct menu { char name[12]; uint32_t ground, steps; uint16_t kind, cells, columns, lists; uint32_t empty; };

static struct step steps[32];
static const struct menu *menu;                 /* 0 = our own, the classic one */
static uint32_t top, bottom;                    /* the rows that are drawn */

#define SETS ((const struct set *)(head + 256))

static void take_menu(void)
{
	uint32_t n = nk->home[H_MENU], mode = nk->phone(S_MODE), other;

	menu = 0;
	if (!n || !nk->look_read(0, buf))
		return;
	other = *(uint32_t *)(buf + 52);
	if (mode && other && *(uint16_t *)(buf + 56) != mode && !nk->look_read(other, buf))
		return;
	other = *(uint32_t *)(buf + 84);
	if (other && nk->look_read(other, head) && head[0] == 'N' && head[2] == 'M' && n <= *(uint16_t *)(head + 4))
		menu = (const struct menu *)(head + 16) + n - 1;
}

static void dot(uint32_t x, uint32_t y, uint32_t colour, uint32_t a)
{
	uint16_t *p = PICTURE + y * 240 + x;
	uint32_t c = a >= 15 ? colour : nk->mix(*p, colour, a * 32 / 15);

	*p = c == 0x1F ? 0x3F : c;              /* 0x1F is see-through on this phone */
}

static void put_mask(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t first, uint32_t colour, uint32_t strength)
{
	uint32_t p, q, at, v, have = ~0u, line = (w + 1) / 2;

	for (q = y < top ? top - y : 0; q < h && y + q < bottom; q++)
		for (p = 0; p < w && x + p < 240; p++) {
			at = q * line + p / 2;
			if (at >> 9 != have) {
				have = at >> 9;
				if (!nk->look_read(first + have, buf))
					return;
			}
			v = (buf[at & 511] >> (p & 1 ? 0 : 4) & 15) * strength / 15;
			if (v)
				dot(x + p, y + q, colour, v);
		}
}

static void write(uint32_t font, uint32_t x, uint32_t y, const char *t, uint32_t colour)
{
	char one[2] = { 0, 0 };
	uint32_t gap = 2 * nk->width(font, "i"), high, w;

	gap = nk->width(font, "ii") - gap;
	if (!nk->look_read(nk->look_parts[font], buf))
		return;
	high = buf[0];
	for (; *t; t++) {
		one[0] = *t;
		w = nk->width(font, one);
		put_mask(x, y, w, high, nk->look_parts[font] + 1 + *t - 32, colour, 15);
		x += w + gap;
	}
}

static void write_title(const struct set *s, uint32_t n, const struct step *a)
{
	char t[16];
	const char *from = title_of(n);
	uint32_t i, font = s->small, w;

	for (i = 0; i < 15 && from[i]; i++)
		t[i] = from[i];
	t[i] = 0;
	while ((w = nk->width(font, t)) > s->w && i) {
		if (font)
			t[--i] = 0;
		font = 1;
	}
	nk->look_read(nk->look_parts[font], buf);
	write(font, a->x + (s->middle ? (s->w - w) / 2 : 0), a->y + (s->h - buf[0]) / 2, t, a->colour);
}

/* An app's own picture as a mask in any size, for the looks that have none of it */
static void put_own(uint32_t n, uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t colour, uint32_t strength)
{
	static uint8_t mask[48 * 48];
	static uint32_t have;                   /* number + 1 of the app in there */
	struct nk_file f;
	uint32_t i, j, most, v;

	if (have != item[n].file) {
		have = 0;
		if (!nk->find(&f, 0, "APP", item[n].file - 1) || !nk->read(&f, buf))
			return;
		for (i = 0; i < 16; i++)
			colours[i] = ((uint16_t *)buf)[16 + i];
		for (i = 0; i < sizeof(mask); i++) {
			if (!(i & 1023))
				nk->read(&f, buf);
			mask[i] = buf[(i & 1023) >> 1] >> (i & 1 ? 0 : 4) & 15;
		}
		v = colours[mask[0]];           /* the corner is the ground */
		most = apart(far(colours, v), v);
		for (i = 0; i < 16; i++)
			colours[i] = most ? apart(colours[i], v) * 15 / most : 0;
		for (i = 0; i < sizeof(mask); i++)
			mask[i] = colours[mask[i]];
		have = item[n].file;
	}
	for (j = 0; j < h; j++)
		for (i = 0; i < w && y + j >= top && y + j < bottom; i++) {
			const uint8_t *a = mask + j * 48 / h * 48, *b = mask + (2 * j + 1) * 24 / h * 48;
			uint32_t p = i * 48 / w, q = (2 * i + 1) * 24 / w;

			v = (a[p] + a[q] + b[p] + b[q]) * strength / 60;
			if (v && x + i < 240)
				dot(x + i, y + j, colour, v);
		}
}

static void draw_steps(uint32_t list)
{
	const struct step *a = steps;
	const struct set *s;
	uint32_t i, j, n, tile;
	char t[8], *p;
	int m;

	if (!nk->look_read(menu->steps + list, steps))
		return;
	for (; a < steps + 32 && a->what; a++) {
		s = SETS + a->set;
		tile = 0;
		if (a->what <= 2) {
			if (menu->kind) {
				n = chosen - chosen % menu->cells + a->place;
				if (n >= count || (!list && n == chosen))
					continue;
			} else {
				n = (chosen + 2 * count + a->place) % count;
			}
			tile = item[n].title + (item[n].theirs ? pictures : 0);
			if (item[n].picture == OWN_PICTURE) {
				if (a->what == 2) {
					if (a->y < bottom && a->y + s->h > top)
						write_title(s, n, a);
					continue;
				}
				if (a->y < bottom && a->y + s->h > top)
					put_own(n, a->x, a->y, s->w, s->h, a->colour, a->strength);
				continue;
			}
		} else if (a->what == 3) {
			n = a->x + (count > 1 ? a->range * chosen / (count - 1) : 0);
			for (j = 0; j < a->h; j++)
				for (i = 0; i < a->w; i++)
					if (a->y + j >= top && a->y + j < bottom)
						dot(n + i, a->y + j, a->colour, 15);
			continue;
		} else if (a->what == 4) {
			m = nk->minutes();
			if (m < 0)
				continue;
			p = digits(t, m / 60, 2);
			*p++ = ':';
			digits(p, m % 60, 2);
			write(1, a->x, a->y, t, a->colour);
			continue;
		} else if (a->what == 5) {
			m = nk->phone(S_BATTERY);
			tile = m < 0 ? 0 : m;
		} else if (a->what == 6) {
			m = nk->phone(S_SIGNAL);
			tile = m <= 0 ? 5 : m > 4 ? 4 : m;
		}
		put_mask(a->x, a->y, s->w, s->h, s->first + tile * s->sectors, a->colour, a->strength);
	}
}

static void draw_rows(uint32_t from, uint32_t to)
{
	uint32_t y, x, n;

	top = from;
	bottom = to;
	nk->window(0, from, 240, to - from);    /* these rows will be shown */
	for (y = from; y < to; y++) {
		uint16_t *p = PICTURE + y * 240;

		if (!nk->look_read(menu->ground + y, buf))
			return;
		for (x = 0; x < 240; x++) {
			p[x] = ((uint16_t *)buf)[x];
			if (p[x] == 0x1F)
				p[x] = 0x3F;
		}
	}
	/* Places of the grid without an app: the picture without their tiles. The tiles
	 * are 70x86, from 10, 30 in steps of 75, 95 (menu_places.py). One after the other,
	 * because the card is slow when we jump back and forth. */
	for (y = from; y < to; y++) {
		uint16_t *p = PICTURE + y * 240;

		if (!menu->empty || y < 30 || (y - 30) % 95 >= 86)
			continue;
		n = chosen - chosen % 9 + (y - 30) / 95 * 3;
		if (n + 3 <= count || !nk->look_read(menu->empty + y, buf))
			continue;
		for (x = n < count ? 10 + (count - n) * 75 : 10; x < 230; x++) {
			p[x] = ((uint16_t *)buf)[x];
			if (p[x] == 0x1F)
				p[x] = 0x3F;
		}
	}
	draw_steps(0);
	if (menu->kind)
		draw_steps(1 + chosen % menu->cells);
}

/* The rows of one place of a page: those of its list for when it is selected */
static void rows_of(uint32_t place, uint32_t *from, uint32_t *to)
{
	const struct step *a = steps;

	*from = 320;
	*to = 0;
	if (!nk->look_read(menu->steps + 1 + place, steps))
		return;
	for (; a < steps + 32 && a->what; a++) {
		uint32_t h = a->what == 3 ? a->h : SETS[a->set].h;

		if (a->what > 2 && a->what < 7)
			continue;
		if (a->y < *from)
			*from = a->y;
		if (a->y + h > *to)
			*to = a->y + h;
	}
}

static void menu_moved(uint32_t old)
{
	uint32_t a, b, c, d;

	if (!menu->kind) {
		if (menu == (const struct menu *)(head + 16))
			draw_rows(166, 310);
		else
			draw_rows(9, 315);
		return;
	}
	if (old / menu->cells != chosen / menu->cells) {
		draw_rows(0, 320);
		return;
	}
	rows_of(old % menu->cells, &a, &b);
	rows_of(chosen % menu->cells, &c, &d);
	if (a != c)
		draw_rows(a, b);
	draw_rows(c, d);
	draw_rows(9, 13);
}

static void draw_all(void)
{
	if (menu && count)
		draw_rows(0, 320);
	else
		draw_classic();
}

/* The top line: network, new messages, time, battery */
static uint32_t top_line, drawn_at;

static void show_top(void)
{
	int m = nk->minutes(), signal = nk->phone(S_SIGNAL), battery = nk->phone(S_BATTERY);
	int messages = nk->phone(S_MESSAGES);
	uint32_t now, i;
	char t[8], *p;

	if (messages < 0)
		messages = 0;
	now = (m + 1) << 16 | (signal + 1) << 12 | (battery + 1) << 8 | (messages > 254 ? 254 : messages) | 1u << 31;
	if (now == top_line)
		return;
	top_line = now;
	if (menu && count) {
		if (nk->ms() - drawn_at > 2000)
			draw_rows(0, 320);
		return;
	}
	clear(0, 24);
	for (i = 0; i < 4; i++)         /* bars; a cross when there is no SIM card */
		nk->box(8 + i * 5, 17 - i * 3, 3, 4 + i * 3, 0, (int)i < signal ? INK : PANEL, 0);
	if (signal <= 0)
		nk->text(9, 5, 1, "x", nk->look[L_WARNING], BACK);
	if (messages) {
		nk->box(34, 8, 16, 12, 2, ACCENT, BACK);
		for (i = 0; i < 6; i++) {
			nk->box(36 + i, 10 + i / 2, 1, 1, 0, ON_ACC, 0);
			nk->box(47 - i, 10 + i / 2, 1, 1, 0, ON_ACC, 0);
		}
		digits(t, messages, 1);
		nk->put(1, 54, 6, t, INK, BACK);
	}
	if (m >= 0) {
		p = digits(t, m / 60, 2);
		*p++ = ':';
		digits(p, m % 60, 2);
		mid(1, 6, t, INK, BACK);
	}
	if (battery >= 0) {
		nk->box(206, 8, 24, 13, 2, QUIET, BACK);
		nk->box(207, 9, 22, 11, 1, BACK, QUIET);
		nk->box(230, 12, 2, 5, 0, QUIET, 0);
		for (i = 0; (int)i < battery; i++)
			nk->box(209 + i * 5, 11, 4, 7, 0, battery == 1 ? nk->look[L_WARNING] : INK, 0);
		if (!battery)
			nk->box(209, 11, 2, 7, 0, nk->look[L_WARNING], 0);
	}
}

/* Puts the helper of the music player (music.c) where it can stay */
static void place_music(void)
{
	volatile uint32_t *to = (uint32_t *)nk->room;
	uint32_t i;

	for (i = 0; i < ROOM / 4; i++)
		to[i] = i < sizeof(music_part) / 4 ? music_part[i] : 0;
	*(volatile uint32_t *)0xA0530004u = 0x13;       /* the cache must see the new code */
	((void (*)(uint32_t, const struct nk *))(nk->room + 5))(0, nk);
}

/* Puts this app in front of the last used ones */
static void remember(uint32_t app)
{
	uint16_t *h = nk->home + H_LAST;
	uint32_t i;

	for (i = 0; i < LASTS - 1 && h[i] != app; i++)
		;
	for (; i; i--)
		h[i] = h[i - 1];
	h[0] = app;
}

void app(const struct nk *n)
{
	uint16_t *h;
	uint32_t i;
	int k;

	nk = n;
	h = nk->home;
	if (!nk->load(&kept, sizeof(kept)) || kept.version != 2) {
		kept.look = kept.no_welcome = kept.mode = kept.back = kept.left = kept.plain = kept.menu = 0;
	}
	if (nk->version > 5 && *(uint32_t *)nk->room != ROOM_MARK)
		place_music();
	if (!h[H_STARTED]) {
		h[H_STARTED] = 1;
		h[H_CHOSEN] = 0;
		h[H_LOOK] = kept.look;
		h[H_LEFT] = kept.left;
		h[H_MENU] = kept.menu;
		h[H_MODE] = kept.plain ? kept.mode : 0; /* by the sun; before 8.9 0 was something else */
		h[H_BACK] = kept.back;
		if (!nk->set_look(kept.look))
			nk->set_look(0);
	} else if (kept.look != h[H_LOOK] ||
	           !kept.plain || kept.mode != h[H_MODE] || kept.back != h[H_BACK] ||
	           kept.left != h[H_LEFT] || kept.menu != h[H_MENU]) {
		kept.version = 2;
		kept.look = h[H_LOOK];
		kept.no_welcome = 0;
		kept.plain = 1;
		kept.mode = h[H_MODE];
		kept.back = h[H_BACK];
		kept.left = h[H_LEFT];
		kept.menu = h[H_MENU];
		nk->save(&kept, sizeof(kept));
	}
	if (h[H_GO]) {                          /* a folder of songs was chosen */
		h[H_GO] = 0;
		h[H_PHONE] = PLAYER;
		return;
	}
	in_recent = h[H_RECENT];
	h[H_RECENT] = 0;
	in_games = !in_recent && h[H_CHOSEN] >= IN_GAMES;
	find_apps();
	chosen = in_recent ? in_recent - 1u : h[H_CHOSEN] - (in_games ? IN_GAMES : 0);
	if (chosen >= count)
		chosen = 0;
	take_menu();
	drawn_at = nk->ms();
	show_top();
	draw_all();
	if (h[H_FAILED]) {
		nk->box(20, 130, 200, 64, 12, nk->look[L_WARNING], BACK);
		mid(1, 152, "This app does not open", INK, nk->look[L_WARNING]);
		nk->wait(1800);
		h[H_FAILED] = 0;
		draw_all();
	}
	for (;;) {
		uint32_t old = chosen, cells = menu ? menu->cells : 9, page, across = menu ? menu->columns : 3;
		int open = 0;

		if (menu && !menu->kind)
			cells = across = 1;
		page = chosen - chosen % cells;

		show_top();
		k = nk->phone(S_WAIT);
		if (k == K_SIDE) {
			if (in_recent) {
				k = across == 1 ? K_DOWN : K_RIGHT;
			} else {
				h[H_CHOSEN] = chosen + (in_games ? IN_GAMES : 0);
				in_recent = 3;
				find_apps();
				chosen = 0;
				draw_all();
				continue;
			}
		}
		if (k == K_BACK && in_recent > 1) {     /* back to the menu, where it was */
			in_recent = 0;
			in_games = h[H_CHOSEN] >= IN_GAMES;
			find_apps();
			chosen = h[H_CHOSEN] - (in_games ? IN_GAMES : 0);
			if (chosen >= count)
				chosen = 0;
			draw_all();
			continue;
		}
		if (k == K_BACK && in_recent)
			return;
		if (k == K_BACK && in_games) {
			in_games = 0;
			find_apps();
			for (chosen = 0; chosen + 1 < count && (item[chosen].file || item[chosen].phone); chosen++)
				;
			draw_all();
			continue;
		}
		if (k == K_BACK) {
			h[H_CHOSEN] = chosen;
			return;
		}
		if (k < 0 || !count)
			continue;
		if (k == K_UP)
			chosen = chosen >= across ? chosen - across : count - 1;
		if (k == K_DOWN)
			chosen = chosen + across < count ? chosen + across : across > 1 && chosen + 1 < count ? count - 1 : 0;
		if (k == K_LEFT || k == K_RIGHT) {
			/* in a list with one column: a whole page */
			i = across == 1 ? cells : 1;
			if (k == K_LEFT)
				chosen = chosen >= i ? chosen - i : count - 1;
			else
				chosen = chosen + i < count ? chosen + i : page + cells < count ? count - 1 : 0;
		}
		if (k > K_0 && cells > 1 && k <= K_0 + (int)cells && page + k - K_0 - 1 < count) {
			chosen = page + k - K_0 - 1;
			open = 1;
		}
		if (chosen != old && menu) {
			menu_moved(old);
		} else if (chosen / 9 != old / 9) {
			draw_all();
		} else if (chosen != old) {
			draw_cell(old);
			draw_cell(chosen);
			show_name();
		}
		if (open || k == K_OK || k == K_CALL || k == K_LSOFT) {
			if (!item[chosen].file && !item[chosen].phone) {
				in_games = 1;
				find_apps();
				chosen = 0;
				draw_all();
				continue;
			}
			if (!in_recent)
				h[H_CHOSEN] = chosen + (in_games ? IN_GAMES : 0);
			remember(item[chosen].file ? item[chosen].file : 256 + item[chosen].phone);
			h[H_OPEN] = item[chosen].file;
			h[H_PHONE] = item[chosen].phone;
			return;
		}
	}
}
