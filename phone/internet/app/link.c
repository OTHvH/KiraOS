#include "link.h"

/* The phone's own functions; only to be called from the Bluetooth task */
#define rf_accept  ((int (*)(void *, int))0x10375B51)
#define rf_credit  ((int (*)(void *, int))0x10386D4D)
#define rf_send    ((int (*)(void *, void *))0x10383779)
#define rf_close   ((int (*)(void *))0x1038E655)
#define phones_own ((void (*)(void *, const void *))0x102CCDDD)
#define rf_open    ((int (*)(void *, uint32_t, void *, uint32_t))0x10372421)
#define listen     ((void (*)(void))0x102D9FE1)
#define start_timer ((void (*)(void *, uint32_t))0x10394C1D)
#define call_device ((int (*)(void *, const void *, void *, void *))0x10390965)
#define radio_on   ((int (*)(void))0x10389341)
#define find_device ((uint8_t *(*)(const void *))0x103915A9)
#define leave_list ((void (*)(void *))0x1039415D)
#define LISTENING  (*(uint8_t *volatile *)0xF0166A70u)  /* the channel where the phone waits for files */
#define PAIRED     ((const uint8_t *)0xF0166438u)       /* a count, then 27 bytes each, address first */
#define NOW        (*(volatile uint32_t *)0xA0180104u)

struct event { uint8_t type; uint16_t status, length; uint8_t *data; };
enum { E_ASKED = 1, E_OPEN, E_CLOSING, E_CLOSED, E_DATA, E_SENT };

struct packet {                         /* the phone's own form of a thing to send */
	uint32_t node[2];
	uint8_t *data;
	uint16_t length;
	uint8_t flags, more;
	uint32_t rest[12];
};

void event(void *channel, const struct event *e);

__attribute__((section(".first"))) struct link link = { .magic = LINK_MAGIC };
static void *mine;                      /* the channel, while a connection is ours */
static uint8_t busy, closing, part, kind;
static uint32_t left, most = UP_MOST;
static uint32_t handler[8];             /* and of somebody who wants a connection */
static uint8_t peer[6], number, pause;

/* Where our PC program waits: the first of these that is free on the PC */
#define CHANNELS   3
#define CHANNEL(n) (23 + 3 * (n))

static __attribute__((noinline)) void clear(volatile uint32_t *p, uint32_t n)
{
	while (n--)
		*p++ = 0;
}

static int app_lives(void)
{
	int i;

	if (!link.alive || NOW - link.beat > 8 * 32768)
		return 0;
	for (i = 0; i < 4; i++)
		if (link.area[i] != link.first[i])
			return 0;
	return 1;
}

static void reply(void)
{
	uint32_t i, n = link.out - link.start, k = 0;
	struct packet *out = (struct packet *)(link.chan + CHAN / 4);
	uint8_t *answer = (uint8_t *)link.chan + ANSWER_AT;

	if (busy)
		return;
	if ((int32_t)n < 0)             /* the app still has bytes of the last connection */
		n = 0;
	clear((uint32_t *)out, PACKET / 4);
	out->length = ANSWER;
	answer[0] = 0xA5;
	if (kind == 3) {                /* with sound from the microphone */
		k = link.up_in - link.up_out;
		if (k > most)
			k = most;
		answer[0] = 0xA6;
		answer[32] = link.mic;
		answer[33] = k;
		answer[34] = k >> 8;
		for (i = 0; i < k; i++)
			answer[35 + i] = link.up[(link.up_out + i) % UP];
		out->length = ANSWER + 3 + k;
	}
	for (i = 0; i < 4; i++)
		answer[1 + i] = n >> 8 * i;
	out->data = answer;
	out->more = 0x40;
	if (rf_send(mine, out) == 2) {
		busy = 1;
		link.up_out += k;
	} else if (most > 80) {
		most /= 2;              /* too much for one piece on this connection */
	}
}

/* What comes: a kind (1 = for the screen, 2 and 3 = questions), the length in two bytes, the bytes */
static void take(const uint8_t *p, uint32_t n)
{
	while (n--) {
		uint8_t b = *p++;

		if (part == 0) {
			kind = b;
			part = 1;
		} else if (part == 1) {
			left = b;
			part = 2;
		} else if (part == 2) {
			left |= b << 8;
			part = left ? 3 : 0;
			if (kind & 2 && !left)
				reply();
		} else {
			if (kind == 1 && link.in - link.out < RING) {
				link.ring[link.in % RING] = b;
				link.in++;
			}
			if (!--left)
				part = 0;
		}
	}
}

/* A call is over. The same device on the next channel, then the next device. */
static void ended(uint32_t why, uint32_t code)
{
	if (link.state == C_CLOSING)
		pause = 0;
	else
		pause = 3;
	link.state = C_REST;
	link.why = why;
	link.code = code;
	if (why == W_LOST) {
		pause = 10;             /* it was the right one: the same again */
		return;
	}
	if (why == W_CLOSED && ++number < CHANNELS)
		return;
	number = 0;
	pause = 15;
	if (++link.who >= PAIRED[0])
		pause = 40;             /* after a round, time for the PC to call us */
}

__attribute__((used)) void event(void *channel, const struct event *e)
{
	if (e->type == E_ASKED && app_lives() && !mine) {
		mine = channel;
		busy = closing = part = 0;
		rf_accept(channel, 1);
		return;
	}
	if (channel == link.chan && channel != mine) {       /* our call to the PC */
		if (e->type == E_OPEN && !mine && link.state == C_CHANNEL) {
			mine = channel;
			busy = closing = part = 0;
			link.state = C_OPEN;
		} else if (e->type == E_OPEN) {
			rf_close(channel);
			return;
		} else {
			if (e->type == E_CLOSED)
				ended(W_CLOSED, e->status);
			return;
		}
	}
	if (channel != mine) {
		phones_own(channel, e);
		return;
	}
	switch (e->type) {
	case E_OPEN:
		link.start = link.in;
		link.sessions++;
		link.open = 1;
		rf_credit(channel, 6);
		kind = 0;
		reply();                /* so that the PC knows who is there before it says anything */
		break;
	case E_DATA:
		if (!app_lives()) {
			if (!closing) {
				closing = 1;
				rf_close(channel);
			}
			break;
		}
		take(e->data, e->length);
		rf_credit(channel, 1);
		break;
	case E_SENT:
		busy = 0;
		if (most < UP_MOST)
			most += 40;     /* it can have been refused only because much was going on */
		if (kind == 3 && link.up_in - link.up_out >= most)
			reply();        /* sound is waiting: on, without a question */
		break;
	case E_CLOSED:
		link.open = 0;
		mine = 0;
		if (channel == link.chan)
			ended(W_LOST, e->status);
		break;
	}
}

/* The phone needs the memory for its own apps. It takes it back itself after this. */
__attribute__((used)) void taken(void *block)
{
	uint32_t *w = link.wave;

	(void)block;
	link.lent = 0;
	if (w && w[WAVE_SIZE] == link.wave_size)
		w[WAVE_SIZE] = w[WAVE_AT];      /* the sound ends here */
}

static void nobody(void) { }

static void let_go(void)
{
	if (handler[0])
		leave_list(handler);
	handler[0] = 0;
}

static void call(void)
{
	uint32_t n = PAIRED[0] | PAIRED[1] << 8, i, r;
	uint8_t *device = 0;

	if (!n || n > 32)
		return;
	if (link.who >= n)
		link.who = 0;
	for (i = 0; i < 6; i++)
		peer[i] = PAIRED[2 + 27 * link.who + i];
	let_go();
	clear((uint32_t *)handler, 8);
	handler[2] = (uint32_t)nobody | 1;
	link.state = C_LINK;
	pause = 120;
	r = call_device(handler, peer, 0, &device);
	if (r != 0 && r != 2)
		ended(W_REFUSED, r);
}

/* Comes ten times a second while the app is open */
__attribute__((used)) void tick(void)
{
	int lives = app_lives();
	uint8_t *d;
	uint32_t r;

	link.ticked = NOW;
	if (link.fresh) {
		link.fresh = link.state = pause = 0;
		link.open = handler[0] = 0;
		mine = 0;
	}
	if (lives && !LISTENING)
		listen();               /* the phone's own way to wait for files again */
	if (!lives && link.state != C_CLOSING) {
		pause = 50;
		if (mine && mine != link.chan && !closing)
			rf_close(mine);
		closing = 1;
		if (link.state == C_CHANNEL || link.state == C_OPEN) {
			link.state = C_CLOSING;
			rf_close(link.chan);
		} else {
			link.state = C_REST;
		}
	}
	switch (link.state) {
	case C_REST:
		if (!lives) {
			let_go();
			pause = 5;      /* opened again: call soon */
			link.ticked = 0;
			return;         /* no more ticks until the app is opened again */
		}
		if (pause)
			pause--;
		else if (!mine && radio_on() == 1)
			call();
		break;
	case C_LINK:
		d = find_device(peer);
		if (!d || !--pause) {
			ended(W_AWAY, 0);
			break;
		}
		if (d[0xDA] != 3)
			break;
		clear(link.chan, 48);
		link.chan[2] = (uint32_t)event | 1;
		*(uint16_t *)&link.chan[3] = 0x3DE;
		link.state = C_CHANNEL;
		pause = 120;
		r = rf_open(d, CHANNEL(number), link.chan, 1);
		if (r != 2 && link.state == C_CHANNEL)
			ended(W_REFUSED, r);
		break;
	case C_CHANNEL:
	case C_CLOSING:
		if (--pause)
			break;
		if (link.state == C_CHANNEL)
			rf_close(link.chan);
		ended(W_REFUSED, 0xFF);
		break;
	}
	start_timer(link.timer, 100);
}
