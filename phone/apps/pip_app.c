/* Pip as an app for the phone's menu (nk.h). The app memory has no room for a
 * whole picture, so it is drawn and sent a few rows at a time.
 *
 * The levels are in APPS\PIP\LEVELS.PIP on the card, one block of 512 bytes each.
 * Progress is saved when a level is finished and when the player leaves. Needs
 * version 2 of nk.h. */
#include "nk.h"
#include "pip.c"

enum {
	STRIP = 5,              /* rows drawn at a time; must divide 40 */
	STEPS = 2               /* game steps per picture, for 15 pictures a second */
};
static struct {
	uint8_t version, level, lit, spare;
} saved;

static uint16_t strip[240 * STRIP] __attribute__((aligned(4)));

/* The picture memory is free between two pictures, so the level is read there. */
static int open_level(const struct nk *nk, int level, int lit)
{
	struct nk_file f;
	int i;

	if (!nk->find(&f, "PIP", "PIP", 0))
		return 0;
	for (i = 0; i <= level; i++)
		if (nk->read(&f, strip) != 512)
			return 0;
	return pip_init((const uint8_t *)strip, level, lit);
}

static void save(const struct nk *nk, int level, int lit)
{
	saved.version = 1;
	saved.level = level;
	saved.lit = lit;
	nk->save(&saved, sizeof(saved));
}

void app(const struct nk *nk)
{
	int level = 0, lit = 0, won, y, i;

	nk->screen(0);
	if (nk->load(&saved, sizeof(saved)) && saved.version == 1) {
		level = saved.level;
		lit = saved.lit;
	}
start:
	if (!open_level(nk, level, lit)) {
		level = lit = 0;        /* after the last level comes the first */
		if (!open_level(nk, 0, 0)) {
			nk->box(0, 0, 240, 320, 0, 0, 0);
			nk->centred(150, 2, "NO APPS/PIP", 0xFFFF, 0);
			nk->wait_key();
			return;
		}
	}
	won = 0;
	nk->forget_keys();
	for (;;) {
		uint32_t held = nk->held();
		int k = nk->key(), keys = 0;

		if (k == K_END || k == K_BACK) {
			save(nk, level, pip_lit());
			return;
		}
		if (won > 30 || k == K_HASH) {
			level++;
			lit = 0;
			if (won)
				save(nk, level, 0);
			goto start;
		}
		if (k == K_STAR) {
			level -= level > 0;
			lit = 0;
			goto start;
		}
		if (held & (1u << K_LEFT | 1u << (K_0 + 4)))
			keys |= PIP_LEFT;
		if (held & (1u << K_RIGHT | 1u << (K_0 + 6)))
			keys |= PIP_RIGHT;
		if (held & (1u << K_UP | 1u << K_OK | 1u << (K_0 + 2) | 1u << (K_0 + 5)))
			keys |= PIP_JUMP;
		if (k == K_UP || k == K_OK)     /* a tap that is already over */
			keys |= PIP_JUMP;
		for (i = 0; i < STEPS; i++)
			if (pip_step(keys) == PIP_WON)
				won++;
		nk->window(0, 0, 240, 320);
		for (y = 0; y < 320; y += STRIP) {
			pip_draw_rows(strip, y, STRIP);
			nk->row(strip, 240 * STRIP);
			if (y % 40 == 0)
				nk->wait(1);    /* the keys are read in here */
		}
	}
}
