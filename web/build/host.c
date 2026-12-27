/* The phone, as our apps see it, for a web page.
 *
 * The apps are the same C files that run on the Nokia. On the phone, system.c gives
 * them struct nk (nk.h); here this file does. Everything that draws is taken out of
 * system.c by build.py (the lines with "from system.c" below), so letters, looks,
 * start screen and back screen are made by the code of the phone. Only the ground
 * under it is new: the card, the keys, the clock and the saves come from phone.js. */
#include "nk.h"

typedef uint16_t wchar;
#define JS(name) __attribute__((import_module("env"), import_name(#name)))
JS(pause) void js_pause(uint32_t ms);           /* 0xFFFFFFFF = until a key comes */
JS(ms) uint32_t js_ms(void);
JS(clock) void js_clock(uint32_t *out);         /* minutes, year - 2000, month, day */
JS(key) int js_key(void);
JS(held) uint32_t js_held(void);
JS(list) int js_list(struct nk_file *f, uint32_t folder, uint32_t ext, uint32_t index);
JS(folder) int js_folder(uint32_t up, const char *name);
JS(block) int js_block(uint32_t cluster, const char *name, uint32_t n, void *to);       /* -1 = still loading */
JS(load) int js_load(const char *running, uint32_t slot, void *to, uint32_t n);
JS(save) int js_save(const char *running, uint32_t slot, const void *from, uint32_t n);

#define R8(a)  (*(volatile uint8_t *)(a))
#define R16(a) (*(volatile uint16_t *)(a))
#define R32(a) (*(volatile uint32_t *)(a))
enum { FONTS = 0x7CC0, FILE_MARK = 0x80000000u, OWN_RECORD = 0xFFFFFFFFu };

void *memset(void *d, int c, __SIZE_TYPE__ n) { uint8_t *p = d; while (n--) *p++ = c; return d; }
void *memcpy(void *d, const void *s, __SIZE_TYPE__ n) { uint8_t *p = d; const uint8_t *q = s; while (n--) *p++ = *q++; return d; }

static uint8_t fonts[FONTS] __attribute__((aligned(4)));
uint16_t home_state[H_COUNT];
static uint16_t main_picture[240 * 320] __attribute__((aligned(4)));
static uint16_t back_picture[128 * 128] __attribute__((aligned(4)));
static uint32_t left = 1000, top = 1000, right, bottom, outer;
static uint32_t wx, wy, ww, wh, px, py;
static uint16_t *at;

/*@ from system.c: length same copy select_screen line_start changed window pixel row scroll fits */
#include "draw_part.h"

/* ---- Time and keys ---- */

static uint8_t date[4];

static int minutes(void)
{
	uint32_t t[4];

	js_clock(t);
	date[0] = t[1];
	date[1] = t[2];
	date[2] = t[3];
	return t[0];
}

static void wait_ms(uint32_t ms) { js_pause(ms); }
static uint32_t ms_now(void) { return js_ms(); }
static int key(void) { return js_key(); }
static uint32_t held_keys(void) { return js_held(); }
static void forget_keys(void) { while (js_key() >= 0) ; }
static void show_clock(void) { }

static int wait_key(void)
{
	int k;

	while ((k = js_key()) < 0)
		js_pause(0xFFFFFFFFu);
	return k;
}

static int key_or_second(void)
{
	int k = js_key();

	if (k < 0) {
		js_pause(0xFFFFFFFEu);          /* until a key comes, but at most a second */
		k = js_key();
	}
	return k;
}

static uint32_t rnd = 2463534242u;
/*@ from system.c: random letters_in */

/* ---- The card ---- */

struct open_file { uint8_t *data; uint32_t cluster, n, there; char name[8]; };
static uint8_t ahead[3][512] __attribute__((aligned(16)));
static struct open_file for_apps = { ahead[0], 0, 0, 0, {0} }, for_home = { ahead[1], 0, 0, 0, {0} }, for_look = { ahead[2], 0, 0, 0, {0} };

static const uint8_t *block_of(struct open_file *o, uint32_t cluster, const char *name, uint32_t n)
{
	int r;

	if (o != &for_apps && o->there && o->cluster == cluster && o->n == n && same(o->name, name, 8))
		return o->data;
	o->there = 0;
	while ((r = js_block(cluster, name, n, o->data)) < 0)
		js_pause(40);
	if (!r)
		return 0;
	o->cluster = cluster;
	copy(o->name, name, 8);
	o->n = n;
	o->there = 1;
	return o->data;
}

static int list(struct nk_file *f, uint32_t folder, const char *ext, uint32_t index)
{
	return js_list(f, folder, ext ? letters_in(ext) : 0, index);
}

static uint32_t folder_number(uint32_t up, const char *name) { return js_folder(up, name); }

/*@ from system.c: find_file read_file skip */

/* ---- Saves ---- */

static char running[9];
static int load(void *to, uint32_t n) { return js_load(running, OWN_RECORD, to, n); }
static int save(const void *from, uint32_t n) { return n <= SAVE_MAX && js_save(running, OWN_RECORD, from, n); }
static int load_at(uint32_t slot, void *to, uint32_t n) { return js_load(running, slot, to, n); }
static int save_at(uint32_t slot, const void *from, uint32_t n) { return n <= SAVE_MAX && js_save(running, slot, from, n); }
static int mic(int what) { (void)what; return 0; }     /* the page doesn't ask for your microphone */

/* ---- Looks ---- */

static void recolour(void) { }                  /* on the phone: the colours of its own screens */
/*@ from system.c: LOOKS */

/* ---- What the phone knows ---- */

static int new_messages(void) { return 0; }
static int missed_calls(void) { return 0; }
uint32_t battery = 4, signal_bars = 4;

static int phone(uint32_t what)
{
	return what == S_MODE ? (int)now_mode() : what == S_BACK ? home_state[H_BACK] : what == S_WAIT ? key_or_second() :
	       what == S_BATTERY ? (int)battery : what == S_SIGNAL ? (int)signal_bars : what == S_MESSAGES ? 0 : -1;
}

/*@ from system.c: set app_text */

/* ---- The start screen and the back screen ---- */

static uint32_t sound = 4;
enum { NOTE_VOLUME = 1, NOTE_WAITS, NOTE_GOES, NOTE_NEXT };
static uint8_t back_note;
/*@ from system.c: BACK LEFT left_choice volume_places home_part home_tile paint_home picture */

/* ---- For phone.js ---- */

static uint16_t best[16];
static char clip[CLIP_MAX];
static uint8_t spare_room[ROOM] __attribute__((aligned(4)));

/*@ from system.c: functions */

#define EXPORT(name) __attribute__((export_name(#name)))
EXPORT(main_picture) void *main_at(void) { return main_picture; }
EXPORT(back_picture) void *back_at(void) { return back_picture; }
EXPORT(home_state) void *home_at(void) { return home_state; }
EXPORT(best) void *best_at(void) { return best; }
EXPORT(clip) void *clip_at(void) { return clip; }
EXPORT(running) void *running_at(void) { return running; }
EXPORT(set_battery) void set_battery(uint32_t bars, uint32_t net) { battery = bars; signal_bars = net; }

static int ready(void)
{
	return look_file.cluster || set_look(home_state[H_LOOK]) || set_look(0);
}

/* 0 = start screen, 1 = welcome, 2 = lock */
EXPORT(home) int home(uint32_t what)
{
	if (look_shown != home_state[H_LOOK] || mode_shown != now_mode())
		look_file.cluster = 0;
	if (!ready())
		return 0;
	if (!what)
		return paint_home(main_picture);
	return picture(main_picture, what == 2 && lock_block ? lock_block : look_parts[3]);
}

EXPORT(volume) int volume(uint32_t level)
{
	uint16_t places[24];

	return ready() && volume_places(places, home_part) && home_tile(main_picture, 240, places + 16, level);
}

EXPORT(back) int back(void)
{
	if (look_shown != home_state[H_LOOK] || mode_shown != now_mode())
		look_file.cluster = 0;
	return ready() && draw_back(back_picture);
}

EXPORT(left) const char *left_name(void) { return left_apps[left_choice()].name; }
EXPORT(left_phone) int left_phone(void) { return left_apps[left_choice()].phone; }

/* The number + 1 of the file of an app, as HOME keeps it, or 0 */
EXPORT(file_of) int file_of(uint32_t n)
{
	static struct nk_file f;
	uint32_t i;

	if (!n || !find_file(&f, 0, "APP", n - 1))
		return 0;
	for (i = 0; i < 9; i++)
		running[i] = f.name[i];
	return 1;
}

/* The name of one of the phone's own apps, from the look, 16 bytes */
EXPORT(phone_app) const char *phone_app(uint32_t n)
{
	static uint8_t names[512] __attribute__((aligned(4)));

	return ready() && look_parts[4] && look_read(look_parts[4], names) ? (char *)names + 16 * (n - 1) : 0;
}

void app_home(const struct nk *), app_none(const struct nk *);
/*@ declarations */

EXPORT(run) int run(int n)
{
	void (*f)(const struct nk *) = 0;

	switch (n) {
/*@ cases */
	}
	if (!f)
		return 0;
	if (!ready())
		return 0;
	R32(spare_room) = ROOM_MARK;            /* the helper of the phone's music player isn't needed */
	select_screen(0);
	f(&functions);
	return 1;
}
