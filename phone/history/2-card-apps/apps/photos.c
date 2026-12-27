/* Shows the pictures in the folder APPS\PHOTOS: .BMP files with 24 bits per dot,
 * at most 240 wide and 320 high. */
#include "../nk.h"

static const struct nk *nk;
static uint8_t s[512] __attribute__((aligned(4)));
static uint8_t line[720];
static uint32_t at;             /* place in the sector; 512 = read the next one */

static uint32_t next_byte(struct nk_file *f)
{
	if (at == 512) {
		nk->read(f, s);
		at = 0;
	}
	return s[at++];
}

static uint32_t le32(uint32_t p)
{
	return s[p] | s[p + 1] << 8 | s[p + 2] << 16 | (uint32_t)s[p + 3] << 24;
}

static const uint8_t pattern[16] = { 0, 4, 1, 5, 6, 2, 7, 3, 1, 5, 0, 4, 7, 3, 6, 2 };

static uint32_t more(uint32_t v, uint32_t d) { return v + d > 255 ? 255 : v + d; }

static int show(struct nk_file *f)
{
	uint32_t skip, w, y, i;
	int h, up;

	if (!nk->read(f, s) || s[0] != 'B' || s[1] != 'M' || s[28] != 24 || s[30])
		return 0;
	skip = le32(10);
	w = le32(18);
	h = le32(22);
	up = h > 0;
	h = up ? h : -h;
	if (!w || w > 240 || !h || h > 320 || skip >= 512)
		return 0;
	if (w < 240 || h < 320)
		nk->box(0, 0, 240, 320, 0, 0, 0);
	at = skip;
	for (y = 0; y < (uint32_t)h; y++) {
		for (i = 0; i < w * 3; i++)
			line[i] = next_byte(f);
		for (; i & 3; i++)
			next_byte(f);
		nk->window((240 - w) / 2, (320 - h) / 2 + (up ? h - 1 - y : y), w, 1);
		for (i = 0; i < w * 3; i += 3) {
			/* a fine pattern hides the steps between the screen's colours */
			uint32_t d = pattern[(y & 3) * 4 + (i / 3 & 3)];

			nk->pixel((more(line[i + 2], d) & 0xF8) << 8 | (more(line[i + 1], d / 2) & 0xFC) << 3 |
			          more(line[i], d) >> 3);
		}
	}
	return 1;
}

void app(const struct nk *n)
{
	struct nk_file f;
	uint32_t count = 0, now = 0;
	int k;

	nk = n;
	while (nk->find(&f, "PHOTOS", "BMP", count))
		count++;
	if (!count) {
		nk->box(0, 0, 240, 320, 0, 0, 0);
		nk->centred(130, 2, "NO PICTURES IN", 0xFFFF, 0);
		nk->centred(154, 2, "APPS/PHOTOS", 0xFE60, 0);
		nk->wait_key();
		return;
	}
	for (;;) {
		if (!nk->find(&f, "PHOTOS", "BMP", now) || !show(&f)) {
			nk->box(0, 0, 240, 320, 0, 0, 0);
			nk->centred(120, 2, f.name, 0xFE60, 0);
			nk->centred(150, 2, "IS NOT A 24-BIT BMP", 0xFFFF, 0);
			nk->centred(174, 2, "OF 240 X 320", 0xFFFF, 0);
		}
		for (;;) {
			k = nk->wait_key();
			if (k == K_END || k == K_BACK)
				return;
			if (k == K_RIGHT || k == K_DOWN || k == K_OK || k == K_0 + 6) {
				now = now + 1 < count ? now + 1 : 0;
				break;
			}
			if (k == K_LEFT || k == K_UP || k == K_0 + 4) {
				now = now ? now - 1 : count - 1;
				break;
			}
		}
	}
}
