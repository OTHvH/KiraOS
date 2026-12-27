/* The program for the final session: puts single 4 KB blocks into the phone's storage.
 * A block comes over the cable completely first and is checked. Only then the storage is
 * touched, without needing the cable or the computer, and read back, up to three times.
 * It refuses the start-up part (below 0x5000) and the phone's private part (from 0x3A0000). */
#include "sfi.h"

typedef struct {
	int unused[4];
	int (*recv8)(void);
	int (*send8)(int value, int flush);
	int unused2[6];
} usbio_t;

enum { BLOCK = 4096, FIRST = 0x5000, END = 0x3A0000 };
#define block ((uint8_t *)0x7000A000u)
#define R32(a) (*(volatile uint32_t *)(a))

static usbio_t *find_usbio(void)
{
	uint32_t a;

	for (a = 0xFFF00000u; a < 0xFFF10000u; a += 4)
		if (R32(a) >> 16 == 0xFFF0 && R32(a + 4) - R32(a) == 48 && a - R32(a + 4) == sizeof(usbio_t))
			return (usbio_t *)R32(a + 4);
	return 0;
}

static void ask(uint8_t *m, uint32_t what, uint32_t at)
{
	m[0] = what;
	m[1] = at >> 16;
	m[2] = at >> 8;
	m[3] = at;
}

/* Waits until the chip is ready; 0 = it takes far too long */
static int ready(void)
{
	uint32_t n;
	uint8_t m[4];

	for (n = 0; n < 4000000; n++) {
		m[0] = 0x05;
		chip(m, 1, 1);
		if (!(m[0] & 1))
			return 1;
	}
	return 0;
}

static int allow(void)
{
	uint8_t m[4];

	m[0] = 0x06;
	chip(m, 1, 0);
	m[0] = 0x05;
	chip(m, 1, 1);
	return m[0] & 2;
}

static int same(uint32_t at)
{
	uint8_t m[132];
	uint32_t i, j;

	for (i = 0; i < BLOCK; i += 128) {
		ask(m, 0x03, at + i);
		chip(m, 4, 128);
		for (j = 0; j < 128; j++)
			if (m[j] != block[i + j])
				return 0;
	}
	return 1;
}

static int put(uint32_t at)
{
	uint8_t m[132];
	uint32_t i, j, k, all;

	if (at < FIRST || at >= END || (at & (BLOCK - 1)))
		return 'N';
	for (k = 0; k < 3; k++) {
		if (same(at))
			return 'K';
		if (!ready() || !allow())
			return 'P';                     /* the chip doesn't allow it */
		ask(m, 0x20, at);
		chip(m, 4, 0);
		if (!ready())
			return 'T';
		for (i = 0; i < BLOCK; i += 128) {
			for (all = 255, j = 0; j < 128; j++)
				all &= m[4 + j] = block[i + j];
			if (all == 255)
				continue;
			if (!allow())
				return 'P';
			ask(m, 0x02, at + i);
			chip(m, 132, 0);
			if (!ready())
				return 'T';
		}
	}
	return same(at) ? 'K' : 'X';
}

void work(void)
{
	usbio_t *io = find_usbio();
	uint32_t at, sum, i;
	uint8_t m[8];
	int c;

	*(volatile uint16_t *)0xA0700C10 = 0;   /* the white camera light: off */
	while (!io)
		;
	for (;;) {
		c = io->recv8() & 255;
		if (c == 'H') {
			for (i = 0; i < 4; i++)
				io->send8("NKW1"[i], i == 3);
		} else if (c == 'I') {
			chip_id(m);
			for (i = 0; i < 6; i++)
				io->send8(m[i], i == 5);
		} else if (c == 'B') {
			for (at = i = 0; i < 3; i++)
				at = at << 8 | (io->recv8() & 255);
			for (sum = at, i = 0; i < BLOCK; i++) {
				block[i] = io->recv8();
				sum = (sum << 5 | sum >> 27) + block[i];
			}
			for (i = 0; i < 4; i++)
				sum -= (uint32_t)(io->recv8() & 255) << (8 * i);
			io->send8(sum ? 'S' : 'O', 1);  /* it arrived well, or not */
			if (!sum)
				io->send8(put(at), 1);
		}
	}
}
