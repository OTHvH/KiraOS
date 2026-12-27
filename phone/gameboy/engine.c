/*
 * Game Boy player for the phone's menu (nk.h). GAMEBOY.APP loads it into memory
 * borrowed from the phone. The Game Boy itself is Peanut-GB (MIT, peanut_gb.h).
 *
 * Games are .GB files in APPS\GAMEBOY. They are read in pieces of 16 KB when the
 * game asks for them, so a game may be bigger than the memory.
 *
 * What is written: only APPS\GAMEBOY\SAVES.GBS, which comes from the PC, and in it
 * only places that already have their own mark and number. Two copies for each
 * game, written in turn: if the battery goes in the middle, the older one is good.
 */
#include <stdint.h>
#include <stddef.h>
#include "nk.h"
#include "phone_memory.h"

#define ENABLE_SOUND 0
#define PEANUT_GB_HIGH_LCD_ACCURACY 1
#include "peanut_gb.h"

typedef uint16_t wide;
#define fs_open   ((int (*)(const wide *, uint32_t))0x10036035)
#define fs_close  ((int (*)(int))0x1003603F)
#define fs_read   ((int (*)(int, void *, uint32_t, uint32_t *))0x100322D5)
#define fs_write  ((int (*)(int, const void *, uint32_t, uint32_t *))0x10034599)
#define fs_seek   ((int (*)(int, int, int))0x10049EFD)
#define light_on  ((void (*)(int))0x103A5C11)
#define layer_now ((void (*)(uint32_t *))0xF0261875)
enum { FS_READ_ONLY = 0x100, FS_SHARED = 0x200 };

enum { PAGE = 0x4000, MAX_PAGES = 40, MAX_BANKS = 512, NONE = 255, CART_MAX = 0x8000,
       LISTED = 60, SHOWN = 8, TOP = 36 };

static const struct nk *nk;
static struct link *app_link;
static int playing;                     /* there is a game to store */
static taken_fn taken;
static struct gb_s gb;
static uint8_t cart[CART_MAX];

/* ---- The game's file, in pieces ------------------------------------------ */

static struct nk_file game;
static uint8_t *pages[MAX_PAGES];
static uint32_t used[MAX_PAGES], clock_of_use;
static uint16_t holds[MAX_PAGES];
static uint8_t page_of[MAX_BANKS];
static uint32_t page_count, reads, read_time;
static int failed;                      /* 1 = card, 2 = the game itself */

static int read_bank(uint32_t bank, uint8_t *to)
{
	struct nk_file f = game;
	uint32_t i, j, t = nk->ms();

	nk->skip(&f, bank * (PAGE / 512));
	for (i = 0; i < PAGE; i += 512)
		if (!nk->read(&f, to + i)) {
			if (!i)
				return 0;
			for (j = i; j < PAGE; j++)      /* a file that ends early */
				to[j] = 0xFF;
			break;
		}
	reads++;
	read_time += nk->ms() - t;
	return 1;
}

static const uint8_t *bank_at(uint32_t bank)
{
	uint32_t p = page_of[bank], i;

	if (p == NONE) {
		for (p = 1, i = 1; i < page_count; i++)         /* page 0 keeps bank 0 */
			if (used[i] < used[p])
				p = i;
		if (used[p])
			page_of[holds[p]] = NONE;
		if (!read_bank(bank, pages[p]))
			failed = 1;
		page_of[bank] = p;
		holds[p] = bank;
	}
	used[p] = ++clock_of_use;
	return pages[p];
}

void pgb_bank_changed(struct gb_s *g)
{
	uint32_t bank = g->selected_rom_bank;

	if (g->mbc == 1 && g->cart_mode_select)
		bank &= 0x1F;
	g->direct.romx = bank_at(bank) - PAGE;
}

static uint8_t rom_read(struct gb_s *g, const uint_fast32_t a) { return a < PAGE ? g->direct.rom0[a] : 0xFF; }

/* ---- Memory in the cartridge ---------------------------------------------- */

static uint32_t cart_changes;
static uint8_t cart_read(struct gb_s *g, const uint_fast32_t a) { (void)g; return cart[a & (CART_MAX - 1)]; }
static void cart_write(struct gb_s *g, const uint_fast32_t a, const uint8_t v)
{
	(void)g;
	cart[a & (CART_MAX - 1)] = v;
	cart_changes++;
}

static void on_error(struct gb_s *g, const enum gb_error_e e, const uint16_t a)
{
	(void)g; (void)e; (void)a;
	failed = 2;
	g->gb_frame = 1;
}

/* ---- Saves ------------------------------------------------------------------ */

enum { GAMES = 32, SECTORS = 104, PIECE = 4096, STATE = 1 };
struct save_head {
	char magic[4];                  /* NKGB */
	uint32_t number, turn, id[5], cart_size, state_kind, state_size, sum;
	uint8_t rest[512 - 48];
};
static union { struct save_head head; uint8_t bytes[PIECE]; uint32_t words[PIECE / 4]; }
	buf __attribute__((aligned(32)));
static uint32_t id[5], cart_size;
static int slot, can_save;
static uint32_t turn;                   /* of the newest copy, copy = turn & 1 */

static int open_saves(uint32_t how)
{
	static const char name[] = "E:\\APPS\\GAMEBOY\\SAVES.GBS";
	wide path[sizeof(name)];
	uint32_t i;

	for (i = 0; i < sizeof(name); i++)
		path[i] = name[i];
	return fs_open(path, how);
}

static uint32_t place_of(int s, uint32_t t) { return (s * 2 + (t & 1)) * SECTORS * 512; }

static int read_head(int h, int s, uint32_t t)
{
	uint32_t got = 0;

	return fs_seek(h, place_of(s, t), 0) >= 0 && fs_read(h, &buf, 512, &got) >= 0 && got == 512 &&
	       buf.head.magic[0] == 'N' && buf.head.magic[1] == 'K' && buf.head.magic[2] == 'G' &&
	       buf.head.magic[3] == 'B' && buf.head.number == s * 2 + (t & 1);
}

static int same_id(const uint32_t *a)
{
	int i;

	for (i = 0; i < 5; i++)
		if (a[i] != id[i])
			return 0;
	return 1;
}

static uint32_t add_up(uint32_t s, const uint32_t *p, uint32_t n)
{
	while (n--)
		s = (s << 5) - s + *p++;
	return s;
}

/* Is the copy that buf.head describes whole? The data itself is not kept. */
static int read_data(int h, int s, uint32_t t, int keep)
{
	static struct save_head head;
	uint8_t *parts[2] = { cart, (uint8_t *)&gb };
	uint32_t sizes[2], sum = 0, at = place_of(s, t) + 512, i, n, got, k, j;
	int exact;      /* else another version of the player wrote it: only the game's own save counts */

	head = buf.head;
	sizes[0] = head.cart_size;
	sizes[1] = head.state_size;
	if (sizes[0] > CART_MAX || (sizes[0] & 3) || (sizes[1] & 3) || sizes[1] > (SECTORS - 1) * 512 - CART_MAX)
		return 0;
	exact = sizes[1] == sizeof(gb) && head.state_kind == STATE;
	for (k = 0; k < 2; k++)
		for (i = 0; i < sizes[k]; i += n, at += PIECE) {
			n = sizes[k] - i < PIECE ? sizes[k] - i : PIECE;
			if (fs_seek(h, at, 0) < 0 || fs_read(h, &buf, (n + 511) & ~511u, &got) < 0 || got < n)
				return 0;
			sum = add_up(sum, buf.words, n / 4);
			if (keep && (!k || exact))
				for (j = 0; j < n; j++)
					parts[k][i + j] = buf.bytes[j];
		}
	return sum == head.sum;
}

/* Finds this game's place, or a free one. 1 = the save was read, 2 = with the
 * exact moment. The oldest game gives its place when all are taken. */
static int load_save(void)
{
	int h = open_saves(FS_READ_ONLY | FS_SHARED), s, free = -1, result = 0;
	uint32_t t, turns[2], kind, low = ~0u, oldest = 0, k;

	slot = can_save = 0;
	turn = 0;
	if (h <= 0)
		return 0;
	for (s = 0; s < GAMES; s++) {
		int mine = 0, marks = 0;
		uint32_t newest = 0;

		for (k = 0; k < 2; k++) {
			turns[k] = 0;
			if (!read_head(h, s, k))
				continue;
			marks++;
			if (!buf.head.turn)
				continue;
			if (buf.head.turn > newest)
				newest = buf.head.turn;
			if (same_id(buf.head.id)) {
				mine = 1;
				turns[k] = buf.head.turn;
			}
		}
		if (marks < 2)
			continue;
		if (mine) {
			for (k = 0; k < 2 && !result; k++) {
				t = turns[0] > turns[1] ? 0 : 1;
				if (!turns[t])
					break;
				if (read_head(h, s, t) && read_data(h, s, t, 0) && read_head(h, s, t)) {
					kind = buf.head.state_size == sizeof(gb) && buf.head.state_kind == STATE;
					turn = turns[t];
					result = read_data(h, s, t, 1) ? 1 + kind : 0;
				}
				turns[t] = 0;
			}
			slot = s;
			can_save = 1;
			break;
		}
		if (!newest && free < 0)
			free = s;
		if (newest && newest < low) {
			low = newest;
			oldest = s;
		}
	}
	fs_close(h);
	if (!can_save && (free >= 0 || low != ~0u)) {
		slot = free >= 0 ? free : (int)oldest;
		can_save = 1;
	}
	return result;
}

/* One sector at a time, as the menu writes its own records: known to work on the
 * phone, and in the simulated phone faster than several at once. */
static int put(int h, uint32_t at, uint32_t n)
{
	uint32_t done, i;

	if (fs_seek(h, at, 0) < 0)
		return 0;
	for (i = 0; i < n; i += 512)
		if (fs_write(h, buf.bytes + i, 512, &done) < 0 || done != 512)
			return 0;
	return 1;
}

static int write_save(void)
{
	const uint8_t *parts[2] = { cart, (const uint8_t *)&gb };
	uint32_t sizes[2] = { cart_size, sizeof(gb) }, sum = 0, at, i, j, k, n, t = turn + 1;
	int h, ok = 0;

	if (!can_save || (h = open_saves(0)) <= 0)
		return 0;
	/* first the head without a turn: a half-written copy must not count */
	if (!read_head(h, slot, t))
		goto end;
	buf.head.turn = 0;
	if (!put(h, place_of(slot, t), 512))
		goto end;
	at = place_of(slot, t) + 512;
	for (k = 0; k < 2; k++)
		for (i = 0; i < sizes[k]; i += n, at += PIECE) {
			n = sizes[k] - i < PIECE ? sizes[k] - i : PIECE;
			for (j = 0; j < n; j++)
				buf.bytes[j] = parts[k][i + j];
			for (; j & 511; j++)
				buf.bytes[j] = 0;
			sum = add_up(sum, buf.words, n / 4);
			if (!put(h, at, j))
				goto end;
		}
	if (!read_head(h, slot, t) || buf.head.turn)
		goto end;
	buf.head.turn = t;
	for (i = 0; i < 5; i++)
		buf.head.id[i] = id[i];
	buf.head.cart_size = cart_size;
	buf.head.state_kind = STATE;
	buf.head.state_size = sizeof(gb);
	buf.head.sum = sum;
	if (!put(h, place_of(slot, t), 512))
		goto end;
	ok = read_head(h, slot, t) && buf.head.turn == t && read_data(h, slot, t, 0);
	if (ok)
		turn = t;
end:
	fs_close(h);
	return ok;
}

/* The phone takes our memory back, see phone_memory.h. It calls this for each block;
 * the player's own block is the last one, so the first call still finds everything. */
static void taken(void *block)
{
	(void)block;
	if (app_link->mark == LINKED && !app_link->taken)
		app_link->taken = playing ? 2 : 1;
	if (playing) {
		playing = 0;
		write_save();
	}
}

/* ---- Picture ---------------------------------------------------------------- */

static uint16_t *screen;
static uint16_t shade[4];
static uint8_t palette;

static uint32_t mix(uint32_t a, uint32_t b) { return ((a & 0xF7DE) >> 1) + ((b & 0xF7DE) >> 1); }

static uint16_t two[16][3];             /* two dots become three */

static void set_palette(void)
{
	static const uint16_t sets[3][4] = {
		{ 0xE7DA, 0x8E0E, 0x334A, 0x08C4 },     /* green */
		{ 0xFFFF, 0xAD55, 0x52AA, 0x0000 },     /* grey */
		{ 0xFFDB, 0xF5EE, 0xA2E9, 0x3126 },     /* warm */
	};
	uint32_t i;

	for (i = 0; i < 4; i++) {
		uint32_t c = palette < 3 ? sets[palette][i] : 0;

		if (palette == 3)                       /* the colours of the look */
			c = nk->mix(nk->look[L_TEXT], nk->look[L_BACK], i * 32 / 3);
		shade[i] = c == 0x001F ? 0x003F : c;    /* the phone sees through 0x001F */
	}
	for (i = 0; i < 16; i++) {
		two[i][0] = shade[i >> 2];
		two[i][1] = mix(shade[i >> 2], shade[i & 3]);
		two[i][2] = shade[i & 3];
	}
}

/* 160 x 144 becomes 240 x 216: every second line is there twice. */
static void line(struct gb_s *g, const uint8_t *p, const uint_fast8_t y)
{
	uint32_t *d = (uint32_t *)(screen + 240 * (TOP + y * 3 / 2)), x;

	(void)g;
	for (x = 0; x < 40; x++, p += 4) {
		const uint16_t *a = two[(p[0] & 3) << 2 | (p[1] & 3)], *b = two[(p[2] & 3) << 2 | (p[3] & 3)];
		uint32_t u = a[0] | a[1] << 16, v = a[2] | b[0] << 16, w = b[1] | b[2] << 16;

		d[0] = u;
		d[1] = v;
		d[2] = w;
		if (y & 1) {
			d[120] = u;
			d[121] = v;
			d[122] = w;
		}
		d += 3;
	}
}

/* ---- Words on the screen ------------------------------------------------------ */

static uint32_t C(int c) { return nk->look[c]; }

static void middle(uint32_t font, uint32_t y, const char *t, uint32_t colour, uint32_t back)
{
	uint32_t w = nk->width(font, t);

	nk->put(font, w < 240 ? (240 - w) / 2 : 0, y, t, colour, back);
}

static void clear(void) { nk->box(0, 0, 240, 320, 0, C(L_BACK), 0); }

static void two_ends(const char *left, const char *right)
{
	nk->box(0, 292, 240, 28, 0, C(L_PANEL), 0);
	nk->put(1, 8, 297, left, C(L_TEXT), C(L_PANEL));
	nk->put(1, 232 - nk->width(1, right), 297, right, C(L_TEXT), C(L_PANEL));
}

static int message(const char *a, const char *b, const char *c)
{
	clear();
	middle(1, 120, a, C(L_TEXT), C(L_BACK));
	middle(1, 150, b, C(L_QUIET), C(L_BACK));
	middle(1, 180, c, C(L_QUIET), C(L_BACK));
	two_ends("", "Back");
	return nk->wait_key();
}

/* ---- List of games -------------------------------------------------------------- */

static struct { uint8_t index, kind; char title[17]; } games[LISTED];
static int game_count;

static void name_of(char *to, const struct nk_file *f, const uint8_t *head)
{
	int i, n = 0, short_name = 0;

	for (i = 0; i < 8; i++)
		short_name |= f->name[i] == '~';
	if (short_name && head[0x134] > ' ' && head[0x134] < 127) {
		/* a long file name: the name in the game itself says more */
		for (i = 0; i < 16 && head[0x134 + i] >= ' ' && head[0x134 + i] < 127; i++)
			to[n++] = head[0x134 + i];
	} else {
		for (i = 0; i < 8 && f->name[i] > ' '; i++)
			to[n++] = f->name[i];
	}
	while (n && to[n - 1] == ' ')
		n--;
	for (i = 1; i < n; i++)
		if (to[i] >= 'A' && to[i] <= 'Z' && to[i - 1] != ' ' && to[i - 1] != '-')
			to[i] += 32;
	to[n] = 0;
}

static void find_games(void)
{
	static const char kinds[2][4] = { "GB ", "GBC" };
	struct nk_file f, g;
	int k, i;

	game_count = 0;
	for (k = 0; k < 2; k++)
		for (i = 0; game_count < LISTED && nk->find(&f, "GAMEBOY", kinds[k], i); i++) {
			g = f;
			if (nk->read(&g, &buf) != 512)
				continue;
			games[game_count].index = i;
			games[game_count].kind = k;
			name_of(games[game_count].title, &f, buf.bytes);
			game_count++;
		}
}

static void show_list(int chosen, int first)
{
	int i;

	for (i = 0; i < SHOWN; i++) {
		int n = first + i, on = n == chosen;

		nk->box(0, 44 + i * 30, 240, 30, 0, C(L_BACK), 0);
		if (n >= game_count)
			continue;
		if (on)
			nk->box(6, 45 + i * 30, 228, 28, 6, C(L_ACCENT), C(L_BACK));
		nk->put(1, 16, 50 + i * 30, games[n].title, C(on ? L_ON_ACCENT : L_TEXT), C(on ? L_ACCENT : L_BACK));
	}
}

/* Gives the game that was chosen, or -1 */
static int choose(int chosen)
{
	int first = 0, k;

	clear();
	nk->put(0, 10, 8, "Game Boy", C(L_TEXT), C(L_BACK));
	two_ends("Keys", "Back");
	if (!game_count) {
		middle(1, 120, "No games yet.", C(L_TEXT), C(L_BACK));
		middle(1, 150, "Put .gb files in the", C(L_QUIET), C(L_BACK));
		middle(1, 174, "folder APPS/GAMEBOY.", C(L_QUIET), C(L_BACK));
	}
	for (;;) {
		if (chosen < first)
			first = chosen;
		if (chosen >= first + SHOWN)
			first = chosen - SHOWN + 1;
		if (game_count)
			show_list(chosen, first);
		k = nk->wait_key();
		if (k == K_BACK || k == K_END || k == K_RSOFT)
			return -1;
		if (k == K_LSOFT || k == K_MENU)
			return -2 - chosen;
		if (!game_count)
			continue;
		if (k == K_UP || k == K_0 + 2)
			chosen = chosen ? chosen - 1 : game_count - 1;
		if (k == K_DOWN || k == K_0 + 8)
			chosen = chosen + 1 < game_count ? chosen + 1 : 0;
		if (k == K_OK || k == K_0 + 5)
			return chosen;
	}
}

static int show_keys(void)
{
	static const char lines[8][26] = {
		"Arrows: move", "OK, 3, 6, 9: A", "1, 4, 7: B", "Right key: START", "Left key: SELECT",
		"Back: pause", "Red key: save and leave", "Your place is kept.",
	};
	int i;

	clear();
	nk->put(0, 10, 8, "Keys", C(L_TEXT), C(L_BACK));
	for (i = 0; i < 8; i++)
		nk->put(1, 16, 52 + i * 28, lines[i], C(i == 7 ? L_QUIET : L_TEXT), C(L_BACK));
	two_ends("", "Back");
	return nk->wait_key();
}

/* ---- Playing ----------------------------------------------------------------------- */

static struct { uint8_t kind, last, palette, numbers; } settings = { 1, 0, 0, 0 };

static uint32_t shown_frames, run_frames, play_ms;

static void link_state(void)            /* pointers are new after each start */
{
	gb.gb_rom_read = rom_read;
	gb.gb_cart_ram_read = cart_read;
	gb.gb_cart_ram_write = cart_write;
	gb.gb_error = on_error;
	gb.gb_serial_tx = 0;
	gb.gb_serial_rx = 0;
	gb.gb_bootrom_read = 0;
	gb.direct.rom0 = pages[0];
	gb.direct.priv = 0;
	gb.direct.joypad = 0xFF;
	gb.display.lcd_draw_line = line;
	pgb_bank_changed(&gb);
}

static const char *open_game(int n)
{
	static const uint16_t kb[6] = { 0, 2, 8, 32, 128, 64 };
	static const char kinds[2][4] = { "GB ", "GBC" };
	uint32_t banks, i;
	const uint8_t *head;
	int r;

	failed = 0;
	reads = read_time = clock_of_use = 0;
	for (i = 0; i < MAX_BANKS; i++)
		page_of[i] = NONE;
	for (i = 0; i < MAX_PAGES; i++)
		used[i] = 0;
	if (!nk->find(&game, "GAMEBOY", kinds[games[n].kind], games[n].index))
		return "The game is not there.";
	if (game.size < 2 * PAGE)
		return "This file is not whole.";
	/* pages: as many as the game has, while the phone keeps enough for itself */
	banks = (game.size + PAGE - 1) / PAGE;
	while (page_count < MAX_PAGES && page_count < banks && memory_largest() >= KEEP_FREE + PAGE + 128) {
		uint8_t *p = memory_get(PAGE, taken);

		if (!p)
			break;
		pages[page_count++] = p;
	}
	if (page_count < 2)
		return "Not enough memory.";
	page_of[0] = 0;
	used[0] = 1;
	if (!read_bank(0, pages[0]))
		return "The card can't be read.";
	head = pages[0];
	if (head[0x143] == 0xC0)
		return "Game Boy Color only.";
	if (head[0x148] > 8 || (32u << head[0x148]) * 1024 > game.size + PAGE)
		return "This file is not whole.";
	if (head[0x149] > 5 || kb[head[0x149]] > 32)
		return "Its save is too big.";
	cart_size = kb[head[0x149]] * 1024;
	if (head[0x147] == 5 || head[0x147] == 6)
		cart_size = 512;
	for (i = 0; i < 4; i++)
		id[i] = head[0x134 + i * 4] | head[0x135 + i * 4] << 8 | head[0x136 + i * 4] << 16 |
		        (uint32_t)head[0x137 + i * 4] << 24;
	id[4] = head[0x14D] | head[0x14E] << 8 | head[0x14F] << 16 | (uint32_t)head[0x148] << 24;
	for (i = 0; i < CART_MAX; i++)
		cart[i] = 0xFF;
	gb.direct.rom0 = pages[0];
	r = load_save();
	if (r != 2) {
		/* pgb_bank_changed() is not needed before link_state() */
		if (gb_init(&gb, rom_read, cart_read, cart_write, on_error, 0) != GB_INIT_NO_ERROR)
			return "Not a Game Boy game.";
	}
	link_state();
	cart_changes = 0;
	return failed ? "The card can't be read." : 0;
}

static uint32_t text_number(char *t, uint32_t v)
{
	char d[10];
	uint32_t n = 0, i = 0;

	do
		d[n++] = '0' + v % 10;
	while (v /= 10);
	while (n)
		t[i++] = d[--n];
	t[i] = 0;
	return i;
}

static void bars(int n)
{
	nk->box(0, 0, 240, TOP, 0, C(L_BACK), 0);
	nk->put(1, 8, 8, games[n].title, C(L_QUIET), C(L_BACK));
	nk->box(0, TOP + 216, 240, 320 - TOP - 216, 0, C(L_BACK), 0);
	two_ends("Select", "Start");
	middle(1, 262, "OK = A     1 4 7 = B", C(L_QUIET), C(L_BACK));
}

static void show_speed(void)
{
	char t[48];
	uint32_t n = 0, ms = play_ms ? play_ms : 1;
	const char *p;

	n += text_number(t + n, run_frames * 1674 / ms);
	for (p = "% speed, "; *p; p++)
		t[n++] = *p;
	n += text_number(t + n, shown_frames * 1000 / ms);
	for (p = " pictures/s"; *p; p++)
		t[n++] = *p;
	t[n] = 0;
	nk->box(0, TOP + 216, 240, 36, 0, C(L_BACK), 0);
	middle(1, 262, t, C(L_QUIET), C(L_BACK));
}

enum { GO_ON, LEAVE, RED_KEY };

/* 0 = go on, 1 = to the list, 2 = the red key */
static int pause_menu(int n)
{
	static const char lines[5][20] = { "Go on", "Colours", "Start again", "Save and leave", "Speed test" };
	int chosen = 0, i, k, saved, sure = 0;

	saved = write_save();
	cart_changes = 0;
	for (;;) {
		nk->box(30, 70, 180, 184, 10, C(L_PANEL), C(L_BACK));
		for (i = 0; i < 5; i++) {
			int on = i == chosen;

			if (on)
				nk->box(36, 78 + i * 28, 168, 26, 6, C(L_ACCENT), C(L_PANEL));
			nk->put(1, 46, 82 + i * 28, i == 2 && sure ? "Sure? OK" : i == 4 && settings.numbers ? "Hide speed" : lines[i],
			        C(on ? L_ON_ACCENT : L_TEXT), C(on ? L_ACCENT : L_PANEL));
		}
		nk->put(1, 46, 226, saved ? "Saved" : "Can't save", C(saved ? L_QUIET : L_WARNING), C(L_PANEL));
		k = nk->wait_key();
		if (k == K_END)
			return RED_KEY;
		if (k == K_BACK || k == K_RSOFT)
			break;
		if (k == K_UP || k == K_0 + 2)
			chosen = (chosen + 4) % 5;
		if (k == K_DOWN || k == K_0 + 8)
			chosen = (chosen + 1) % 5;
		if (k != K_OK && k != K_0 + 5) {
			sure = 0;
			continue;
		}
		if (chosen == 0)
			break;
		if (chosen == 1) {
			settings.palette = palette = (palette + 1) % 4;
			set_palette();
			nk->save(&settings, sizeof(settings));
			break;
		}
		if (chosen == 2 && !sure) {
			sure = 1;
			continue;
		}
		if (chosen == 2) {
			gb_reset(&gb);
			link_state();
			break;
		}
		if (chosen == 3)
			return LEAVE;
		if (chosen == 4) {
			settings.numbers = !settings.numbers;
			nk->save(&settings, sizeof(settings));
			break;
		}
	}
	bars(n);
	nk->forget_keys();
	return GO_ON;
}

static uint32_t pad_of(uint32_t held)
{
	uint32_t p = 0;

#define K(k) (1u << (k))
	if (held & (K(K_OK) | K(K_0 + 3) | K(K_0 + 6) | K(K_0 + 9)))
		p |= JOYPAD_A;
	if (held & (K(K_0 + 1) | K(K_0 + 4) | K(K_0 + 7)))
		p |= JOYPAD_B;
	if (held & K(K_RSOFT))
		p |= JOYPAD_START;
	if (held & K(K_LSOFT))
		p |= JOYPAD_SELECT;
	if (held & K(K_UP))
		p |= JOYPAD_UP;
	if (held & K(K_DOWN))
		p |= JOYPAD_DOWN;
	if (held & K(K_LEFT))
		p |= JOYPAD_LEFT;
	if (held & K(K_RIGHT))
		p |= JOYPAD_RIGHT;
#undef K
	return p;
}

/* Gives 1 when the red key was pressed */
static int play_game(int n)
{
	uint32_t layer, now, last, owed = 0, taps = 0, tap_left = 0, lit = 0, quiet = 0, seen = 0, saved_at, still;
	const char *wrong;
	int k, r;

	clear();
	middle(1, 140, games[n].title, C(L_TEXT), C(L_BACK));
	middle(1, 170, "Loading ...", C(L_QUIET), C(L_BACK));
	nk->wait(1);
	if ((wrong = open_game(n)))
		return message(games[n].title, wrong, "") == K_END;
	playing = 1;
	layer_now(&layer);
	screen = *(uint16_t **)(layer + 36);
	bars(n);
	nk->forget_keys();
	shown_frames = run_frames = play_ms = 0;
	last = saved_at = still = nk->ms();
	for (;;) {
		uint32_t frames, i, held;

		while ((k = nk->key()) >= 0) {
			still = nk->ms();
			if (k == K_END) {
				write_save();
				return 1;
			}
			if (k == K_BACK || k == K_MENU) {
				if ((r = pause_menu(n)))
					return r == RED_KEY;
				shown_frames = run_frames = play_ms = owed = 0;
				last = still = nk->ms();
				taps = 0;
			} else {
				taps |= 1u << k;        /* a tap that is already over counts for a while */
				tap_left = 4;
			}
		}
		held = nk->held();
		if (held)
			still = nk->ms();
		now = nk->ms();
		if (now - still > 180000) {             /* nobody plays: spare the battery */
			if ((r = pause_menu(n)))
				return r == RED_KEY;
			last = now = still = nk->ms();
			owed = 0;
		}
		play_ms += now - last;
		owed += (now - last) * 100;             /* one picture is 16.74 ms */
		last = now;
		frames = owed / 1674;
		if (frames > 5) {                       /* too slow: the game goes slower */
			frames = 5;
			owed = 5 * 1674;
		}
		owed -= frames * 1674;
		if (now - lit > 4000) {
			light_on(1);
			lit = now;
		}
		for (i = 0; i < frames && !failed; i++) {
			if (nk->ms() - now > 60)        /* the phone wants its turn: show this one and stop */
				frames = i + 1;
			gb.direct.joypad = ~pad_of(held | taps);
			gb.display.lcd_draw_line = i + 1 == frames ? line : 0;
			gb_run_frame(&gb);
			if (tap_left && !--tap_left)
				taps = 0;
		}
		run_frames += frames;
		if (failed)
			return message(games[n].title, failed == 1 ? "The card can't be read." : "The game stopped.",
			               "Your last save is kept.") == K_END;
		if (frames) {
			shown_frames++;
			nk->window(0, TOP, 240, 216);
			if (settings.numbers && !(shown_frames & 31))
				show_speed();
		}
		/* the game has written its own save: keep it once it is quiet again */
		if (cart_changes != seen) {
			seen = cart_changes;
			quiet = now;
		} else if (cart_changes && now - quiet > 1500 && now - saved_at > 30000) {
			write_save();
			cart_changes = seen = 0;
			last = saved_at = nk->ms();
		}
		nk->wait(1);
	}
}

static int play(int n)
{
	int r;

	app_link->game = n;
	r = play_game(n);

	playing = 0;
	return r;
}

/* block = the borrowed memory that this player is in */
__attribute__((section(".text.engine"))) void engine(const struct nk *from_menu, struct link *link, uint32_t *block)
{
	int n;

	nk = from_menu;
	app_link = link;
	block[-8] = (uint32_t)taken;            /* in the phone's own head of the block */
	nk->load(&settings, sizeof(settings));
	if (settings.kind != 1 || settings.palette > 3)
		settings.kind = 1, settings.last = settings.palette = settings.numbers = 0;
	palette = settings.palette;
	set_palette();
	clear();
	middle(1, 150, "Looking for games ...", C(L_QUIET), C(L_BACK));
	nk->wait(1);
	find_games();
	n = settings.last < game_count ? settings.last : 0;
	if (link->play && link->game < game_count) {
		n = link->game;
		if (play(n))
			return;
	}
	for (;;) {
		n = choose(n);
		if (n == -1)
			return;
		if (n <= -2) {
			n = -2 - n;
			if (show_keys() == K_END)
				return;
			continue;
		}
		if (settings.last != n) {
			settings.last = n;
			nk->save(&settings, sizeof(settings));
		}
		if (play(n))
			return;
	}
}
