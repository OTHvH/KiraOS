/*
 * What an app for the phone can use. An app is one .APP file in the folder
 * APPS on the memory card. The menu loads it into the chip's temporary memory
 * and calls app(); returning from it goes back to the menu.
 *
 * An app must not contain tables of pointers (it can run from any address),
 * and has room for APP_MAX bytes of code and variables.
 */
#ifndef NK_H
#define NK_H
#include <stdint.h>

enum { APP_MAX = 0x2200, NK_API = 1 };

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
};

void app(const struct nk *nk);
#endif
