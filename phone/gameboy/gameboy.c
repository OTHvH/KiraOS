/* GAMEBOY.APP: borrows memory from the phone, puts the player (ENGINE.BIN) in it
 * and runs it. The player is too big for the memory of our own apps.
 *
 * The phone can take the memory back while another screen is in front (a call, the
 * camera). The player stores the game then. As soon as our app gets its next turn,
 * it must not go back into that memory: wait() and wait_key(), the only places
 * where the player stops, come through here and jump out in that case. */
#include "nk.h"
#include "phone_memory.h"

struct engine_head { char magic[4]; uint32_t size, memory, sum; };

static uint8_t block[512] __attribute__((aligned(4)));
static struct link link;
static struct nk ours;
static const struct nk *menu;
static void *back[5];

static __attribute__((noinline)) void check(void)
{
	if (link.taken)
		__builtin_longjmp(back, 1);
}

static void wait(uint32_t ms)
{
	menu->wait(ms);
	check();
}

static int wait_key(void)
{
	int k = menu->wait_key();

	check();
	return k;
}

/* Gives everything back. ask = 1: blocks of an earlier run, whose player may still
 * have a game to store. */
static void memory_return_all(int ask)
{
	uint32_t *b, n;

	for (n = 0, b = PHONE_LIST; b && b[0] == PHONE_MARK && n < 200; n++) {
		uint32_t *next = (uint32_t *)b[1];

		if (b[8] == OURS_1 && b[9] == OURS_2) {
			if (ask)
				((taken_fn *)b[2])(b + 8);
			ask = 0;
			phone_free(b + 8);
		}
		b = next;
	}
}

static int start(const struct nk *nk)
{
	struct nk_file f;
	const struct engine_head *head = (const struct engine_head *)block;
	uint32_t i, j, size, memory, sum, now = 0;
	uint8_t *raw, *to;

	for (i = 0; ; i++) {
		if (!nk->find(&f, "GAMEBOY", "BIN", i))
			return 1;
		if (f.name[0] == 'E' && f.name[1] == 'N' && f.name[2] == 'G')
			break;
	}
	if (nk->read(&f, block) != 512 || head->magic[0] != 'N' || head->magic[1] != 'K' ||
	    head->magic[2] != 'G' || head->magic[3] != 'E')
		return 2;
	size = head->size;
	memory = head->memory;
	sum = head->sum;
	if (size > memory || (size & 3) || memory > 0x30000 || memory_largest() < memory + KEEP_FREE)
		return 3;
	/* Nothing can take it back before the player runs: that happens between turns only.
	 * The player gives its own function for this block. */
	raw = memory_get(memory + 32, 0);
	if (!raw)
		return 3;
	to = (uint8_t *)(((uint32_t)raw + 31) & ~31u);
	for (i = 0; i < size; i += 512) {
		if (!nk->read(&f, block)) {
			phone_free(raw - OURS);
			return 2;
		}
		for (j = 0; j < 512 && i + j < size; j += 4)
			now += *(uint32_t *)(to + i + j) = *(uint32_t *)(block + j);
	}
	for (i = size; i < memory; i += 4)
		*(uint32_t *)(to + i) = 0;
	if (now != sum) {
		phone_free(raw - OURS);
		return 2;
	}
	*(volatile uint32_t *)0xA0530004u = 0x13;       /* the cache must see the new code */
	/* ARM code at its start */
	((void (*)(const struct nk *, struct link *, void *))to)(nk, &link, raw);
	return 0;
}

void app(const struct nk *nk)
{
	uint32_t i;
	int r;

	menu = nk;
	for (i = 0; i < sizeof(ours) / 4; i++)
		((uint32_t *)&ours)[i] = ((const uint32_t *)nk)[i];
	ours.wait = wait;
	ours.wait_key = wait_key;
	link.mark = LINKED;
	memory_return_all(1);
	link.taken = 0;
	if (__builtin_setjmp(back)) {
		memory_return_all(0);           /* the phone took only what it needed */
		link.play = link.taken == 2;
		link.taken = 0;
	}
	r = start(&ours);
	memory_return_all(0);
	link.mark = 0;
	if (!r)
		return;
	nk = menu;
	nk->screen(0);
	nk->box(0, 0, 240, 320, 0, nk->look[L_BACK], 0);
	nk->centred(130, 2, r == 1 ? "NO ENGINE.BIN IN" : r == 2 ? "PLAYER IS DAMAGED:" : "NOT ENOUGH MEMORY",
	            nk->look[L_TEXT], nk->look[L_BACK]);
	nk->centred(156, 2, r == 3 ? "RESTART THE PHONE" : "APPS/GAMEBOY", nk->look[L_QUIET], nk->look[L_BACK]);
	nk->wait_key();
}
