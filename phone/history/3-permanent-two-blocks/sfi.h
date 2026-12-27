/* Talks to the phone's storage chip. The way of doing it is from the public domain
 * payload in https://github.com/ilyakurdyukov/mediatek_flash. */
#include <stdint.h>
#define SFI(a) (*(volatile uint32_t *)(0xA0140000u + (a)))

/* Sends n bytes of m to the chip and gets back into the same place. */
static void chip(uint8_t *m, uint32_t n, uint32_t back)
{
	uint32_t i, j, w;

	for (i = 0; i < n; i += 4) {
		for (w = j = 0; j < 4 && i + j < n; j++)
			w |= (uint32_t)m[i + j] << (8 * j);
		SFI(0x800 + i) = w;
	}
	SFI(0x10) = n;
	SFI(0x14) = back;
	w = (SFI(0) | 0x1C) & ~0x10u;
	while (!(SFI(8) & 0x100))
		;
	SFI(0) = w;
	while (!(SFI(0) & 2))
		;
	while (SFI(0) & 1)
		;
	SFI(0) &= ~0x1Cu;
	for (i = 0; i < back; i++)
		m[i] = *(volatile uint8_t *)(0xA0140800u + n + i);
}

/* The chip's number (3 bytes) and its three status bytes. Reading only. */
static void chip_id(uint8_t *to)
{
	static const uint8_t ask[3] = { 0x05, 0x35, 0x15 };
	uint8_t m[4];
	int i;

	m[0] = 0x9F;
	chip(m, 1, 3);
	for (i = 0; i < 3; i++)
		to[i] = m[i];
	for (i = 0; i < 3; i++) {
		m[0] = ask[i];
		chip(m, 1, 1);
		to[3 + i] = m[0];
	}
}
