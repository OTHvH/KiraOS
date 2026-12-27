#include "pipe.h"

/* The phone's own functions; only to be called from the Bluetooth task */
#define start_timer  ((void (*)(void *, uint32_t))0x10394C1D)
#define call_device  ((int (*)(void *, const void *, void *, void *))0x10390965)
#define find_device  ((uint8_t *(*)(const void *))0x103915A9)
#define leave_list   ((void (*)(void *))0x1039415D)
#define bluetooth_on ((int (*)(void))0x10389341)
#define add_service  ((int (*)(void *))0x10355F2D)
#define has_service  ((int (*)(void *))0x102FCE69)
#define add_security ((int (*)(void *))0x102E5B61)
#define open_channel ((int (*)(void *, uint32_t, void *, uint32_t, uint16_t *))0x102F98D9)
#define shut_channel ((int (*)(uint32_t))0x10360AD5)
#define send_packet  ((int (*)(uint32_t, void *))0x10367131)
#define OUTGOING     0x102F9965u        /* how the phone names calls that go out */
#define NOW          (*(volatile uint32_t *)0xA0180104u)

struct news { uint8_t type; uint8_t a; uint16_t status; uint32_t device, x; uint16_t size, y; uint8_t *data; };
enum { N_ASKED = 1, N_OPEN, N_CLOSED = 4, N_DATA, N_SENT };
enum { STEP_OFF = 0x100, STEP_SERVICE = 0x200, STEP_CALL = 0x300, STEP_AWAY = 0x400, STEP_CHANNEL = 0x500, STEP_CLOSED = 0x600 };

__attribute__((section(".first"))) struct pipe pipe = { .magic = PIPE_MAGIC };
static uint8_t *device;
static uint16_t channel;
static uint8_t busy, patience;

static int app_lives(void)
{
	int i;

	if (!pipe.alive || NOW - pipe.beat > 8 * 32768)
		return 0;
	for (i = 0; i < 4; i++)
		if (pipe.area[i] != pipe.first[i])
			return 0;
	return 1;
}

static void fail(uint32_t code)
{
	pipe.code = code;
	pipe.state = P_FAILED;
	channel = 0;
}

static void push(void)
{
	uint32_t i;

	if (busy || !pipe.send_size || pipe.state != P_OPEN)
		return;
	for (i = 0; i < 16; i++)
		((volatile uint32_t *)pipe.packet)[i] = 0;
	pipe.packet[2] = (uint32_t)pipe.send;
	*(uint16_t *)&pipe.packet[3] = pipe.send_size;
	busy = 1;
	if (send_packet(channel, pipe.packet) != 2)
		busy = pipe.send_size = 0;
}

__attribute__((used)) void event(uint32_t id, const struct news *n)
{
	uint32_t i, size;

	if (id != channel || !channel) {
		/* the answer can come before open_channel() has given us the number */
		if (pipe.state != P_CHANNEL || channel)
			return;
		channel = id;
	}
	switch (n->type) {
	case N_OPEN:
		busy = 0;
		if (pipe.state == P_CHANNEL)
			pipe.state = P_OPEN;
		break;
	case N_CLOSED:
		busy = pipe.send_size = 0;
		if (pipe.state == P_CLOSING)
			pipe.state = P_IDLE;
		else
			fail(STEP_CLOSED | (n->status & 0xFF));
		channel = 0;
		break;
	case N_DATA:
		size = n->size;
		if (pipe.state != P_OPEN || !app_lives())
			break;
		if (size > BIGGEST || pipe.in - pipe.out + size + 2 > pipe.ring_size) {
			pipe.lost++;
			break;
		}
		pipe.ring[pipe.in & pipe.ring_size - 1] = size;
		pipe.ring[(pipe.in + 1) & pipe.ring_size - 1] = size >> 8;
		for (i = 0; i < size; i++)
			pipe.ring[(pipe.in + 2 + i) & pipe.ring_size - 1] = n->data[i];
		pipe.in += size + 2;
		break;
	case N_SENT:
		busy = pipe.send_size = 0;
		break;
	}
}

static void nothing(void) { }

static void begin(void)
{
	uint32_t i, base = (uint32_t)&pipe;
	int r;

	pipe.in = pipe.out = pipe.send_size = 0;
	channel = 0;
	if (bluetooth_on() != 1) {
		fail(STEP_OFF);
		return;
	}
	if (!has_service(&pipe.service)) {
		for (i = 0; i < 8; i++)
			((volatile uint32_t *)pipe.security)[i] = ((volatile uint32_t *)pipe.handler)[i] = 0;
		pipe.service.event = base + pipe.event;
		pipe.service.psm = 15;
		pipe.service.size = 0x3FD;
		pipe.service.least = 0x30;
		r = add_service(&pipe.service);
		if (r) {
			fail(STEP_SERVICE | r);
			return;
		}
		/* The rules of this service ask for at least this; the phone itself only
		 * takes 1023, so net.c asks for smaller pieces. */
		pipe.service.size = 1691;
		pipe.security[2] = OUTGOING;
		pipe.security[3] = 15;
		r = add_security(pipe.security);
		if (r) {
			fail(STEP_SERVICE | 0x80 | r);
			return;
		}
	}
	if (pipe.handler[0])
		leave_list(pipe.handler);
	pipe.handler[2] = (uint32_t)nothing | 1;
	device = 0;
	pipe.state = P_LINK;
	r = call_device(pipe.handler, pipe.peer, 0, &device);
	if (r != 0 && r != 2)
		fail(STEP_CALL | r);
}

/* Comes 30 times a second, 100 when connected, as long as the app wants something */
__attribute__((used)) void tick(void)
{
	int want = pipe.want && app_lives(), r;
	uint16_t id = 0;

	pipe.ticking = 0;
	if (!want && pipe.state != P_CLOSING) {
		if (channel) {
			pipe.state = P_CLOSING;
			patience = 100;
			shut_channel(channel);
		} else {
			pipe.state = P_IDLE;
		}
	}
	switch (pipe.state) {
	case P_IDLE:
		if (!want) {
			if (pipe.handler[0])
				leave_list(pipe.handler);
			return;
		}
		begin();
		break;
	case P_LINK:
		device = find_device(pipe.peer);
		if (!device) {
			fail(STEP_AWAY);
			break;
		}
		if (device[0xDA] != 3)
			break;
		pipe.state = P_CHANNEL;
		r = open_channel(&pipe.service, 15, device, 0, &id);
		if (r != 2)
			fail(STEP_CHANNEL | r);
		else if (pipe.state == P_CHANNEL && !channel)
			channel = id;
		break;
	case P_OPEN:
		push();
		break;
	case P_CLOSING:
		if (!--patience) {
			channel = 0;
			pipe.state = P_IDLE;
		}
		break;
	}
	pipe.ticking = 1;
	start_timer(pipe.timer, pipe.state == P_OPEN ? 10 : 30);
}
