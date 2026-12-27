/* Only for the web page: the memory pool, the door to the Game Boy player, and the
 * page that says what an app does on the real phone when it can't run here. */
#include "ui.h"
#include "phone_part.h"

static uint8_t pool[0xC0000] __attribute__((aligned(32)));
static uint32_t given;

uint32_t web_largest(void) { return sizeof(pool) - given; }

void *web_alloc(uint32_t n)
{
	uint32_t at = given;

	n = (n + 31) & ~31u;
	if (n > sizeof(pool) - given)
		return 0;
	given += n;
	return pool + at;
}

/* Blocks go back in the opposite order here, or all together when the app ends */
void web_free(void *p) { given = (uint8_t *)p - pool; }

void engine(const struct nk *, struct link *, uint32_t *);

void app_gameboy(const struct nk *n)
{
	static struct link link;
	static uint32_t block[16];

	nk = n;
	link.mark = LINKED;
	engine(n, &link, block + 8);
}

__attribute__((import_module("env"), import_name("about"))) int js_about(char *title, char *text, uint32_t room);

void app_about(const struct nk *n)
{
	static char title[32], text[600], line[64];
	uint32_t y = 46, i, last, colour;
	const char *t = text;
	int k;

	nk = n;
	js_about(title, text, sizeof(text));
	page(title, "Back");
	nk->box(8, 38, 224, 250, 12, PANEL, BACK);
	while (*t && y < 270) {
		colour = *t == '*' ? ACCENT : INK;
		if (*t == '*')
			t++;
		for (i = last = 0; t[i] && t[i] != '\n' && i < 63; i++) {     /* as many words as fit */
			line[i] = t[i];
			line[i + 1] = 0;
			if (nk->width(1, line) > 204)
				break;
			if (t[i + 1] == ' ' || t[i + 1] == '\n' || !t[i + 1])
				last = i + 1;
		}
		line[last] = 0;
		nk->put(1, 18, y, line, colour, PANEL);
		t += last;
		y += last ? 20 : 10;
		if (*t == ' ' || *t == '\n')
			t++;
	}
	do
		k = nk->wait_key();
	while (!leaving(k) && k != K_RSOFT && k != K_OK && k != K_LSOFT);
}
