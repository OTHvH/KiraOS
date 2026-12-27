/*
 * The Bluetooth side of the Browser app (WEB.APP). This part is copied into a piece of memory
 * that the phone hands out, and stays there: the phone's Bluetooth task calls it, also when the
 * app is not in memory any more.
 *
 * Two ways to the PC, while the app is open:
 * 1. The phone calls the PC: tick() tries the paired devices one after the other, on the
 *    channels in CHANNELS, where our PC program waits. Nothing has to be timed by hand.
 * 2. The PC calls the phone, on the channel where the phone waits for files (Object Push).
 *    Without the app that channel is the phone's own, as ever.
 */
#ifndef LINK_H
#define LINK_H
#include <stdint.h>

enum { LINK_MAGIC = 0x4E424B4F, RING = 0x2000, KEYS = 8, ANSWER = 32,
       CHAN = 192, PACKET = 64, ANSWER_AT = CHAN + PACKET, UP = 0x800, UP_MOST = 640, MORE = ANSWER_AT + ANSWER + 4 + UP_MOST };
/* In an answer the app itself fills in A_KEYS (a count, then KEYS events) and all from A_LOOK on. */
enum { A_KEYS = 5, A_LOOK = 14, A_KIND = 30, A_END };
enum { C_REST, C_LINK, C_CHANNEL, C_OPEN, C_CLOSING };                  /* what a call is doing */
enum { W_NOTHING, W_AWAY, W_CLOSED, W_REFUSED, W_LOST };                /* how the last one ended */

struct link {
	uint32_t magic;
	uint16_t entry, tick;           /* where these functions are, from the start */
	volatile uint32_t alive;        /* 1 = the app is open */
	volatile uint32_t beat;         /* last sign of life of the app, 32768 a second */
	volatile uint32_t open;         /* 1 = the PC is connected */
	volatile uint32_t in, out;      /* bytes put into the ring and taken from it, since ever */
	volatile uint32_t start;        /* in, when this connection began */
	volatile uint32_t sessions;     /* counts connections */
	uint8_t *ring;                  /* RING bytes inside the app */
	const uint32_t *area;           /* the app's first words, and what they should be: */
	uint32_t first[4];
	volatile uint8_t fresh;         /* 1 = Bluetooth began again: forget what was going on */
	volatile uint8_t state, why;    /* of the calls: C_, W_ */
	volatile uint8_t code;          /* the phone's own number for that */
	volatile uint8_t who;           /* which paired device */
	volatile uint32_t ticked;       /* when tick() last ran */
	uint32_t *chan;                 /* MORE bytes: the phone's own form of a channel, for our calls; of a thing to send; an answer */
	uint32_t timer[8];              /* the phone's own form */
	uint8_t *volatile lent;         /* memory from the phone for whole pictures; 0 = none, or taken back */
	const uint8_t *up;              /* UP bytes inside the app: a ring with sound from the microphone */
	volatile uint32_t up_in, up_out;
	volatile uint8_t mic;           /* 0 off, 1 on, 2 it did not start */
	uint32_t *volatile wave;        /* the phone's own note of the sound it plays from that memory, or 0 */
	uint32_t wave_size;             /* what we wrote there last as its size */
};
enum { WAVE_FROM = 2, WAVE_SIZE, WAVE_AT, WAVE_LONG = 0x08000000 };     /* words of that note */
#endif
