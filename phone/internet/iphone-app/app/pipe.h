/*
 * The Bluetooth side of the iPhone app and of the Browser's way over the iPhone: calls a paired device on its internet service
 * (L2CAP channel 15, "PAN") and passes messages both ways. This part is copied into a piece
 * of memory that the phone hands out, because the phone's Bluetooth task keeps on calling
 * it, also after the app has gone. It knows nothing about internet; that is in net.c.
 */
#ifndef PIPE_H
#define PIPE_H
#include <stdint.h>

enum { PIPE_MAGIC = 0x3242494E, BIGGEST = 1019, SEND_MAX = 360 };
enum { P_IDLE, P_LINK, P_CHANNEL, P_OPEN, P_CLOSING, P_FAILED };

struct pipe {
	uint32_t magic;
	uint16_t tick, event;           /* where these functions are, from the start */
	volatile uint32_t alive, beat;  /* 1 = the app is open; its last sign of life, 32768 a second */
	volatile uint32_t want;         /* 1 = be connected */
	volatile uint32_t state;        /* P_ */
	volatile uint32_t code;         /* why it failed: step * 0x100 + the phone's own number */
	volatile uint32_t ticking;      /* 1 = tick() will come again by itself */
	volatile uint32_t lost;         /* messages that did not fit in the ring */
	uint8_t peer[6];                /* lowest byte first */
	volatile uint16_t send_size;    /* not 0 = send[] waits; the pipe puts it back to 0 */
	uint8_t send[SEND_MAX];
	volatile uint32_t in, out;      /* bytes in the ring: 2 for the length, then the message */
	uint8_t *ring;                  /* inside the app */
	uint32_t ring_size;             /* a power of two */
	uint8_t good, spare[3];         /* 1 = the last time our program answered there; peer is still that iPhone */
	const uint32_t *area;           /* the app's first words, and what they should be: */
	uint32_t first[4];
	/* the phone's own forms */
	uint32_t timer[8];
	uint32_t security[8];
	uint32_t handler[8];
	struct { uint32_t event; uint16_t psm, zero, size, least; uint32_t rest[4]; } service;
	uint32_t packet[16];
};
#endif
