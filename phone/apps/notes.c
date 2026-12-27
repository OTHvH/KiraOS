/*
 * Notes. One press per letter: the word lists in APPS\WORDS (made by
 * make_words.py) give the words that fit the keys. Hold the green key and speak:
 * words it was taught are written into the note.
 *
 * Every note is one record of load_at(), from FIRST on. The places before are
 * the taught words (ear.h). The red key closes an app at once, so a note is saved
 * each time the keys rest for a moment.
 */
#include "ui.h"

enum { WORD_ROOM = 16 };

/* A record of the word list: the places of the records after keys 2 to 9, and
 * the best words for the keys so far */
struct step {
	uint32_t next[8];
	char word[6][WORD_ROOM];
};
#include "ear.h"

enum { GREEN = 0x2CCA, NOTES = 24, FIRST = 224, SIZE = 480, LINES = 8, TOP = 48, STEP = 21, WIDE = 212,
       KEYS = 15, TAP = 4, BAR = 226, TALK = 223, SHOWN = 9 };

/* Kept with the app. The first version of Notes had its four notes in there too. */
struct kept {
	uint8_t version, now, big, way;         /* way: the language, + TAP for letter tapping */
	char text[4][119];
};
#define all_kept ((struct kept *)buf)
static struct { uint8_t version, now, big, way; } s __attribute__((aligned(4)));

static struct { uint8_t used, spare[3]; char text[SIZE]; } note;
static uint32_t now, cur, dirty;        /* the place of the note, of the cursor */
static char list_name[13];

static const char letters[10][10] = {
	" ", "", "abc", "def", "ghi", "jkl", "mno", "pqrs", "tuv", "wxyz" };

#define sector raw.step
static struct nk_file list, nexts;
static uint32_t trail[KEYS + 1], keys, chosen;  /* the word being typed */
static uint32_t have;                   /* the list is there */
static uint32_t old;                    /* letters of it that are in the note now */
static uint32_t spoken;                 /* letters that the voice wrote just now */
static uint8_t wide[96];
static char offer[6][WORD_ROOM];             /* what is offered now */
static uint32_t offered;
static char after[8][WORD_ROOM];             /* what often comes after the words before */
static uint32_t afters, have_next, phrase;      /* phrase: these are offered now */
static uint8_t typed[KEYS];
static int talk_key;

static uint32_t length(const char *t)
{
	uint32_t n = 0;

	while (t[n])
		n++;
	return n;
}

static void bar(uint32_t y, const char *t, uint32_t colour)
{
	clear(y, 22);
	mid(1, y + 1, t, colour, BACK);
}

/* The names of the two keys below the screen, and of the middle one */
static void below(const char *left, const char *middle, const char *right)
{
	clear(296, 24);
	nk->put(1, 8, 298, left, ACCENT, BACK);
	mid(1, 298, middle, ACCENT, BACK);
	nk->put(1, 232 - nk->width(1, right), 298, right, ACCENT, BACK);
}

static void sign_phone(uint32_t x, uint32_t y, uint32_t colour)
{
	static const uint16_t phone[13] = { 0x0600, 0x0F00, 0x1F00, 0x1F80, 0x1F80, 0x1F00, 0x1E00,
	                                    0x0F18, 0x0FBE, 0x07FF, 0x03FF, 0x01FE, 0x007C };
	uint32_t i, j;

	for (i = 0; i < 13; i++)
		for (j = 0; j < 13; j++)
			if (phone[i] >> (12 - j) & 1)
				nk->box(x + j, y + i, 1, 1, 0, colour, 0);
}

/* The green key, and what holding it does. Green in every look: it is that key. */
static void talk_button(uint32_t x, uint32_t y, const char *t, uint32_t colour)
{
	nk->box(x, y, 22, 22, 11, GREEN, BACK);
	sign_phone(x + 4, y + 4, 0xFFFF);
	nk->put(1, x + 27, y + 2, t, colour, BACK);
}

/* The same place in the title bar while the key is held */
static void talking(uint32_t t)
{
	static const uint8_t high[8] = { 6, 12, 16, 10, 14, 8, 18, 12 };
	uint32_t i;

	nk->box(6, 9, 72, 22, 11, ACCENT, BACK);
	sign_phone(11, 13, ON_ACC);
	for (i = 0; i < 6; i++) {
		uint32_t h = high[(i + t) & 7];

		nk->box(31 + 7 * i, 20 - h / 2, 3, h, 0, ON_ACC, 0);
	}
}

/* ---- the note ---- */

static void keep(void)
{
	if (dirty) {
		note.used = !!note.text[0];
		if (nk->save_at(FIRST + now, &note, sizeof(note)) <= 0)
			bar(275, "Not saved: is the card in?", ACCENT);
		dirty = 0;
	}
}

static void keep_way(void)
{
	uint32_t i;

	if (!nk->load(buf, sizeof(struct kept)))
		for (i = 0; i < sizeof(struct kept); i++)
			buf[i] = 0;
	*(uint32_t *)buf = *(uint32_t *)&s;
	nk->save(buf, sizeof(struct kept));
}

static int open_note(uint32_t n)
{
	uint32_t i;
	int there = nk->load_at(FIRST + n, &note, sizeof(note)) > 0;

	note.text[SIZE - 1] = 0;
	if (!there || !note.used)
		note.text[0] = 0;
	for (i = 0; note.text[i]; i++)
		if ((note.text[i] < 32 && note.text[i] != '\n') || note.text[i] > 126)
			note.text[i] = ' ';
	return there;
}

static void put_in(char c)
{
	char *t = note.text;
	uint32_t n = length(t);

	if (n >= SIZE - 1)
		return;
	for (n++; n > cur; n--)
		t[n] = t[n - 1];
	t[cur++] = c;
	dirty = 1;
}

/* Takes out n letters before the cursor */
static void take_out(uint32_t n)
{
	char *t = note.text;
	uint32_t i;

	if (n > cur)
		n = cur;
	if (!n)
		return;
	cur -= n;
	for (i = cur; (t[i] = t[i + n]); i++)
		;
	dirty = 1;
}

/* A capital after the end of a sentence and on an empty page */
static void capital(void)
{
	uint32_t i = cur;

	while (i && note.text[i - 1] == ' ')
		i--;
	s.big = !i || note.text[i - 1] == '\n' ||
	        (i < cur && (note.text[i - 1] == '.' || note.text[i - 1] == '!' || note.text[i - 1] == '?'));
}

/* Where the line after this one begins */
static uint32_t line_end(uint32_t from)
{
	const char *t = note.text;
	uint32_t i, w = 0, space = 0;

	for (i = from; t[i]; i++) {
		if (t[i] == '\n')
			return i + 1;
		w += wide[t[i] - 32];
		if (w > WIDE || i - from == 63)
			return space ? space : i > from ? i : i + 1;
		if (t[i] == ' ')
			space = i + 1;
	}
	return i;
}

static int last_line(uint32_t from, uint32_t next)
{
	return !note.text[next] && !(next > from && note.text[next - 1] == '\n');
}

static void show(void)
{
	static uint32_t first;                  /* the line on top */
	uint32_t at, next, l, here = 0;

	for (at = 0, l = 0;; at = next, l++) {
		next = line_end(at);
		if (cur >= at)
			here = l;
		if (last_line(at, next))
			break;
	}
	if (here < first)
		first = here;
	if (here >= first + LINES)
		first = here - LINES + 1;
	if (l < LINES)
		first = 0;
	nk->box(6, TOP - 6, 228, LINES * STEP + 10, 12, PANEL, BACK);
	for (at = 0, l = 0;; at = next, l++) {
		next = line_end(at);
		if (l >= first && l < first + LINES) {
			char part[66];
			uint32_t i, y = TOP + (l - first) * STEP, x = 14, a = 14, mark = 14;

			for (i = at; i < next && note.text[i] != '\n'; i++) {
				part[i - at] = note.text[i];
				x += wide[note.text[i] - 32];
				if (old && i + 1 == cur - old)
					a = x;
				if (i + 1 == cur)
					mark = x;
			}
			part[i - at] = 0;
			nk->put(1, 14, y, part, INK, PANEL);
			if (l == here && old && cur - old >= at) {
				uint32_t n = 0;         /* the part that was not typed is paler */

				for (i = cur - old, x = a; i < cur && n < keys; i++) {
					n += part[i - at] != '\'';
					x += wide[part[i - at] - 32];
				}
				nk->put(1, x, y, part + i - at, QUIET, PANEL);
				mark = x;
			} else if (l == here && phrase && mark + nk->width(1, after[chosen]) < 228) {
				nk->put(1, mark + 2, y, after[chosen], QUIET, PANEL);
			}
			if (l == here) {
				if (old && mark > a)
					nk->box(a, y + 18, mark - a, 2, 0, ACCENT, 0);
				nk->box(mark, y + 1, 2, 17, 0, ACCENT, 0);
			}
		}
		if (last_line(at, next))
			break;
	}
}

/* ---- words from the list ---- */

static struct step *look_up(uint32_t record)
{
	struct nk_file f = list;

	nk->skip(&f, 1 + record / 4);
	nk->read(&f, sector);
	return &sector[record & 3];
}

static void open_list(void)
{
	uint32_t i;

	have = 0;
	copy(list_name, "abc");
	if (!(s.way & TAP) && (have = nk->find(&list, "WORDS", "DIC", s.way & 3))) {
		struct nk_file f = list;

		nk->read(&f, sector);
		for (i = 0; i < 12; i++)
			list_name[i] = ((char *)sector)[4 + i];
		have_next = 0;
		for (i = 0; !have_next && nk->find(&nexts, "WORDS", "NXT", i); i++)
			have_next = nexts.name[0] == list.name[0] && nexts.name[1] == list.name[1];
	}
}

static char low(char c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }

static int in_word(char c) { return (low(c) >= 'a' && low(c) <= 'z') || c == '\'' || c == '-'; }

static void copy_word(char *to, const char *from)
{
	uint32_t i;

	for (i = 0; i < WORD_ROOM - 1 && from[i]; i++)
		to[i] = from[i];
	to[i] = 0;
}

static void add_offer(char to[][WORD_ROOM], uint32_t *n, uint32_t most, const char *t)
{
	uint32_t i;

	for (i = 0; i < *n; i++)
		if (same(to[i], t))
			return;
	if (*n < most && t[0])
		copy_word(to[(*n)++], t);
}

/* What comes after this context (see make_next.py): added to after[] */
static void look_after(const char *t, uint32_t n)
{
	struct nk_file f = nexts;
	uint32_t h = 0, i, at_block, p = 0;

	nk->read(&f, buf);
	at_block = *(uint32_t *)(buf + 4) - 1;
	for (i = 0; i < n; i++)
		h = h * 31 + (uint8_t)low(t[i]);
	f = nexts;
	nk->skip(&f, 1 + ((h ^ h >> 15) & at_block));
	if (!nk->read(&f, buf))
		return;
	buf[510] = buf[511] = 0;
	while (p < 510 && buf[p]) {
		const char *c = (char *)buf + p;
		int hit;

		for (i = 0; i < n && c[i] == low(t[i]); i++)
			;
		hit = i == n && !c[i];
		while (buf[p++])
			;
		while (p < 511 && buf[p]) {
			if (hit)
				add_offer(after, &afters, 8, (char *)buf + p);
			while (buf[p++])
				;
		}
		p++;
		if (hit)
			return;
	}
}

/* Looks what could follow the words before the cursor */
static void look_ahead(void)
{
	const char *t = note.text;
	uint32_t end = cur, one, two;

	afters = phrase = chosen = 0;
	if (!have || !have_next || s.way & TAP || in_word(t[cur]) || (cur && in_word(t[cur - 1])))
		return;
	while (end && t[end - 1] == ' ')
		end--;
	for (one = end; one && in_word(t[one - 1]); one--)
		;
	if (one == end) {
		look_after(".", 1);             /* the first word of a sentence */
		return;
	}
	if (one > 1 && t[one - 1] == ' ' && in_word(t[one - 2])) {
		for (two = one - 1; two && in_word(t[two - 1]); two--)
			;
		look_after(t + two, end - two);
	}
	look_after(t + one, end - one);
	phrase = !t[cur] && afters;
}

/* Does this word begin with the keys that were pressed? */
static int fits_keys(const char *w)
{
	static const char key_of[27] = "22233344455566677778889999";
	uint32_t i;

	for (i = 0; i < keys; w++) {
		if (!*w)
			return 0;
		if (low(*w) >= 'a' && low(*w) <= 'z' && key_of[low(*w) - 'a'] != '0' + typed[i++])
			return 0;
	}
	return 1;
}

/* The offered words, the chosen one marked */
static void offers(void)
{
	char (*w)[WORD_ROOM] = keys ? offer : after;
	uint32_t i, x = 10, n = keys ? offered : phrase ? afters : 0;

	clear(TALK, 33);
	for (i = 0; i < n; i++) {
		uint32_t wd = nk->width(1, w[i]);

		if (x + wd > 232) {
			if (i > chosen)
				break;
			clear(TALK, 33);                /* begin a new row with this one */
			x = 10;
		}
		if (i == chosen)
			nk->box(x - 4, BAR, wd + 8, 24, 6, ACCENT, BACK);
		nk->put(1, x, BAR + 2, w[i], i == chosen ? ON_ACC : INK, i == chosen ? ACCENT : BACK);
		x += wd + 12;
	}
}

static void hints(void)
{
	offers();
	if (keys) {
		bar(256, "Right: take it   Down: other", QUIET);
		below("Menu", "Take it", "Signs");
	} else if (spoken) {
		bar(256, "Wrong word? Press Fix", ACCENT);
		below("Fix", "Next line", "Signs");
	} else {
		bar(256, phrase ? "Right: take it   Down: other" : "1  . , ? !      0  space", QUIET);
		below("Menu", "Next line", "Signs");
	}
	bar(275, "#  next line      *  ABC", QUIET);
}

/* The cursor has come to rest somewhere: what could come here? */
static void fresh(void)
{
	look_ahead();
	show();
	hints();
}

static void frame(void)
{
	clear(0, 320);
	mid(0, 4, "Notes", INK, BACK);
	nk->put(1, 232 - nk->width(1, list_name), 14, list_name, QUIET, BACK);
	if (nk->version > 3)
		talk_button(6, 9, "Speak", QUIET);
	fresh();
}

/* Puts the chosen word for the keys so far before the cursor. */
static void suggest(void)
{
	uint32_t i;

	offered = 0;
	if (keys) {
		struct step *r = look_up(trail[keys]);

		for (i = 0; i < afters; i++)    /* first what fits the words before */
			if (fits_keys(after[i]) && offered < 3)
				add_offer(offer, &offered, 6, after[i]);
		for (i = 0; i < 6; i++) {
			r->word[i][WORD_ROOM - 1] = 0;
			add_offer(offer, &offered, 6, r->word[i]);
		}
	}
	if (chosen >= offered)
		chosen = 0;
	take_out(old);
	old = 0;
	for (i = 0; keys && offered && offer[chosen][i]; i++, old++) {
		char c = offer[chosen][i];

		if (length(note.text) >= SIZE - 1)
			break;
		put_in(c - (s.big && !i && c >= 'a' && c <= 'z' ? 32 : 0));
	}
	show();
	hints();
}

static void done(void)
{
	keys = old = chosen = phrase = 0;
}

/* ---- signs ---- */

static const char signs[2][13] = { ".,?!'\"-:;(@)", "+=/%&*#$_<~>" };

static void sign(void)
{
	uint32_t set = 0, i;
	int k;

	for (;;) {
		clear(BAR - 2, 96);
		nk->box(6, 114, 228, 180, 12, BACK, BACK);
		for (i = 0; i < 12; i++) {
			uint32_t line = divide(i, 3), x = 14 + (i - 3 * line) * 72, y = 118 + line * 43;
			char c[2] = { signs[set][i], 0 }, d[2] = { i < 9 ? '1' + i : "*0#"[i - 9], 0 };

			nk->box(x, y, 68, 39, 8, PANEL, BACK);
			nk->put(1, x + 6, y + 10, d, QUIET, PANEL);
			nk->put(0, x + 34, y + 3, c, INK, PANEL);
		}
		below("Back", "", "More");
		k = nk->wait_key();
		if (k == K_RSOFT) {
			set ^= 1;
			continue;
		}
		i = k == K_0 ? 10 : k > K_0 && k <= K_9 ? k - K_0 - 1 : k == K_STAR ? 9 : k == K_HASH ? 11 : 12;
		if (i < 12)
			put_in(signs[set][i]);
		if (i < 12 || leaving(k) || k == K_LSOFT || k == K_OK)
			return;
	}
}

/* ---- typing a word on its own, letter by letter ---- */

static uint8_t ended;                   /* the red key was pressed */
static int waiting = -1;                /* a key that came too early */

static int any_key(void)
{
	int k = waiting;

	waiting = -1;
	return k >= 0 ? k : nk->wait_key();
}

/* Is it held for half a second? */
static int long_press(int k)
{
	uint32_t from = nk->ms();

	while (nk->held() >> k & 1) {
		if (nk->ms() - from > 500)
			return 1;
		nk->wait(20);
		if ((waiting = nk->key()) >= 0)
			return 0;
	}
	return 0;
}

struct tapping { int last; uint32_t turn, time; };

/* The letter for this press. *again: it takes the place of the one before */
static char tap(struct tapping *p, int k, int *again)
{
	const char *set = letters[k - K_0];

	*again = k == p->last && nk->ms() - p->time < 1000;
	if (!*again || !set[++p->turn])
		p->turn = 0;
	p->last = k;
	p->time = nk->ms();
	return set[p->turn];
}

/* Types a word into t, drawn at y. k = the first key, or -1. 0 = nothing typed */
static int type(char *t, uint32_t y, int k)
{
	struct tapping p = { -1, 0, 0 };
	uint32_t n = 0;

	t[0] = 0;
	for (;; k = any_key()) {
		if (k > K_0 + 1 && k <= K_9) {
			int again;
			char c = tap(&p, k, &again);

			n -= again && n;
			if (n < LETTERS - 1)
				t[n++] = c;
		} else if (k == K_BACK || k == K_LSOFT) {
			if (!n)
				return 0;
			n--;
			p.last = -1;
		} else if (k == K_OK && n) {
			return 1;
		}
		t[n] = 0;
		nk->box(14, y, 212, 34, 8, PANEL, BACK);
		nk->box(nk->put(1, 24, y + 8, t, INK, PANEL) + 1, y + 8, 2, 18, 0, ACCENT, 0);
	}
}

/* ---- the voice ---- */

static void say(const char *a, const char *b)
{
	nk->box(6, 106, 228, 116, 12, PANEL, BACK);
	mid(0, 118, a, INK, PANEL);
	mid(1, 166, b, QUIET, PANEL);
}

/* Records for as long as the green key is held, and opens the sound.
 * 0 = nothing useful, and it was said why. */
static int hear(void)
{
	uint32_t from, i, t = 0;

	if (nk->version < 4 || !nk->mic(MIC_ON)) {
		say("No microphone", "The phone is using it.");
		nk->wait(1500);
		return 0;
	}
	say("Speak now", "Let go when you are done");
	from = nk->ms();
	while (nk->held() >> talk_key & 1 && t < 15000 && nk->mic(MIC_BUSY)) {
		nk->wait(40);
		t = nk->ms() - from;
		talking(t >> 7);
		nk->box(24, 200, 8 + (t >> 6) - (t >> 8), 8, 4, nk->look[L_WARNING], PANEL);
	}
	nk->wait(150);
	nk->mic(MIC_OFF);
	nk->forget_keys();
	if (t < 400) {
		say("Hold the key", "Hold green while you speak");
		nk->wait(1800);
		return 0;
	}
	say("One moment", "");
	for (i = 0; nk->find(&file, 0, "WAV", i); i++) {
		file.name[8] = 0;
		if (same(file.name, "VOICE   "))
			break;
	}
	if (file.name[0] == 'V' && start()) {
		level();
		return 1;
	}
	say("No sound", "The recording is empty.");
	nk->wait(1500);
	return 0;
}

static void done_teaching(uint32_t ok)
{
	say(ok ? "Learned" : "Not saved", ok ? "" : "No room, or no card");
	nk->wait(ok ? 700 : 1500);
}

/* Teaches one word: typed once, said three times */
static void teach(void)
{
	char name[LETTERS];
	uint32_t n;
	int k;

	page("New word", "");
	mid(1, 60, "Type the word, then OK.", INK, BACK);
	mid(1, 84, "Same key again: next letter", QUIET, BACK);
	below("Back", "OK", "");
	nk->box(14, 130, 212, 34, 8, PANEL, BACK);
	if (!type(name, 130, -1))
		return;
	for (n = 0; n < 3;) {
		page(name, "");
		mid(1, 60, "Hold the green key,", INK, BACK);
		mid(1, 82, "say this word, let go.", INK, BACK);
		talk_button(50, 136, "Hold and say it", INK);
		{
			static char count[] = "1 of 3";

			count[0] = '1' + n;
			mid(0, 230, count, ACCENT, BACK);
		}
		below("Stop", "", "");
		k = nk->wait_key();
		if (leaving(k) || k == K_LSOFT)
			return;
		talk_key = k;
		if ((k != K_CALL && k != K_SIDE) || !hear())
			continue;
		if (!listen(0)) {
			say("Not heard", "A little louder, please.");
			nk->wait(1500);
			continue;
		}
		k = learn(0, name);
		done_teaching(k);
		if (!k)
			return;
		n++;
	}
}

/* The taught words. Each one is there about three times; the first counts. */
static void my_words(void)
{
	uint8_t *place = buf;                   /* not needed now for sound */
	uint16_t *sums = (uint16_t *)buf + 128;
	uint32_t on = 0, n, i, total = 0, first, again = 1;
	char row[LETTERS];
	int k;

	for (;;) {
		if (again) {                    /* go through all of them once */
			total = again = on = 0;
			for (n = 0; fetch(n) && total < 120; n++) {
				uint32_t sum = 0;

				if (!known.used)
					continue;
				for (i = 0; known.text[i]; i++)
					sum = sum * 31 + (uint8_t)known.text[i];
				for (i = 0; i < total && sums[i] != (uint16_t)sum; i++)
					;
				if (i == total) {
					sums[total] = sum;
					place[total++] = n;
				}
			}
		}
		page("My words", "");
		first = on >= SHOWN ? on - SHOWN + 1 : 0;
		for (i = first; i < total && i < first + SHOWN; i++) {
			uint32_t y = 44 + (i - first) * 27;

			fetch(place[i]);
			if (i == on) {
				nk->box(10, y, 220, 25, 8, ACCENT, BACK);
				copy(row, known.text);
			}
			nk->put(1, 22, y + 4, known.text, i == on ? ON_ACC : INK, i == on ? ACCENT : BACK);
		}
		if (!total) {
			mid(1, 70, "No words yet. Press New,", INK, BACK);
			mid(1, 92, "type a word and say it.", INK, BACK);
			mid(1, 130, "Best with up to 20 words,", QUIET, BACK);
			mid(1, 152, "in any language.", QUIET, BACK);
		}
		below("Back", "New", total ? "Forget" : "");
		k = nk->wait_key();
		if (leaving(k) || k == K_LSOFT)
			return;
		if (k == K_UP)
			on = on ? on - 1 : total - !!total;
		if (k == K_DOWN)
			on = on + 1 < total ? on + 1 : 0;
		if (k == K_OK) {
			teach();
			again = 1;
		}
		if (k == K_RSOFT && total) {
			below("", "Forget it? OK = yes", "");
			if (nk->wait_key() != K_OK)
				continue;
			for (i = 0; fetch(i); i++)
				if (known.used && same(known.text, row)) {
					known.used = 0;
					nk->save_at(i, &known, sizeof(known));
				}
			again = 1;
		}
	}
}

/* The heard words below each other, to change them. 1 = write them */
static int check(void)
{
	uint32_t row = 0, i, w;
	int k;

	for (w = 0; w < words && text[w][0]; w++)
		;
	if (w < words)
		row = w;                        /* the first one it does not know */
	for (;;) {
		uint32_t first = row > 5 ? row - 5 : 0;

		page("I heard", "");
		for (i = first; i < words && i < first + 6; i++) {
			uint32_t y = 44 + (i - first) * 28, on = i == row, back = on ? ACCENT : BACK;

			if (on)
				nk->box(10, y, 220, 26, 8, ACCENT, BACK);
			nk->put(1, 22, y + 4, text[i][0] ? text[i] : "(a new word)", on ? ON_ACC : text[i][0] ? INK : QUIET, back);
		}
		bar(220, "Left, Right: another word", QUIET);
		bar(244, "2 to 9: type the right one", QUIET);
		bar(268, "New words are left out", QUIET);
		below("Back", "Write", "");
		k = any_key();
		if (leaving(k) || k == K_LSOFT)
			return 0;
		if (k == K_OK)
			break;
		if (k == K_UP && row)
			row--;
		if (k == K_DOWN && row + 1 < words)
			row++;
		if (k == K_LEFT || k == K_RIGHT) {
			uint32_t n = pick[row] + (text[row][0] ? k == K_LEFT ? 2 : 1 : 0);

			n = n > 2 ? n - 3 : n;
			if (guess[row][n] == 255)
				n = 0;
			pick[row] = n;
			if (guess[row][n] != 255 && fetch(guess[row][n]) == 1 && known.used) {
				copy(text[row], known.text);
				changed[row] = 1;
			}
		}
		if (k > K_0 + 1 && k <= K_9) {
			below("Delete", "OK", "");
			changed[row] = type(text[row], 44 + (row - first) * 28, k);
		}
	}
	for (w = i = 0; w < words; w++)
		if (changed[w] && text[w][0]) {
			if (!i++)
				say("Learning", "");
			if (!learn(w, text[w])) {
				done_teaching(0);
				break;
			}
			changed[w] = 0;
		}
	return 1;
}

/* Writes the words at the cursor */
static void write_words(void)
{
	uint32_t w, i, from = cur;

	for (w = 0; w < words; w++) {
		if (!text[w][0])
			continue;
		if (cur && note.text[cur - 1] != ' ' && note.text[cur - 1] != '\n')
			put_in(' ');
		capital();
		for (i = 0; text[w][i]; i++) {
			char c = text[w][i];

			put_in(c - (s.big && !i && c >= 'a' && c <= 'z' ? 32 : 0));
		}
		put_in(' ');
	}
	s.big = 0;
	spoken = cur - from;
}

/* How to write by voice; also shown the first time */
static void guide(void)
{
	int k;

	page("Write by voice", "");
	mid(1, 44, "First teach it your words:", ACCENT, BACK);
	mid(1, 66, "type a word, say it 3 times.", INK, BACK);
	mid(1, 98, "Then, in a note:", ACCENT, BACK);
	talk_button(56, 124, "Hold to speak", INK);
	mid(1, 162, "Say the words, with a", INK, BACK);
	mid(1, 184, "short pause after each.", INK, BACK);
	mid(1, 206, "Let go: they are written.", INK, BACK);
	mid(1, 240, "It only knows the words", QUIET, BACK);
	mid(1, 262, "that you taught it.", QUIET, BACK);
	below("Later", "", "Teach now");
	nk->forget_keys();
	do {
		k = nk->wait_key();
		if (k == K_RSOFT || k == K_OK) {
			teach();
			my_words();
			return;
		}
	} while (k != K_LSOFT && !leaving(k));
}

static void speak(void)
{
	uint32_t w;

	for (w = 0; fetch(w) && !known.used; w++)
		;
	if (!fetch(w)) {                        /* nothing taught yet */
		guide();
		return;
	}
	if (!hear())
		return;
	words = 0;
	listen(ALL);
	if (!words) {
		say("Nothing heard", "Speak a little louder.");
		nk->wait(1500);
		return;
	}
	for (w = 0; w < words && text[w][0]; w++)
		;
	if (w == words || check())
		write_words();
}

/* ---- pages ---- */

static void help(void)
{
	static const char lines[11][30] = {
		"One press for each letter. It", "finishes words and phrases.",
		"Right: take it. Down: other", "0: space    1: . , ? !",
		"#: next line    *: capital", "Hold 0 to 9: the number",
		"Arrows: move in the text", "Hold green: speak. It writes",
		"about 20 words you teach it.", "A pause after each word.",
		"It saves by itself." };
	uint32_t i;

	page("The keys", "Back");
	for (i = 0; i < 11; i++)
		mid(1, 44 + i * 22, lines[i], i == 7 || i == 8 || i == 9 ? ACCENT : INK, BACK);
	nk->wait_key();
}

/* A page of choices. Returns the chosen one, or -1 */
static int choose(const char *title, const char (*names)[24], uint32_t n)
{
	uint32_t on = 0, i;
	int k;

	for (;;) {
		page(title, "Select");
		for (i = 0; i < n; i++) {
			if (i == on)
				nk->box(10, 52 + i * 34, 220, 31, 8, ACCENT, BACK);
			nk->number(22, 60 + i * 34, 2, i + 1, 1, ' ', i == on ? ON_ACC : QUIET, i == on ? ACCENT : BACK);
			nk->put(1, 48, 58 + i * 34, names[i], i == on ? ON_ACC : INK, i == on ? ACCENT : BACK);
		}
		k = nk->wait_key();
		if (leaving(k) || k == K_LSOFT)
			return -1;
		if (k == K_UP)
			on = on ? on - 1 : n - 1;
		if (k == K_DOWN)
			on = on + 1 < n ? on + 1 : 0;
		if (k > K_0 && (uint32_t)k <= K_0 + n)
			return k - K_0 - 1;
		if (k == K_OK)
			return on;
	}
}

/* 1 = go to the list of notes */
static int menu(void)
{
	static const char names[6][24] = { "All notes", "Write by voice: words", "Word help: language",
	                                   "Word help: off", "What the keys do", "Delete this note" };
	static const char sure[2][24] = { "No, keep it", "Yes, delete it" };
	int c = choose("Menu", names, 6);

	if (c == 1)
		my_words();
	if (c == 2) {
		s.way = s.way & TAP ? s.way & 3 : (s.way + 1) & 3;
		open_list();
		if (!have) {
			s.way = 0;
			open_list();
		}
	}
	if (c == 3) {
		s.way |= TAP;
		open_list();
	}
	if (c == 2 || c == 3)
		keep_way();
	if (c == 4)
		help();
	if (c == 5 && choose("Delete?", sure, 2) == 1) {
		note.text[0] = 0;
		dirty = 1;
		c = 0;
	}
	return !c;
}

/* The list of notes. Returns the place of the chosen one, -1 = leave */
static int all_notes(void)
{
	static uint8_t place[NOTES];
	uint32_t count = 0, i, on, first, free = NOTES;
	int k;

	for (i = 0; i < NOTES; i++) {
		if (!open_note(i))
			continue;
		if (note.text[0])
			place[count++] = i;
		else if (free == NOTES)
			free = i;
	}
	if (!count && free < NOTES)
		return free;
	for (on = 0;;) {
		page("Notes", "Open");
		first = on >= SHOWN ? on - SHOWN + 1 : 0;
		for (i = first; i <= count && i < first + SHOWN; i++) {
			uint32_t y = 44 + (i - first) * 28, back = i == on ? ACCENT : BACK, j, w = 0, from = 0;

			if (i == on)
				nk->box(10, y, 220, 26, 8, ACCENT, BACK);
			if (i) {
				open_note(place[i - 1]);
				for (from = 0; note.text[from] == '\n'; from++)
					;
				for (j = from; note.text[j] && note.text[j] != '\n' && w < 190; j++)
					w += wide[note.text[j] - 32];
				note.text[j] = 0;
			}
			nk->put(1, 20, y + 4, i ? note.text + from : free < NOTES ? "+ New note" : "All pages are full",
			        i == on ? ON_ACC : i ? INK : ACCENT, back);
		}
		k = nk->wait_key();
		if (leaving(k) || k == K_LSOFT)
			return -1;
		if (k == K_UP)
			on = on ? on - 1 : count;
		if (k == K_DOWN)
			on = on < count ? on + 1 : 0;
		if (k == K_OK && (on || free < NOTES))
			return on ? place[on - 1] : free;
	}
}

/* The four notes of the first version move to places of their own. */
static void bring_over(void)
{
	uint32_t i, j;

	if (nk->load(buf, sizeof(struct kept)))
		*(uint32_t *)&s = *(uint32_t *)buf;
	if (s.version >= 2)
		return;
	if (s.version != 1) {
		*(uint32_t *)&s = 0;
		s.big = 1;
	}
	for (i = 0; s.version && i < 4; i++) {
		all_kept->text[i][118] = 0;
		if (!all_kept->text[i][0] || !open_note(i) || note.text[0])
			continue;
		for (j = 0; (note.text[j] = all_kept->text[i][j]); j++)
			;
		note.used = 1;
		if (nk->save_at(FIRST + i, &note, sizeof(note)) <= 0)
			return;                         /* the next time, then */
	}
	dirty = 0;
	s.version = 2;                          /* the old text stays in there */
	keep_way();
}

static void edit(void)
{
	struct tapping p = { -1, 0, 0 };
	uint32_t i, l, at_line, next_at, len;
	int k, rest = 0;

	cur = length(note.text);
	done();
	spoken = 0;
	capital();
	frame();
	for (;;) {
		char *t = note.text;

		k = waiting;
		waiting = -1;
		if (k < 0)
			k = nk->phone(S_WAIT);
		if (k < 0) {
			if (++rest > 1)
				keep();
			continue;
		}
		rest = 0;
		len = length(t);
		if (have && k > K_0 + 1 && k <= K_9) {
			uint32_t to = keys < KEYS ? look_up(trail[keys])->next[k - K_0 - 2] : 0;

			spoken = 0;
			if (long_press(k)) {
				if (keys)
					suggest();
				done();
				put_in('0' + k - K_0);
				s.big = 0;
				fresh();
				continue;
			}
			if (len >= SIZE - 1)
				continue;
			if (!to) {              /* no such word */
				clear(TALK, 33);
				bar(BAR, "Not in the word help", ACCENT);
				bar(256, "Menu, 4: letter by letter", QUIET);
				continue;
			}
			/* the list has only whole words, so a word is always offered */
			if (!keys)
				look_ahead();
			phrase = 0;
			typed[keys] = k - K_0;
			trail[++keys] = to;
			chosen = 0;
			suggest();
			continue;
		}
		if (keys && (k == K_UP || k == K_DOWN)) {
			chosen = k == K_DOWN ? chosen + 1 : chosen ? chosen - 1 : offered - 1;
			suggest();
			continue;
		}
		if (keys && k == K_BACK) {
			keys--;
			chosen = 0;
			suggest();
			if (!keys)
				fresh();
			continue;
		}
		if (keys) {
			p.last = -1;
			s.big = 0;
			if (k == K_OK || k == K_RIGHT) {        /* takes the word, with a space */
				done();
				put_in(' ');
				fresh();
				continue;
			}
		}
		if (phrase && k == K_DOWN) {
			chosen = chosen + 1 < afters ? chosen + 1 : 0;
			show();
			hints();
			continue;
		}
		if (phrase && k == K_RIGHT) {
			for (i = 0; after[chosen][i]; i++)
				put_in(after[chosen][i] - (s.big && !i && after[chosen][i] >= 'a' ? 32 : 0));
			put_in(' ');
			s.big = 0;
			done();
			fresh();
			continue;
		}
		done();
		if (k == K_LSOFT && spoken) {
			i = spoken;
			spoken = 0;
			if (check()) {
				take_out(i);
				write_words();
			}
			frame();
			continue;
		}
		spoken = 0;
		if (k > K_0 && k <= K_9 && k != K_0 + 1) {
			int again;
			char c = tap(&p, k, &again);

			if (again)
				take_out(1);
			if (s.big && c >= 'a' && c <= 'z')
				c -= 32;
			put_in(c);
			show();
			if (long_press(k)) {
				take_out(1);
				put_in('0' + k - K_0);
				p.last = -1;
			}
			show();
			hints();
			continue;
		}
		if (p.last >= 0)
			s.big = 0;
		p.last = -1;
		if (k == K_LSOFT || k == K_MENU) {
			keep();
			if (menu())
				break;
			frame();
			continue;
		}
		if (k == K_CALL || k == K_SIDE) {
			talk_key = k;
			keep();
			speak();
			frame();
			continue;
		}
		if (k == K_END)
			ended = 1;              /* not into the next note: that takes long */
		if (k == K_END || (k == K_BACK && !len))
			break;
		if (k == K_STAR) {
			s.big ^= 1;
			bar(275, s.big ? "Next letter: ABC" : "Next letter: abc", ACCENT);
			continue;
		}
		if (k == K_BACK) {
			take_out(1);
			show();
			if (long_press(k))
				while (nk->held() >> K_BACK & 1 && cur) {
					take_out(1);
					show();
					nk->wait(60);
				}
		} else if (k == K_LEFT && cur) {
			cur--;
		} else if (k == K_RIGHT && t[cur]) {
			cur++;
		} else if (k == K_UP || k == K_DOWN) {
			uint32_t before = 0, col;

			for (at_line = 0, l = 0;; before = at_line, at_line = next_at, l++) {
				next_at = line_end(at_line);
				if (cur < next_at || last_line(at_line, next_at))
					break;
			}
			col = cur - at_line;
			if (k == K_UP && l) {
				cur = before + col < at_line ? before + col : at_line - 1;
			} else if (k == K_DOWN && !last_line(at_line, next_at)) {
				i = line_end(next_at);
				if (i > next_at && (t[i] || t[i - 1] == '\n'))
					i--;
				cur = next_at + col < i ? next_at + col : i;
			}
		} else if (k == K_OK || k == K_HASH) {
			put_in('\n');
		} else if (k == K_0) {
			put_in(long_press(k) ? '0' : ' ');
		} else if (k == K_0 + 1 || k == K_RSOFT) {
			if (k != K_RSOFT && long_press(k)) {
				put_in('1');
			} else {
				/* ". " after a word that was taken with its space */
				if (cur > 1 && t[cur - 1] == ' ') {
					uint32_t before = cur;

					sign();
					if (cur > before && (t[before] == '.' || t[before] == ',' || t[before] == '?' ||
					                     t[before] == '!' || t[before] == ':' || t[before] == ';')) {
						t[before - 1] = t[before];
						t[before] = ' ';
					}
				} else {
					sign();
				}
				capital();
				frame();
				continue;
			}
		} else {
			continue;
		}
		capital();
		fresh();
	}
	if (dirty)
		keep();
}

void app(const struct nk *n)
{
	uint32_t i;
	int c;

	nk = n;
	if (nk->version < 3) {
		page("Notes", "Back");
		mid(1, 120, "Not in this version", INK, BACK);
		nk->wait_key();
		return;
	}
	for (i = 1; i < 95; i++) {
		char t[2] = { 32 + i, 0 };

		wide[i] = nk->width(1, t);
	}
	wide[0] = nk->width(1, " ");
	bring_over();
	s.way &= 7;
	open_list();
	if (s.version < 4) {                    /* only the first time */
		s.version = 4;
		keep_way();
		help();
	}
	while (!ended && (c = all_notes()) >= 0) {
		now = c;
		open_note(now);
		dirty = 0;
		edit();
	}
}
