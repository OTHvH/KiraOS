/* Memory from the phone's own pool for its apps.
 *
 * When one of the phone's apps (the camera, the player) needs that memory, the
 * phone goes through the blocks, newest first. For each it calls the function that
 * was given with it, then takes the block back itself. So that function must not
 * free anything; it is the last moment to store what must be kept.
 *
 * Our blocks start with two words of our own, so that blocks which stayed behind
 * can be found: a call in the middle of a game may end our app without a word. */
#ifndef PHONE_MEMORY_H
#define PHONE_MEMORY_H
#include <stdint.h>

enum { KEEP_FREE = 0x40000, OURS = 8 }; /* what the phone keeps for itself: 256 KB */
#define OURS_1 0x42474B4Eu              /* NKGB */
#define OURS_2 0x4C4F4F50u              /* POOL */

typedef void taken_fn(void *block);
#define phone_alloc   ((void *(*)(uint32_t size, uint32_t top, taken_fn *taken))0xF02C62D9u)
#define phone_free    ((void (*)(void *))0xF02C6631u)
#define phone_largest ((uint32_t (*)(void))0xF02BB641u)
#define PHONE_LIST    (*(uint32_t *volatile *)0xF00D8F6Cu)      /* mark, next, taken, start, .. */
#define PHONE_MARK    0xCACACACAu

static inline uint32_t memory_largest(void) { return phone_largest(); }

static inline void *memory_get(uint32_t n, taken_fn *taken)
{
	uint32_t *p = phone_alloc(n + OURS, 0, taken);

	if (!p)
		return 0;
	p[0] = OURS_1;
	p[1] = OURS_2;
	return p + 2;
}

/* What the menu's app and the player in the borrowed memory know of each other */
struct link {
	uint32_t mark;                  /* LINKED while the app is there */
	uint32_t taken;                 /* 1 = memory was taken back, 2 = in the middle of a game */
	uint32_t play;                  /* go on with this game of the list at once */
	int game;
};
#define LINKED 0x4B4E494Cu
#endif
