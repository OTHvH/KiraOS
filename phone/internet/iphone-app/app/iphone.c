/*
 * IPHONE: internet from the iPhone (Personal Hotspot) over Bluetooth, without a PC.
 * pipe.c talks to the phone's Bluetooth, net.c is the internet. This file is the screen.
 */
#include "nk.h"
#include "pipe.h"
#include "net.h"
#include "pipe_code.h"

#define SERVICES   ((uint32_t *)0xF00DF07Cu)    /* the phone's 9 pointers to such services */
#define PAIRED     ((const uint8_t *)0xF0166438u)       /* a count, then 27 bytes each, newest first */
#define OWN        ((const uint8_t *)0xF00DAC74u)       /* this phone's Bluetooth address */
#define get_memory ((void *(*)(uint32_t, uint32_t, uint32_t, uint32_t))0x10034EDF)
#define NOW        (*(volatile uint32_t *)0xA0180104u)
#define CLEAN      (*(volatile uint32_t *)0xA0530004u)

enum { RING = 0x1000, MOST = 8, TEXT = 1700, LINES = 100, ROWS = 11, ROW = 22, TOP = 34 };

extern const uint8_t __start[] __attribute__((visibility("hidden")));
static const struct nk *nk;
static struct pipe *l;
static struct net net;
static uint8_t ring[RING], message[BIGGEST + 1], paired[MOST][6];
static uint32_t count, trying, fails[MOST], took[MOST], lit, line_count, top, text_size, last_ms;
static uint16_t lines[LINES];
static char text[TEXT], head[5];
static uint8_t stop, in_tag, in_head, gap, entity, page, drawn, skip;
static char word[8];

__attribute__((target("arm"), noinline)) static uint32_t quiet(uint32_t on)
{
	uint32_t old;

	__asm__ volatile("mrs %0, cpsr" : "=r"(old));
	__asm__ volatile("msr cpsr_c, %0" : : "r"(on ? old | 0xC0 : old & ~0xC0u));
	return old;
}

/* ---- text of a page ---- */

static void add(uint32_t c)
{
	if (c == '\n') {
		while (text_size && text[text_size - 1] == ' ')
			text_size--;
		if (!text_size || text_size > 1 && text[text_size - 1] == '\n' && text[text_size - 2] == '\n')
			return;
	} else if (c <= ' ') {
		if (!text_size || text[text_size - 1] <= ' ')
			return;
		c = ' ';
	} else if (c > 126) {
		c = c == 0x99 ? '\'' : 0;       /* the last byte of a curly apostrophe */
		if (!c)
			return;
	}
	if (text_size < TEXT - 1)
		text[text_size++] = c;
}

static int is(const char *w)
{
	uint32_t i;

	for (i = 0; w[i]; i++)
		if (word[i] != w[i])
			return 0;
	return word[i] <= ' ' || word[i] == '/' && i;
}

static void tag_ends(void)
{
	if (is("script") || is("style") || is("head"))
		skip = 1;
	if (is("/script") || is("/style") || is("/head"))
		skip = 0;
	if (skip)
		return;
	if (is("p") || is("/p") || is("/h1") || is("/h2") || is("/h3") || is("/title") || is("h1") || is("h2") || is("h3")) {
		add('\n');
		add('\n');
	} else if (is("br") || is("li") || is("tr") || is("/div") || is("hr")) {
		add('\n');
	}
}

void net_text(const uint8_t *p, uint32_t len)
{
	while (len--) {
		uint32_t c = *p++;

		if (in_head) {                  /* until the first empty line */
			if (c == '\n') {
				if (gap)
					in_head = 0;
				gap = 1;
			} else if (c != '\r') {
				gap = 0;
			}
			continue;
		}
		if (in_tag) {
			if (c == '>') {
				in_tag = 0;
				tag_ends();
			} else if (in_tag < 9) {
				if (in_tag < 8)
					word[in_tag - 1] = c >= 'A' && c <= 'Z' ? c + 32 : c;
				in_tag++;
			}
			continue;
		}
		if (c == '<') {
			uint32_t i;

			for (i = 0; i < 8; i++)
				word[i] = 0;
			in_tag = 1;
			entity = 0;
			continue;
		}
		if (skip)
			continue;
		if (c == '&') {
			entity = 1;
			head[0] = 0;
			continue;
		}
		if (entity) {
			if (c != ';' && c > ' ' && entity < 9) {
				if (entity < 5)
					head[entity - 1] = c;
				entity++;
				continue;
			}
			c = c != ';' ? c : head[0] == 'a' && head[1] == 'm' ? '&' : head[0] == 'l' ? '<' : head[0] == 'g' ? '>' :
			    head[0] == 'q' ? '"' : head[0] == 'n' ? ' ' : '\'';
			entity = 0;
		}
		add(c == '\n' || c == '\r' || c == '\t' ? ' ' : c);
	}
}

int net_send(const uint8_t *p, uint32_t len)
{
	uint32_t i;

	if (!l || l->state != P_OPEN || l->send_size || len > SEND_MAX)
		return 0;
	for (i = 0; i < len; i++)
		l->send[i] = p[i];
	l->send_size = len;
	return 1;
}

/* ---- the screen ---- */

static void row(uint32_t y, const char *t, uint32_t colour)
{
	uint32_t x = nk->put(1, 10, y, t, nk->look[colour], nk->look[L_BACK]);

	if (x < 240)
		nk->box(x, y, 240 - x, ROW, 0, nk->look[L_BACK], nk->look[L_BACK]);
}

static char *say(char *to, const char *t) { while (*t) *to++ = *t++; *to = 0; return to; }

static char *hex(char *to, uint32_t v, uint32_t digits)
{
	while (digits--) {
		uint32_t d = v >> 4 * digits & 15;

		*to++ = d < 10 ? '0' + d : 'A' + d - 10;
	}
	*to = 0;
	return to;
}

static char *number(char *to, uint32_t v)
{
	char b[10];
	uint32_t n = 0;

	do
		b[n++] = '0' + v % 10;
	while (v /= 10);
	while (n)
		*to++ = b[--n];
	*to = 0;
	return to;
}

static void frame(const char *foot)
{
	const uint16_t *c = nk->look;

	nk->box(0, 0, 240, 320, 0, c[L_BACK], c[L_BACK]);
	nk->put(0, 10, 2, "iPhone", c[L_TEXT], c[L_BACK]);
	nk->box(0, 296, 240, 24, 0, c[L_PANEL], c[L_PANEL]);
	nk->put(1, 8, 300, foot, c[L_TEXT], c[L_PANEL]);
	drawn = 0xFF;
}

/* With the screen light off the phone lets its timers wait, and the call would stand still */
#define light_on   ((void (*)(uint32_t))0x103A5C11)

static void look_after(uint32_t ms)
{
	int k;

	if (nk->ms() - lit > 4000) {
		lit = nk->ms();
		light_on(1);
	}

	if (l)
		l->beat = NOW;
	nk->wait(ms);
	while ((k = nk->key()) >= 0) {
		if (k == K_END || k == K_BACK || k == K_RSOFT)
			stop = 1;
		else
			page = k;
	}
}

/* Leaves the pipe closed. Waits for the Bluetooth side, at most 5 seconds. */
static void shut(void)
{
	uint32_t t = 100;

	if (!l)
		return;
	l->want = 0;
	while (l->ticking && t--) {
		l->beat = NOW;
		nk->wait(50);
	}
}

static void hook(void)
{
	uint32_t i, p, old;
	uint8_t *to;

	l = 0;
	for (i = 0; i < 9; i++) {
		p = SERVICES[i] - __builtin_offsetof(struct pipe, service);
		if (p - 0xF0000000u < 0x3FF000u && !(p & 3) && ((struct pipe *)p)->magic == PIPE_MAGIC)
			l = (struct pipe *)p;   /* still there from the last time */
	}
	if (!l) {
		to = get_memory(PIPE_SIZE, 0, 0, 0);
		if ((uint32_t)to - 0xF0000000u > 0x3FF000u || (uint32_t)to & 3)
			return;
		for (i = 0; i < PIPE_SIZE; i++)
			to[i] = pipe_code[i];
		CLEAN = 0x13;
		l = (struct pipe *)to;
	}
	old = quiet(1);
	l->alive = 0;
	l->ring = ring;
	l->ring_size = RING;
	l->area = (const uint32_t *)__start;
	for (i = 0; i < 4; i++)
		l->first[i] = l->area[i];
	l->timer[2] = 0;
	l->timer[3] = (uint32_t)l + l->tick;
	l->beat = NOW;
	l->alive = 1;
	if (!(old & 0x80))
		quiet(0);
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

static void begin(const uint8_t *peer)
{
	uint32_t i;

	for (i = 0; i < 6; i++)
		l->peer[i] = peer[i];
	l->state = P_IDLE;
	l->code = 0;
	l->want = 1;
	l->beat = NOW;
	l->ticking = 1;
	first_tick(l->timer);
}

static void steps(uint32_t now)
{
	static const char what[6][22] = { "Bluetooth", "Internet service", "Hello", "Own address", "Finding the site", "Getting the page" };
	uint32_t at = l->state != P_OPEN ? l->state == P_CHANNEL : net.state == N_BAD ? 9 :
	              net.state <= N_ADDRESS ? 2 + net.state : net.state <= N_NAME ? 4 : 5, i;
	char t[40], *p;

	if (at == drawn || at == 9)
		return;
	drawn = at;
	p = say(t, "Device ");
	p = number(p, trying + 1);
	p = say(p, " of ");
	number(p, count);
	row(TOP, t, L_QUIET);
	for (i = 0; i < 6; i++) {
		p = say(t, i < at ? "ok  " : i == at ? "...  " : "      ");
		say(p, what[i]);
		row(TOP + 30 + i * 28, t, i < at ? L_TEXT : i == at ? L_ACCENT : L_QUIET);
	}
	(void)now;
}

/* Moves packets; 0 = the connection has gone */
static int work(uint32_t ms)
{
	uint32_t n, i;

	look_after(ms);
	last_ms = nk->ms();
	while (l->in != l->out && !l->send_size) {
		n = ring[l->out % RING] | ring[(l->out + 1) % RING] << 8;
		if (n > BIGGEST)
			return 0;
		for (i = 0; i < n; i++)
			message[i] = ring[(l->out + 2 + i) % RING];
		l->out += n + 2;
		net_packet(&net, message, n, last_ms);
	}
	if (l->state != P_OPEN)
		return 0;
	if (!l->send_size)
		net_tick(&net, last_ms);
	return 1;
}

/* The phone's own sign that Bluetooth runs, and that its list of timers is there. Without
 * that, a call of the phone's own would stop the whole phone. */
static int bluetooth_on(void)
{
	uint32_t p = *(volatile uint32_t *)0xF008B1FCu;

	return p - 0xF0000000u < 0x3FFF00u && ((volatile uint8_t *)p)[0x18] == 1 && *(volatile uint32_t *)0xF00DB0D8u;
}

/* Tries the paired devices one after the other; 1 = one of them gives internet */
static int connect(void)
{
	uint32_t i, t;

	for (trying = 0; trying < count && !stop; trying++) {
		drawn = 0xFF;
		begin(paired[trying]);
		t = nk->ms();
		while (!stop && l->state != P_OPEN && l->state != P_FAILED && nk->ms() - t < 40000) {
			steps(0);
			look_after(40);
		}
		fails[trying] = l->state == P_FAILED ? l->code : 0x700 + l->state;
		if (!stop && l->state == P_OPEN) {
			for (i = 0; i < 6; i++)
				net.mac[i] = OWN[5 - i];
			net_start(&net, nk->ms(), NOW ^ nk->random());
			while (!stop && work(20) && net.state < N_READY)
				steps(0);
			if (net.state == N_READY)
				return 1;
			fails[trying] = l->state != P_OPEN ? l->code : 0x800 | net.bad_at << 4 | net.why;
		}
		took[trying] = (nk->ms() - t) / 1000;
		shut();
		if (l->ticking)
			break;                  /* Bluetooth does not answer any more */
	}
	return 0;
}

/* What a code means, in words. The number stays on the screen for the list in README.md */
static const char *meaning(uint32_t c)
{
	uint32_t step = c >> 4 & 15, why = c & 15;

	switch (c >> 8) {
	case 1: return "Bluetooth went off";
	case 2: return "Nokia not ready: restart it";
	case 3: case 5: return "the Nokia could not call";
	case 4: return "not found: near? on?";
	case 6: return c == 0x642 ? "found, but hotspot is off" : c == 0x643 ? "found: pair it again" :
	               c == 0x644 ? "found, but it is busy" : "found, then it hung up";
	case 7: return why == P_LINK ? "no answer to the call" : "found, hotspot is silent";
	case 8:
		if (why == B_REFUSED)
			return "hotspot said no";
		return step == N_HELLO ? "hotspot is silent" : step == N_ADDRESS ? "hotspot gives no address" :
		       "hotspot ok, no internet";
	}
	return "stopped";
}

static void problem(void)
{
	char t[48], *p;
	uint32_t i, y = TOP, most = count > 4 ? 4 : count;

	frame("OK = again      Back = close");
	if (!bluetooth_on()) {
		row(y, "Bluetooth is off", L_WARNING);
	} else if (!l) {
		row(y, "No memory for this now", L_WARNING);
	} else if (!count) {
		row(y, "No paired device found", L_WARNING);
		row(y + 24, "Bluetooth on? iPhone paired?", L_TEXT);
	} else {
		row(y, "No internet yet", L_WARNING);
		y += 4;
		for (i = 0; i < most; i++) {
			p = hex(t, paired[i][2] << 16 | paired[i][1] << 8 | paired[i][0], 6);
			p = say(p, "  code ");
			p = hex(p, fails[i], 3);
			p = say(p, "-");
			number(p, took[i]);
			row(y += 22, t, L_TEXT);
			row(y += 20, meaning(fails[i]), L_ACCENT);
		}
	}
	y = 228;
	row(y, "iPhone: Settings, Personal", L_QUIET);
	row(y + 22, "Hotspot, on. Stay on that", L_QUIET);
	row(y + 44, "page and press OK here.", L_QUIET);
}

/* ---- a page ---- */

static void wrap(void)
{
	uint32_t i = 0, start, good;
	char c;

	line_count = 0;
	text[text_size] = 0;
	while (i < text_size && line_count < LINES) {
		start = i;
		good = 0;
		while (i < text_size && text[i] != '\n') {
			if (text[i] == ' ')
				good = i;
			i++;
			c = text[i];
			text[i] = 0;
			if (nk->width(1, text + start) > 222) {
				text[i] = c;
				i = good ? good : i - 1;
				break;
			}
			text[i] = c;
		}
		lines[line_count++] = start;
		if (text[i] == '\n' || text[i] == ' ')
			text[i++] = 0;
		else if (i < text_size)
			good = 0;               /* a very long word is cut */
	}
}

static void show(void)
{
	uint32_t i, k, end;
	char t[40];

	for (i = 0; i < ROWS; i++) {
		t[0] = 0;
		if (top + i < line_count) {
			end = top + i + 1 < line_count ? lines[top + i + 1] : text_size;
			for (k = 0; k < 39 && lines[top + i] + k < end; k++)
				t[k] = text[lines[top + i] + k];
			t[k] = 0;
		}
		row(TOP + i * ROW + 6, t, L_TEXT);
	}
}

static void copy_name(char *to, const char *from) { while ((*to++ = *from++)) { } }

static const char *const site_names = "example.com\0    68k.news\0       frogfind.com\0   example.com";

/* 1 = a page came. seen = the steps are shown on the way */
static int ask(uint32_t which, uint32_t seen)
{
	uint32_t t = nk->ms();

	copy_name(net.host, site_names + 16 * which);
	copy_name(net.path, "/");
	net.through = which == 3 ? 1082 : 0;    /* 3 = our program on the iPhone answers itself */
	text_size = line_count = top = 0;
	in_tag = gap = entity = skip = 0;
	in_head = 1;
	net_get(&net, t);
	while (!stop && work(10) && net.state != N_DONE && net.state != N_BAD && (seen || nk->ms() - t < 9000 && page == 0xFF))
		if (seen)
			steps(0);
	return net.state == N_DONE && text_size;
}

static void fetch(uint32_t which)
{
	frame("Back = close");
	ask(which, 1);
	if (stop || l->state != P_OPEN)
		return;
	if (net.state == N_BAD && !text_size) {
		char t[40], *p = say(t, "The site did not answer ");

		hex(p, 0x800 | net.bad_at << 4 | net.why, 3);
		add('N'), add('o'), add(' '), add('p'), add('a'), add('g'), add('e');
		text_size = say(text, t) - text;
	}
	wrap();
	frame("OK = connection");
	show();
}

/* ---- is everything there? ---- */

static uint8_t known[2];                        /* internet, our program: 0 not known yet, 1 yes, 2 no */

static void line(uint32_t y, uint32_t what, const char *yes, const char *no)
{
	row(y, what == 1 ? yes : what ? no : "...", what == 1 ? L_TEXT : what ? L_WARNING : L_QUIET);
}

static void status(void)
{
	uint32_t all = known[1] == 1;

	row(TOP + 4, all ? "CONNECTED" : known[1] ? "iPhone found" : "Looking ...", all || !known[1] ? L_ACCENT : L_WARNING);
	line(TOP + 44, 1, "ok   Bluetooth", "");
	line(TOP + 70, 1, "ok   iPhone's hotspot", "");
	line(TOP + 96, known[1], "ok   Nokia program", "no   Nokia program");
	line(TOP + 122, known[0], "ok   Internet", "no   Internet");
	row(TOP + 168, all ? "Browser, WhatsApp and the" : known[1] ? "On the iPhone: open" : "", L_QUIET);
	row(TOP + 190, all ? "others work now." : known[1] ? "Scripting, start Nokia" : "", L_QUIET);
}

/* Looks again every ten seconds; one of the two at a time */
static void watch(uint32_t *next, uint32_t *turn)
{
	uint32_t which = *turn & 1;

	if ((int32_t)(nk->ms() - *next) < 0)
		return;
	known[which] = ask(which ? 3 : 0, 0) ? 1 : page == 0xFF && l->state == P_OPEN ? 2 : known[which];
	status();
	*next = nk->ms() + (++*turn < 3 ? 100 : 5000);
}

__attribute__((section(".text.app"))) void app(const struct nk *k)
{
	uint32_t i, n, key;

	nk = k;
	l = 0;
	stop = 0;
	count = lit = 0;
	while (!stop) {
		if (!l && bluetooth_on())
			hook();
		frame("Back = close");
		n = PAIRED[0] | PAIRED[1] << 8;
		count = n > 40 ? 0 : n > MOST ? MOST : n;
		for (n = 0; n < count; n++)
			for (i = 0; i < 6; i++)
				paired[n][i] = PAIRED[2 + 27 * n + i];
		if (l && count && bluetooth_on() && connect()) {
			uint32_t next = nk->ms(), turn = 1, reading = 0;

			page = 0xFF;
			known[0] = known[1] = 0;
			frame("Pages: 1  2  3");
			status();
			while (!stop && work(30)) {
				key = page;
				page = 0xFF;
				if (!reading && key == 0xFF)
					watch(&next, &turn);
				if (key == K_OK) {
					reading = 0;
					frame("Pages: 1  2  3");
					status();
					next = nk->ms();
				} else if (key == K_DOWN && top + ROWS < line_count) {
					top += ROWS - 1;
					show();
				} else if (key == K_UP && top) {
					top = top > ROWS - 1 ? top - (ROWS - 1) : 0;
					show();
				} else if (key > K_0 && key <= K_0 + 3) {
					reading = 1;
					fetch(key - K_0 - 1);
				}
			}
			fails[trying] = l->code;
			took[trying] = 0;
			shut();
			if (stop)
				break;
		}
		if (stop)
			break;
		problem();
		page = 0xFF;
		while (!stop && page != K_OK)
			look_after(50);
	}
	shut();
	if (l)
		l->alive = 0;
}
