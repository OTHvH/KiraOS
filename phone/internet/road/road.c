/*
 * ROAD.BIN: the Browser's second road. link.c goes to our program on the PC; this one goes over the
 * iPhone's Personal Hotspot to our program on the iPhone. The Browser loads it from the card, WEB\ROAD.BIN,
 * into the memory that the phone lends, and calls road() all the time. Same bytes on both roads (PROTOCOL.md),
 * so for the Browser it makes no difference: struct link says what is open, only the ring is here.
 *
 * link.c calls the paired devices first. When it has gone through all of them, this road is tried with those that
 * were near, then link.c again. And a device that is near but has no PC program on it is tried at once, because
 * calling a PC that is far away takes long. The road that worked last goes first the next time (as long as the phone is on).
 */
#include "nk.h"
#include "../app/link.h"
#include "pipe.h"
#include "net.h"
#include "pipe_code.h"

#define SERVICES   ((uint32_t *)0xF00DF07Cu)            /* the phone's 9 pointers to such services */
#define PAIRED     ((const uint8_t *)0xF0166438u)       /* a count, then 27 bytes each, newest first */
#define OWN        ((const uint8_t *)0xF00DAC74u)       /* this phone's Bluetooth address */
#define get_memory ((void *(*)(uint32_t, uint32_t, uint32_t, uint32_t))0x10034EDF)
#define NOW        (*(volatile uint32_t *)0xA0180104u)
#define CLEAN      (*(volatile uint32_t *)0xA0530004u)
#define light_on   ((void (*)(uint32_t))0x103A5C11)

enum { MOST = 8, PACKET_MOST = 1024 };
enum { R_REST,          /* link.c's turn */
       R_TAKE,          /* it was told to stop */
       R_CALL,          /* Bluetooth, the internet service */
       R_NET,           /* an address */
       R_LINE,          /* our program */
       R_OPEN, R_END };

static const struct nk *nk;
static struct link *l;
static struct pipe *p;
static struct net net;
static uint8_t stream[RING], message[BIGGEST + 1], far[MOST];
static uint8_t state, round_on, last_state, drawn, last_keys, only;   /* only: this one device, before link.c has tried the others */
static uint32_t which, since, lit, told, asked, now;
static uint32_t left, part, kind, speaks;                     /* speaks: the sound of the microphone is wanted, see PROTOCOL.md */

__attribute__((target("arm"), noinline)) static uint32_t quiet(uint32_t on)
{
	uint32_t old;

	__asm__ volatile("mrs %0, cpsr" : "=r"(old));
	__asm__ volatile("msr cpsr_c, %0" : : "r"(on ? old | 0xC0 : old & ~0xC0u));
	return old;
}

int net_send(const uint8_t *b, uint32_t len)
{
	uint32_t i;

	if (p->state != P_OPEN || p->send_size || len > SEND_MAX)
		return 0;
	for (i = 0; i < len; i++)
		p->send[i] = b[i];
	p->send_size = len;
	return 1;
}

/* What comes: a kind (1 = for the screen, 2 and 3 = questions), the length in two bytes, the bytes */
void net_byte(uint32_t b)
{
	if (part == 0) {
		kind = b;
		part = 1;
	} else if (part == 1) {
		left = b;
		part = 2;
	} else if (part == 2) {
		left |= b << 8;
		part = left ? 3 : 0;
		if (kind & 2 && !left) {
			asked = 1;
			speaks = kind == 3;
		}
	} else {
		if (kind == 1 && l->in - l->out < RING) {
			stream[l->in % RING] = b;
			l->in++;
		}
		if (!--left)
			part = 0;
	}
}

static void say(uint32_t b) { net.out[net.end++ % OUT] = b; }

/* The same 32 bytes as in link.c: when asked, when a key was pressed, and when much was taken. While the microphone
 * is wanted its sound goes along, and goes on without a question. */
static void answer(void)
{
	const volatile uint8_t *a = (const volatile uint8_t *)l->chan + ANSWER_AT;
	uint32_t i, n = l->out - l->start, k = 0, there = net.end - net.una;

	if (there > OUT - 2 * ANSWER)
		return;
	if (speaks) {
		k = l->up_in - l->up_out;
		i = OUT - ANSWER - ANSWER - there;
		k = k > i ? i : k;
		k = k > UP_MOST ? UP_MOST : k;
	}
	if (!asked && a[A_KEYS] == last_keys && n - told < 1500 && k < 400)
		return;
	if (a[A_KEYS] == last_keys && k < 200 && there >= 4 * ANSWER)
		return;                 /* enough of them are on their way */
	last_keys = a[A_KEYS];
	asked = 0;
	told = n;
	for (i = 0; i < ANSWER; i++)
		say(i == 0 ? 0xA5 + speaks : i < 5 ? n >> 8 * (i - 1) : a[i]);
	if (speaks) {
		say(l->mic);
		say(k);
		say(k >> 8);
		for (i = 0; i < k; i++)
			say(l->up[(l->up_out + i) % UP]);
		l->up_out += k;
	}
}

/* ---- the screen, while nothing is open; the same places as in web.c ---- */

static void row(uint32_t y, const char *t, uint32_t colour)
{
	nk->box(0, y, 240, 24, 0, nk->look[L_BACK], nk->look[L_BACK]);
	nk->put(1, (240 - nk->width(1, t)) / 2, y, t, nk->look[colour], nk->look[L_BACK]);
}

static void show(uint32_t what, uint32_t code)
{
	char t[12];
	uint32_t i;

	if (what == drawn)
		return;
	drawn = what;
	row(120, what == 4 ? "iPhone found" : "Calling the iPhone ...", L_ACCENT);
	row(160, what == 4 ? "Open Scripting there" : what > 1 ? "Bluetooth is open," : "Hotspot on there?", L_QUIET);
	row(184, what == 4 ? "and start Nokia" : what > 1 ? "waiting for the hotspot" : "", L_QUIET);
	t[0] = 'i';
	t[1] = '1' + which;
	t[2] = '-';
	for (i = 0; i < 3; i++)
		t[3 + i] = "0123456789abcdef"[code >> 8 - 4 * i & 15];
	t[6] = 0;
	row(236, t, L_QUIET);
}

/* ---- the way there ---- */

static int hook(const uint32_t *area, uint8_t *ring)
{
	uint32_t i, old;
	uint8_t *to;

	if (!p) {
		to = get_memory(PIPE_SIZE, 0, 0, 0);
		if ((uint32_t)to - 0xF0000000u > 0x3FF000u || (uint32_t)to & 3)
			return 0;
		for (i = 0; i < PIPE_SIZE; i++)
			to[i] = pipe_code[i];
		CLEAN = 0x13;
		p = (struct pipe *)to;
	}
	old = quiet(1);
	p->alive = 0;
	p->ring = ring;
	p->ring_size = RING;
	p->area = area;
	for (i = 0; i < 4; i++)
		p->first[i] = area[i];
	p->timer[2] = 0;
	p->timer[3] = (uint32_t)p + p->tick;
	p->beat = NOW;
	p->alive = 1;
	if (!(old & 0x80))
		quiet(0);
	return 1;
}

static void find_pipe(void)
{
	uint32_t i, q;

	for (i = 0; i < 9; i++) {
		q = SERVICES[i] - __builtin_offsetof(struct pipe, service);
		if (q - 0xF0000000u < 0x3FF000u && !(q & 3) && ((struct pipe *)q)->magic == PIPE_MAGIC)
			p = (struct pipe *)q;   /* still there from the last time */
	}
}

/* As in web.c: has tick() called in the Bluetooth task */
#define TIMERS     ((volatile uint32_t *)0xF00DB0D8u)
#define new_message ((uint16_t *(*)(uint32_t))0x10034F1F)
#define send_message ((void (*)(void *))0x100352D5)
enum { MENUS = 0x91, BLUETOOTH = 0xCA, LOOK_AGAIN = 0x3EDF };

static void first_tick(volatile uint32_t *t)
{
	volatile uint32_t *q;
	uint32_t old = quiet(1), n = 0;
	uint16_t *m;

	for (q = (volatile uint32_t *)TIMERS[0]; q != TIMERS && q != t && n < 64; n++)
		q = (volatile uint32_t *)q[0];
	if (q == TIMERS) {
		t[4] = t[5] = 0;
		t[0] = (uint32_t)TIMERS;
		t[1] = TIMERS[1];
		*(volatile uint32_t *)TIMERS[1] = (uint32_t)t;
		TIMERS[1] = (uint32_t)t;
	}
	if (!(old & 0x80))
		quiet(0);
	m = new_message(MENUS);
	m[0] = MENUS;
	m[1] = BLUETOOTH;
	m[2] = 0x9F;
	m[3] = LOOK_AGAIN;
	m[4] = m[5] = m[6] = m[7] = 0;
	send_message(m);
}

static uint32_t devices(void)
{
	uint32_t n = PAIRED[0] | PAIRED[1] << 8;

	return n > 32 ? 0 : n > MOST ? MOST : n;
}

/* The next device that can be it; 0 = none is left */
static int next_one(void)
{
	uint32_t i;

	for (; which < devices(); which++) {
		if (far[which])
			continue;
		for (i = 0; i < 6; i++)
			p->peer[i] = PAIRED[2 + 27 * which + i];
		p->state = P_IDLE;
		p->code = 0;
		p->want = 1;
		p->beat = NOW;
		p->ticking = 1;
		first_tick(p->timer);
		state = R_CALL;
		since = now;
		return 1;
	}
	return 0;
}

static void close(void)
{
	if (l->open && state == R_OPEN)
		l->open = 0;
	p->want = 0;
	state = R_END;
	since = now;
}

static void line(void)
{
	net_call(&net, now, NOW ^ nk->random());
	net.end = net.una + 1;
	part = kind = asked = speaks = 0;
	state = R_LINE;
}

/* What link.c is doing, to know when it has tried everybody, and who is not near at all */
static void watch(void)
{
	uint32_t n = devices(), s = l->state, w = l->who;

	if (l->open) {
		round_on = 0;
		if (p)
			p->good = 0;
		return;
	}
	if (s != C_REST)
		round_on = 1;
	if (s == C_LINK && w < MOST)
		far[w] = 0;
	if (s == C_REST && last_state != C_REST && w && w <= MOST && l->why == W_AWAY)
		far[w - 1] = 1;                 /* it has gone on to the next one */
	only = s == C_REST && last_state != C_REST && w && w <= MOST && w < n && l->why == W_CLOSED && !far[w - 1];
	last_state = s;
	if (only) {
		which = w - 1;
		state = R_TAKE;
	} else if (n && s == C_REST && round_on && w >= n) {
		which = 0;
		state = R_TAKE;
	}
}

/* area = 0: the app closes. Gives the ring with what came, or 0 when this is link.c's turn. */
__attribute__((section(".text.app"), used)) uint8_t *road(const struct nk *k, struct link *li, uint8_t *ring, const uint32_t *area)
{
	uint32_t n, i;

	nk = k;
	now = nk->ms();
	if (!l) {                               /* the first time */
		l = li;
		find_pipe();
		last_state = l->state;
		if (p && p->good) {
			for (i = 0; i < devices(); i++) {
				for (n = 0; n < 6 && p->peer[n] == PAIRED[2 + 27 * i + n]; n++)
					;
				if (n == 6) {
					only = 0;
					which = i;
					state = R_TAKE;
				}
			}
			p->good = 0;
		}
	}
	if (!area) {
		if (state > R_TAKE) {
			if (state == R_OPEN)
				l->open = 0;
			p->alive = 0;           /* tick() closes the rest */
		}
		return 0;
	}
	if (p)
		p->beat = NOW;
	if (state == R_REST) {
		watch();
		if (state == R_REST)
			return 0;
		l->alive = 0;                   /* link.c stops by itself */
		since = now;
		drawn = 0;
		return stream;
	}
	if (now - lit > 4000) {                 /* with the light off the phone lets its timers wait */
		lit = now;
		light_on(1);
	}
	/* packets */
	if (state > R_CALL && state < R_END) {
		while (p->in != p->out && !p->send_size && l->in - l->out < RING - PACKET_MOST) {
			n = ring[p->out % RING] | ring[(p->out + 1) % RING] << 8;
			if (n > BIGGEST) {
				close();
				return stream;
			}
			for (i = 0; i < n; i++)
				message[i] = ring[(p->out + 2 + i) % RING];
			p->out += n + 2;
			net_packet(&net, message, n, now);
		}
		if (p->state != P_OPEN) {
			close();
			return stream;
		}
		if (!p->send_size)
			net_tick(&net, now);
	}
	switch (state) {
	case R_TAKE:
		show(1, 0);
		if ((l->ticked || l->state != C_REST) && now - since < 3000)
			break;
		l->ticked = 0;
		if (!hook(area, ring) || !next_one())
			state = R_END;
		since = now;
		break;
	case R_CALL:
		show(1, 0);
		if (p->state == P_OPEN) {
			for (i = 0; i < 6; i++)
				net.mac[i] = OWN[5 - i];
			net_start(&net, now, NOW ^ nk->random());
			state = R_NET;
			since = now;
		} else if (p->state == P_FAILED || now - since > 20000) {
			close();
		}
		break;
	case R_NET:
		show(2, 0);
		if (net.state == N_LINE)
			line();
		else if (net.state == N_BAD)
			close();
		break;
	case R_LINE:
		if (net.line == T_CALL && now - net.heard > 15000)
			net_hang_up(&net);
		if (net.line == T_SHUT && only) {
			only = 2;               /* our program is not open there; perhaps on the next device */
			close();
			break;
		}
		if (net.line == T_SHUT) {
			show(4, 0x800 | net.why);
			if (now - net.heard > 2500)
				line();         /* again and again: it is the right phone, the program is not open yet */
			break;
		}
		if (net.line != T_OPEN)
			break;
		p->good = 1;
		only = 0;
		state = R_OPEN;
		drawn = 0;
		net.end = net.una;
		last_keys = ((const volatile uint8_t *)l->chan)[ANSWER_AT + A_KEYS];
		l->in = l->out;
		l->start = l->in;
		told = 0;
		asked = 1;                      /* so that it knows who is there before it says anything */
		l->sessions++;
		l->open = 1;
		break;
	case R_OPEN:
		if (now - net.heard > 12000)
			net_hang_up(&net);      /* the iPhone shows something else; its program stands still */
		if (net.line == T_SHUT) {
			l->open = 0;
			state = R_LINE;
			net.heard = now;
			break;
		}
		answer();
		break;
	case R_END:
		if (p && p->ticking && now - since < 6000)
			break;
		if (p && p->good)
			p->good = 0;            /* it was open: the same once more */
		else if (only) {
			if (only == 1)
				far[which] = 1; /* not on this round again */
			which = MOST;
		} else
			which++;
		if (p && next_one())
			break;
		if (p)
			p->alive = 0;
		state = R_REST;
		round_on = 0;
		last_state = C_REST;
		return 0;                       /* the app starts link.c again */
	}
	if (state >= R_LINE && state < R_END && !p->send_size)
		net_line(&net, now);
	return stream;
}
