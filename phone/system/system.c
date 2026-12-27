/*
 * Our menu and apps inside the phone's own software (MT6260, MediaTek).
 *
 * It lives in memory that the phone's software leaves unused, takes the place
 * of the phone's main menu, and opens the phone's own apps (calls, messages,
 * camera, radio, ...) through the same functions as that menu. Our apps come
 * from the folder APPS on the memory card.
 *
 * One of our apps runs on a stack of its own. It only gets time from the
 * phone's timers, so calls, alarms and messages arrive as always: the phone
 * then calls menu_leave(), shows its own screen, and later menu_enter().
 *
 * Files are opened through the phone's file functions, only for reading. The
 * only thing written is one 512-byte record at a time in APPS\\SAVES.SAV,
 * after checking that the place already holds that record.
 */
#include "nk.h"
#include "phone.h"

#define R8(a)  (*(volatile uint8_t *)(a))
#define R16(a) (*(volatile uint16_t *)(a))
#define R32(a) (*(volatile uint32_t *)(a))

enum { STACK = 0x1000, FONTS = 0x7CC0, AHEAD = 8 };

static uint8_t app_area[APP_MAX] __attribute__((aligned(32)));
static uint32_t app_stack[STACK / 4];
static uint8_t fonts[FONTS] __attribute__((aligned(4)));
static uint16_t home_state[H_COUNT];

static uint32_t length(const char *t)
{
	uint32_t n = 0;

	while (t[n])
		n++;
	return n;
}

static int same(const void *p, const char *t, int n)
{
	const char *q = p;

	while (n--)
		if (*q++ != *t++)
			return 0;
	return 1;
}

static void copy(void *to, const void *from, uint32_t n)
{
	uint8_t *a = to;
	const uint8_t *b = from;

	while (n--)
		*a++ = *b++;
}

/* ---- Drawing ------------------------------------------------------------- */

/* Both screens are pictures in memory that the phone's software sends out. */
static uint16_t *main_picture;
static uint16_t *const back_picture = (uint16_t *)0x596E0;
static uint32_t layer, outer;
static uint32_t left = 1000, top = 1000, right, bottom;  /* the part that has changed */
static uint32_t wx, wy, ww, wh, px, py;
static uint16_t *at;

static uint32_t leaving;                /* the red key was pressed: the app only saves */

static void show(void)
{
	if (bottom && !leaving) {
		layers_show(layer, 0, 0, 0, 0, 0, left, top, right - 1, bottom - 1);
		left = top = 1000;
		right = bottom = 0;
	}
}

static void select_screen(uint32_t n) { outer = n; }

static void line_start(void)
{
	at = outer ? back_picture + (wy + py) * 128 + wx : main_picture + (wy + py) * 240 + wx;
}

static void changed(uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
	if (x < left)
		left = x;
	if (y < top)
		top = y;
	if (x + w > right)
		right = x + w;
	if (y + h > bottom)
		bottom = y + h;
}

static void window(uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
	wx = x; wy = y; ww = w; wh = h;
	px = py = 0;
	line_start();
	if (!outer)
		changed(x, y, w, h);
}

static void pixel(uint32_t colour)
{
	*at++ = colour == 0x001F ? 0x003F : colour;     /* the phone sees through 0x001F */
	if (++px == ww) {
		px = 0;
		if (++py == wh)
			py = 0;
		line_start();
	}
}

static void row(const uint16_t *p, uint32_t n)
{
	while (n--)
		pixel(*p++);
}

static void scroll(uint32_t y, uint32_t h, int n)
{
	uint32_t by = n < 0 ? -n : n, i;
	uint32_t *a, *b;

	if (y + h > 320 || by >= h)
		return;
	a = (uint32_t *)(main_picture + y * 240);
	b = a + by * 120;
	i = (h - by) * 120;
	if (n > 0)
		while (i--)
			*a++ = *b++;
	else
		while (i--)
			b[i] = a[i];
	window(0, y, 240, h);
}

static int fits(uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
	uint32_t sw = outer ? 128 : 240, sh = outer ? 128 : 320;

	return w && h && w <= sw && h <= sh && x <= sw - w && y <= sh - h;
}

#include "draw_part.h"

/* ---- Taking turns with the phone ------------------------------------------ */

enum { W_KEY = 0xFFFFFFFFu };           /* wait until a key comes */

static uint32_t *app_sp, *phone_sp;     /* the stack that is not in use */
static uint8_t entering;
static uint32_t screen_now, screen_before, screen_since;       /* the phone's screen that came last */
static uint32_t in_front, inside, wake_at, in_app, ask;

/* Over the start screen, until a key is pressed: the welcome picture, when the phone
 * starts and when it is opened; and before it the locked one, after Lock was chosen. */
enum { WELCOME = 1, LOCKED };
static uint8_t holds = WELCOME;
enum { ASK_NOTHING, ASK_CLOSE, ASK_PHONE_APP };

extern void swap_stack(uint32_t **save, uint32_t *to);
extern int real_enter(uint32_t, uint32_t, void (*)(void), void (*)(void), int);

static uint32_t ms_now(void)
{
	uint32_t t = R32(0xA0180104u);

	return (t >> 12) * 125 + ((t & 4095) * 125 >> 12);
}

static void pause_app(uint32_t until)
{
	show();
	wake_at = until;
	inside = 0;
	swap_stack(&app_sp, phone_sp);
	if (py && !outer)                       /* in the middle of a picture: the rest is still to be shown */
		changed(wx, wy + py, ww, wh - py);
}

static void turn(void);

static void next_turn(void)
{
	int32_t left = wake_at - ms_now();

	if (wake_at == W_KEY)
		left = 1000;                    /* for the clock */
	timer_start(left < 5 ? 5 : left, turn);
}

/* ---- Keys ----------------------------------------------------------------- */

static uint8_t queue[8];
static uint32_t queued, held, ended;

/* The phone's numbers for its keys */
static const uint8_t key_map[32] = {
	K_0, K_0 + 1, K_0 + 2, K_0 + 3, K_0 + 4, K_0 + 5, K_0 + 6, K_0 + 7, K_0 + 8, K_9,
	K_RSOFT, K_BACK, K_OK, K_UP, K_DOWN, K_LEFT, K_RIGHT, K_CALL, 255, 255,
	K_STAR, K_HASH, K_VOLUP, K_VOLDOWN, 255, K_LSOFT, K_MENU, 255, 255, 255, 255, K_SIDE,
};

static int next_key(void)
{
	int k, i;

	if (!queued)
		return -1;
	k = queue[0];
	queued--;
	for (i = 0; i < 7; i++)
		queue[i] = queue[i + 1];
	return k;
}

static int at_home(void), home_key(uint32_t k, uint32_t type);

static void push(uint32_t k)
{
	light_on(1);
	if (queued == sizeof(queue))
		next_key();
	queue[queued++] = k;
	if (wake_at == W_KEY) {
		wake_at = ms_now();
		next_turn();
	}
}

/* Called by the phone before a key does anything */
static void open_songs(void);
static int volume_key(uint32_t k, uint32_t type);
static void hush(void);
static void lock(void);
static int locked(void);
static void bar_ends(void);
static uint8_t touched;                 /* locked: a key was pressed on a screen that came over the lock */

static int key_hook(const struct key_event *e)
{
	uint32_t k = e->code < 32 ? key_map[e->code] : 255;

	if (in_front && e->code == 18)
		ended = 1;                      /* the red key: the phone goes to its first screen */
	if (volume_key(k, e->type))
		return 2;
	if (locked() && !in_front) {
		if (screen_now != HOME_SCREEN)
			touched = 1;
		else if (k != 255)
			return home_key(k, e->type) * 2;
	}
	if (at_home() && k != 255 && home_key(k, e->type))
		return 2;
	if (screen_now == LIST_SCREEN && LIST_CHOSEN == SONGS_ENTRY && (k == K_OK || k == K_RSOFT)) {
		if (e->type == KEY_DOWN)
			timer_start(5, open_songs);
		return 2;
	}
	if (screen_now == PLAYER_SCREEN && !in_front && e->type == KEY_UP)
		timer_start(300, hush);
	if (screen_now == OFF_SCREEN && k == K_OK && !OFF_CHOSEN) {     /* Lock */
		if (e->type == KEY_DOWN)
			timer_start(5, lock);
		return 2;
	}
	if (!in_front || k == 255)
		return 0;
	if (e->type == KEY_DOWN) {
		held |= 1u << k;
		push(k);
	} else if (e->type == KEY_UP) {
		held &= ~(1u << k);
	}
	return 2;
}

static uint32_t held_keys(void) { return held; }
static void forget_keys(void) { queued = 0; }

static void wait_ms(uint32_t ms) { pause_app(ms_now() + ms); }

static int key(void) { return next_key(); }

static void show_clock(void) { }

static int wait_key(void)
{
	int k;

	while ((k = next_key()) < 0) {
		pause_app(W_KEY);
		show_clock();
	}
	return k;
}

/* Waits for a key, but not longer than a second. */
static int key_or_second(void)
{
	if (!queued)
		pause_app(W_KEY);
	return next_key();
}

/* ---- Time ------------------------------------------------------------------ */

static uint8_t date[4];                 /* year from 2000 on, month, day */

static int minutes(void)
{
	date[0] = R16(0xA071002Cu);
	date[1] = R16(0xA0710028u);
	date[2] = R16(0xA0710020u);
	return (R16(0xA071001Cu) & 31) * 60 + (R16(0xA0710018u) & 63);
}

static uint32_t rnd = 2463534242u;

static uint32_t random(void)
{
	rnd ^= rnd << 13;
	rnd ^= rnd >> 17;
	rnd ^= rnd << 5;
	return rnd;
}

/* ---- Files ------------------------------------------------------------------ */

/* A folder has a number: 0 = APPS, 1 = the card itself, others as they are met.
 * nk_file.cluster holds, for a file, its folder and the three letters after
 * the dot; for a folder, its number. */
enum { FOLDERS = 56, FILE_MARK = 0x80000000u };
static struct { uint8_t up; char name[11]; } folders[FOLDERS];
static uint32_t folder_count;

/* The buffer begins at a full 32 bytes: only then the card writes straight into it,
 * many blocks at once. */
struct open_file { uint8_t *data; uint32_t most, cluster, first, count; int h; char name[8]; };
enum { AHEAD_LOOK = 3 };                /* a look gets less, that is the room for music.c */
static uint8_t ahead[(2 * AHEAD + AHEAD_LOOK) * 512 + ROOM] __attribute__((aligned(32)));
static struct open_file for_apps = { ahead, AHEAD * 512, 0, 0, 0, 0, "" };
static struct open_file for_home = { ahead + AHEAD * 512, AHEAD * 512, 0, 0, 0, 0, "" };
static struct open_file for_look = { ahead + 2 * AHEAD * 512, AHEAD_LOOK * 512, 0, 0, 0, 0, "" };
#define spare_room (ahead + (2 * AHEAD + AHEAD_LOOK) * 512)

static wchar *add_name(wchar *p, const char *name, const char *ext)
{
	int i;

	for (i = 0; i < 8 && name[i] && name[i] != ' '; i++)
		*p++ = name[i];
	for (i = 0; i < 3 && ext[i] > ' '; i++) {
		if (!i)
			*p++ = '.';
		*p++ = ext[i];
	}
	return p;
}

static wchar *folder_path(wchar *p, uint32_t n)
{
	if (n == 1) {
		*p++ = CARD_DRIVE; *p++ = ':'; *p++ = '\\';
		return p;
	}
	p = folder_path(p, folders[n].up);
	p = add_name(p, folders[n].name, folders[n].name + 8);
	*p++ = '\\';
	return p;
}

static uint32_t folder_number(uint32_t up, const char *name)
{
	uint32_t i;

	for (i = 2; i < folder_count; i++)
		if (folders[i].up == up && same(folders[i].name, name, 11))
			return i;
	if (folder_count == FOLDERS)
		folder_count = 6;               /* the oldest ones make room */
	i = folder_count++;
	folders[i].up = up;
	copy(folders[i].name, name, 11);
	return i;
}

static uint32_t letters_in(const char *t)       /* 3 letters in 24 bits */
{
	return (uint8_t)t[0] | (uint8_t)t[1] << 8 | (uint8_t)t[2] << 16;
}

static void shut(struct open_file *o)
{
	if (o->h > 0)
		fs_close(o->h);
	o->h = o->count = o->cluster = 0;
}

/* Block n of a file, through a buffer that is filled with a few at a time */
static const uint8_t *block_of(struct open_file *o, uint32_t cluster, const char *name, uint32_t n)
{
	uint32_t got = 0;

	if (o->h <= 0 || o->cluster != cluster || !same(o->name, name, 8)) {
		wchar path[80], *p;
		char ext[3] = { cluster, cluster >> 8, cluster >> 16 };

		shut(o);
		p = add_name(folder_path(path, cluster >> 24 & 127), name, ext);
		*p = 0;
		o->h = fs_open(path, FS_READ_ONLY | FS_SHARED);
		if (o->h <= 0)
			return 0;
		o->cluster = cluster;
		copy(o->name, name, 8);
	}
	if (n - o->first >= o->count) {
		o->first = n;
		o->count = 0;
		if (fs_seek(o->h, n * 512, 0) < 0 || fs_read(o->h, o->data, o->most, &got) < 0) {
			shut(o);
			return 0;
		}
		o->count = (got + 511) / 512;
		if (!o->count)
			return 0;
	}
	return o->data + (n - o->first) * 512;
}

/* The folder that is being gone through stays open */
static struct { int h; uint32_t folder, ext, next; } going;

static void stop_going(void)
{
	if (going.h > 0)
		fs_done(going.h);
	going.h = 0;
}

static int list(struct nk_file *f, uint32_t folder, const char *ext, uint32_t index)
{
	uint8_t e[64] __attribute__((aligned(4)));
	wchar name[40];
	uint32_t want = ext ? letters_in(ext) : 0;
	int r;

	if (going.h > 0 && (going.folder != folder || going.ext != want || index < going.next))
		stop_going();
	if (going.h > 0) {
		r = fs_next(going.h, e, name, sizeof(name), 0);
	} else {
		wchar path[80], *p = folder_path(path, folder);

		*p++ = '*'; *p = 0;
		r = going.h = fs_first(path, 0, 0, e, name, sizeof(name), 0);
		going.folder = folder;
		going.ext = want;
		going.next = 0;
	}
	for (; r >= 0; r = fs_next(going.h, e, name, sizeof(name), 0)) {
		if ((e[11] & 0x0A) || !(e[11] & 0x10) != !!ext || e[0] == '.' ||
		    (ext && !same(e + 8, ext, 3)) || going.next++ != index)
			continue;
		f->cluster = ext ? FILE_MARK | folder << 24 | want : folder_number(folder, (char *)e);
		f->size = f->left = *(uint32_t *)(e + 28);
		f->sector = 0;
		copy(f->name, e, 8);
		f->name[8] = 0;
		return 1;
	}
	stop_going();
	return 0;
}

static int find_file(struct nk_file *f, const char *dir, const char *ext, uint32_t index)
{
	char name[11];
	uint32_t i;

	if (!dir)
		return list(f, 0, ext, index);
	for (i = 0; i < 11; i++)
		name[i] = *dir ? *dir++ : ' ';
	return list(f, folder_number(0, name), ext, index);
}

static int read_file(struct nk_file *f, void *to)
{
	const uint8_t *b;
	uint32_t n = f->left < 512 ? f->left : 512;

	if (!n || !(b = block_of(&for_apps, f->cluster, f->name, f->sector)))
		return 0;
	copy(to, b, 512);
	f->sector++;
	f->left -= n;
	return n;
}

static void skip(struct nk_file *f, uint32_t n)
{
	f->left = f->left > n << 9 ? f->left - (n << 9) : 0;
	f->sector += n;
}

/* ---- Saved records ------------------------------------------------------------ */

/* Records 0 to 63: two for each app, written in turn. From 64 on: two for each
 * place of load_at(). */
struct record {
	char magic[4];                  /* NKSV */
	uint32_t number, turn;          /* its place in the file; the higher turn is newer */
	char name[8];                   /* the app's file; 0 = free */
	uint32_t length, sum;
	uint8_t data[SAVE_MAX];
};
enum { RECORDS = 64 };

static struct record record, old_record;
static char running[8];
static int save_error;

static uint32_t record_sum(const struct record *r)
{
	uint32_t i, s = r->turn;

	for (i = 0; i < SAVE_MAX; i++)
		s = (s << 5) - s + r->data[i];
	return s;
}

static int open_saves(uint32_t flags)
{
	wchar path[32], *p = folder_path(path, 0);

	p = add_name(p, "SAVES", "SAV");
	*p = 0;
	return fs_open(path, flags);
}

static int read_record(int h, uint32_t i, struct record *r)
{
	uint32_t got = 0;

	return fs_seek(h, i * 512, 0) >= 0 && fs_read(h, r, 512, &got) >= 0 && got == 512 &&
	       same(r->magic, "NKSV", 4) && r->number == i;
}

static int good(const struct record *r)
{
	return same(r->name, running, 8) && r->turn && r->sum == record_sum(r);
}

/* The newer good one of the pair at i in old_record. Returns its number, -1 if
 * the pair is free, -2 if it is another app's or not there. */
static int newest_of(int h, uint32_t i)
{
	int best = -1, j, seen = 0;
	uint32_t turn = 0;

	for (j = 0; j < 2; j++) {
		if (!read_record(h, i + j, &record))
			continue;
		seen = 1;
		if (record.name[0] && !same(record.name, running, 8))
			return -2;
		if (good(&record) && record.turn > turn) {
			turn = record.turn;
			best = i + j;
			copy(&old_record, &record, 512);
		}
	}
	return seen ? best : -2;
}

/* The pair of the running app among the first 64; free_too: or a free one */
static int own_pair(int h, int free_too)
{
	int i, free = -1, r;

	for (i = 0; i < RECORDS; i += 2) {
		r = newest_of(h, i);
		if (r >= 0)
			return i;
		if (r == -1 && free < 0)
			free = i;
	}
	return free_too ? free : -1;
}

static int store(int h, uint32_t pair, const void *from, uint32_t n)
{
	int r = newest_of(h, pair);
	uint32_t place, turn, put = 0, i;

	if (r == -2)
		return 0;
	turn = r < 0 ? 1 : old_record.turn + 1;
	place = r < 0 ? pair : (uint32_t)r ^ 1;
	if (!read_record(h, place, &record))    /* it must already be that record */
		return 0;
	for (i = 0; i < SAVE_MAX; i++)
		record.data[i] = i < n ? ((const uint8_t *)from)[i] : 0;
	copy(record.name, running, 8);
	record.length = n;
	record.turn = turn;
	record.sum = record_sum(&record);
	if (fs_seek(h, place * 512, 0) < 0 || fs_write(h, &record, 512, &put) < 0 || put != 512)
		return 0;
	return read_record(h, place, &record) && good(&record) && record.turn == turn;
}

static int load(void *to, uint32_t n)
{
	int h = open_saves(FS_READ_ONLY | FS_SHARED), r;

	if (h <= 0)
		return 0;
	r = own_pair(h, 0);
	fs_close(h);
	if (r < 0 || old_record.length != n)
		return 0;
	copy(to, old_record.data, n);
	return 1;
}

static int save(const void *from, uint32_t n)
{
	int h, r = 0, pair;

	if (n > SAVE_MAX || (h = open_saves(0)) <= 0)
		return 0;
	pair = own_pair(h, 1);
	if (pair >= 0)
		r = store(h, pair, from, n);
	fs_close(h);
	save_error = !r;
	return r;
}

static int load_at(uint32_t slot, void *to, uint32_t n)
{
	int h = open_saves(FS_READ_ONLY | FS_SHARED), r;
	uint32_t i;

	if (h <= 0)
		return 0;
	r = newest_of(h, RECORDS + 2 * slot);
	fs_close(h);
	if (r == -2)
		return 0;
	for (i = 0; i < n; i++)
		((uint8_t *)to)[i] = r >= 0 ? old_record.data[i] : 0;
	return 1;
}

static int save_at(uint32_t slot, const void *from, uint32_t n)
{
	int h, r;

	if (n > SAVE_MAX || (h = open_saves(0)) <= 0)
		return 0;
	r = store(h, RECORDS + 2 * slot, from, n);
	fs_close(h);
	return r;
}

/* ---- The microphone ------------------------------------------------------------ */

/* The phone writes this file itself, like its Recorder app does. */
static int mic_used;

static void mic_done(int result, int user) { (void)result; (void)user; mic_used = 0; }

static int mic(int what)
{
	int busy = mic_used && SOUND_KIND == 5 && (SOUND_STATE == 3 || SOUND_STATE == 4);

	if (what == 1 && !busy) {
		wchar path[32], *p = folder_path(path, 0);
		int h;

		p = add_name(p, "VOICE", "WAV");
		*p = 0;
		stop_going();
		shut(&for_apps);
		/* the phone would go on behind an old recording */
		h = fs_open(path, FS_EMPTY);
		if (h <= 0)
			return 0;
		fs_close(h);
		mic_used = 1;
		if (record_start(path, 0x1A, 3, mic_done, 0, 0, 0)) {
			mic_used = 0;
			return 0;
		}
		return 1;
	}
	if (!what && busy) {
		record_stop();
		mic_used = 0;
		return 1;
	}
	return what == 2 ? busy : 0;
}

/* ---- Looks -------------------------------------------------------------------- */

static struct nk_file look_file;
static uint32_t look_parts[8], fonts_ready;
static uint16_t font_at[2][96];
static uint8_t font_width[2][96], font_high[2], font_gap[2];
static uint16_t look_colours[8] = { 0x0863, 0xFFFF, 0x9D76, 0xFE60, 0x192B, 0x0000, 0x3C5B, 0xF9E7 };
static char look_name[13];

static const uint8_t *look_block(uint32_t n)
{
	return look_file.cluster ? block_of(&for_look, look_file.cluster, look_file.name, n) : 0;
}

static int look_read(uint32_t n, void *to)
{
	const uint8_t *b = look_block(n);

	if (b)
		copy(to, b, 512);
	return !!b;
}

static void recolour(void);
static uint32_t home_block, volume_block, lock_block, home_shown; /* the start screen in the look, and what it shows */

/* Dark from sunset to sunrise, if nothing else was chosen in Settings. The sun of the
 * place it was made for, on the 15th of each month, in units of 5 minutes of winter time. */
static uint32_t weekday(uint32_t d, uint32_t m, uint32_t y);
static uint32_t mode_shown;
static uint8_t look_shown, look_tries;   /* the look that is open, and how often it didn't open */

static uint32_t now_mode(void)
{
	static const uint8_t up[12] = { 91, 85, 76, 66, 58, 55, 58, 64, 70, 76, 84, 90 };
	static const uint8_t down[12] = { 204, 212, 219, 226, 232, 237, 236, 230, 220, 210, 202, 200 };
	uint32_t now = minutes(), m = date[1] - 1u, d = date[2], sunday, other, far;

	if (home_state[H_MODE])
		return home_state[H_MODE];
	if (m > 11)
		return 1;
	/* summer time: from the last Sunday of March to that of October */
	sunday = d > 24 + (weekday(d, m + 1, date[0]) + 1) % 7;
	if (m == 2 ? sunday : m == 9 ? !sunday : m - 3 < 6)
		now -= 60;
	other = (d < 15 ? m + 11 : m + 1) % 12;
	far = d < 15 ? 15 - d : d - 15;
	now = now * 6;                          /* 30 parts of 5 minutes */
	return now < up[m] * (30 - far) + up[other] * far || now >= down[m] * (30 - far) + down[other] * far ? 1 : 2;
}

/* Opens look number n in the chosen mode. Returns its name, or 0. */
static const char *set_look(uint32_t n)
{
	const uint8_t *b;
	uint32_t head = 0, want = now_mode(), i;

	fonts_ready = 0;
	if (!find_file(&look_file, "LOOKS", "LKS", n) || !(b = look_block(0)) || !same(b, "NKLK", 4)) {
		look_file.cluster = 0;
		return 0;
	}
	mode_shown = want;
	if (R32(b + 52) && R16(b + 56) != want) {
		head = R32(b + 52);
		b = look_block(head);
		if (!b)
			return 0;
	}
	for (i = 0; i < 8; i++)
		look_colours[i] = R16(b + 20 + 2 * i);
	for (i = 0; i < 4; i++)
		look_parts[i] = R32(b + 36 + 4 * i);
	for (i = 0; i < 3; i++)
		look_parts[4 + i] = R32(b + (i < 2 ? 68 + 4 * i : 60));
	look_parts[7] = R16(b + 66) | R16(b + 64) << 16;
	home_block = R32(b + 76);
	volume_block = R32(b + 80);
	lock_block = R32(b + 88);
	recolour();
	home_shown = 0;
	look_shown = n;
	copy(look_name, b + 8, 12);
	return look_name;
}

/* Both fonts are kept in memory, without the gaps they have in the file */
static int use_fonts(void)
{
	uint32_t f, i, j, n, room = 0;
	const uint8_t *b;

	if (fonts_ready)
		return 1;
	for (f = 0; f < 2; f++) {
		if (!(b = look_block(look_parts[f])))
			return 0;
		font_high[f] = b[0];
		font_gap[f] = b[2];
		for (i = 0; i < 95; i++)
			font_width[f][i] = b[4 + i];
		for (i = 0; i < 95; i++) {
			n = ((font_width[f][i] + 1) >> 1) * font_high[f];
			if (room + n > FONTS || n > 512 || !(b = look_block(look_parts[f] + 1 + i)))
				return 0;
			font_at[f][i] = room;
			for (j = 0; j < n; j++)
				fonts[room++] = b[j];
		}
	}
	return fonts_ready = 1;
}

static uint32_t letter_of(char c) { return c > ' ' && c <= '~' ? c - ' ' : 0; }

static uint32_t width(uint32_t font, const char *t)
{
	uint32_t w = 0;

	if (!use_fonts())
		return length(t) * 12;
	for (; *t; t++)
		w += font_width[font][letter_of(*t)] + font_gap[font];
	return w;
}

static uint32_t put(uint32_t font, uint32_t x, uint32_t y, const char *t, uint32_t colour, uint32_t back)
{
	uint16_t shade[16];
	uint32_t i, j;

	if (!use_fonts()) {
		text(x, y, 2, t, length(t), colour, back);
		return x + length(t) * 12;
	}
	for (i = 0; i < 16; i++)
		shade[i] = mix(back, colour, (i * 35) >> 4);
	for (; *t; t++) {
		uint32_t n = letter_of(*t), w = font_width[font][n], h = font_high[font];
		uint32_t whole = w + font_gap[font];
		const uint8_t *g = fonts + font_at[font][n];

		if (!fits(x, y, whole, h))
			break;
		window(x, y, whole, h);
		for (j = 0; j < h; j++, g += (w + 1) >> 1)
			for (i = 0; i < whole; i++)
				pixel(i < w && n ? shade[g[i >> 1] >> (i & 1 ? 0 : 4) & 15] : back);
		x += whole;
	}
	return x;
}

/* ---- Apps ------------------------------------------------------------------------ */

struct app_head {
	char magic[4];
	uint16_t api, slot;
	uint32_t size, memory, sum;
};

static int missed_calls(void) { return 0; }     /* not found yet */

static uint16_t best[16];
static char clip[CLIP_MAX];

static int phone(uint32_t what)
{
	if (what == S_MODE)
		return now_mode();
	if (what == S_BACK)
		return home_state[H_BACK];
	if (what == S_WAIT)
		return key_or_second();
	if (what == S_BATTERY)
		return BATTERY_LEVEL > 4 ? 4 : BATTERY_LEVEL;
	if (what == S_MESSAGES)
		return new_messages();
	if (what == S_SIGNAL) {
		uint32_t sim, bars;

		for (sim = 1; sim <= 2; sim++) {
			const uint8_t *net = network_of(sim);

			if (net[2] == 3 || net[2] == 11)
				continue;               /* no SIM card in this place */
			bars = SIGNAL_BARS(sim);
			return !net[4] ? 0 : bars < 1 ? 1 : bars > 4 ? 4 : bars;
		}
	}
	return -1;
}

static int set(uint32_t what, uint32_t value)
{
	if (what == S_MODE)
		home_state[H_MODE] = value;
	else if (what == S_BACK)
		home_state[H_BACK] = value;
	else
		return 0;
	return 1;
}

static void app_text(uint32_t x, uint32_t y, int s, const char *t, uint32_t colour, uint32_t back)
{
	text(x, y, s, t, length(t), colour, back);
}

static const struct nk functions = {
	6, best, select_screen, round_box, app_text, centred, number, window, pixel, mix,
	cover, wait_ms, key, wait_key, held_keys, forget_keys, random,
	find_file, read_file, load, save, row, ms_now, minutes, date, skip, put, width, look_colours,
	show_clock, clip, list, set_look, look_read, look_parts, home_state, load_at, save_at, phone, set, mic,
	scroll, spare_room, running,
};

/* Reads an app from the card and runs it. 0 = that did not work */
static int run_app(struct nk_file *f)
{
	struct app_head head;
	uint8_t block[512] __attribute__((aligned(4)));
	uint32_t i, j;

	if (read_file(f, block) != 512 || !same(block, "NKAP", 4))
		return 0;
	copy(&head, block, sizeof(head));
	if (head.api != NK_API || !head.size || (head.size & 3) || head.memory < head.size || head.memory > APP_MAX)
		return 0;
	copy(running, f->name, 8);
	skip(f, 3);
	for (i = 0; i < head.size; i += 512) {
		if (!read_file(f, block))
			return 0;
		copy(app_area + i, block, head.size - i < 512 ? head.size - i : 512);
	}
	for (; i < APP_MAX; i++)
		app_area[i] = 0;
	for (i = head.size; i < head.memory; i++)
		app_area[i] = 0;
	for (i = j = 0; i < head.size; i += 4)
		j += *(uint32_t *)(app_area + i);
	if (j != head.sum)
		return 0;
	R32(0xA0530004u) = 0x13;                /* the cache must see the new code */
	queued = 0;
	select_screen(0);
	((void (*)(const struct nk *))(app_area + 1))(&functions);
	mic(0);
	select_screen(0);
	return 1;
}

static void no_card(void)
{
	round_box(0, 0, 240, 320, 0, 0, 0);
	centred(110, 3, "NO CARD", 0xFFFF, 0);
	centred(160, 2, "APPS FOLDER NOT", 0x9D76, 0);
	centred(184, 2, "FOUND ON THE CARD", 0x9D76, 0);
	wait_key();
}

static const char *direct;

/* What runs on our own stack: the menu, then what was chosen in it. */
static void our_part(void)
{
	struct nk_file f;
	uint32_t i, k;

	home_state[H_UNLOCK] = locked() * 2;
	if (locked())
		direct = "PIN     ";            /* whatever led here: first the PIN */
	if (direct) {                           /* an app that the left key opens */
		const char *t = direct;

		direct = 0;
		in_app = 1;
		for (i = 0; find_file(&f, 0, "APP", i); i++)
			if (same(f.name, t, 8)) {
				run_app(&f);
				break;
			}
		in_app = 0;
		if (home_state[H_UNLOCK] == 1)
			holds = WELCOME;
		if (leaving)
			pause_app(W_KEY);
		if (home_state[H_UNLOCK] || (!home_state[H_RECENT] && !home_state[H_GO])) {
			ask = ASK_CLOSE;
			pause_app(ms_now());
		}
	}
	for (;;) {
		for (i = 0; find_file(&f, 0, "APP", i) && !same(f.name, "HOME    ", 8); i++)
			;
		home_state[H_OPEN] = home_state[H_PHONE] = 0;
		if (!same(f.name, "HOME    ", 8) || !run_app(&f)) {
			no_card();
		} else if (home_state[H_PHONE]) {
			ask = ASK_PHONE_APP;
			pause_app(ms_now());
			continue;
		} else if ((k = home_state[H_OPEN])) {
			in_app = 1;
			home_state[H_FAILED] = !(find_file(&f, 0, "APP", k - 1) && run_app(&f));
			in_app = 0;
			if (leaving)
				pause_app(W_KEY);
			continue;
		}
		ask = ASK_CLOSE;
		pause_app(ms_now());
	}
}

static void prepare(void)
{
	uint32_t *p = app_stack + STACK / 4;
	int i;

	*--p = (uint32_t)our_part;              /* where swap_stack() goes */
	for (i = 0; i < 8; i++)
		*--p = 0;
	app_sp = p;
	stop_going();
	shut(&for_apps);
	in_app = 0;
}

/* The phone may have noted the first try to open its app, and does it as soon as the old one is
 * closed. A second try would close it again, and Contacts and Messages then hang. */
static void open_late(void)
{
	if (screen_now == HOME_SCREEN)
		((void (*)(void))phone_apps[home_state[H_PHONE] - 1])();
}

/* Gives our part some time, on the phone's own task. */
static void turn(void)
{
	uint32_t a;

	if (!in_front || inside)
		return;
	if (wake_at != W_KEY && (int32_t)(wake_at - ms_now()) > 1) {
		next_turn();
		return;
	}
	if (wake_at == W_KEY && queued)
		wake_at = 0;
	inside = 1;
	swap_stack(&phone_sp, app_sp);
	a = ask;
	ask = ASK_NOTHING;
	if (a == ASK_CLOSE) {
		in_front = 0;
		screen_close();
	} else if (a == ASK_PHONE_APP) {
		void (*open)(void) = (void (*)(void))phone_apps[home_state[H_PHONE] - 1];

		if (LOOK_AGAIN)                 /* another music folder: the player starts afresh */
			group_close(PLAYER_GROUP);
		open();
		if (in_front && screen_before != HOME_SCREEN && screen_before != POPUP_SCREEN) {
			uint16_t chosen = home_state[H_CHOSEN];

			go_home();              /* it was open already, under us: the phone opens nothing twice */
			home_state[H_CHOSEN] = chosen;
			timer_start(60, open_late);
		}
		if (in_front)                   /* it did not open */
			next_turn();
	} else {
		next_turn();
	}
}

/* When a call comes in the middle of a game, its picture is kept in the place of
 * the fonts, as pairs of a length and a colour. If it does not fit there, the
 * app starts again afterwards. */
static uint32_t packed;

static void pack_picture(void)
{
	uint16_t *to = (uint16_t *)fonts, *end = to + FONTS / 2 - 1;
	const uint16_t *p = main_picture, *stop = p + 240 * 320;

	fonts_ready = packed = 0;
	while (p < stop) {
		const uint16_t *q = p + 1;

		while (q < stop && *q == *p)
			q++;
		if (to >= end || q - p > 65535)
			return;
		*to++ = q - p;
		*to++ = *p;
		p = q;
	}
	packed = 1;
}

static void unpack_picture(void)
{
	const uint16_t *from = (uint16_t *)fonts;
	uint16_t *p = main_picture, *stop = p + 240 * 320;
	uint32_t n;

	for (; p < stop; from += 2)
		for (n = from[0]; n; n--)
			*p++ = from[1];
	left = top = packed = 0;
	right = 240;
	bottom = 320;
}

static void menu_leave(void)
{
	uint32_t n;

	/* The red key ends an app too. It gets a moment to save, as when it is left with its own keys. */
	if (in_front && in_app && ended && !inside) {
		leaving = 1;
		for (n = ms_now(); ms_now() - n < 1500 && in_app; ) {
			queue[0] = K_END;
			queued = 1;
			inside = 1;
			swap_stack(&phone_sp, app_sp);
		}
		leaving = 0;
		ask = ASK_NOTHING;
	}
	if (in_front && in_app && !ended)
		pack_picture();
	in_front = 0;
	held = queued = 0;
	mic(0);
	stop_going();
	shut(&for_apps);
	shut(&for_look);
}

/* Is our menu on the card? Not without a card, or while a computer uses it. */
int menu_there(void)
{
	wchar path[32], *p = folder_path(path, 0);
	int h;

	p = add_name(p, "HOME", "APP");
	*p = 0;
	h = fs_open(path, FS_READ_ONLY | FS_SHARED);
	if (h <= 0)
		return 0;
	fs_close(h);
	return 1;
}

void menu_enter(void)
{
	bar_ends();                             /* not into the picture of an app */
	entering = 1;                           /* the phone may still want to show what was there before */
	if (!screen_enter(MENU_GROUP, MENU_SCREEN, menu_leave, menu_enter, 2)) {
		entering = 0;
		return;
	}
	layers_on();
	layer_base(&layer);
	layer_active(layer);
	layers_shown(layer, 0, 0, 0, 0, 0);
	main_picture = *(uint16_t **)(layer + 36);
	in_front = 1;
	entering = 0;
	ended = queued = held = 0;
	if (packed) {
		unpack_picture();
		show();
	} else {
		prepare();
	}
	wake_at = ms_now();
	next_turn();
}

/* ---- The small screen on the back ------------------------------------------------- */

static int back_is_clock;

static const uint8_t *back_block(uint32_t n)
{
	return block_of(&for_home, look_file.cluster, look_file.name, n);
}

/* Copies tile n of a place of the style to the picture in memory */
static int back_tile(uint16_t *to, const uint8_t *place, uint32_t n)
{
	uint32_t x = place[0], y = place[1], w = place[2], h = place[3], i, j, at = 0;
	uint32_t sector = R32(place + 8) + n * R16(place + 6);
	const uint16_t *from = 0;

	if (n >= R16(place + 4) || x + w > 128 || y + h > 128)
		return 0;
	for (j = 0; j < h; j++)
		for (i = 0; i < w; i++, at++) {
			if (!(at & 255) && !(from = (const uint16_t *)back_block(sector + (at >> 8))))
				return 0;
			to[(y + j) * 128 + x + i] = from[at & 255];
		}
	return 1;
}

static uint32_t weekday(uint32_t d, uint32_t m, uint32_t y)     /* 0 = Monday; y from 2000 on */
{
	static const uint8_t t[12] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };

	y += 28 - (m < 3);
	return (y + y / 4 + t[m - 1] + d + 6) % 7;
}

static int draw_back(uint16_t *to)
{
	static uint8_t places[11 * 12] __attribute__((aligned(4)));
	uint32_t style = home_state[H_BACK], now, n, i;
	const uint8_t *b;

	if (!look_parts[6] || style >= look_parts[7] >> 16 || !(b = back_block(look_parts[6])) || !same(b, "NKBK", 4))
		return 0;
	n = R32(b + 16 + 16 * style + 12);
	if (!(b = back_block(n)))
		return 0;
	copy(places, b, sizeof(places));
	now = minutes();
	if (!date[2] || !date[1] || date[1] > 12)
		date[2] = date[1] = 1;
	{
		const uint8_t tile[9] = { 0, now / 600, now / 60 % 10, now % 60 / 10, now % 10,
		                          weekday(date[2], date[1], date[0]), date[2] / 10, date[2] % 10, date[1] - 1 };

		for (i = 0; i < 9; i++)
			if (!back_tile(to, places + 12 * i, tile[i]))
				return 0;
	}
	if (new_messages() > 0)
		back_tile(to, places + 12 * 9, 0);
	if (missed_calls() > 0)
		back_tile(to, places + 12 * 10, 0);
	return 1;
}

/* What was chosen in Settings, for the time before our menu was opened once */
static void first_look(void)
{
	struct { uint8_t version, look, no_welcome, mode, back, left, plain, menu; } kept;

	int h = open_saves(FS_READ_ONLY | FS_SHARED);

	if (h <= 0 && ++look_tries < 15)        /* the card is busy: with the next picture */
		return;
	if (h > 0)
		fs_close(h);
	look_tries = 0;
	copy(running, "HOME    ", 8);
	if (!load(&kept, sizeof(kept)) || kept.version != 2)
		kept.look = kept.mode = kept.back = kept.left = kept.menu = 0;
	home_state[H_LOOK] = kept.look;
	home_state[H_MODE] = kept.plain ? kept.mode : 0;        /* 0 = by the sun, new in 8.9 */
	home_state[H_BACK] = kept.back;
	home_state[H_LEFT] = kept.left;
	home_state[H_MENU] = kept.menu;
	copy(running, "PIN     ", 8);
	home_state[H_PIN] = 0;
	if (load(&kept, 4))                     /* the minutes; what version 9.0 kept there means 30 */
		home_state[H_PIN] = R16(&kept.no_welcome) - 1u < 30 ? R16(&kept.no_welcome) : 30;
	if (home_state[H_PIN])
		holds = LOCKED;                 /* it is asked after a start too */
	home_state[H_STARTED] = 1;
}

/* Opens the chosen look. While the phone starts, the card is sometimes busy: then it is
 * tried again with the next picture. Only a look that never opens gives way to the first. */
static void take_look(void)
{
	if (set_look(home_state[H_LOOK]) || (++look_tries > 15 && set_look(0))) {
		look_shown = home_state[H_LOOK];        /* the choice itself stays saved */
		look_tries = 0;
	}
	stop_going();
	shut(&for_look);
}

/* Sunset or sunrise? Then the look comes in its other mode. */
static void follow_sun(void)
{
	if (!home_state[H_STARTED] && menu_there())
		first_look();
	if (home_state[H_STARTED] && !in_front &&
	    (!look_file.cluster || look_shown != home_state[H_LOOK] || mode_shown != now_mode()) && menu_there())
		take_look();
}

/* The phone wants to send its picture for the small screen, a clock with the
 * date most of the time. Then ours takes its place. For something else, like a
 * call, the phone's stays. Returns 1 if there is nothing to send. */
static void take_places(void);
static const uint8_t *home_part(uint32_t n);
static int home_tile(uint16_t *to, uint32_t wide, const uint16_t *place, uint32_t n);
static int volume_places(uint16_t *places, const uint8_t *(*part)(uint32_t));
static int goes_off(void);

/* ---- Volume and music, from anywhere ------------------------------------------------ */

/* The back screen tells for a moment what a key did. */
enum { NOTE_VOLUME = 1, NOTE_WAITS, NOTE_GOES, NOTE_NEXT };
static uint8_t back_note, hushed;
static uint32_t passing;               /* our own picture is on its way to the screen */
static uint32_t waits_since;            /* the button on the side stopped the music then */
enum { BAR_X = 226, BAR_Y = 105, BAR_W = 10, BAR_H = 102 };
static uint16_t under_bar[BAR_W * BAR_H];
static uint8_t bar_level;               /* + 1; 0 = there is no bar */

static int music(void)
{
	return PLAYER_STATE == 1 || PLAYER_STARTS == 1 || (PLAYER_STATE == 2 && (hushed ||
	       (waits_since && ms_now() - waits_since < 5 * 60 * 1000)));
}

static uint32_t sound_level(void)       /* 0 to 7 */
{
	if (radio_plays())
		return RADIO_VOLUME ? RADIO_VOLUME + 1u : 0;
	if (music())
		return PLAYER_VOLUME ? (PLAYER_VOLUME * 7u + 15) / 16 : 0;
	return SOUND_MODE == 2 || SOUND_MODE == 3 ? 0 : VOLUME_LEVEL;
}

/* The phone's lowest step for music is not silent: there the song waits. */
static void hush(void)
{
	if (PLAYER_STATE == 1 && !PLAYER_VOLUME) {
		player_waits();
		hushed = 1;
	} else if (hushed && PLAYER_VOLUME) {
		hushed = 0;
		if (PLAYER_STATE == 2)
			player_goes();
	}
}

static int in_note(int32_t x, int32_t y)        /* from the middle, in quarters of a dot */
{
	if (back_note == NOTE_WAITS)
		return y > -72 && y < 72 && ((x > -52 && x < -14) || (x > 14 && x < 52));
	if (back_note == NOTE_GOES)
		return x > -44 && y < 0 ? -y * 5 < (68 - x) * 3 + 8 : x > -44 && y * 5 < (68 - x) * 3 + 8;
	if (x > 48 && x < 68)
		return y > -60 && y < 60;
	if (x > 48)
		return 0;
	if (x > -8)
		x -= 56;
	return x > -64 && (y < 0 ? -y : y) < -8 - x + 4;
}

static void draw_note(uint16_t *to)
{
	uint32_t i, n, disc, sign;
	int32_t x, y;

	for (i = 0; i < 128 * 128; i++) {
		for (disc = sign = n = 0; n < 16; n++) {
			x = (int32_t)((i & 127) * 4 + (n & 3)) * 2 - 509;
			y = (int32_t)((i >> 7) * 4 + (n >> 2)) * 2 - 509;
			if (x * x + y * y < 380 * 380) {
				disc += 2;
				sign += 2 * in_note(x / 2, y / 2);
			}
		}
		to[i] = mix(mix(look_colours[L_BACK], look_colours[L_ACCENT], disc), look_colours[L_ON_ACCENT], sign);
	}
}

static void send_back(void)             /* back_screen() draws it on the way */
{
	to_back();
	layers_show(BACK_LAYER, 0, 0, 0, 0, 0, 0, 0, 127, 127);
	to_main();
}

static void note_ends(void)
{
	back_note = 0;
	if (back_is_clock)
		send_back();
	else
		back_again();
}

static void note(uint32_t n)
{
	back_note = n;
	send_back();
	timer_start(1500, note_ends);
}

/* A small bar at the right side of our screens. What an app draws there meanwhile stays. */
static void volume_bar(uint32_t level)  /* + 1 */
{
	uint16_t *p = *(uint16_t **)((in_front ? layer : MAIN_LAYER) + 36) + BAR_Y * 240 + BAR_X;
	uint32_t x, y, i = 0, k, c[2], l[2] = { bar_level, level };

	for (y = 0; y < BAR_H; y++, p += 240 - BAR_W)
		for (x = 0; x < BAR_W; x++, i++, p++) {
			uint32_t dx = x < 5 ? 4 - x : x - 5, dy = y < 5 ? 4 - y : y > BAR_H - 6 ? y - BAR_H + 5 : 0;

			if (dx + dy > 5)
				continue;       /* round ends */
			for (k = 0; k < 2; k++)
				c[k] = dx + dy > 3 || dx > 2 || y < 2 || y > BAR_H - 3 ? look_colours[L_PANEL] :
				       (BAR_H - 2 - y) * 7 <= (l[k] - 1) * (BAR_H - 4) ? look_colours[L_ACCENT] :
				       look_colours[L_BACK];
			if (!l[0] || *p != c[0])
				under_bar[i] = *p;
			*p = l[1] ? c[1] : under_bar[i];
		}
	bar_level = level;
	passing = 1;
	layers_show(in_front ? layer : MAIN_LAYER, 0, 0, 0, 0, 0, BAR_X, BAR_Y, BAR_X + BAR_W - 1, BAR_Y + BAR_H - 1);
	passing = 0;
}

static void bar_ends(void)
{
	if (bar_level && (in_front || at_home()))
		volume_bar(0);
	bar_level = 0;
}

static void volume_step(int up)
{
	uint32_t n = sound_level();

	if (radio_plays()) {
		n = RADIO_VOLUME;
		if (up ? n < 6 : n)
			radio_volume(up ? n + 1 : n - 1, 0);
	} else if (music()) {
		n = up ? n + (n < 7) : n - !!n;
		PLAYER_VOLUME = n * 16 / 7;
		player_volume(PLAYER_VOLUME);
		hush();
	} else if (up) {
		if (!n)
			sound_mode(1, 0);
		ring_level(n + (n < 7));
	} else if (n > 1) {
		ring_level(n - 1);
	} else if (SOUND_MODE != 2) {
		sound_mode(n ? 3 : 2, 0);
	}
	light_on(1);
	if (in_front || at_home()) {
		volume_bar(sound_level() + 1);
		timer_start(1500, bar_ends);
	}
	note(NOTE_VOLUME);
}

static int volume_key(uint32_t k, uint32_t type)
{
	if ((k != K_VOLUP && k != K_VOLDOWN) || calls_now(15, 0x7FFF, 0) > 0 ||
	    !(in_front || (at_home() && (radio_plays() || music()))))
		return 0;
	if (type != KEY_UP)
		volume_step(k == K_VOLUP);
	return 1;
}

int back_screen(uint32_t layer_at, uint32_t *more, uint32_t from)
{
	static uint32_t shown;
	uint32_t now, key;

	take_places();
	if (goes_off() && look_file.cluster)
		return 1;
	if (back_note >= NOTE_WAITS && look_file.cluster) {
		draw_note(*(uint16_t **)(layer_at + 36));
		shown = 0;
		more[2] = more[3] = 0;
		more[4] = more[5] = 127;
		return 0;
	}
	if (screen_now == VOLUME_SCREEN || back_note) {
		uint16_t places[24], *to = *(uint16_t **)(layer_at + 36);
		int done = volume_places(places, home_part) && sound_level() < places[8 + 4] &&
		           home_tile(to, 128, places, 0) && home_tile(to, 128, places + 8, sound_level());

		shut(&for_home);
		shown = 0;
		if (done) {
			more[2] = more[3] = 0;
			more[4] = more[5] = 127;
		}
		return 0;
	}
	if (from == SHOW_WHOLE)
		back_is_clock = SCREEN_DRAWN == HOME_SCREEN || more[37] == BACK_CLOCK;
	if (!back_is_clock)
		return 0;
	now = minutes();
	follow_sun();
	key = 1u << 31 | now << 16 | (date[2] & 31) << 8 | (mode_shown & 1) << 7 | home_state[H_LOOK] << 3 | home_state[H_BACK];
	if (from != SHOW_WHOLE && (more[2] || more[3]) && key == shown)
		return 1;
	shown = 0;
	if (look_file.cluster && draw_back(*(uint16_t **)(layer_at + 36))) {
		shown = key;
		more[2] = more[3] = 0;
		more[4] = more[5] = 127;
	}
	shut(&for_home);
	return 0;
}

/* ---- The phone's own screens in the colours of the look ----------------------------- */

/* The phone keeps the colours of its lists and buttons in memory, as red, green,
 * blue and 100. Its orange (FF4800) becomes the look's main colour there,
 * and the text on it gets a mark (01FE07) by which tint() knows it. All other
 * colours go through a function that makes a 16-bit colour; ours takes its place. */
static uint16_t *orange[48];
static uint8_t oranges;
enum { MARK = 0x6407FE01 };

static void red_green_blue(uint8_t *to, uint32_t p)
{
	to[0] = (p >> 11) * 255 / 31;
	to[1] = (p >> 5 & 63) * 255 / 63;
	to[2] = (p & 31) * 255 / 31;
}

/* The ground of the phone's own screens. Its small pictures are white, so in a light
 * look the ground stays a little darker than white; fit_picture() makes them dark. */
static uint16_t ground_colour;

static void recolour(void)
{
	uint32_t a, i;
	uint8_t c[3] = { 0xFF, 0x48, 0x00 };

	if (!oranges) {
		for (a = 0xF008CF00; a < 0xF0366700 && oranges < 48; a += 4) {
			if (a == 0xF008D800)
				a = 0xF0365E00;
			if (R32(a) == 0x640048FF)
				orange[oranges++] = (uint16_t *)a;
		}
	}
	i = look_colours[L_BACK];
	ground_colour = ((i >> 11) > 29 ? 29 : i >> 11) << 11 | ((i >> 5 & 63) > 58 ? 58 : i >> 5 & 63) << 5 |
	                ((i & 31) > 29 ? 29 : i & 31);
	red_green_blue(c, look_colours[L_ACCENT]);
	R32(FOCUS_TEXT) = MARK;
	for (i = 0; i < oranges; i++) {
		orange[i][0] = c[0] | c[1] << 8;
		orange[i][1] = c[2] | 100 << 8;
	}
}

/* The white paper under a text that is being written is a layer of its own, all white.
 * It gets the colour that our own apps have there. */
#define PAPER (*(uint16_t **)(OVER_LAYER + 36) + 200 * 240 + 120)
static uint32_t paper;                  /* the screen that has it now */

static void recolour_paper(void)
{
	uint16_t *p = PAPER, *stop = p + 120 * 240 - 120;

	if (*p != 0xFFFF || p[-100 * 240] != 0xFFFF)
		return;
	paper = screen_now;
	for (p = stop - 320 * 240; p < stop; p++)
		if (*p == 0xFFFF)
			*p = look_colours[L_PANEL];
}


/* Black, white and what is between them go from the look's background to its text.
 * Alpha 0 is the phone's colour for "see through", which has to stay. */
static uint32_t tint(uint32_t alpha, uint32_t r, uint32_t g, uint32_t b)
{
	uint32_t p = (r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3, low = r, high = r;
	uint32_t from = (uint32_t)__builtin_return_address(0) | 1;

	if (!alpha || !look_file.cluster || screen_now == BROWSER_SCREEN || screen_now >> 4 == RADIO_SCREENS)
		return p;
	if (r == 1 && g == 0xFE && b == 7)
		return look_colours[L_ON_ACCENT];
	if (g < low) low = g;
	if (b < low) low = b;
	if (g > high) high = g;
	if (b > high) high = b;
	if (high == b && r < 16 && b > 220 && g > 120)  /* its blue for small texts, and the ground of the weather */
		return alpha == 100 && g == 128 ? ground_colour : look_colours[L_ACCENT];
	if (high - low > 12)
		return p;
	/* black letters are on the paper of a text that is being written, see recolour_paper() */
	if (r < 0x30 && (from == 0xF02BCAFB || from == 0xF02AD75D) &&
	    ((ground_colour & 0x400) || paper == screen_now || *PAPER == 0xFFFF))
		return look_colours[L_TEXT];
	return mix(ground_colour, look_colours[L_TEXT], (r + 4) >> 3);
}

/* ---- The start screen ------------------------------------------------------------- */

/* In place of the phone's picture for its start screen comes ours. All keys go on
 * working as the phone wants, except the left one, which opens what was chosen. */
static uint32_t home_sum, home_tries;

static uint8_t not_closed;             /* COVER_OPEN is wrong: a key was pressed that a closed phone hides */
static uint8_t soon;       /* 1 = the start screen is coming, 2 = it will be drawn in a moment */

/* As the names in the look files. The number is that of the phone's own app + 1, 0 = ours. */
static const struct { char name[9]; uint8_t phone; } left_apps[] = {
	{ "NOTICES ", 0 }, { "MUSIC   ", 7 }, { "RADIO   ", 8 }, { "MESSAGES", 3 }, { "CONTACTS", 2 },
	{ "CALLS   ", 1 }, { "GALLERY ", 5 }, { "VIDEO   ", 6 }, { "FILES   ", 10 }, { "CLOCK   ", 9 },
	{ "CALENDAR", 0 }, { "RECORDER", 11 }, { "NOTES   ", 0 }, { "BOOKS   ", 0 }, { "MANGA   ", 0 },
	{ "TIMER   ", 0 }, { "CALC    ", 0 }, { "PHOTOS  ", 0 }, { "SNAKE   ", 0 }, { "PIP     ", 0 },
	{ "SETTINGS", 0 },
};
enum { LEFT_APPS = sizeof(left_apps) / sizeof(left_apps[0]) };

/* kept is 0 = Music, the first choice; else number + 1 */
static uint32_t left_choice(void)
{
	uint32_t n = home_state[H_LEFT] ? home_state[H_LEFT] - 1u : 1;

	return n < LEFT_APPS ? n : 1;
}

/* Volume: a screen of the phone's own, for a moment. The look has a picture of it for
 * each level: places 0 and 1 make the back screen (0 is always the same), 2 is the
 * card for the main one. */
static int volume_places(uint16_t *places, const uint8_t *(*part)(uint32_t))
{
	const uint8_t *b;

	if (!volume_block || !look_file.cluster || !(b = part(volume_block)) || !same(b, "NKVL", 4) ||
	    !(b = part(R32(b + 16 + 12))))
		return 0;
	copy(places, b, 48);
	return 1;
}

static int at_home(void)
{
	return screen_now == HOME_SCREEN && SCREEN_DRAWN == HOME_SCREEN && !in_front;
}

static void open_app(const char *name)
{
	direct = name;
	packed = 0;
	open_menu();
}

static void open_left(void)
{
	uint32_t n = left_choice();

	if (!at_home() || !n)
		return;
	if (left_apps[n].phone) {
		((void (*)(void))phone_apps[left_apps[n].phone - 1])();
	} else {
		open_app(left_apps[n].name);
	}
}

static void open_songs(void)
{
	light_on(1);
	open_app("FOLDERS ");
}

static void home_draw(void);

static void lock(void)
{
	holds = LOCKED;
	go_home();
}

/* With a PIN, only PIN.APP ends the lock. */
static int locked(void) { return holds == LOCKED && home_state[H_PIN]; }

static void open_pin(void)
{
	if (locked() && !in_front && menu_there())
		open_app(0);
}

/* Calls, alarms and messages may come over the lock, but no way leads from them into the phone. */
static void back_to_lock(void)
{
	if (locked() && !in_front && screen_now != HOME_SCREEN && calls_now(15, 0x7FFF, 0) <= 0)
		go_home();
}

/* A time without a key, chosen in PIN.APP: then the phone asks for the PIN when it is opened, or
 * when it still shows the start screen. */
static uint32_t used_at;
static uint8_t was_shut;

static uint32_t minute_now(void)
{
	uint32_t m = minutes();

	return date[2] * 1440 + m;
}

static void long_ago(void)
{
	if (home_state[H_PIN] && !in_front && (was_shut || screen_now == HOME_SCREEN) && minute_now() - used_at >= home_state[H_PIN])
		holds = LOCKED;
}

static int home_key(uint32_t k, uint32_t type)
{
	if (locked() || (holds && home_shown && (COVER_OPEN || not_closed))) {
		if (type == KEY_DOWN && locked()) {
			timer_start(5, open_pin);
		} else if (type == KEY_DOWN) {
			holds--;
			light_on(1);
			timer_start(5, home_draw);
		}
		return 1;
	}
	/* the arrow to the left would open the phone's old wheel of icons: it does the same as the left key */
	if ((k != K_LSOFT && k != K_LEFT) || !home_shown || !left_choice())
		return 0;
	if (type == KEY_DOWN) {
		light_on(1);
		timer_start(5, open_left);
	}
	return 1;
}

static const uint8_t *home_part(uint32_t n)
{
	return block_of(&for_home, look_file.cluster, look_file.name, n);
}

static int home_tile(uint16_t *to, uint32_t wide, const uint16_t *place, uint32_t n)
{
	uint32_t x = place[0], y = place[1], w = place[2], h = place[3], i, j, at = 0;
	uint32_t sector = *(const uint32_t *)(place + 6) + n * place[5];
	const uint16_t *from = 0;

	if (n >= place[4])
		return 1;
	if (x + w > wide || y + h > 320)
		return 0;
	for (j = 0; j < h; j++)
		for (i = 0; i < w; i++, at++) {
			if (!(at & 255) && !(from = (const uint16_t *)home_part(sector + (at >> 8))))
				return 0;
			to[(y + j) * wide + x + i] = from[at & 255];
		}
	return 1;
}

static uint32_t home_key_now(void)
{
	return 1u << 31 | minutes() << 16 | (date[2] & 31) << 11 | (new_messages() > 0) << 10 |
	       (phone(S_BATTERY) & 7) << 7 | (phone(S_SIGNAL) & 7) << 4;
}

static int paint_home(uint16_t *to)
{
	static uint16_t places[15 * 8] __attribute__((aligned(4)));
	int signal = phone(S_SIGNAL);
	const uint8_t *b;
	uint32_t i, now;

	if (!home_block || !(b = home_part(home_block)) || !same(b, "NKHM", 4))
		return 0;
	i = R32(b + 16 + 12);
	if (!(b = home_part(i)))
		return 0;
	copy(places, b, sizeof(places));
	now = minutes();
	if (!date[2] || !date[1] || date[1] > 12)
		date[2] = date[1] = 1;
	{
		const uint8_t tile[15] = { 0, now / 600, now / 60 % 10, now % 60 / 10, now % 10,
			weekday(date[2], date[1], date[0]), date[2] / 10, date[2] % 10, date[1] - 1,
			signal < 0 ? 5 : signal, phone(S_BATTERY), new_messages() > 0 ? 0 : 255, 255, 255,
			left_choice() };

		for (i = 0; i < 15; i++)
			if (!home_tile(to, 240, places + 8 * i, tile[i]))
				return 0;
	}
	return 1;
}

static uint32_t some_sum(const uint16_t *p)
{
	uint32_t n = 0, i;

	for (i = 0; i < 240 * 320 / 2; i += 7)
		n = n * 31 + ((const uint32_t *)p)[i];
	return n;
}

static void send_home(uint32_t one, uint32_t two, uint32_t y, uint32_t end)
{
	passing = 1;
	layers_show(one, two, 0, 0, 0, 0, 0, y, 239, end);
	passing = 0;
}

static void volume_draw(void)
{
	uint16_t places[24], *to = *(uint16_t **)(MAIN_LAYER + 36);
	uint32_t i, level = sound_level(), done = 0;

	if (screen_now != VOLUME_SCREEN || in_front || passing)
		return;
	if (volume_places(places, home_part) && level < places[16 + 4]) {
		if (some_sum(to) == home_sum)
			;                       /* our start screen, or the card from a moment ago, is still there */
		else if (screen_before != HOME_SCREEN || !paint_home(to))
			for (i = 0; i < 240 * 320; i++)
				to[i] = look_colours[L_BACK];
		done = home_tile(to, 240, places + 16, level);
		home_sum = some_sum(to);
	}
	home_shown = 0;
	shut(&for_home);
	send_home(done ? MAIN_LAYER : OVER_LAYER, done ? 0 : MAIN_LAYER, 0, 319);
}

/* The phone forgets the time when its battery is out. The computer that starts us
 * writes its own time here, behind the mark, and start.c what the phone's clock
 * said at that moment. now is that of the computer: year from 2000, month, day,
 * hours, minutes, seconds; year 0 = not there. */
static struct { char mark[8]; volatile uint8_t now[6], then[3], spare[3]; } pc_clock =
	{ "NKCLOCK", { 0, 0, 0, 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 } };

static void clock_from_computer(void)
{
	static const uint8_t days[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
	uint8_t t[7];
	uint32_t y = pc_clock.now[0], m = pc_clock.now[1], d = pc_clock.now[2], length;
	int32_t s, day = 24 * 60 * 60;

	pc_clock.now[0] = 0;
	if (!y || y > 99 || !m || m > 12 || !d || d > 31)
		return;
	/* what went by since then, by the phone's clock; unless it was set back to
	 * 1 May 2019, 0:00 in between, which it does a few seconds after the start */
	s = minutes() * 60 + (R16(0xA0710014u) & 63);
	length = (s - (pc_clock.then[2] * 60 + pc_clock.then[1]) * 60 - pc_clock.then[0] + day) % (uint32_t)day;
	if (date[0] == 19 && date[1] == 5 && date[2] == 1 && s < 3600)
		length = s + 5;
	s = (pc_clock.now[3] * 60 + pc_clock.now[4]) * 60 + pc_clock.now[5] + length;
	if (s >= day) {
		s -= day;
		if (++d > days[m - 1] + (uint32_t)(m == 2 && !(y & 3))) {
			d = 1;
			if (++m > 12) {
				m = 1;
				y++;
			}
		}
	}
	t[0] = (uint32_t)s % 60;
	t[1] = (uint32_t)s / 60 % 60;
	t[2] = (uint32_t)s / 3600;
	t[3] = d;
	t[4] = m;
	t[5] = (weekday(d, m, y) + 1) % 7;
	t[6] = y;
	set_clock(t);
	alarms_again();
	minutes();
}

/* A moment after the phone has drawn its start screen */
static int picture(uint16_t *to, uint32_t first)
{
	uint32_t i;
	const uint8_t *b;

	for (i = 0; i < 300; i++) {
		if (!(b = home_part(first + i)))
			return 0;
		copy(to + i * 256, b, 512);
	}
	return 1;
}

/* While the phone starts, the welcome picture comes in place of its film, and stays
 * until the start screen is there. When it goes off, a last word on a plain ground. */
static uint8_t curtain;                 /* 1 = will be drawn in a moment, 2 = it hangs */

static int starts(void) { return screen_now == 0x816B || screen_now == 0x8167; }
static int goes_off(void) { return screen_now == 0x825A || screen_now == 0x825B; }

static void draw_curtain(void)
{
	static const char bye[] = "See you soon";
	uint16_t *to = *(uint16_t **)(MAIN_LAYER + 36);
	uint32_t i;
	int done = 0;

	if (!starts() && !goes_off())
		return;
	follow_sun();
	if (look_file.cluster && starts())
		done = picture(to, look_parts[3]);
	if (look_file.cluster && goes_off()) {
		for (i = 0; i < 320 * 240; i++)
			to[i] = look_colours[L_BACK];
		outer = 0;
		main_picture = to;
		put(0, (240 - width(0, bye)) / 2, 140, bye, look_colours[L_TEXT], look_colours[L_BACK]);
		done = 1;
	}
	shut(&for_home);
	if (done) {
		curtain = 2;
		send_home(MAIN_LAYER, 0, 0, 319);
	} else {
		timer_start(700, draw_curtain);
	}
}

static void home_draw(void)
{
	uint16_t *to = *(uint16_t **)(MAIN_LAYER + 36);
	uint32_t now, done = 0, y, step = 320;

	soon = 0;
	if (!at_home() || passing)
		return;
	long_ago();
	if (pc_clock.now[0])
		clock_from_computer();
	follow_sun();
	if (look_file.cluster) {
		now = holds ? holds : home_key_now();
		if (now == home_shown && some_sum(to) == home_sum) {
			done = 1;
		} else if (holds ? picture(to, holds == LOCKED && lock_block ? lock_block : look_parts[3]) : paint_home(to)) {
			done = 1;
			if (home_shown - 1 < LOCKED)    /* after the lock and the welcome it comes from the top down */
				step = 16;
			home_shown = now;
			home_sum = some_sum(to);
		}
	}
	shut(&for_home);
	if (done) {
		home_tries = 0;
		for (y = 0; y < 320; y += step) {
			send_home(MAIN_LAYER, 0, y, y + step - 1);
			for (now = ms_now(); step < 320 && ms_now() - now < 9; )
				;
		}
		return;
	}
	home_shown = 0;                         /* the card isn't there (yet): the phone's own picture */
	send_home(OVER_LAYER, MAIN_LAYER, 0, 319);
	if (home_tries++ < 20)
		timer_start(1000, home_draw);
}

static void radio_end(void)
{
	if (radio_plays() && (in_front || at_home()))
		radio_power(0);
}

/* Called when a screen of the phone comes */
static const uint16_t player_list[] = { 0x8977, SONGS_ENTRY, 0x8978, 0x897A, 0x8969, 0x8983 };

void screen_comes(uint32_t id)
{
	if (id != screen_now)
		screen_before = screen_now;
	screen_now = id;
	soon = 0;
	if (id == HOME_SCREEN) {
		soon = 1;
		if (!was_shut)
			used_at = minute_now(); /* the end of a call too */
		touched = 0;
		home_state[H_CHOSEN] = 0;       /* the menu begins on its first page */
	} else if ((id | 2) == 0xBB53 || (touched && id >> 4 != POPUP_SCREEN >> 4)) {
		timer_start(5, back_to_lock);   /* 0xBB51 and 0xBB53: the phone's own quick panel and menu */
	}
	if (soon || id == MENU_SCREEN)
		timer_start(300, radio_end);
	screen_since = ms_now();
	if (id == SEARCH_SCREEN && !SONGS_IN[3])        /* only the folder chosen in Music folders */
		for (id = 0; id < FOLDER_MAX; id++)
			SONGS_IN[3 + id] = home_state[H_FOLDER + id];
	if (id == PLAYER_SCREEN) {
		copy(text_of(SPARE_TEXT), L"Music folders", 28);
		R16(LIST_RECORD(SONGS_ENTRY)) = PLAYER_LIST;
		R16(LIST_RECORD(SONGS_ENTRY) + 6) = SPARE_TEXT;
		R16(LIST_RECORD(PLAYER_LIST) + 2) = 6;
		R32(LIST_RECORD(PLAYER_LIST) + 12) = (uint32_t)player_list;
	}
	if (*(uint32_t *)spare_room == ROOM_MARK)
		((void (*)(uint32_t))(spare_room + 5))(screen_now);
}

/* a / b for a below 0 too; the compiler's own way for that needs much more room */
static int32_t divide(int32_t a, uint32_t b)
{
	return a < 0 ? -(int32_t)((uint32_t)-a / b) : (int32_t)((uint32_t)a / b);
}

static uint32_t grey_of(uint32_t p) { return ((p >> 11) + (p >> 6 & 31) + (p & 31)) / 3; }

/* What the phone doesn't draw with a colour of its lists is put right in its finished
 * picture. Each part leaves nothing that it would change again: the phone sends the
 * same picture many times. */
static void fit_picture(uint16_t *p)
{
	uint32_t back = ground_colour, full = look_colours[L_TEXT], over = look_colours[L_ON_ACCENT];
	uint32_t accent = look_colours[L_ACCENT], ground[2], x, y, i, g;
	int32_t d[3], k[3], all;
	uint16_t *row;

	/* a light look: the white pictures at the top, and on some pages all of them */
	x = p[482];
	if (grey_of(back) > 16 && (x == back || x == 0x1F) && p[540] == x && p[600] == x) {
		int32_t room = 63 - (back >> 5 & 63);
		uint32_t rows = screen_now == PANEL_SCREEN ? (p[224 * 240 + 30] == x ? 290 : 200) : screen_now == RECORDER_SCREEN || screen_now == FILES_SCREEN ? 292 : 25;

		for (i = 0; i < rows * 240; i++) {
			d[0] = (int32_t)(p[i] >> 5 & 63) - (63 - room);
			if (d[0] > 0 && (p[i] >> 11) + 1u >= back >> 11 && (p[i] & 31) + 1u >= (back & 31))
				p[i] = mix(back, full, (uint32_t)d[0] * 32 / (uint32_t)room);
		}
	}
	/* the second line in the chosen row of a list: from the look's text colour to the one for its accent */
	ground[0] = accent;
	ground[1] = mix(back, accent, 27);
	for (y = screen_now == PLAYER_SCREEN ? 290 : 50; y < 290; y++) {       /* its volume bar is at that edge */
		row = p + y * 240;
		for (i = 0; i < 2; i++) {
			g = row[234] ^ ground[i];
			if ((g >> 11) < 2 && (g >> 6 & 31) < 2 && (g & 31) < 2)
				break;
		}
		if (i == 2)
			continue;
		g = row[234];
		d[0] = (int32_t)(full >> 11) - (int32_t)(g >> 11);
		d[1] = (int32_t)(full >> 6 & 31) - (int32_t)(g >> 6 & 31);
		d[2] = (int32_t)(full & 31) - (int32_t)(g & 31);
		all = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
		if ((grey_of(full) > grey_of(g)) == (grey_of(over) > grey_of(g)) || all < 12)
			continue;
		for (x = 4; x < 234; x++) {
			if (row[x] == g)
				continue;
			k[0] = (int32_t)(row[x] >> 11) - (int32_t)(g >> 11);
			k[1] = (int32_t)(row[x] >> 6 & 31) - (int32_t)(g >> 6 & 31);
			k[2] = (int32_t)(row[x] & 31) - (int32_t)(g & 31);
			k[0] = (k[0] * d[0] + k[1] * d[1] + k[2] * d[2]) * 32;
			if (k[0] > 0)
				row[x] = mix(g, over, k[0] > all * 31 ? 32 : (uint32_t)k[0] / (uint32_t)all);
		}
	}
	/* the black strip over a text that is being written */
	row = p + 26 * 240;
	for (x = 0; x < 240; x++) {
		if (row[x] || row[x + 240] || row[x + 26 * 240])
			continue;
		for (y = 0; y < 31; y++) {
			g = row[x + y * 240];
			if (y > 26 && g)
				break;
			if ((g >> 11) - (g & 31) + 2 < 5)
				row[x + y * 240] = mix(back, full, grey_of(g) + (grey_of(g) >> 4));
		}
	}
	/* the violet on the page of quick settings (key up on the start screen) and on the one
	 * for switching off: the volume bar and what is chosen, with the soft pixels at their edges */
	if (screen_now == PANEL_SCREEN || screen_now == OFF_SCREEN) {
		g = grey_of(look_colours[L_CHOSEN]) < grey_of(accent) ? look_colours[L_CHOSEN] : accent;
		for (i = 26 * 240; i < 290 * 240; i++) {
			d[0] = p[i] >> 11;
			d[1] = p[i] >> 6 & 31;
			d[2] = p[i] & 31;
			if (d[2] >= 28 && d[1] + 3 < d[2] && d[1] + 2 < d[0])
				p[i] = mix(g, 0xFFFF, d[1] > 5 ? d[1] - 5 + ((d[1] - 5) >> 2) : 0);
			else if (d[2] > d[0] + 3 && d[0] > d[1] + 2)
				p[i] = mix(back, g, d[0] - d[1] > 11 ? 32 : (uint32_t)(d[0] - d[1]) * 8 / 3);
		}
	}
	/* in a light look, the dark letters in the chosen line of the list for switching off */
	if (screen_now == OFF_SCREEN)
		for (y = 50; y < 290; y++) {
			row = p + y * 240;
			g = row[30];
			all = (int32_t)grey_of(g) - (int32_t)grey_of(full);
			if (all < 3 || grey_of(back) < grey_of(g) + 6)
				continue;
			for (x = 40; x < 200; x++) {
				k[0] = divide(((int32_t)grey_of(g) - (int32_t)grey_of(row[x])) * 32, all);
				if (k[0] > 0)
					row[x] = mix(g, over, k[0] > 32 ? 32 : (uint32_t)k[0]);
			}
		}
	/* the violet picture of the radio, also with a pop-up over it, and its needle;
	 * its letters stay white */
	if (screen_now >> 4 == RADIO_SCREENS || (screen_now >> 4 == POPUP_SCREEN >> 4 && radio_plays()))
		for (i = 0; i < 320 * 240; i++) {
			x = p[i] >> 11;
			y = p[i] >> 6 & 31;
			if (p[i] == 0xFA40)     /* the volume */
				p[i] = accent;
			else if (x > y + 2 && (p[i] & 31) > y + 2)
				p[i] = x > 26 && y < 12 ? accent : grey_of(back) > 16 ? full : back;
		}
	/* a pop-up over the music player: the blue there means "see through" */
	if (screen_now == POPUP_SCREEN)
		for (i = 288 * 240; i < 320 * 240; i++)
			if (p[i] == 0x1F)
				p[i] = back;
	/* the orange picture in the music player, and its blue volume */
	if (screen_now != PLAYER_SCREEN)
		return;
	g = mix(back, look_colours[L_CHOSEN], 16);
	for (row = p + 82 * 240, i = 0; i < 206 * 240; i++) {
		x = row[i] >> 11;
		y = row[i] & 31;
		if (y > 20 && x < 4 && (row[i] >> 6 & 31) > 12 && i % 240 > 230)
			row[i] = accent ^ 1;    /* so that it is told apart from that picture */
		else if (x >= 24 && row[i] != (accent ^ 1) && x > y + 6 && x > (row[i] >> 6 & 31) + 5u)
			row[i] = grey_of(back) > 16 ? mix(g, full, y > 9 ? (y - 9) * 3 / 2 : 0) :
			         mix(look_colours[L_PANEL], look_colours[L_CHOSEN], (y - 6) & 31);
		else if (grey_of(back) > 16 && row[i] > 0xFFDC)
			row[i] = full;
	}
}

/* The phone wants to send a picture for the main screen. Returns 1 if ours comes instead. */
int main_screen(uint32_t layer_at, uint32_t from, const uint32_t *more)
{
	if (entering || (in_front && from < 0xF03D8000))
		return 1;                       /* ours is there: nothing that the phone still wants to show */
	if (!passing && (starts() || goes_off())) {
		if (!curtain) {
			curtain = 1;
			timer_start(starts() ? 300 : 20, draw_curtain);
		}
		return curtain == 2 || (goes_off() && look_file.cluster);
	}
	if (!passing)
		curtain = 0;
	if (!passing && !in_front && screen_now == VOLUME_SCREEN && volume_block && look_file.cluster) {
		timer_start(10, volume_draw);
		return 1;
	}
	if (!in_front && screen_now == DIAL_SCREEN && look_file.cluster) {
		/* the phone lays its dark start screen under the number: a plain ground is clearer */
		uint16_t *p = *(uint16_t **)(MAIN_LAYER + 36) + 92 * 240;
		uint32_t i;

		for (i = 0; i < 196 * 240; i++)
			p[i] = ground_colour;
		for (p -= 92 * 240, i = 0; i < 26 * 240; i++)
			if ((p[i] >> 11) + (p[i] >> 6 & 31) + (p[i] & 31) < 24 && p[i] != 0x1F)
				p[i] = ground_colour;
	}
	if (!passing && !in_front && look_file.cluster && screen_now != HOME_SCREEN &&
	    screen_now != VOLUME_SCREEN && (layer_at == MAIN_LAYER || layer_at == OVER_LAYER)) {
		recolour_paper();
		fit_picture(*(uint16_t **)(MAIN_LAYER + 36));
		if (layer_at == OVER_LAYER)
			fit_picture(*(uint16_t **)(OVER_LAYER + 36));
	}
	if (passing || in_front || screen_now != HOME_SCREEN || (layer_at != MAIN_LAYER && layer_at != OVER_LAYER))
		return 0;
	if (SCREEN_DRAWN != HOME_SCREEN) {      /* only just coming: its first pieces */
		if (SCREEN_DRAWN || !home_shown || ms_now() - screen_since >= 800)
			return 0;
	}
	if (home_shown && more[3] >= 288)
		return 1;                       /* only its own three words at the bottom, when a key is pressed */
	/* the phone slides its screen in, for more than a second: ours comes at once, and
	 * again after the last of its pieces */
	if (soon < 2) {
		timer_start(soon ? 5 : 30, home_draw);
		soon <<= 1;
	}
	return 1;
}

/* The button on the side, while the phone is open and lit: short = the apps that were used
 * last, long = the recorder. In Notes it is for speaking. Closed, it switches the back
 * screen on and off, as ever; with music: once = wait or go on, twice = the next song. */
#define PHONE_LIGHT ((int (*)(const struct key_event *))0x1031D0DD)
static uint8_t side;                    /* 1 = pressed */
static uint32_t side_since;

static void side_long(void)
{
	if (!side || ms_now() - side_since < 550)
		return;
	side = 0;
	((void (*)(void))phone_apps[11 - 1])();
}

static void side_short(void)
{
	if (in_front && !in_app) {
		push(K_SIDE);
	} else if (in_front) {
		home_state[H_RECENT] = 2;
		push(K_END);
	} else {
		home_state[H_RECENT] = 1;
		packed = 0;
		open_menu();
	}
}

static uint8_t taps;

static void side_taps(void)
{
	uint32_t n = taps, state = PLAYER_STATE;

	taps = 0;
	if (!PLAYER_VOLUME && (n > 1 || state != 1))
		PLAYER_VOLUME = 4;
	if (n > 1) {
		player_next();
		if (state == 2)
			timer_start(5, player_starts);
	} else if (state == 1) {
		player_waits();
	} else {
		player_goes();
	}
	hushed = 0;
	waits_since = n < 2 && state == 1 ? ms_now() | 1 : 0;
	note(n > 1 ? NOTE_NEXT : state == 1 ? NOTE_WAITS : NOTE_GOES);
}

/* The cover closes. The phone goes to its start screen, so the welcome is there already
 * when it is opened again. Ours is the first in the list: others may end it. */
static int shut_hook(const struct key_event *e)
{
	if (!locked())
		holds = WELCOME;
	side = not_closed = 0;
	long_ago();
	used_at = minute_now();         /* closing it was the last use */
	was_shut = 1;
	timer_start(5, home_draw);
	return FIRST_SHUT(e);
}

static int side_hook(const struct key_event *e)
{
	uint32_t k = e->code < 32 ? key_map[e->code] : 255;

	if (COVER_OPEN)
		not_closed = 0;
	else if (e->id == KEY_EVENT && k != K_SIDE && k != K_VOLUP && k != K_VOLDOWN && k != 255)
		not_closed = 1;                 /* nobody can press that on a closed phone */
	if (e->id == KEY_EVENT && (COVER_OPEN || not_closed)) {
		long_ago();
		used_at = minute_now();
		was_shut = 0;
	}
	if (e->id == KEY_EVENT && !COVER_OPEN && !not_closed && !starts() && !goes_off()) {
		if (calls_now(15, 0x7FFF, 0) > 0 || !(music() || (radio_plays() && k != K_SIDE)) ||
		    (k != K_SIDE && k != K_VOLUP && k != K_VOLDOWN))
			return PHONE_LIGHT(e);
		if (k != K_SIDE) {
			if (e->type != KEY_UP)
				volume_step(k == K_VOLUP);
		} else if (e->type == KEY_DOWN) {
			light_on(1);
			taps++;
			timer_start(400, side_taps);
		}
		return 2;
	}
	if (e->code == 31 && (locked() || (holds && at_home())))
		return key_hook(e);
	if (e->code != 31 || !((uint8_t *)R32(0xF008D50C))[3] || *(uint8_t *)0xF010EE48 ||
	    starts() || goes_off())
		return PHONE_LIGHT(e);
	if (in_front && in_app && same(running, "NOTES", 5))
		return key_hook(e);
	if (e->type == KEY_DOWN) {
		side = 1;
		side_since = ms_now();
		timer_start(600, side_long);
	} else if (e->type == KEY_UP && side) {
		side = 0;
		timer_start(5, side_short);
	}
	return 2;
}

/* ---- Start ------------------------------------------------------------------------ */

extern void catch_menu(void), catch_show(void);
static void *hooks[8];
static uint32_t colours[10];

static void take_place(uint32_t at, void (*ours)(void))
{
	uint32_t *p = (uint32_t *)at;

	p[0] = 0x46C04778;                      /* bx pc; nop; ldr pc, [pc, #-4] */
	p[1] = 0xE51FF004;
	p[2] = (uint32_t)ours;
	*(volatile uint32_t *)0xA0530004 = 0x13;        /* bring it from the cache to memory */
}

/* The brightness. The phone tells the level (1 to 5) to its power chip and to a
 * pulse output, but this screen's light hangs on the chip alone, which always got
 * the full current, 48. So the level chooses the current of the three big lights,
 * in thousandths of an ampere, just before the chip reads it. The byte before
 * them belongs to the white camera light and stays as it is. */
#define POWER (*(int (*volatile *)(uint32_t, uint32_t, const uint32_t *))0xF00BBDD8)
#define PHONE_POWER ((int (*)(uint32_t, uint32_t, const uint32_t *))0x10009641)

static int power(uint32_t who, uint32_t what, const uint32_t *value)
{
	volatile uint8_t *current = (volatile uint8_t *)0xF00D5AA0;

	if (what == 0x138A && *value - 1 < 5)
		current[1] = current[2] = current[3] = "\010\014\024\040\050"[*value - 1];
	return PHONE_POWER(who, what, value);
}

/* The phone unpacks some of its code and fills its list of key functions only
 * after install(). So this is looked at each time the back screen changes. */
static void take_places(void)
{
	void **from = KEY_LIST;
	int i;

	if (POWER == PHONE_POWER)
		POWER = power;
	if (R32(0xF0261694) == 0x1006080C) {    /* the phone's list of colour functions */
		for (i = 0; i < 10; i++)
			colours[i] = R32(0x1006080C + 4 * i) == 0x1004721D ? (uint32_t)tint : R32(0x1006080C + 4 * i);
		R32(0xF0261694) = (uint32_t)colours;
		R32(0xA0530004) = 0x13;
	}
	if (*(uint32_t *)0xF02A0514 == 0x0006B5FF)
		take_place(0xF02A0514, catch_menu);
	if (!screen_now && R32(0xF010A5CC) == HOME_SCREEN)
		screen_comes(HOME_SCREEN);      /* the card was slow, and the phone's first screen is there already */
	if (from == hooks || !from || !from[0])
		return;
	for (i = 0; i < 6 && from[i]; i++)
		hooks[i] = from[i] == PHONE_LIGHT ? (void *)side_hook : from[i];
	hooks[i] = (void *)key_hook;
	KEY_LIST = hooks;
	if (SHUT_LIST[0] == (void *)FIRST_SHUT)
		SHUT_LIST[0] = (void *)shut_hook;
}

/* Called once, before the phone's software starts its tasks */
__attribute__((section(".text.install"))) void install(void)
{
	folder_count = 2;
	folders[0].up = 1;
	copy(folders[0].name, "APPS       ", 11);
	if (*(uint32_t *)0xF0261BBC == 0xB089B5FF)
		take_place(0xF0261BBC, catch_show);
}
