/*
 * The ear: goes through a recording of the phone (IMA ADPCM, 16000 a second),
 * splits it at the pauses and compares each word with those it was taught.
 */
#include "../match.h"

enum { WORDS = 12, SLOTS = 200, LETTERS = 14, UNKNOWN = 2400, QUIET_GAP = 13, PAD = 2, ALL = -1 };

static uint8_t buf[512] __attribute__((aligned(4)));
static struct nk_file file, at;
static struct word heard;
static union {                          /* never needed at the same time */
	struct word word;
	int8_t row[LONGEST][K];
	uint16_t count[256];
	struct step step[4];            /* a block of the word list */
} raw;
#define known raw.word
static int16_t window[WINDOW];
static uint32_t pos, have_sound, block, in_block, half, pair;
static int32_t value, step;
static uint32_t threshold, strongest;
static uint32_t words;                  /* how many were heard */
static char text[WORDS][LETTERS];       /* what they are; empty = not known */
static uint8_t guess[WORDS][3], pick[WORDS];    /* slots of the three best */
static uint8_t changed[WORDS];          /* typed or chosen by hand: to be learned */

/* ---- the sound file ---- */

static uint32_t byte(void)
{
	if (!(pos & 511))
		have_sound = nk->read(&at, buf);
	if (!have_sound || pos >= file.size)
		return 0;
	return buf[pos++ & 511];
}

static uint32_t number(uint32_t n)
{
	uint32_t v = 0, i;

	for (i = 0; i < n; i++)
		v |= byte() << (8 * i);
	return v;
}

static int sound_over(void) { return pos >= file.size || (pos && !have_sound); }

/* Goes to the first sample. 0 = not the kind of sound the phone's recorder makes. */
static int start(void)
{
	uint32_t kind, last = 0;

	at = file;
	pos = 0;
	have_sound = 1;
	half = 0;
	number(20);
	kind = number(4);
	number(8);
	block = number(2);
	while (last != 0x61746164) {            /* until after "data" */
		if (sound_over())
			return 0;
		last = last >> 8 | byte() << 24;
	}
	number(4);
	in_block = 0;
	return kind == 0x10011 && block > 4;
}

/* The next sample */
static int32_t next(void)
{
	static const uint16_t steps[89] = {
		7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66,
		73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408,
		449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
		2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630,
		9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767 };
	int32_t d, s;
	uint32_t c;

	if (!half) {
		if (!in_block) {
			in_block = block - 4;
			value = (int16_t)number(2);
			step = number(2) & 0xFF;
			return value;
		}
		in_block--;
		pair = byte();
	}
	c = half ? pair >> 4 : pair & 15;
	half ^= 1;
	step = limit(step - 44, 44) + 44;
	s = steps[step];
	d = s >> 3;
	if (c & 1)
		d += s >> 2;
	if (c & 2)
		d += s >> 1;
	if (c & 4)
		d += s;
	value = limit(value + (c & 8 ? -d : d), 32767);
	step += c & 4 ? (int32_t)((c & 3) * 2 + 2) : -1;
	return value;
}

/* Fills the window with the next 20 ms. 0 = the recording is over. */
static int hop(uint32_t n)
{
	uint32_t i;

	for (i = 0; i + n < WINDOW; i++)
		window[i] = window[i + n];
	for (; i < WINDOW; i++) {
		int32_t v = next();

		window[i] = (v + next()) >> 1;
	}
	return !sound_over();
}

/* ---- finding and knowing words ---- */

static int same(const char *a, const char *b)
{
	while (*a && *a == *b)
		a++, b++;
	return *a == *b;
}

static void copy(char *to, const char *from)
{
	uint32_t i;

	for (i = 0; i < LETTERS - 1 && from[i]; i++)
		to[i] = from[i];
	to[i] = 0;
}

/* The taught word in this place. 0 = here the list ends, 2 = this place is not
 * ours. A forgotten word keeps its number of rows, so that the ones behind it are
 * still found. */
static int fetch(uint32_t slot)
{
	uint32_t i;

	if (slot >= SLOTS)
		return 0;
	if (nk->load_at(slot, &known, sizeof(known)) <= 0) {
		known.used = 0;
		return 2;
	}
	if (!known.n)
		return 0;
	known.text[LETTERS - 1] = 0;
	for (i = 0; known.text[i]; i++)
		if (known.text[i] < 33 || known.text[i] > 126)
			known.used = 0;
	if (!i)
		known.used = 0;
	return 1;
}

/* The three taught words that are closest to the one heard */
static void know(uint32_t w)
{
	uint32_t best[3] = { 0xFFFF, 0xFFFF, 0xFFFF }, s, i;
	char name[3][LETTERS];

	for (i = 0; i < 3; i++) {
		name[i][0] = 0;
		guess[w][i] = 255;
	}
	for (s = 0; fetch(s); s++) {
		uint32_t d;

		if (!known.used)
			continue;
		d = compare(&heard, &known);
		/* its place, or the place its word has already */
		for (i = 0; i < 3 && !same(name[i], known.text); i++)
			;
		if (i == 3)
			i = 2;
		if (d >= best[i])
			continue;
		for (; i && d < best[i - 1]; i--) {
			best[i] = best[i - 1];
			guess[w][i] = guess[w][i - 1];
			copy(name[i], name[i - 1]);
		}
		best[i] = d;
		guess[w][i] = s;
		copy(name[i], known.text);
	}
	pick[w] = changed[w] = 0;
	copy(text[w], best[0] < UNKNOWN ? name[0] : "");
}

/* Goes through the recording. only = ALL: looks up all words. Otherwise it stops
 * when word number `only` is in heard, and gives 1. */
static int listen(int only)
{
	uint32_t n = 0, quiet = 0, w = 0, i, talking = 0, strong = 0, more;

	start();
	hop(WINDOW);
	do {
		int8_t *r;
		uint32_t loud;

		more = !sound_over();
		if (n == LONGEST) {                     /* too long for one word: cut it */
			n--;
			quiet++;
		}
		r = raw.row[n];
		loud = more ? analyse(window, r) : 0;
		r[CEPS] = loud;
		n++;
		if (loud > threshold) {
			talking = talking ? talking : n;
			quiet = 0;
			strong += loud > strongest;
		} else {
			quiet++;
		}
		if (talking && (quiet > QUIET_GAP || !more)) {
			uint32_t end = n - quiet + PAD;

			if (strong > 4) {               /* not a click or a breath */
				finish(raw.row, end < n ? end : n, &heard);
				if ((int)w == only)
					return 1;
				if (only == ALL) {
					know(w);
					words = w + 1;
				}
				if (++w == WORDS)
					return 0;
			}
			talking = n = quiet = strong = 0;
		} else if (!talking && n > PAD) {
			for (i = 0; i < PAD * K; i++)
				((int8_t *)raw.row)[i] = ((int8_t *)raw.row)[i + K];
			n = PAD;
		}
		hop(HOP);
	} while (more);
	return 0;
}

/* How loud speech is in this recording */
static void level(void)
{
	uint32_t i, all = 0, low, high, sum = 0;
	int8_t c[CEPS];

	for (i = 0; i < 256; i++)
		raw.count[i] = 0;
	hop(WINDOW);
	do {
		uint32_t l = analyse(window, c);

		raw.count[l > 255 ? 255 : l]++;
		all++;
	} while (hop(HOP));
	for (low = 0; low < 255 && (sum += raw.count[low]) * 10 <= all; low++)
		;
	sum = 0;
	for (high = 255; high && (sum += raw.count[high]) * 100 <= all; high--)
		;
	threshold = high < low + 24 ? 255 : low + (high - low) * 3 / 8;
	strongest = low + (high - low) * 5 / 8;
}

/* Remembers how word w sounded, under this name. 0 = no room, or not saved */
static int learn(uint32_t w, const char *name)
{
	uint32_t s;
	int r;

	for (s = 0; (r = fetch(s)) && (known.used || r == 2); s++)
		;
	if (s == SLOTS || !listen(w))
		return 0;
	heard.used = 1;
	copy(heard.text, name);
	return nk->save_at(s, &heard, sizeof(heard)) > 0;
}
