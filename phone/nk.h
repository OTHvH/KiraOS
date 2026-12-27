/*
 * What an app for the phone can use. An app is one .APP file in the folder
 * APPS on the memory card. The menu loads it into the chip's temporary memory
 * and calls app(); returning from it goes back to the menu.
 *
 * An app must not contain tables of pointers (it can run from any address),
 * and has room for APP_MAX bytes of code and variables. (If the
 * phone's extra memory does not pass its test, only APP_SMALL.)
 */
#ifndef NK_H
#define NK_H
#include <stdint.h>

enum { APP_MAX = 0x5000, APP_SMALL = 0x1A00, NK_API = 1, SAVE_MAX = 484, CLIP_MAX = 120 };

/* Keys as given by key() and wait_key(), and as bits in held(). */
enum { K_UP, K_RIGHT, K_DOWN, K_LEFT, K_OK, K_LSOFT, K_RSOFT, K_MENU, K_BACK,
       K_CALL, K_END, K_VOLUP, K_VOLDOWN, K_SIDE, K_0 = 16, K_9 = 25, K_STAR, K_HASH };

struct nk_file {
	uint32_t cluster, sector, left, size;
	char name[9];
};

struct nk {
	uint32_t version;
	uint16_t *best;         /* a number that is kept for this app */

	/* Drawing. Screen 0 is the inner one (240x320), 1 the outer one (128x128).
	 * Colours are 5-6-5. Text is drawn s times as large as 5x7 dots. */
	void (*screen)(uint32_t n);
	void (*box)(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int radius,
	            uint32_t colour, uint32_t back);
	void (*text)(uint32_t x, uint32_t y, int s, const char *t, uint32_t colour, uint32_t back);
	void (*centred)(uint32_t y, int s, const char *t, uint32_t colour, uint32_t back);
	void (*number)(uint32_t x, uint32_t y, int s, uint32_t v, int digits, uint32_t pad,
	               uint32_t colour, uint32_t back);
	void (*window)(uint32_t x, uint32_t y, uint32_t w, uint32_t h);
	void (*pixel)(uint32_t colour);                 /* fills the window row by row */
	uint32_t (*mix)(uint32_t p, uint32_t q, uint32_t a);    /* a = 0..32 */
	uint32_t (*cover)(int d2, int r);

	/* Time and keys */
	void (*wait)(uint32_t ms);
	int (*key)(void);                               /* -1 = none */
	int (*wait_key)(void);
	uint32_t (*held)(void);
	void (*forget_keys)(void);
	uint32_t (*random)(void);

	/* Files in the folder APPS (dir = 0) or in a folder inside it, only
	 * reading. Names are 8 letters filled up with spaces. */
	int (*find)(struct nk_file *f, const char *dir, const char *ext, uint32_t index);
	int (*read)(struct nk_file *f, void *sector);   /* the next 512 bytes; 0 = no more */

	/* ---- from version 2 on ---- */

	/* The app's own record on the card, kept when the phone is off. load() gives
	 * 0 if there is none of exactly n bytes; save() gives 1 when it is stored
	 * and reads back right. At most SAVE_MAX bytes. */
	int (*load)(void *data, uint32_t n);
	int (*save)(const void *data, uint32_t n);

	void (*row)(const uint16_t *pixels, uint32_t n);        /* like pixel(), n times */
	uint32_t (*ms)(void);                   /* counts milliseconds */
	int (*minutes)(void);                   /* since midnight, or -1 */
	const uint8_t *date;                    /* year - 2000, month, day; 0 = unknown */
	void (*skip)(struct nk_file *f, uint32_t n);    /* n blocks of 512 bytes further */

	/* The look that is chosen in Settings. Fonts: 0 = title, 1 = small. put()
	 * gives the place after the text. */
	uint32_t (*put)(uint32_t font, uint32_t x, uint32_t y, const char *t, uint32_t colour, uint32_t back);
	uint32_t (*width)(uint32_t font, const char *t);
	const uint16_t *look;                   /* L_ colours */

	void (*tick)(void);                     /* keeps the outer clock right while waiting */

	/* Copy and paste between apps: a text of at most CLIP_MAX - 1 letters. It is
	 * empty again after the battery was out. */
	char *clip;

	/* Like find(), in the folder with this f->cluster (0 = APPS,
	 * 1 = the outermost folder of the card). ext = 0 lists the folders in it. To read from place p of a file: copy its nk_file, then
	 * skip(&copy, p / 512). That takes about one card read for every 128
	 * clusters (2 MB) to pass. */
	int (*list)(struct nk_file *f, uint32_t folder, const char *ext, uint32_t index);

	/* For HOME.APP and SETTINGS.APP */
	const char *(*set_look)(uint32_t n);
	int (*look_read)(uint32_t block, void *to);
	const uint32_t *look_parts;
	uint16_t *home;

	/* ---- from version 3 on ---- */

	/* More records for this app, slot 0 is its first. n is at most SAVE_MAX. 0 or
	 * less: not there. */
	int (*load_at)(uint32_t slot, void *data, uint32_t n);
	int (*save_at)(uint32_t slot, const void *data, uint32_t n);

	/* What the phone itself knows; see S_ below. */
	int (*phone)(uint32_t what);
	int (*set)(uint32_t what, uint32_t value);

	/* ---- from version 4 on ---- */

	/* The microphone. MIC_ON lets the phone record into APPS\VOICE.WAV, in place
	 * of the last recording; MIC_OFF ends that. Both give 1 when it worked.
	 * MIC_BUSY: 1 = recording now. Then find(f, 0, "WAV", i) gives the file. */
	int (*mic)(int what);

	/* ---- from version 5 on ---- */

	/* Moves what is on the screen: the rows y to y + h - 1 go up by n dots (down when
	 * n is negative). The rows that come free keep what was there; draw them anew. */
	void (*scroll)(uint32_t y, uint32_t h, int n);

	/* ---- from version 9.3 on ---- */

	/* ROOM bytes for code that stays when no app is open. It begins with ROOM_MARK;
	 * the code behind that is called with the number of each screen that comes.
	 * running: whose record load() and save() use, 8 letters. */
	uint8_t *room;
	char *running;
};
enum { ROOM = 2048, ROOM_MARK = 0x4D4F4F52 };
enum { MIC_OFF, MIC_ON, MIC_BUSY };

/* phone(): S_BATTERY 0 to 4, S_SIGNAL 0 to 5 or -1 without network, S_MISSED and
 * S_MESSAGES numbers of new ones, S_MODE and S_BACK as chosen in Settings.
 * -1 = not known. set() is for the last two. */
enum { S_BATTERY, S_SIGNAL, S_MISSED, S_MESSAGES, S_MODE, S_BACK,
       S_WAIT };        /* waits for a key, at most a second; -1 = none */

/* look_parts: 0 title font, 1 small font, 2 icons, 3 welcome picture, 4 names and
 * 5 icons of the phone's own apps, 6 back screens, 7 how many of these icons
 * (low half) and back screens (high half) */

/* nk->home, between HOME, SETTINGS and the system */
enum { H_OPEN, H_FAILED, H_STARTED, H_CHOSEN, H_LOOK, H_RECENT, H_PHONE, H_MODE, H_BACK, H_LEFT, H_MENU,
       H_LAST, LASTS = 6, H_GO = H_LAST + LASTS, H_FOLDER, FOLDER_MAX = 40,
       H_PIN = H_FOLDER + FOLDER_MAX, H_UNLOCK, H_WRONG, H_TYPED, H_COUNT };
/* H_RECENT: 1 = show the apps that were used last, 2 = and an app of ours was open.
 * H_LAST: these apps, a file number + 1, or 256 + the number of one of the phone's.
 * H_GO: 1 = the menu opens the phone's music player at once. H_FOLDER: what that
 * plays, such as MUSIC\RAP\ in short names, ending with 0; empty = the whole card.
 * H_PIN: 0 = the lock asks for nothing; else for a PIN, also after so many minutes
 * without a key. H_TYPED: that was typed since the phone started. H_UNLOCK: 2 = the lock opened PIN.APP, 1 = its answer: right.
 * H_WRONG: how many times it was wrong. */

enum { L_BACK, L_TEXT, L_QUIET, L_ACCENT, L_PANEL, L_ON_ACCENT, L_CHOSEN, L_WARNING };

void app(const struct nk *nk);
#endif
