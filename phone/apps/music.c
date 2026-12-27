/* Stays in memory while the phone is on (HOME.APP puts it there) and helps the phone's
 * own music player: it goes on with the song of the last time, also after a restart, and
 * songs that are opened in Files play here and not in the screen of the recorder. */
#include "../nk.h"
#include "phone_part.h"

#define R32(a) (*(volatile uint32_t *)(a))
#define timer_start   ((void (*)(uint32_t ms, void (*f)(void)))0xF02C6F59)
#define group_close   ((int (*)(int))0xF02A8B35)
#define PLAYER_GROUP  0x897B
#define open_player   ((void (*)(void))0x103B3339)
#define player_stops  ((void (*)(void))0x1038D5E1)
#define player_starts ((void (*)(void))0x1036F635)
#define player_song   ((void (*)(uint32_t))0x1038B311)  /* the next one to play */
#define player_name   ((void (*)(void))0x1038C559)      /* reads what the screen shows about it */
#define fs_read       ((int (*)(int, void *, uint32_t, uint32_t *))0x100322D5)
#define SONG          R32(0xF00F06F8)                   /* from 0 on */
#define SONGS         R32(0xF00F0700)
#define SONG_LIST     ((const wchar *)0xF00F0788)       /* the file with the player's list */
#define LIST_READY    (*(volatile uint8_t *)0xF00F1F02)
#define LOOK_AGAIN    (*(volatile uint8_t *)0xF00F02A4)
#define PLAYER_SCREEN 0x8964u
enum { ENTRY = 0x20A };                                 /* bytes for each song in that file */

/* What Files does with a sound file: the first function of its record for them.
 * f[0] is the kind of list, f + 12 the number of the file in it, f + 32 its folder.
 * name_in_files() gives the name and fills FILE_ROOM bytes. */
#define FILES_SOUND   0xF03712E8u
#define sound_before  ((int (*)(const uint8_t *, uint32_t))0x1040DC61)
#define name_in_files ((int (*)(uint32_t, int, wchar *))0x103868D5)
enum { FILES_OPEN = 0x10007, FILE_ROOM = 0x224 };

static const struct nk *nk;
static struct { uint32_t song, at; uint16_t folder[FOLDER_MAX]; } kept;
static uint32_t wanted;                 /* a song from Files */
static uint8_t began, watching, looked;
static wchar path[FILE_ROOM / 2];

enum { FIRST_SUM = 5381 };

static uint32_t sum_of(uint32_t s, const wchar *p)
{
	for (; *p; p++)
		s = s * 33 + (*p >= 'a' && *p <= 'z' ? *p - 32 : *p);
	return s;
}

/* The sum of the name of song n in the player's list, 0 = not there */
static uint32_t song_at(int h, uint32_t n)
{
	uint32_t got = 0;

	if (n >= SONGS || fs_seek(h, n * ENTRY, 0) < 0 || fs_read(h, path, ENTRY, &got) < 0 || got < 8)
		return 0;
	path[ENTRY / 2] = 0;
	return sum_of(FIRST_SUM, path + 1) | 1; /* the list has another letter for the card */
}

static int find(uint32_t song, uint32_t guess)
{
	int h = fs_open(SONG_LIST, FS_READ_ONLY | FS_SHARED), at = -1;
	uint32_t i;

	if (h <= 0)
		return -1;
	if (song_at(h, guess) == song)
		at = guess;
	for (i = 0; at < 0 && i < SONGS; i++)
		if (song_at(h, i) == song)
			at = i;
	fs_close(h);
	return at;
}

/* load() and save() with a record of our own */
static int record(int (*f)(void *, uint32_t))
{
	char was[8];
	uint32_t i;
	int r;

	for (i = 0; i < 8; i++) {
		was[i] = nk->running[i];
		nk->running[i] = "MUSIC   "[i];
	}
	r = f(&kept, sizeof(kept));
	for (i = 0; i < 8; i++)
		nk->running[i] = was[i];
	return r;
}

/* Every few seconds: is it another song now? */
static void watch(void)
{
	uint32_t song, i, new = 0;
	int h;

	if (LIST_READY && SONGS && began && SONG < SONGS && !LOOK_AGAIN) {
		for (i = 0; i < FOLDER_MAX; i++)
			new |= kept.folder[i] ^ nk->home[H_FOLDER + i];
		if (new || SONG != kept.at) {
			h = fs_open(SONG_LIST, FS_READ_ONLY | FS_SHARED);
			song = h > 0 ? song_at(h, SONG) : 0;
			if (h > 0)
				fs_close(h);
			if (song) {
				kept.song = song;
				kept.at = SONG;
				for (i = 0; i < FOLDER_MAX; i++)
					kept.folder[i] = nk->home[H_FOLDER + i];
				record((int (*)(void *, uint32_t))nk->save);
			}
		}
	}
	timer_start(3000, watch);
}

static void open_again(void) { open_player(); }

/* The player is there and has its list */
static void settle(void)
{
	int at;

	if (!LIST_READY || !SONGS || LOOK_AGAIN)
		return;
	if (wanted) {
		at = find(wanted, SONG);
		if (at < 0 && looked < 2) {     /* in another folder, or new on the card */
			looked++;
			nk->home[H_FOLDER] = 0;
			group_close(PLAYER_GROUP);
			LOOK_AGAIN = 1;
			timer_start(20, open_again);
			return;
		}
		wanted = 0;
		if (at >= 0) {
			player_stops();
			player_song(at);
			player_name();
			player_starts();
		}
	} else if (!began && kept.song && SONG != (uint32_t)(at = find(kept.song, kept.at)) && at >= 0) {
		player_song(at);
		player_name();
	}
	began = 1;
	if (!watching) {
		watching = 1;
		timer_start(3000, watch);
	}
}

static int sound_file(const uint8_t *f, uint32_t what)
{
	const wchar *folder = (const wchar *)(f + 32);
	int n = *(const int *)(f + 12);
	wchar *p = path;
	uint32_t kind;

	if (what == FILES_OPEN && n >= 0 && folder[0] == CARD_DRIVE && name_in_files(f[0], n, path) >= 0) {
		while (*p)
			p++;
		if (p - path > 4) {
			kind = (p[-3] & 0xDF) << 16 | (p[-2] & 0xDF) << 8 | (p[-1] & 0xDF);
			if (kind == ('M' << 16 | 'P' << 8 | ('3' & 0xDF)) || kind == ('A' << 16 | 'A' << 8 | 'C')) {
				wanted = sum_of(sum_of(FIRST_SUM, folder + 1), path) | 1;
				looked = 0;
				open_player();
				return 0;
			}
		}
	}
	return sound_before(f, what);
}

/* Called by the system for every screen of the phone; by HOME.APP once, with nk */
void comes(uint32_t screen, const struct nk *n);
__attribute__((section(".text.app"))) void comes(uint32_t screen, const struct nk *n)
{
	uint32_t i;

	if (!screen) {
		nk = n;
		if (record((int (*)(void *, uint32_t))nk->load))
			for (i = 0; i < FOLDER_MAX; i++)
				nk->home[H_FOLDER + i] = kept.folder[i];
		else
			kept.song = 0;
		R32(FILES_SOUND) = (uint32_t)sound_file;
	} else if (screen == PLAYER_SCREEN) {
		settle();
	}
}
