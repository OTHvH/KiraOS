/*
 * WEB: the PC's browser on this screen, over Bluetooth. The PC sends pictures of the page
 * and gets the keys; everything about pages happens there. See PROTOCOL.md.
 */
#include "nk.h"
#include "link.h"
#include "link_code.h"

#define LISTENING  (*(uint8_t *volatile *)0xF0166A70u)   /* where the phone waits for files */
#define PHONES_OWN 0x102CCDDDu
#define get_memory ((void *(*)(uint32_t, uint32_t, uint32_t, uint32_t))0x10034EDF)
#define NOW        (*(volatile uint32_t *)0xA0180104u)
#define CLEAN      (*(volatile uint32_t *)0xA0530004u)

enum { TOP = 24, PAGE = 320, WIDE = 240, BAR = 296 };   /* PAGE: the most rows a page can have */

/* The same app is built for several sites: its own icon, and the PC opens that page at once */
#ifndef SITE
#define SITE 0
#define TITLE "Browser"
#endif

extern const uint8_t __start[] __attribute__((visibility("hidden")));    /* the app's first byte */
static const struct nk *nk;
static struct link *l;
static uint8_t ring[RING], up[UP];
/* The other road, over the iPhone, see road.c. It stands on the card, WEB\ROAD.BIN, and runs in the lent
 * memory. While it is in charge, 'way_in' is its ring with what came. */
typedef uint8_t *road_code(const struct nk *, struct link *, uint8_t *ring, const uint32_t *area);
static road_code *road;
static uint8_t *way_in;
static uint16_t seen[64];
static uint32_t down, session, shown, told;
static uint8_t stop;
/* 0 = between the two strips; 1 and 2 = the whole screen, for a phone lying on its left or right side */
static uint8_t way;
#define ROWS  (way ? 320u : 272u)
#define ABOVE (way ? 0 : TOP)
static char words[64];

/* What the PC gets when it asks; see link.h */
#define ANSWERS ((volatile uint8_t *)l->chan + ANSWER_AT)

static void note_key(uint32_t k)
{
	volatile uint8_t *a = ANSWERS;
	uint32_t n = a[A_KEYS];

	a[A_KEYS + 1 + n % KEYS] = k;
	a[A_KEYS] = n + 1;
}

static void sound_goes_on(void), mic_goes_on(void);

/* Keys, and a sign of life for the Bluetooth side */
static void look_after(uint32_t ms)
{
	uint32_t now, i;
	int k;

	if (l)
		l->beat = NOW;
	nk->wait(ms);
	while ((k = nk->key()) >= 0) {
		if (k == K_END || !l || !l->open) {
			if (k == K_END || k == K_BACK || k == K_RSOFT)
				stop = 1;
			continue;
		}
		note_key(k);
		down |= 1u << k;
	}
	now = nk->held();
	for (i = 0; i < 28; i++)
		if (down >> i & 1 && !(now >> i & 1)) {
			down &= ~(1u << i);
			if (l && l->open)
				note_key(0x80 | i);
		}
	sound_goes_on();
	mic_goes_on();
	if (l && road) {
		if (l->lent) {
			way_in = road(nk, l, ring, (const uint32_t *)__start);
		} else {                /* the phone has taken the memory back, with the road in it */
			if (way_in)
				l->open = 0;
			way_in = 0;
			road = 0;
		}
	}
	shown = NOW;
}

static int over(void) { return stop || !l->open || l->sessions != session; }

static uint32_t get(void)
{
	uint32_t b;

	while (l->in == l->out) {
		if (over())
			return 0;
		look_after(5);
	}
	b = (way_in ? way_in : ring)[l->out % RING];
	if (!(++l->out % 512)) {        /* also while a lot is coming in */
		sound_goes_on();
		mic_goes_on();
	}
	return b;
}

static uint32_t get2(void) { uint32_t a = get(); return a | get() << 8; }

/* Whole pictures. A new picture is put together in 'back', out of sight; 'E' shows it in one
 * go. 'front' is what the screen shows, without the pointer, so that the pointer can move
 * while the next picture still comes in. Both are in memory that the phone lends its apps
 * (see the Game Boy player). It can take that back when another screen is in front. */
enum { SOUND = 0x10000, AGAIN = 0x8000 };        /* bytes, see 'Sound' */
enum { DOTS = WIDE * PAGE, PICTURES = 4 * DOTS + 8 + 512,
       PACKED = 0x2000, FILM_ROOM = 0x2000, ROAD_ROOM = 0x4C00, NEED = PICTURES + SOUND + AGAIN + PACKED + FILM_ROOM + ROAD_ROOM, KEEP_FREE = 0x40000, OURS_1 = 0x42574B4E, OURS_2 = 0x4C4F4F50 };
#define phone_alloc   ((uint8_t *(*)(uint32_t size, uint32_t top, uint32_t taken))0xF02C62D9u)
#define phone_free    ((void (*)(void *))0xF02C6631u)
#define phone_largest ((uint32_t (*)(void))0xF02BB641u)
#define PHONE_LIST    (*(uint32_t *volatile *)0xF00D8F6Cu)      /* mark, next, taken, start, .. */
#define PHONE_MARK    0xCACACACAu

static uint32_t left, top, right, bottom;       /* the part of 'back' that differs from 'front' */
static uint8_t room_for_sound;
static uint32_t px, py;                         /* the pointer; px >= WIDE = none */

#define BACK  ((uint16_t *)(l->lent + 8))
#define FRONT (BACK + DOTS)
#define ROW_ABOVE (FRONT + DOTS)

/* Also what an earlier run left behind when it was ended without a word */
static void give_back(void)
{
	uint32_t *b, n;

	for (n = 0, b = PHONE_LIST; b && b[0] == PHONE_MARK && n < 200; n++) {
		uint32_t *next = (uint32_t *)b[1];

		if (b[8] == OURS_1 && b[9] == OURS_2)
			phone_free(b + 8);
		b = next;
	}
	if (l)
		l->lent = 0;
}

/* Photos and films come packed, see film.c. What unpacks them stands on the card, WEB\FILM.BIN, and
 * runs in the lent memory: PACKED bytes for what comes, then its own work, then its code. */
typedef int film_code(const uint8_t *in, uint32_t n, uint32_t q, uint16_t *back, uint32_t rows, void *work);
#define PACK_IN   (l->lent + PICTURES + SOUND + AGAIN)
#define FILM_WORK (PACK_IN + PACKED)
#define FILM_CODE ((uint8_t *)(((uint32_t)FILM_WORK + 0x800 + 31) & ~31u))
#define ROAD_CODE (PACK_IN + PACKED + FILM_ROOM)
static uint8_t film_there;

/* Both files: a word with its name, the bytes of code and of memory, the code. The card may list them in any order. */
static int load(uint32_t name, uint8_t *to, uint32_t room)
{
	struct nk_file f;
	uint32_t i, n, *w = (uint32_t *)to;

	for (i = 0; room_for_sound && nk->find(&f, "WEB", "BIN", i); i++) {
		if (f.size + 512 > room)
			continue;
		for (n = 0; n < f.size && nk->read(&f, to + n) > 0; n += 512)
			;
		if (n < f.size || w[0] != name)
			continue;
		for (n = f.size; n < room; n += 4)
			w[n / 4] = 0;   /* its variables; also what the last block had behind the code */
		CLEAN = 0x13;
		return 1;
	}
	return 0;
}

static void load_film(void)
{
	film_there = load(0x4D4C4946, FILM_CODE + 20, FILM_ROOM - 0x840);
	road = load(0x44414F52, ROAD_CODE, ROAD_ROOM) ? (road_code *)(ROAD_CODE + 13) : 0;
}

static void changed(uint32_t x, uint32_t y, uint32_t w, uint32_t h);

static void film(void)
{
	uint32_t q = get(), n = get2(), i;

	for (i = 0; i < n && !over(); i++) {
		uint32_t b = get();

		if (l->lent && i < PACKED)
			PACK_IN[i] = b;
	}
	if (over() || !l->lent || !film_there || n > PACKED)
		return;
	if (((film_code *)(FILM_CODE + 32))(PACK_IN, n, q, BACK, ROWS, FILM_WORK))
		for (i = 0; i < 30; i++)
			if (PACK_IN[1 + i / 8] >> i % 8 & 1)
				changed(i % 15 * 16, (PACK_IN[0] + i / 15) * 16, 16, 16);
	look_after(1);
}

static int borrow(void)
{
	uint32_t i, *p, all = phone_largest();

	if (l->lent)
		return 1;
	if (all < PICTURES + KEEP_FREE)
		return 0;
	room_for_sound = all >= NEED + KEEP_FREE;
	p = (uint32_t *)phone_alloc(room_for_sound ? NEED : PICTURES, 0, (uint32_t)l + LINK_TAKEN | 1);
	if (!p)
		return 0;
	p[0] = OURS_1;
	p[1] = OURS_2;
	for (i = 2; i < DOTS + 2; i++)
		p[i] = nk->look[L_BACK] * 0x10001u;
	l->lent = (uint8_t *)p;
	load_film();
	ANSWERS[A_KIND] = (ANSWERS[A_KIND] & ~1u) + (1 << 5) | film_there;                     /* the PC has to send everything */
	left = top = 1000;
	right = bottom = 0;
	px = WIDE;
	return 1;
}

/* Sound. The phone plays a wave file from memory, 16000 numbers a second. We tell it that the
 * file is hours long, but it is a ring of SOUND bytes that we fill while it plays. The phone
 * notes where the file is and how far it has read (it reads about a second ahead); each time it
 * passes the end of the ring, we set the beginning of the file SOUND bytes back. The first AGAIN
 * bytes stand after the end once more, for what it reads before we get to that. What was read
 * becomes silence, so late sound is a gap and not an echo. The size it notes is only as far as
 * our memory goes: when nobody looks after it any more, a call for example, the sound ends. */
#define SND           (l->lent + PICTURES)
#define play_memory   ((int (*)(const void *, uint32_t, uint32_t kind, uint32_t once, uint32_t, uint32_t, uint32_t volume, uint32_t way))0x103CAFADu)
#define play_stop     ((void (*)(void))0x1038A45Du)
#define SOUND_STATE   (*(volatile uint8_t *)0xF015B5F3u)   /* 1 plays, 2 waits, 3 and 4 record */
#define PLAYER_STATE  (*(volatile uint8_t *)0xF00F2731u)
#define radio_plays   ((int (*)(void))0x1039E585u)
#define calls_now     ((int (*)(uint32_t, uint32_t, uint32_t))0x103A5A31u)
#define VOLUME_LEVEL  (*(volatile uint8_t *)0xF0157E20u)       /* 0 to 7 */
#define SOUND_MODE    (*(volatile uint8_t *)0xF0157E08u)       /* 2 silent, 3 vibrate */
enum { WAVE_KIND = 0x10, HEADER = 44, SECOND = 32768 };

static uint32_t write_at, clean_to, heard, began, moved, last_at;
static uint8_t playing;
/* In a call the sound has to be there soon. The phone always reads about 32 KB ahead, so the same
 * sound in a fatter form (two channels: twice the bytes) is heard after 0.7 seconds instead of 1.5.
 * Fatter still, and the ring would be too short for a phone that is drawing a picture. 2 = the phone did not play that. */
static uint8_t quick, fat;                      /* what the PC wants; how the sound that plays now is made */
#define light_on ((void (*)(uint32_t))0x103A5C11u)

/* With the light off the phone lets this app wait, and then nothing is heard any more. */
static void stay_awake(void)
{
	static uint32_t lit;

	if (NOW - lit > 4 * 32768) {
		lit = NOW;
		light_on(1);
	}
}

static void sample(uint32_t at, int v)
{
	at %= SOUND;
	*(int16_t *)(SND + at) = v;
	if (at < AGAIN)
		*(int16_t *)(SND + SOUND + at) = v;
}

static void sound_stop(void)
{
	uint32_t *w = l->wave;

	if (!playing)
		return;
	playing = 0;
	l->wave = 0;
	began = NOW;
	if (w && w[WAVE_SIZE] != l->wave_size)
		return;                 /* it ended by itself; what plays now is not ours */
	if (w)
		w[WAVE_SIZE] = w[WAVE_AT];      /* it reads no more of our memory */
	play_stop();
}

static void sound_start(void)
{
	static const uint32_t head[] = { 0x46464952, WAVE_LONG - 8, 0x45564157, 0x20746D66, 16, 0x10001, 16000, 32000,
	                                 0x100002, 0x61746164, WAVE_LONG - HEADER };
	uint32_t i;

	/* the phone's own sounds go first; after a failure, not again at once */
	if (!l->lent || !room_for_sound || SOUND_STATE || PLAYER_STATE == 1 || radio_plays() || calls_now(15, 0x7FFF, 0) > 0 || (began && NOW - began < (quick == 1 ? SECOND / 4 : 2 * SECOND)))
		return;
	for (i = 0; i < SOUND + AGAIN; i += 4)
		*(uint32_t *)(SND + i) = i < HEADER ? head[i / 4] : 0;
	fat = quick == 1;
	if (fat) {
		((uint16_t *)SND)[11] = 2;              /* channels, bytes a second, bytes a step */
		((uint32_t *)SND)[7] = 64000;
		((uint16_t *)SND)[16] = 4;
	}
	l->wave = 0;
	began = NOW | 1;
	clean_to = 0;
	write_at = HEADER + (fat ? 0xB000 : 0xC000);
	moved = NOW;
	last_at = 0;
	playing = play_memory(SND, WAVE_LONG, WAVE_KIND, 2, 0, 0, 6, 6) == 0;
}

static int is_wave(const uint32_t *w)
{
	return w[WAVE_FROM] == (uint32_t)SND && w[WAVE_SIZE] == WAVE_LONG && w[WAVE_AT] - HEADER < 8 * SOUND;
}

static void sound_goes_on(void)
{
	static uint32_t *known, searched;
	uint32_t *w, at;

	if (!playing)
		return;
	if (!l->lent || NOW - heard > 5 * SECOND) {
		sound_stop();
		return;
	}
	w = l->wave;
	if (!w) {               /* where is the phone's note of it? */
		if (NOW - began < SECOND / 8 || NOW - searched < SECOND / 8)
			return;
		if (!SOUND_STATE) {             /* refused */
			playing = 0;
			began = NOW;
			return;
		}
		w = known;              /* mostly where it was the last time */
		if (!w || !is_wave(w))
			for (w = (uint32_t *)0x10000; w < (uint32_t *)0x3FFFE0 && !is_wave(w); w++)
				;
		searched = NOW;
		if (w == (uint32_t *)0x3FFFE0) {
			if (NOW - began > SECOND)
				sound_stop();
			return;
		}
		l->wave_size = WAVE_LONG;
		l->wave = known = w;
	}
	at = w[WAVE_AT];
	if (w[WAVE_SIZE] != l->wave_size || (uint32_t)SND - w[WAVE_FROM] & SOUND - 1 || at >= l->wave_size) {
		playing = 0;            /* the phone has ended it, for a call perhaps */
		l->wave = 0;
		began = NOW;
		return;
	}
	if (at != last_at) {
		last_at = at;
		moved = NOW;
	} else if (fat && NOW - moved > SECOND) {
		sound_stop();
		if (l->mic == 3)
			l->mic = 4;
		quick = 2;                      /* so from now on in the usual form */
		began = 0;
		return;
	}
	stay_awake();
	w[WAVE_FROM] = (uint32_t)SND - at / SOUND * SOUND;
	l->wave_size = w[WAVE_SIZE] = at / SOUND * SOUND + SOUND + AGAIN;
	for (; clean_to < at; clean_to += 2)
		sample(clean_to, 0);
}

/* A piece of sound: IMA ADPCM, two numbers in a byte, the lower half first */
static void sound(void)
{
	static const uint8_t loud[] = { 0, 1, 2, 4, 6, 9, 12, 16 };
	static const int8_t turn[] = { -1, -1, -1, -1, 2, 4, 6, 8 };
	static const uint16_t steps[] = {
		7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107,
		118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
		1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894,
		6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767 };
	uint32_t n = get2(), at, k, b, volume;
	int v = (int16_t)get2(), i = get(), d;

	if (over() || i > 88)
		return;
	heard = NOW;
	if (!playing)
		sound_start();
	at = l->wave ? l->wave[WAVE_AT] : 0;
	if (write_at < at + 2048)
		write_at = at + (fat ? 0x3800 : 0x3000) & ~3u;   /* it came late: a gap, then on */
	volume = SOUND_MODE == 2 || SOUND_MODE == 3 ? 0 : loud[VOLUME_LEVEL & 7];
	while (n--) {
		b = get();
		if (over())
			return;
		for (k = 0; k < 2; k++, b >>= 4) {
			d = (steps[i] * (2 * (b & 7) + 1)) >> 3;
			v += b & 8 ? -d : d;
			v = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
			i += turn[b & 7];
			i = i < 0 ? 0 : i > 88 ? 88 : i;
			if (playing && l->lent && write_at < at + SOUND - 4096) {
				for (d = fat ? 2 : 1; d; d--, write_at += 2)
					sample(write_at, v * (int)volume >> 4);
			}
		}
	}
}

/* The microphone. The phone records into APPS\VOICE.WAV as ever (IMA ADPCM, 16000 numbers a
 * second, 8 KB a second). We take the same numbers from the ring where it collects them before
 * they go to the card, so the PC hears them at once. The first REC_HEAD words are the file's head. */
#define REC_BUFFER (*(volatile uint32_t *)0xF00C7574u)
#define REC_SIZE   (*(volatile uint32_t *)0xF00C7578u)          /* in words of two bytes, like the next */
#define REC_AT     (*(volatile uint32_t *)0xF00C757Cu)
enum { REC_HEAD = 30 };
static uint32_t mic_at;

static void mic_goes_on(void)
{
	uint32_t at, size;

	if (!l || l->mic != 1)
		return;
	if (nk->mic(MIC_BUSY) != 1) {
		l->mic = 2;
		return;
	}
	stay_awake();
	at = REC_AT;
	size = REC_SIZE;
	if (!REC_BUFFER || size > 0x10000 || at > size)
		return;
	if (at == size)
		at = 0;
	while (mic_at != at && l->up_in - l->up_out < UP - 1) {
		uint32_t v = ((volatile uint16_t *)REC_BUFFER)[mic_at];

		up[l->up_in % UP] = v;
		up[(l->up_in + 1) % UP] = v >> 8;
		l->up_in += 2;
		if (++mic_at >= size)
			mic_at = 0;
	}
}

/* 1 = record; 2 = not now: in a call, the other one speaks and is heard; 0 = the end */
static void mic(uint32_t on)
{
	if (l->mic == 1)
		nk->mic(MIC_OFF);
	l->mic = 0;
	if (on == 2) {
		if (!quick)
			quick = 1;
		l->mic = quick == 1 ? 3 : 4;
		if (!playing)
			began = 0;
		return;
	}
	quick &= 2;
	if (!on)
		return;
	sound_stop();
	l->up_out = l->up_in;
	mic_at = REC_HEAD;
	l->mic = nk->mic(MIC_ON) == 1 ? 1 : 2;
}

static void changed(uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
	if (x < left) left = x;
	if (y < top) top = y;
	if (x + w > right) right = x + w;
	if (y + h > bottom) bottom = y + h;
}

static void blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
	const uint16_t *p = FRONT + y * WIDE + x;

	nk->window(x, y + ABOVE, w, h);
	for (; h--; p += WIDE)
		nk->row(p, w);
}

/* Two bits for each dot, from the left: 1 = black, 2 = white */
static const uint32_t arrow[] = { 0x1, 0x5, 0x19, 0x69, 0x1A9, 0x6A9, 0x1AA9, 0x6AA9, 0x1AAA9, 0x6AAA9, 0x55AA9, 0x1A69, 0x6919, 0x6905, 0x1401 };
enum { ARROW_W = 10, ARROW_H = 15 };

static void pointer(int on)
{
	uint32_t w, h, x, y, x0 = px, y0 = py, x1, y1;

	if (px >= WIDE || py >= ROWS)
		return;
	w = way ? ARROW_H : ARROW_W;
	h = way ? ARROW_W : ARROW_H;
	x1 = px + w;
	y1 = py + h;
	if (way == 1) {                 /* the tip is always at px, py */
		x1 = px + 1;
		x0 = x1 < w ? 0 : x1 - w;
	} else if (way == 2) {
		y1 = py + 1;
		y0 = y1 < h ? 0 : y1 - h;
	}
	if (x1 > WIDE)
		x1 = WIDE;
	if (y1 > ROWS)
		y1 = ROWS;
	if (!on) {
		blit(x0, y0, x1 - x0, y1 - y0);
		return;
	}
	nk->window(x0, y0 + ABOVE, x1 - x0, y1 - y0);
	for (y = y0; y < y1; y++)
		for (x = x0; x < x1; x++) {
			uint32_t i = way == 1 ? y - py : way ? py - y : x - px, j = way == 1 ? px - x : way ? x - px : y - py;
			uint32_t k = arrow[j] >> 2 * i & 3;

			nk->pixel(k == 1 ? 0 : k ? 0xFFFF : FRONT[y * WIDE + x]);
		}
}

/* The new picture is complete */
static void present(void)
{
	uint32_t x, y;

	if (!l->lent || left >= right || top >= bottom)
		return;
	for (y = top; y < bottom; y++)
		for (x = left; x < right; x++)
			FRONT[y * WIDE + x] = BACK[y * WIDE + x];
	blit(left, top, right - left, bottom - top);
	left = top = 1000;
	right = bottom = 0;
	pointer(1);
}

static void move(uint32_t y, uint32_t h, int n)
{
	uint32_t by = n < 0 ? -n : n, i;
	uint16_t *a, *b;

	if (!l->lent || y + h > ROWS || by >= h)
		return;
	changed(0, y, WIDE, h);
	a = BACK + y * WIDE;
	b = a + by * WIDE;
	i = (h - by) * WIDE;
	if (n > 0)
		while (i--)
			*a++ = *b++;
	else
		while (i--)
			b[i] = a[i];
}

/* A piece of the page, see PROTOCOL.md. two = 2: every dot stands for two by two. */
static void picture(uint32_t two)
{
	uint32_t x = get2(), y = get2(), w = get2(), h = get2(), i = 0, j = 0, n, c = 0, b, up;
	uint16_t *above;

	if (over() || !w || !h || x + w > WIDE || y + h > ROWS)
		return;
	if (l->lent)
		changed(x, y, w, h);
	w /= two;
	h /= two;
	for (n = 0; n < WIDE && l->lent; n++)
		ROW_ABOVE[n] = 0;
	for (n = 0; n < 64; n++)
		seen[n] = 0;
	while (j < h) {
		uint16_t *p;

		b = get();
		n = 1;
		up = 0;
		if (over())
			return;
		if (b < 0x40) {
			c = seen[b];
		} else if (b < 0x80) {
			c = ((c >> 11) + (b >> 4 & 3) - 2 & 31) << 11 | ((c >> 5) + ((b >> 2 & 3) - 2) * 2 & 63) << 5 |
			    ((c + (b & 3) - 2) & 31);
		} else if (b < 0xC0) {
			n = (b & 63) + 1;
		} else if (b < 0xE0) {
			n = (b & 31) + 1;
			up = 1;
		} else if (b < 0xF0) {
			n = ((b & 15) << 8 | get()) + 33;
			up = 1;
		} else if (b == 0xF0) {
			c = get2();
		} else {
			n = ((b & 7) << 8 | get()) + 65;
		}
		if (over())
			return;
		p = l->lent ? BACK + (y + j * two) * WIDE + x : 0;
		above = ROW_ABOVE;
		while (n-- && j < h) {
			if (p) {
				if (up)
					c = above[i];
				above[i] = c;
				if (two == 2) {
					uint16_t *q = p + 2 * i;

					q[0] = q[1] = q[WIDE] = q[WIDE + 1] = c;
				} else {
					p[i] = c;
				}
			}
			if (++i == w) {
				i = 0;
				j++;
				if (p)
					p += two * WIDE;
			}
		}
		seen[(c ^ c >> 6 ^ c >> 11) & 63] = c;
		if (NOW - shown > 32768 / 12)
			look_after(5);
	}
}

/* A text on the strip at the top (row 0) or at the bottom */
static void line(void)
{
	uint32_t where = get(), n = get(), i, k = 0, y = where == 0 ? 0 : BAR, w;
	const uint16_t *c = nk->look;

	for (i = 0; i < n; i++) {
		uint32_t b = get();

		if (k < sizeof(words) - 1)
			words[k++] = b < 32 || b > 126 ? '?' : b;
	}
	words[k] = 0;
	while (k && nk->width(1, words) > (where < 2 ? 228 : 110))
		words[--k] = 0;
	w = nk->width(1, words);
	if (where < 2) {
		nk->box(0, y, 240, 24, 0, c[L_PANEL], c[L_PANEL]);
		nk->put(1, 6, y + 4, words, c[L_TEXT], c[L_PANEL]);
	} else {
		nk->put(1, where == 2 ? 6 : 234 - w, y + 4, words, c[L_TEXT], c[L_PANEL]);
	}
}

static void middle(uint32_t y, const char *t, uint32_t font, uint32_t colour)
{
	nk->put(font, (240 - nk->width(font, t)) / 2, y, t, nk->look[colour], nk->look[L_BACK]);
}

static void row(uint32_t y, const char *t, uint32_t colour)
{
	const uint16_t *c = nk->look;

	nk->box(0, y, 240, 24, 0, c[L_BACK], c[L_BACK]);
	middle(y, t, 1, colour);
}

static void waiting(void)
{
	const uint16_t *c = nk->look;

	nk->box(0, 0, 240, 320, 0, c[L_BACK], c[L_BACK]);
	middle(60, TITLE, 0, L_TEXT);
	middle(290, "Back = close", 1, L_QUIET);
	told = ~0u;
}

/* The phone's own sign that Bluetooth runs, and that its list of timers is there. Without
 * that, start_timer() would stop the whole phone. */
static int bluetooth_on(void)
{
	uint32_t p = *(volatile uint32_t *)0xF008B1FCu;

	return p - 0xF0000000u < 0x3FFF00u && ((volatile uint8_t *)p)[0x18] == 1 && *(volatile uint32_t *)0xF00DB0D8u;
}

/* What is going on, while there is no connection. The small line is for finding faults. */
static void tell(void)
{
	uint32_t n = *(volatile uint16_t *)0xF0166438u, on = bluetooth_on(), now;
	char *t = words;

	now = !on ? 1 : !n ? 2 : !l ? 3 : 4 | l->why << 4 | l->code << 8 | l->who << 16 | (l->state != C_REST) << 24;
	if (now == told)
		return;
	if (told == ~0u || (now & 15) != (told & 15)) {
		row(120, !on ? "Bluetooth is off" : !n ? "Pair the PC first" : "Calling the PC ...", L_ACCENT);
		row(160, !on ? "Switch it on, then" : !n ? "Bluetooth, on the PC" : "On the PC, open START", L_QUIET);
		row(184, !on ? "open " TITLE " again" : !n ? "and on this phone" : "in the internet folder", L_QUIET);
	}
	told = now;
	if (now & 4) {
		*t++ = 'a' + (l->who & 15);
		*t++ = '0' + l->why;
		*t++ = '-';
		*t++ = "0123456789abcdef"[l->code >> 4];
		*t++ = "0123456789abcdef"[l->code & 15];
	}
	*t = 0;
	row(236, words, L_QUIET);
}

__attribute__((target("arm"), noinline)) static uint32_t quiet(uint32_t on)
{
	uint32_t old;

	__asm__ volatile("mrs %0, cpsr" : "=r"(old));
	__asm__ volatile("msr cpsr_c, %0" : : "r"(on ? old | 0xC0 : old & ~0xC0u));
	return old;
}

/* Has our function called in the Bluetooth task. The phone's own start_timer() stops the phone
 * when interrupts are off, and it may only be called from the Bluetooth task itself. So the timer
 * goes on the list here, in one go, and a message wakes that task, which looks at its timers. */
#define TIMERS     ((volatile uint32_t *)0xF00DB0D8u)
#define new_message ((uint16_t *(*)(uint32_t))0x10034F1F)
#define send_message ((void (*)(void *))0x100352D5)
enum { MENUS = 0x91, BLUETOOTH = 0xCA, LOOK_AGAIN = 0x3EDF };   /* the phone's numbers for its tasks */

static void first_tick(volatile uint32_t *t)
{
	volatile uint32_t *q;
	uint32_t old = quiet(1), n = 0;
	uint16_t *m;

	for (q = (volatile uint32_t *)TIMERS[0]; q != TIMERS && q != t && n < 64; n++)
		q = (volatile uint32_t *)q[0];
	if (q == TIMERS) {
		t[4] = t[5] = 0;                /* due at once */
		t[0] = (uint32_t)TIMERS;
		t[1] = TIMERS[1];
		*(volatile uint32_t *)TIMERS[1] = (uint32_t)t;
		TIMERS[1] = (uint32_t)t;
	}
	if (!(old & 0x80))
		quiet(0);
	m = new_message(MENUS);         /* each task has only one; this app runs in the menus' task */
	m[0] = MENUS;
	m[1] = BLUETOOTH;
	m[2] = 0x9F;
	m[3] = LOOK_AGAIN;
	m[4] = m[5] = m[6] = m[7] = 0;
	send_message(m);
}

/* Puts our function where the phone keeps its own for this channel, and starts the calls. */
static void hook(const uint32_t *area)
{
	uint8_t *ch, *to, *more;
	uint32_t f = 0, i, old;

	if (!bluetooth_on())
		return;
	ch = LISTENING;
	if ((uint32_t)ch - 0xF0000000u > 0x3FFF00u || (uint32_t)ch & 3)
		ch = 0;
	else
		f = *(volatile uint32_t *)(ch + 8);
	if (!l && f - 0xF0000000u < 0x3FFF00u && ((struct link *)((f & ~1u) - LINK_ENTRY))->magic == LINK_MAGIC)
		l = (struct link *)((f & ~1u) - LINK_ENTRY), l->lent = 0;   /* still there from the last time */
	if (!l) {
		to = get_memory(LINK_SIZE, 0, 0, 0);
		if ((uint32_t)to - 0xF0000000u > 0x3FF000u || (uint32_t)to & 3)
			return;
		more = get_memory(MORE, 0, 0, 0);
		if ((uint32_t)more - 0xF0000000u > 0x3FF000u || (uint32_t)more & 3)
			return;
		for (i = 0; i < MORE; i++)
			more[i] = 0;
		for (i = 0; i < LINK_SIZE; i++)
			to[i] = link_code[i];
		CLEAN = 0x13;
		l = (struct link *)to;
		l->chan = (uint32_t *)more;
	}
	if (!l->alive || l->ring != ring) {
		old = quiet(1);
		l->ring = ring;
		l->up = up;
		l->up_out = l->up_in;
		l->mic = 0;
		l->area = area;
		for (i = 0; i < 4; i++)
			l->first[i] = area[i];
		for (i = 0; i < 16; i++)
			ANSWERS[A_LOOK + i] = ((const uint8_t *)nk->look)[i];
		ANSWERS[A_KIND] = (ANSWERS[A_KIND] & 0xE0) | (SITE & 3) << 3 | 6;     /* see PROTOCOL.md */
		ANSWERS[A_END] = 0x5A | SITE >> 2;
		l->beat = NOW;
		l->alive = 1;
		if (!(old & 0x80))
			quiet(0);
	}
	if (f == PHONES_OWN)
		*(volatile uint32_t *)(ch + 8) = (uint32_t)l + LINK_ENTRY | 1;
	if (!l->ticked || NOW - l->ticked > 5 * 32768) {        /* not running, or Bluetooth was off */
		l->fresh = l->ticked != 0;
		l->ticked = NOW | 1;
		l->timer[2] = 0;
		l->timer[3] = (uint32_t)l + LINK_TICK | 1;
		first_tick(l->timer);
	}
}

__attribute__((section(".text.app"))) void app(const struct nk *k)
{
	const uint32_t *area;
	uint32_t t = 0, short_of;

	area = (const uint32_t *)__start;
	nk = k;
	l = 0;
	stop = playing = 0;
	road = 0;
	way_in = 0;
	began = quick = 0;
	down = shown = 0;
	give_back();
	waiting();
	while (!stop) {
		if (!t--) {
			if (!way_in)
				hook(area);
			if (l)
				borrow();
			t = 20;
		}
		if (!l || !l->open) {
			if (way_in)
				told = ~0u;
			else
				tell();
			look_after(50);
			continue;
		}
		session = l->sessions;
		l->out = l->start;
		down = 0;
		px = WIDE;
		way = 0;
		left = top = 1000;
		right = bottom = 0;
		short_of = 0;
		while (!over()) {
			if (!borrow() && !short_of) {
				short_of = 1;
				row(140, "The phone needs its memory", L_WARNING);
				row(164, "Close Music or the camera", L_QUIET);
			}
			switch (get()) {
			case 'R': picture(1); break;
			case 'H': picture(2); break;
			case 'L': line(); break;
			case 'S': {
				uint32_t y = get2(), h = get2();
				int n = (int16_t)get2();

				if (!over())
					move(y, h, n);
				break;
			}
			case 'P': {
				uint32_t x = get(), y = get2();

				if (over() || !l->lent)
					break;
				pointer(0);
				px = x;
				py = y;
				pointer(1);
				look_after(5);
				break;
			}
			case 'J': film(); break;
			case 'E':
				present();
				look_after(5);
				break;
			case 'A': sound(); break;
			case 'F':
				way = get();            /* now the PC sends the whole picture again */
				px = WIDE;
				left = top = 1000;
				right = bottom = 0;
				break;
			case 'M': mic(get()); break;
			case 'X': stop = 1; break;
			}
		}
		mic(0);
		sound_stop();
		if (!stop)
			waiting();
		t = 0;
	}
	if (road && l->lent)
		road(nk, l, ring, 0);
	give_back();
	/* tick() closes what is open; it needs no more than this app's last moments */
	if (l)
		l->alive = 0;
}
