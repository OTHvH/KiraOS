/* See start.s. */
#include <stdint.h>

extern const uint32_t module_start[], module_end[];

#define R16(a) (*(volatile uint16_t *)(a))
#define R32(a) (*(volatile uint32_t *)(a))

/* ---- The computer ------------------------------------------------------------
 * The way to the USB routines of the boot ROM is from the public domain payload
 * in https://github.com/ilyakurdyukov/mediatek_flash. */

typedef struct {
	int unused[4];
	int (*recv8)(void);
	int (*send8)(int value, int flush);
	int unused2[6];
} usbio_t;

static usbio_t *find_usbio(void)
{
	uint32_t a;

	for (a = 0xFFF00000u; a < 0xFFF10000u; a += 4) {
		uint32_t timer = R32(a), usb = R32(a + 4);

		if (timer >> 16 == 0xFFF0 && usb - timer == 48 && a - usb == sizeof(usbio_t))
			return (usbio_t *)usb;
	}
	return 0;
}

static void wait_loops(uint32_t n)
{
	while (n--)
		__asm__ volatile("");
}

/* The program on the computer writes its time behind the mark: year from 2000,
 * month, day, hours, minutes, seconds. What the phone's clock says goes with it. */
struct { char mark[8]; volatile uint8_t now[6], then[3], spare[3]; } pc_time =
	{ "NKPCTIM", { 0, 0, 0, 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 } };

/* 'H' is answered with who we are. After 'G' it waits until the red key is
 * held, because the phone looks at that key to choose between a normal start and
 * its charging screen. Then it says 'K' and goes on. */
void talk(void)
{
	usbio_t *io = find_usbio();
	int c;

	pc_time.then[0] = R16(0xA0710014);
	pc_time.then[1] = R16(0xA0710018);
	pc_time.then[2] = R16(0xA071001C);
	R16(0xA0700C10) = 0;                    /* the white camera light: off */
	while (!io)
		;
	do {
		c = io->recv8() & 255;
		if (c == 'H') {
			io->send8('N', 0);
			io->send8('K', 0);
			io->send8('0', 0);
			io->send8('6', 1);
		}
	} while (c != 'G');
	while (R16(0xA0730048) & 1)
		;
	io->send8('K', 1);
	wait_loops(2000000);                    /* about 50 ms: let it leave */
	R32(0xA0060020) = R32(0xA0060024) = 0xFFFFFFFF; /* no interrupts from the boot ROM's time */
}

/* Signs for the person if the start should stop: the big screen lit means that
 * the first step worked, the small one lit means the second did too. */
static void big_light(int on)
{
	uint32_t a;

	for (a = 0xA0700C20; a <= 0xA0700C40; a += 0x10) {
		if (on)
			R16(a + 4) |= 1;
		R16(a) = on ? 0x33 : 0;
	}
}

static void small_light(void)
{
	R32(0xA0020C20) &= ~0xFu;
	R16(0xA0020014) = 1;
	R16(0xA0020314) = 1;
}

/* What the boot ROM gives BL1: a few numbers, then a copy of the first sectors */
#define given ((uint32_t *)0x7000C000)         /* BL1 only reads it, and BL2 takes the place after that */

extern uint32_t after_bl1[];

uint32_t prepare_bl1(void)
{
	uint32_t *bl1 = (uint32_t *)0x70006600;
	const uint32_t *flash = (const uint32_t *)0;
	uint32_t i;
	int32_t far;

	R32(0xA0510000) = 2;                    /* the storage is at 0 */
	(void)R32(0xA0510000);
	for (i = 0; i < 0x1C9C / 4; i++)
		bl1[i] = flash[0x800 / 4 + i];
	for (i = 0; i < 0x900 / 4; i++)
		given[i] = 0;
	for (i = 0; i < 0x800 / 4; i++)
		given[2 + i] = flash[i];
	given[0x8A8 / 4] = 2;                   /* the processor runs on a fast clock */
	/* blx to the next step, at 70006A48 */
	far = ((int32_t)after_bl1 - (0x70006A48 + 4)) >> 1;
	R16(0x70006A48) = 0xF000 | ((far >> 11) & 0x7FF);
	R16(0x70006A4A) = 0xE800 | (far & 0x7FE);
	/* It checks itself and the next step with code of the boot ROM, whose place
	 * we don't know. Both come unchanged from the storage, so that is left out. */
	R32(0x70006D34) = 0x47702001;           /* movs r0, #1; bx lr */
	R32(0x70006F00) = 0x46C02000;           /* movs r0, #0; nop */
	R16(0x70006D22) = R16(0x70006D24) = 0x46C0;
	return (uint32_t)given;
}

/* Our system runs at 0xF03D8000. The main software makes the big memory appear at
 * 0xF0000000 (at 0x10006130); before that it is only at 0, as after BL1. So all
 * that happens here uses the places at 0. */
#define MODULE  0xF03D8000u
#define EARLY   0x003D8000u
#define FREE    0x003EF000u
#define COPY    0x003EEA00u

/* Unpacks our system (see pack.py), or looks if it is there as it should be */
enum { FLAG = 0, REP = 4, DIST = 8, LENGTH = 72, LITERAL = 136, ALL = 136 + 8 * 256 };
#define LIKELY ((uint16_t *)0x003E0000u)         /* the room of our system's variables */
static const uint8_t *packed_at;
static uint32_t packed_state;

static uint32_t next_bit(uint32_t which)
{
	uint16_t *p = LIKELY + which;         /* how likely a 1 is, of 4096 */
	uint32_t one = *p, x = packed_state, r;

	while (x < 1 << 16)
		x = x << 8 | *packed_at++;
	r = x & 4095;
	x >>= 12;
	if (r < one) {
		packed_state = one * x + r;
		*p = one + ((4096 - one) >> 4);
		return 1;
	}
	packed_state = (4096 - one) * x + r - one;
	*p = one - (one >> 4);
	return 0;
}

static uint32_t number(uint32_t which)
{
	uint32_t v = 0, k = 1;

	/* never so long when all is well; the big memory may not be */
	for (; k < 1 << 16 && next_bit(which); which += 2, k <<= 1)
		if (next_bit(which + 1))
			v += k;
	return v + k;
}

static int unpack(int look)
{
	uint8_t *start = (uint8_t *)EARLY, *to = start, *end = to + module_start[0];
	uint32_t before = 0, back = 1, n, c = 0, likely;

	for (n = 0; n < ALL; n++)
		LIKELY[n] = 2048;
	packed_at = (const uint8_t *)(module_start + 1);
	packed_state = 0;
	while (to < end) {
		likely = LITERAL + (((to - start) & 1) * 4 + ((c & 255) >> 6)) * 256;
		n = c = 1;
		before = next_bit(FLAG + before * 2 + ((to - start) & 1));
		if (!before) {
			while (c < 256)
				c = c * 2 + next_bit(likely + c);
		} else if (next_bit(REP + ((to - start) & 1))) {
			n = number(LENGTH);
		} else {
			back = number(DIST);
			n = number(LENGTH + 32) + 1;
		}
		for (; n && to < end; n--) {
			if (before)
				c = to[-(int32_t)back];
			if (!look)
				*to = c;
			else if (*to != (uint8_t)c)
				return 0;
			to++;
		}
	}
	while (to < (uint8_t *)FREE)
		*to++ = 0;
	return 1;
}

void prepare_bl2(void)
{
	uint32_t *p, i;

	unpack(0);
	big_light(1);
	while (!unpack(1)) {                    /* the big memory doesn't work: blink */
		big_light(0);
		wait_loops(20000000);
		big_light(1);
		wait_loops(20000000);
	}
	/* the time has a place in the system too */
	for (p = (uint32_t *)EARLY; p < (uint32_t *)(EARLY + module_start[0]); p++)
		if (p[0] == 0x4C434B4E && p[1] == 0x004B434F) {         /* "NKCLOCK" */
			for (i = 8; i < 20; i++)
				((uint8_t *)p)[i] = ((volatile uint8_t *)&pc_time)[i];
			break;
		}
}

/* The first part of the main software, up to where it starts its tasks, runs
 * from a copy, so that we get the turn at its end. */
enum { FROM = 0x100053E0, TO = 0x10005720, ENTRY = 0x100054BC, VECTOR = 0x100053FC, LAST = 0x10005700, TASKS = 0x1000617D };

uint32_t prepare_main(uint32_t entry)
{
	uint32_t *copy = (uint32_t *)COPY, *more = copy + (TO - FROM) / 4, a, w, last, i;
	static const uint32_t end[] = {
		0xE59F3018,             /* ldr r3, install */
		0xE12FFF33,             /* blx r3 */
		0xE59F1014,             /* ldr r1, the cache */
		0xE3A00013,             /* mov r0, #0x13 */
		0xE5810000,             /* str r0, [r1] */
		0xE3A00000,             /* mov r0, #0 */
		0xE59F3008,             /* ldr r3, tasks */
		0xE12FFF13,             /* bx r3 */
		MODULE + 1, 0xA0530004, TASKS,
	};

	if (entry != VECTOR || R32(ENTRY) != 0xE10F0000 || R32(0x100056E0) != 0xE59F3018 || R32(LAST) != TASKS)
		return 0;
	for (a = FROM; a < TO; a += 4) {
		w = R32(a);
		if (a >= ENTRY && a < 0x100056E8 && (w >> 24 == 0xEB || w >> 25 == 0x7D)) {
			/* a call: too far away from here, so it goes by an address */
			uint32_t far = a + 8 + ((int32_t)(w << 8) >> 6);

			if (w >> 25 == 0x7D)
				far |= (w >> 23 & 2) | 1;
			more[0] = 0xE51FF004;
			more[1] = far;
			w = 0xEB000000 | (((uint32_t)more - (COPY + a - FROM) - 8) >> 2 & 0xFFFFFF);
			more += 2;
		}
		*copy++ = w;
	}
	last = (uint32_t)more;
	for (i = 0; i < sizeof(end) / 4; i++)
		*more++ = end[i];
	R32(COPY + LAST - FROM) = last;
	small_light();
	if (R32(0xA0530000) & 1)
		R32(0xA0530004) = 0x13;         /* bring it from the cache to memory */
	return COPY + ENTRY - FROM;
}
