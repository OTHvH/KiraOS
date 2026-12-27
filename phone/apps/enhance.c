/* The Enhance key of the Photos app. It doesn't fit into the app, so photos.c loads it into
 * memory of the phone's pool and calls enhance().
 *
 * Only when the person keeps the better photo it becomes a file: a new one, ENH00001.JPG
 * and so on, in the same folder. While it is written it is called ENHANCED.TMP; it gets
 * its name when all is in it. Then it is read again from start to end, and only when
 * that was right the first photo is deleted. */
#include "ui.h"
#ifndef HOST
#include "phone_part.h"
#endif
#define ENHANCE
#include "photo_file.h"

enum { NAMES = 24 };            /* so many folders in one, as in photos.c */
#include "photo_path.h"

/* ---- A better one ----------------------------------------------------------------- */

/* The memory for it. The phone may take it back between turns; its function for that
 * is an empty one of its own, so nothing goes wrong when this app is gone by then. */
static uint32_t *borrowed;
static uint32_t keep_scale;
static struct photo *photo;

static int still_ours(void) { return is_there(borrowed); }

static void give_back(void)
{
	if (borrowed && still_ours())
		phone_free(borrowed);
	borrowed = 0;
}

static int lend(uint32_t n)
{
	give_back();
	n += OURS * 4;
	if (phone_largest() < n + KEEP_FREE)
		return 0;
	borrowed = phone_alloc(n, 0, PHONE_NOTHING);
	if (!borrowed)
		return 0;
	borrowed[0] = OURS_1;
	borrowed[1] = OURS_2;
	k_ = (struct work *)(borrowed + OURS);
	return 1;
}

/* The size of the photo is known: which size of it is used? */
static int begin(void)
{
	if (progressive)
		return 0;
	if (mode == NOISE || mode == KEEP)
		scale = keep_scale;
	else if (scale < 2)
		scale = 2;
	k_->w = (wide * scale + 7) >> 3;
	k_->h = (high * scale + 7) >> 3;
	far_ = less(most((most(k_->w, k_->h) + 200) / 400, 1), 3);
	if (mode != WATCH && mode != NOISE)
		share((uint8_t *)k_, k_->w, k_->h);
	if (mode == PREVIEW)
		tone_tables();
	if (mode == PREVIEW || mode == KEEP)
		noise_tables();
	if (mode == KEEP)
		file_head(turned);
	return 1;
}

/* Puts the screen light on, or lets it burn longer when it is on already. */
#ifdef HOST
#define light_on(on)
#else
#define light_on ((void (*)(int))0x103A5C11)
#endif

static uint32_t percent;

static void progress(uint32_t y)
{
	char t[8], *p;
	uint32_t n = mode == NOISE ? y * 40 / high : 20 + y * 80 / high;

	if (n == percent)
		return;
	percent = n;
	light_on(1);                    /* without light the phone lets everything wait */
	/* the whole page each time: the start screen may have been over it */
	page("Enhance", "BACK: stop");
	mid(1, 122, "Saving the new photo", INK, BACK);
	nk->box(38, 158, 164, 14, 0, PANEL, 0);
	p = digits(t, n, 1);
	*p++ = '%';
	*p = 0;
	mid(1, 180, t, INK, BACK);
	nk->box(40, 160, 160 * n / 100 + 1, 10, 0, ACCENT, 0);
}

/* What the left and the right key do, over the photo */
static void keys(const char *left_, const char *ok, const char *right_)
{
	nk->box(0, 298, 240, 22, 0, PANEL, 0);
	nk->put(1, 6, 300, left_, ACCENT, PANEL);
	mid(1, 300, ok, INK, PANEL);
	nk->put(1, 234 - nk->width(1, right_), 300, right_, ACCENT, PANEL);
}

/* Files are only open for a moment: a call may come at any time. */
static wchar tmp_path[64], new_path[64];
static uint32_t name_at;                /* the names start here */

static void store(void)
{
	int h = fs_open(tmp_path, 0);
	uint32_t done = 0;

	if (h <= 0) {
		k_->bad = 1;
	} else {
		if (fs_seek(h, k_->size, 0) < 0 || fs_write(h, k_->out, k_->fill, &done) < 0 || done != k_->fill)
			k_->bad = 1;
		if (fs_close(h) < 0)
			k_->bad = 1;
	}
	k_->size += k_->fill;
	k_->fill = 0;
}

/* Finds the photo's folder and a free name in it */
static int choose_name(struct photo *p, char *name)
{
	char new_[13];
	uint32_t i, n;

	name_at = path_of(p, tmp_path);
	if (!name_at)                           /* a folder with an odd name */
		name_at = 3;
	for (i = 0; i < name_at; i++)
		new_path[i] = tmp_path[i];
	put_name(tmp_path + name_at, "ENHANCED.TMP");
	for (n = 1; n < 100000; n++) {
		name[0] = 'E'; name[1] = 'N'; name[2] = 'H';
		digits(name + 3, n, 5);
		for (i = 0; i < 8; i++)
			new_[i] = name[i];
		new_[8] = '.'; new_[9] = 'J'; new_[10] = 'P'; new_[11] = 'G'; new_[12] = 0;
		put_name(new_path + name_at, new_);
		if (!there(new_path))
			return name_at == 3 ? 1 : p->cluster >> 24 & 127;
	}
	return 0;
}

/* Writes the better one. 1 = there, in place of the first one; 3 = there, and the first
 * one too; 0 = stopped, -1 = that did not work */
static int keep(void)
{
	char name[12];
	uint32_t folder, i;
	struct photo first = *photo;
	int h, r = 0, done = 0;

	percent = ~0u;
	if (style != CLEAR && keep_scale > 2 && most(wide, high) * keep_scale >> 3 > 900)
		keep_scale /= 2;                /* a drawing has no finer details */
	folder = choose_name(photo, name);
	h = folder ? fs_open(tmp_path, FS_EMPTY) : 0;
	if (h <= 0)
		return -1;
	fs_close(h);
	for (i = 0; i < 512; i++)
		((uint32_t *)k_->rough)[i] = 0;
	/* as large as the memory allows */
	for (mode = NOISE; mode <= KEEP; mode += KEEP - NOISE) {
		r = open_file(photo, 0) ? jpeg(0, 0, 240, 320, 0, 1, 0) : 0;
		if (r != 1)
			break;
		if (mode == KEEP) {
			out_bits(127, 7);
			k_->have = 0;
			out2(0xFFD9);
			store();
			done = !k_->bad;
		}
	}
	mode = DRAW;
	if (done && !fs_rename(tmp_path, new_path) && there(new_path)) {
		for (i = 0; i < 8; i++)
			photo->name[i] = name[i];
		photo->cluster = 0x80000000u | folder << 24 | 'J' | 'P' << 8 | 'G' << 16;
		photo->size = k_->size;
		photo->turn = upright(turned);
		/* is all of it on the card? */
		nk->box(0, 0, 240, 320, 0, 0, 0);
		do
			r = open_file(photo, 0) ? jpeg(0, 0, 240, 320, photo->turn, 1, 0) : 0;
		while (r == 2);
		if (r == 1 && !over && delete_photo(&first))
			return 1;
		return 3;
	}
	fs_delete(tmp_path);
	return r == 2 ? 0 : -1;
}

static void name_of_style(void)
{
	static const char name[STYLES][10] = { "Clear", "Drawing", "Manga" };

	nk->box(0, 0, 240, 24, 0, PANEL, 0);
	nk->put(1, 8, 3, "<", ACCENT, PANEL);
	mid(1, 3, name[style], INK, PANEL);
	nk->put(1, 224, 3, ">", ACCENT, PANEL);
}

/* Called by photos.c, with the photo that is on the screen. Shows the better one, and
 * asks. 1 = a new one took its place, and p tells which; 3 = the same, but the first one
 * is still there; 0 = nothing changed; 2 = the same, and the red key was pressed; -1 = it
 * did not work. */
__attribute__((section(".text.app"))) int enhance(const struct nk *n, struct photo *p, uint32_t turn)
{
	uint32_t need;
	int r, k, better = 1;

	nk = n;
	photo = p;
	nk->box(0, 0, 240, 320, 0, 0, 0);
	nk->box(0, 298, 240, 22, 0, PANEL, 0);
	mid(1, 300, "Making it better...", INK, PANEL);
	nk->wait(1);
	/* the size of the file's own photo, for the memory that this takes */
	r = open_file(photo, 0) ? jpeg(0, 0, 240, 320, turn, 1, 0) : 0;
	if (r != 1 || progressive)
		return -1;
	for (keep_scale = 8; keep_scale >= 2; keep_scale /= 2) {
		if (keep_scale > 2 && most(wide, high) * keep_scale >> 3 > 1600)
			continue;               /* larger ones only take time */
		need = share(0, (wide * keep_scale + 7) >> 3, 0);
		if (lend(need))
			break;
	}
	if (keep_scale < 2)
		return -1;
	clean(k_, sizeof(*k_));
	mode = WATCH;
	r = open_file(photo, 0) ? jpeg(0, 0, 240, 320, turn, 1, 0) : 0;
	for (;;) {
		if (r == 1) {
			mode = better ? PREVIEW : DRAW;
			r = open_file(photo, 0) ? jpeg(0, 0, 240, 320, turn, 1, 0) : 0;
		}
		mode = DRAW;
		if (r != 1 && r != 2)
			break;
		name_of_style();
		keys("Keep", better ? "OK: before" : "OK: after", "Undo");
		k = r == 2 ? pressed : nk->wait_key();
		if (!still_ours())
			break;
		if (k == K_LSOFT) {
			r = keep();
			give_back();
			return r;
		}
		if (k == K_RSOFT || leaving(k)) {
			give_back();
			return k == K_END ? 2 : 0;
		}
		if (k == K_OK)
			better = !better;
		if (k == K_RIGHT || k == K_LEFT) {
			style = (style + (k == K_RIGHT ? 1 : STYLES - 1)) % STYLES;
			better = 1;
		}
		r = 1;
	}
	give_back();
	return -1;
}

