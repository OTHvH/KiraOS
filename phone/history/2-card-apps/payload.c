/*
 * Screens, keys, memory card and app menu for an MT6260 phone. It runs from the
 * chip's internal RAM only, and is gone when the battery is taken out.
 *
 * It cannot change the phone's storage: there is no flash code here, and the
 * register write command only accepts the small list of blocks in
 * write_allowed(), which leaves out the flash and its controller. It also
 * leaves out the current source of the camera light (0xA0700C10), which is
 * switched off as the very first step.
 *
 * The memory card is only read. The commands that write to or erase a card are
 * not in this program.
 *
 * The way the USB routines in the chip's boot ROM are found comes from the
 * public domain payload in https://github.com/ilyakurdyukov/mediatek_flash.
 *
 * Request:  command, length, data..., XOR of all bytes before it
 * Reply:    command, status (0 = OK), then a fixed number of data bytes
 */
#include "nk.h"

#define R8(a)  (*(volatile uint8_t *)(a))
#define R16(a) (*(volatile uint16_t *)(a))
#define R32(a) (*(volatile uint32_t *)(a))

#define FLASH_LIGHT 0xA0700C10u
#define LCD_CONFIG  0xA0450028u
#define LCD_PORT    0xA0450F80u         /* main; the outer screen is at +0x20 */

/* Memory after this program. The addresses are checked by CMD_MEMORY_TEST. */
#define APP_AREA    0x7000A600u         /* APP_MAX bytes */
#define SECTOR      ((uint8_t *)0x7000C800u)
#define STACK_TOP   0x7000D000u

/* Variables live inside the uploaded image, so nothing else is overwritten. */
#define VAR static __attribute__((section(".data")))

typedef struct {
	int unused[4];
	int (*recv8)(void);
	int (*send8)(int value, int flush);
	int unused2[6];
} usbio_t;

enum { TIMER_TABLE_SIZE = 48 };

enum { CMD_HELLO = 1, CMD_READ32, CMD_READ16, CMD_WRITE, CMD_PLL, CMD_LCD,
       CMD_FILL, CMD_TEXT, CMD_KEYS, CMD_PACE, CMD_PROBE, CMD_OUTER_ID,
       CMD_SPIN, CMD_MENU, CMD_OUTER_OFFSET, CMD_ROUND, CMD_MEMORY_TEST,
       CMD_CARD, CMD_CARD_OFF, CMD_APP_DATA, CMD_APP_RUN };

enum { OK, BAD_CHECKSUM, REFUSED, UNKNOWN };

static usbio_t *find_usbio(void)
{
	uint32_t a;

	for (a = 0xFFF00000u; a < 0xFFF10000u; a += 4) {
		uint32_t timer = R32(a), usb = R32(a + 4);

		if ((timer >> 16) == 0xFFF0 && usb - timer == TIMER_TABLE_SIZE &&
		    a - usb == sizeof(usbio_t))
			return (usbio_t *)usb;
	}
	return 0;
}

static __attribute__((noinline)) void spin(uint32_t loops)
{
	while (loops--)
		__asm__ volatile("nop");
}

static uint32_t be(const uint8_t *p, int n)
{
	uint32_t v = 0;

	while (n--)
		v = v << 8 | *p++;
	return v;
}

static int write_allowed(uint32_t a)
{
	return a == 0xA0030000u || a == 0xA0030004u ||      /* watchdog */
	       (a >= 0xA0170040u && a < 0xA0170704u) ||     /* clock generators */
	       (a >= 0xA0010100u && a < 0xA0010400u) ||     /* clock gates */
	       (a >= 0xA0020000u && a < 0xA0021000u) ||     /* pins */
	       (a >= 0xA00D0000u && a < 0xA00D0040u) ||     /* keypad */
	       (a >= 0xA0450000u && a < 0xA0451000u) ||     /* screens */
	       (a >= 0xA0700C20u && a < 0xA0700C84u);       /* screen and key lights */
}

/* The clock start-up from this phone's own boot code (at 0x70006BC8). */
static void start_plls(void)
{
	uint32_t guard;

	/* After a USB start the boot ROM leaves the processor on a fast clock.
	 * Move it to the slow one first, or the changes below stop the chip. */
	R32(0xA0010108u) = 0x8048;
	for (guard = 100000; guard && (R32(0xA0010108u) & 2); guard--)
		;
	R32(0xA0010108u) = 0x48;
	spin(2000);
	R16(0xA0170048u) = 0;
	R16(0xA017004Cu) = 0;
	R16(0xA0170700u) = 0;
	spin(2000);
	R16(0xA0170140u) |= 1;
	R16(0xA0170180u) = 0x1840;
	R16(0xA0170184u) |= 0x100;
	R16(0xA0170640u) = 1;
	R16(0xA0170100u) |= 1;
	spin(2000);
	R16(0xA0170680u) = 1;
	R16(0xA0170180u) |= 1;
	spin(20000);
	R32(0xA0010104u) |= 0x4000;
	spin(2000);
	R32(0xA0010108u) = 0x8048;
	R32(0xA001011Cu) = 0xD002;
	R32(0xA0010108u) = 0xB6A0;
	spin(20000);
}

/* ---- Drawing ---------------------------------------------------------- */

VAR uint32_t pace = 20;
VAR uint32_t outer;                     /* 1 while drawing on the outer screen */
VAR uint8_t offset_x = 0, offset_y = 0; /* of the outer screen */

/* The outer screen's select line is pin 41, driven as in the firmware. */
static void select_screen(uint32_t n)
{
	outer = n;
	if (n) {
		R16(0xA0020324u) = 0x100;               /* main screen not selected */
		R32(0xA0020C50u) &= ~0xF0u;
		R16(0xA0020024u) = 0x200;
		R16(0xA0020328u) = 0x200;
		R32(LCD_CONFIG) &= ~0x700u;
		spin(5000);
	} else {
		R32(LCD_CONFIG) &= ~7u;
	}
}

static void deselect(void)
{
	if (outer) {
		spin(500);
		R32(0xA0020C50u) &= ~0xF0u;
		R16(0xA0020024u) = 0x200;
		R16(0xA0020324u) = 0x200;
		R32(0xA0020C50u) |= 0x10u;
		spin(5000);
		outer = 0;
	}
}

static void lcd_cmd(uint32_t v)
{
	if (outer)
		R8(LCD_PORT + 0x20) = v;
	else
		R16(LCD_PORT) = v;
	spin(pace);
}

static void lcd_data(uint32_t v)
{
	if (outer)
		R8(LCD_PORT + 0x30) = v;
	else
		R16(LCD_PORT + 0x10) = v;
	spin(pace);
}

static void lcd_range(uint32_t cmd, uint32_t a, uint32_t n)
{
	uint32_t b = a + n - 1;

	lcd_cmd(cmd);
	lcd_data(a >> 8); lcd_data(a & 255);
	lcd_data(b >> 8); lcd_data(b & 255);
}

static void window(uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
	if (outer) {
		x += offset_x;
		y += offset_y;
	}
	lcd_range(0x2A, x, w);
	lcd_range(0x2B, y, h);
	lcd_cmd(0x2C);
}

static void pixel(uint32_t colour)
{
	lcd_data(colour >> 8);
	lcd_data(colour & 255);
}

static int fits(uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
	uint32_t sw = outer ? 128 : 240, sh = outer ? 128 : 320;

	return w && h && w <= sw && h <= sh && x <= sw - w && y <= sh - h;
}

/* Mixes two 5-6-5 colours; a = 0 gives p, a = 32 gives q. */
static uint32_t mix(uint32_t p, uint32_t q, uint32_t a)
{
	p = (p | p << 16) & 0x07E0F81Fu;
	q = (q | q << 16) & 0x07E0F81Fu;
	p = ((p * (32 - a) + q * a) >> 5) & 0x07E0F81Fu;
	return (p | p >> 16) & 0xFFFF;
}

/* How much of a pixel at squared distance d2 lies in a circle of radius r,
 * from 0 to 32. Distances are in half pixels. */
static uint32_t cover(int d2, int r)
{
	int over = (r + 1) * (r + 1) - d2;

	if (over <= 0)
		return 0;
	if (over >= 4 * r)
		return 32;
	return (uint32_t)(over * (8192 / r)) >> 10;
}

static void round_box(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int r,
                      uint32_t colour, uint32_t back)
{
	uint32_t i, j;

	if (!fits(x, y, w, h))
		return;
	window(x, y, w, h);
	for (j = 0; j < h; j++)
		for (i = 0; i < w; i++) {
			uint32_t ex = i < w - 1 - i ? i : w - 1 - i;
			uint32_t ey = j < h - 1 - j ? j : h - 1 - j;
			int dx = 2 * r - 1 - 2 * (int)ex, dy = 2 * r - 1 - 2 * (int)ey;

			pixel(r && dx > 0 && dy > 0 ?
			      mix(back, colour, cover(dx * dx + dy * dy, 2 * r)) : colour);
		}
}

static void fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t colour)
{
	round_box(x, y, w, h, 0, colour, 0);
}

/* 5x7 letters from ' ' to 'Z'; characters that are not needed stay empty.
 * '$' is an up arrow, '%' a down arrow, '<' and '>' are left and right. */
static const uint8_t font[59][7] = {
	['!' - 32] = { 4, 4, 4, 4, 4, 0, 4 },
	['#' - 32] = { 10, 10, 31, 10, 31, 10, 10 },
	['$' - 32] = { 4, 14, 31, 4, 4, 4, 4 },
	['%' - 32] = { 4, 4, 4, 4, 31, 14, 4 },
	['*' - 32] = { 0, 21, 14, 31, 14, 21, 0 },
	['+' - 32] = { 0, 4, 4, 31, 4, 4, 0 },
	['-' - 32] = { 0, 0, 0, 31, 0, 0, 0 },
	['.' - 32] = { 0, 0, 0, 0, 0, 4, 4 },
	['/' - 32] = { 1, 1, 2, 4, 8, 16, 16 },
	['0' - 32] = { 14, 17, 17, 17, 17, 17, 14 },
	['1' - 32] = { 4, 12, 4, 4, 4, 4, 14 },
	['2' - 32] = { 14, 17, 1, 2, 4, 8, 31 },
	['3' - 32] = { 14, 17, 1, 6, 1, 17, 14 },
	['4' - 32] = { 2, 6, 10, 18, 31, 2, 2 },
	['5' - 32] = { 31, 16, 30, 1, 1, 17, 14 },
	['6' - 32] = { 14, 16, 16, 30, 17, 17, 14 },
	['7' - 32] = { 31, 1, 2, 4, 8, 8, 8 },
	['8' - 32] = { 14, 17, 17, 14, 17, 17, 14 },
	['9' - 32] = { 14, 17, 17, 15, 1, 1, 14 },
	[':' - 32] = { 0, 4, 4, 0, 4, 4, 0 },
	['<' - 32] = { 0, 4, 12, 31, 12, 4, 0 },
	['=' - 32] = { 0, 0, 31, 0, 31, 0, 0 },
	['>' - 32] = { 0, 4, 6, 31, 6, 4, 0 },
	['A' - 32] = { 14, 17, 17, 31, 17, 17, 17 },
	['B' - 32] = { 30, 17, 17, 30, 17, 17, 30 },
	['C' - 32] = { 14, 17, 16, 16, 16, 17, 14 },
	['D' - 32] = { 30, 17, 17, 17, 17, 17, 30 },
	['E' - 32] = { 31, 16, 16, 30, 16, 16, 31 },
	['F' - 32] = { 31, 16, 16, 30, 16, 16, 16 },
	['G' - 32] = { 14, 17, 16, 23, 17, 17, 14 },
	['H' - 32] = { 17, 17, 17, 31, 17, 17, 17 },
	['I' - 32] = { 14, 4, 4, 4, 4, 4, 14 },
	['J' - 32] = { 1, 1, 1, 1, 1, 17, 14 },
	['K' - 32] = { 17, 18, 20, 24, 20, 18, 17 },
	['L' - 32] = { 16, 16, 16, 16, 16, 16, 31 },
	['M' - 32] = { 17, 27, 21, 21, 17, 17, 17 },
	['N' - 32] = { 17, 25, 21, 19, 17, 17, 17 },
	['O' - 32] = { 14, 17, 17, 17, 17, 17, 14 },
	['P' - 32] = { 30, 17, 17, 30, 16, 16, 16 },
	['Q' - 32] = { 14, 17, 17, 17, 21, 18, 13 },
	['R' - 32] = { 30, 17, 17, 30, 20, 18, 17 },
	['S' - 32] = { 15, 16, 16, 14, 1, 1, 30 },
	['T' - 32] = { 31, 4, 4, 4, 4, 4, 4 },
	['U' - 32] = { 17, 17, 17, 17, 17, 17, 14 },
	['V' - 32] = { 17, 17, 17, 17, 17, 10, 4 },
	['W' - 32] = { 17, 17, 17, 21, 21, 27, 17 },
	['X' - 32] = { 17, 17, 10, 4, 10, 17, 17 },
	['Y' - 32] = { 17, 17, 10, 4, 4, 4, 4 },
	['Z' - 32] = { 31, 1, 2, 4, 8, 16, 31 },
};

static int dot(const uint8_t *g, int r, int c)
{
	return r >= 0 && r < 7 && c >= 0 && c < 5 && (g[r] >> (4 - c) & 1);
}

/* One letter, s pixels per dot, with rounded corners and smooth diagonals. */
static void letter(uint32_t x, uint32_t y, int s, uint32_t ch, uint32_t colour, uint32_t back)
{
	const uint8_t *g;
	int r, c, i, j;

	if (!fits(x, y, 5 * s, 7 * s))
		return;
	if (ch >= 'a' && ch <= 'z')
		ch -= 32;
	g = font[ch >= ' ' && ch <= 'Z' ? ch - ' ' : 0];

	window(x, y, 5 * s, 7 * s);
	for (r = 0; r < 7; r++)
		for (i = 0; i < s; i++)
			for (c = 0; c < 5; c++)
				for (j = 0; j < s; j++) {
					int v = 2 * i < s ? -1 : 1, h = 2 * j < s ? -1 : 1;
					int k = (v < 0 ? i : s - 1 - i) + (h < 0 ? j : s - 1 - j);
					int on = dot(g, r, c), a = dot(g, r + v, c);
					int b = dot(g, r, c + h), d = dot(g, r + v, c + h);

					if (on && !a && !b && !d && 4 * k < s)
						on = 0;
					else if (!on && a && b && !d && 2 * k < s)
						on = 1;
					pixel(on ? colour : back);
				}
}

static void text(uint32_t x, uint32_t y, int s, const char *t, uint32_t n,
                 uint32_t colour, uint32_t back)
{
	for (; n--; x += 6 * s)
		letter(x, y, s, (uint8_t)*t++, colour, back);
}

static uint32_t length(const char *t)
{
	uint32_t n = 0;

	while (t[n])
		n++;
	return n;
}

/* Text in the middle of the main screen. */
static void centred(uint32_t y, int s, const char *t, uint32_t colour, uint32_t back)
{
	uint32_t n = length(t);

	text((240 - (6 * n - 1) * s) / 2, y, s, t, n, colour, back);
}

/* A number of a fixed width, padded with spaces. */
static void number(uint32_t x, uint32_t y, int s, uint32_t v, int digits, uint32_t pad,
                   uint32_t colour, uint32_t back)
{
	char t[5];
	int i;

	for (i = digits - 1; i >= 0; i--) {
		uint32_t q = v * 52429u >> 19;          /* v / 10 */

		t[i] = v || i == digits - 1 ? '0' + v - 10 * q : pad;
		v = q;
	}
	text(x, y, s, t, digits, colour, back);
}

/* ---- Keys ------------------------------------------------------------- */

/* All places where a key could show up. Reading them changes nothing. */
static const uint32_t inputs[] = {
	0xA00D0004u, 0xA00D0008u, 0xA00D000Cu, 0xA00D0010u, 0xA00D0014u, /* keypad */
	0xA0730048u,                                                     /* power key, bit 0 */
	0xA0020400u, 0xA0020410u, 0xA0020420u, 0xA0020430u, 0xA0020440u, /* pins */
	0xA0700A00u, 0xA0700A08u, 0xA0700A10u, 0xA0700A14u, 0xA0700A24u, 0xA0700A28u, 0xA0700A30u,
};
enum { INPUTS = sizeof(inputs) / sizeof(inputs[0]) };

VAR const uint8_t *key_list;            /* K_ number, input * 16 + bit (bit 15: level at rest) */
VAR uint32_t key_count, held;
VAR uint32_t loops_per_ms;
VAR uint8_t queue[4];
VAR uint32_t queued;

static void poll_keys(void)
{
	uint32_t now = 0, i, a;

	for (i = 0; i < key_count; i++) {
		uint32_t id = be(key_list + 3 * i + 1, 2);

		if ((R16(inputs[id >> 4 & 31]) >> (id & 15) & 1) != id >> 15)
			now |= 1u << key_list[3 * i];
	}
	for (a = 0; a < 32; a++)
		if ((now & ~held) >> a & 1) {
			if (queued == sizeof(queue)) {
				queue[0] = queue[1]; queue[1] = queue[2]; queue[2] = queue[3];
				queued--;
			}
			queue[queued++] = a;
		}
	held = now;
}

static int next_key(void)
{
	int a;

	if (!queued)
		return -1;
	a = queue[0];
	queue[0] = queue[1]; queue[1] = queue[2]; queue[2] = queue[3];
	queued--;
	return a;
}

static void wait_ms(uint32_t ms)
{
	while (ms--) {
		spin(loops_per_ms);
		poll_keys();
	}
}


/* ---- Time --------------------------------------------------------------- */

enum { TIME_KNOWN = 1, OUTER_WORKS = 2 };

VAR uint32_t clock_flags, clock_offset, clock_minute, in_menu;

enum { BACKDROP = 0x0884, BAR = 0x114A, TILE = 0x192B, CHOSEN = 0x3C5B, WHITE = 0xFFFF,
       PALE = 0x9D76, GOLD = 0xFE60 };

static void put_time(uint32_t x, uint32_t y, int s, uint32_t h, uint32_t m, uint32_t back)
{
	number(x, y, s, h, 2, '0', WHITE, back);
	number(x + 18 * s, y, s, m, 2, '0', WHITE, back);
}

/* Once a minute: the clock on the outer screen and in the menu's title bar. */
static void show_clock(void)
{
	uint32_t m = R16(0xA0710034u) & 63, t, h = 0;

	if (!(clock_flags & TIME_KNOWN) || m == clock_minute)
		return;
	clock_minute = m;
	t = (R16(0xA0710038u) & 31) * 60 + m + clock_offset;
	while (t >= 1440)
		t -= 1440;
	while (t >= 60) {
		t -= 60;
		h++;
	}
	if (clock_flags & OUTER_WORKS) {
		select_screen(1);
		put_time(6, 40, 4, h, t, 0);
		deselect();
		select_screen(0);
	}
	if (in_menu) {
		put_time(170, 11, 2, h, t, BAR);
		text(194, 11, 2, ":", 1, WHITE, BAR);
	}
}

static int wait_key(void)
{
	int k;

	while ((k = next_key()) < 0) {
		wait_ms(20);
		show_clock();
	}
	return k;
}

/* ---- Memory card, only reading ------------------------------------------ */

/* The card reader block, the way this phone's firmware sets it up. */
#define CARD(o)    R32(0xA0130000u + (o))
#define CARD16(o)  R16(0xA0130000u + (o))
#define CARD_POWER 0xA07001C0u          /* the card's own 3.3 V supply */

/* These are all the commands this program can send. None of them changes
 * what is on a card. */
enum { GO_IDLE = 0x000, SEND_ID = 0x502, SEND_ADDRESS = 0x303, SELECT_CARD = 0x387,
       SEND_VOLTAGE = 0x088, SEND_INFO = 0x109, SET_BLOCK_LENGTH = 0x090,
       READ_BLOCK = 0x891, NEXT_IS_APP = 0x0B7, APP_START = 0x1A9 };

/* What the PC gets to see about the card */
VAR struct {
	uint8_t step, fat_step;
	uint16_t answer;                /* command state of the last command */
	uint16_t power_before, power_after;
	uint32_t voltage, start, address, state;
	uint32_t id[4], info[4];
	uint32_t volume, cluster_size, apps;
} card;

VAR uint32_t saved_power, block_addresses, swap_bytes, card_ok;
VAR uint32_t fat_start, data_start, cluster_sectors, root_cluster, apps_cluster;

static void card_field(uint32_t reg, uint32_t mask, uint32_t value)
{
	CARD(reg) = (CARD(reg) & ~mask) | value;
}

static void card_reset(void)
{
	uint32_t n;

	CARD(0) |= 2;
	for (n = 100000; n && (CARD(0) & 2); n--)
		;
}

/* 0 = the card answered */
static int card_cmd(uint32_t cmd, uint32_t arg)
{
	uint32_t n, s = 0;

	for (n = 200000; n && (CARD16(0x2C) & 3); n--)
		;
	(void)CARD16(0x08);
	(void)CARD16(0x40);
	(void)CARD16(0x44);
	CARD(0x28) = arg;
	CARD(0x24) = cmd;
	for (n = 1000000; n && !(s = CARD16(0x40)); n--)
		;
	card.answer = s;
	return (s & 7) != 1;
}

static int read_try(uint32_t lba, uint32_t *to)
{
	uint32_t i, n, s = 0;

	if (card_cmd(READ_BLOCK, block_addresses ? lba : lba << 9) || (CARD(0x30) & 0xFDF90008u))
		return 1;
	for (i = 0; i < 128; i++) {
		for (n = 400000; !(CARD16(0x04) & 4); n--)
			if (!n)
				return 2;
		n = CARD(0x10);
		if (swap_bytes)
			n = n << 24 | (n & 0xFF00) << 8 | (n >> 8 & 0xFF00) | n >> 24;
		to[i] = n;
	}
	for (n = 400000; n && !(s = CARD16(0x44)); n--)
		;
	return (s & 0x3FF) != 1 ? 3 : 0;
}

/* Reads 512 bytes. 0 = good */
static int card_read(uint32_t lba, void *to)
{
	int i, r = 1;

	for (i = 0; i < 4 && r; i++) {
		if (i) {
			card.state = CARD16(0x04) | CARD16(0x44) << 16;
			card_reset();
			wait_ms(5);
		}
		r = read_try(lba, to);
	}
	return r;
}

/* speed: the clock is divided by 4 * speed for reading; source: as the
 * firmware (0) or the other clock input (1) */
static int card_start(uint32_t speed, uint32_t source)
{
	uint32_t n, i;

	card_ok = 0;
	for (i = 0; i < sizeof(card); i++)
		((uint8_t *)&card)[i] = 0;
	R32(0xA0010324u) = 8;                           /* clock of the reader on */
	R32(0xA001010Cu) |= 1;
	card.power_before = R16(CARD_POWER);
	if (!saved_power)
		saved_power = card.power_before | 0x10000;
	R16(CARD_POWER) = (R16(CARD_POWER) & ~0x1F1u) | 0x20;   /* 3.3 V, off */
	wait_ms(20);
	R16(CARD_POWER) |= 1;
	wait_ms(60);
	card.power_after = R16(CARD_POWER);

	CARD(0) |= 1;
	CARD(0) |= 1u << 21;
	card_field(0, 0xFu << 24, 1u << 24);
	CARD(0x0C) = 7;
	card_field(0, 1u << 19 | 1u << 16 | 1u << 17, 0);
	CARD(0x4C) = ~0u;
	card_reset();
	card_field(0x14, 0x030000FFu, 0x01200009u);
	card_field(0x80, 0xC0, 0);
	card_field(0x20, 0xFF000000u, 0x50000000u);
	card_field(0, 1u << 23, 0);
	card_field(0x20, 1u << 16 | 1u << 15 | 0xFFF, 512);
	card_field(0, 0xFF18, 103u << 8);               /* slow, about 240 kHz */
	CARD(0x20) |= 1u << 16;
	CARD(0x18) = 0x22222;
	CARD(0) |= 0x80;                                /* let the clock run a while */
	wait_ms(5);
	CARD(0) &= ~0x80u;

	card.step = 1;
	card_cmd(GO_IDLE, 0);
	wait_ms(2);
	card.step = 2;
	n = 0x00FF8000u;
	if (!card_cmd(SEND_VOLTAGE, 0x1AA)) {
		card.voltage = CARD(0x30);
		if ((card.voltage & 0xFFF) != 0x1AA)
			return 1;
		n |= 0x40000000u;                       /* a card from after 2006 */
	} else {
		card_reset();
		card_cmd(GO_IDLE, 0);
	}
	for (i = 0;; i++) {
		card.step = 3;
		if (card_cmd(NEXT_IS_APP, 0))
			return 1;
		card.step = 4;
		if (card_cmd(APP_START, n))
			return 1;
		card.start = CARD(0x30);
		if (card.start >> 31)
			break;
		if (i == 150)
			return 1;
		wait_ms(10);
	}
	block_addresses = card.start >> 30 & 1;
	card.step = 5;
	if (card_cmd(SEND_ID, 0))
		return 1;
	for (i = 0; i < 4; i++)
		card.id[i] = CARD(0x30 + 4 * i);
	card.step = 6;
	if (card_cmd(SEND_ADDRESS, 0))
		return 1;
	card.address = CARD(0x30);
	card.step = 7;
	if (card_cmd(SEND_INFO, card.address & 0xFFFF0000u))
		return 1;
	for (i = 0; i < 4; i++)
		card.info[i] = CARD(0x30 + 4 * i);
	card.step = 8;
	if (card_cmd(SELECT_CARD, card.address & 0xFFFF0000u))
		return 1;
	for (n = 400000; n && (CARD16(0x2C) & 0x10); n--)
		;
	CARD(0x14) |= 1u << 19;
	if (!source)
		R32(0xA001010Cu) &= ~1u;
	card_field(0x20, 1u << 16, 0);
	card_field(0, 0xFF00, speed << 8);
	CARD(0x20) |= 1u << 16;
	card.step = 9;
	if (card_cmd(SET_BLOCK_LENGTH, 512))
		return 1;
	card.step = 10;
	swap_bytes = 0;
	if (card_read(0, SECTOR))
		return 1;
	if (SECTOR[509] == 0x55 && SECTOR[508] == 0xAA) {
		swap_bytes = 1;
		if (card_read(0, SECTOR))
			return 1;
	}
	card.step = 11;
	card_ok = 1;
	return 0;
}

static void card_off(void)
{
	card_ok = 0;
	if (saved_power) {
		R32(0xA0010314u) = 8;
		R16(CARD_POWER) = saved_power;
		saved_power = 0;
	}
}

/* ---- Files (FAT32) -------------------------------------------------------- */

static uint32_t le16(uint32_t at) { return SECTOR[at] | SECTOR[at + 1] << 8; }
static uint32_t le32(uint32_t at) { return le16(at) | le16(at + 2) << 16; }

static uint32_t cluster_lba(uint32_t c)
{
	return data_start + (c - 2) * cluster_sectors;
}

/* The cluster after c, or 0 at the end */
static uint32_t next_cluster(uint32_t c)
{
	uint32_t n;

	if (card_read(fat_start + (c >> 7), SECTOR))
		return 0;
	n = le32((c & 127) * 4) & 0x0FFFFFFFu;
	return n < 2 || n >= 0x0FFFFFF7u ? 0 : n;
}

static int same(const uint8_t *p, const char *t, int n)
{
	while (n--)
		if (*p++ != (uint8_t)*t++)
			return 0;
	return 1;
}

/* Looks through a folder: for the folder called name, or for the file number
 * index with the ending ext. */
static int search(uint32_t folder, const char *name, const char *ext, uint32_t index,
                  struct nk_file *f)
{
	uint32_t s, i, j, steps = 0;

	while (folder && steps++ < 1000) {
		for (s = 0; s < cluster_sectors; s++) {
			if (card_read(cluster_lba(folder) + s, SECTOR))
				return 0;
			for (i = 0; i < 512; i += 32) {
				const uint8_t *e = SECTOR + i;

				if (!e[0])
					return 0;
				/* deleted, hidden, a label or part of a long name */
				if (e[0] == 0xE5 || (e[11] & 0x0A) || !(e[11] & 0x10) != !name)
					continue;
				if (name ? !same(e, name, 11) : !same(e + 8, ext, 3) || index--)
					continue;
				f->cluster = le16(i + 20) << 16 | le16(i + 26);
				f->size = f->left = le32(i + 28);
				f->sector = 0;
				for (j = 0; j < 8; j++)
					f->name[j] = e[j];
				f->name[8] = 0;
				return 1;
			}
		}
		folder = next_cluster(folder);
	}
	return 0;
}

static int find_file(struct nk_file *f, const char *dir, const char *ext, uint32_t index)
{
	uint32_t folder = apps_cluster;
	char name[11];
	int i;

	if (!folder)
		return 0;
	if (dir) {
		for (i = 0; i < 11; i++)
			name[i] = *dir ? *dir++ : ' ';
		if (!search(folder, name, 0, 0, f))
			return 0;
		folder = f->cluster;
	}
	return search(folder, 0, ext, index, f);
}

static int read_file(struct nk_file *f, void *to)
{
	uint32_t n;

	if (!f->left)
		return 0;
	if (f->sector == cluster_sectors) {
		f->sector = 0;
		f->cluster = next_cluster(f->cluster);
	}
	if (f->cluster < 2 || card_read(cluster_lba(f->cluster) + f->sector++, to))
		return 0;
	n = f->left < 512 ? f->left : 512;
	f->left -= n;
	return n;
}

static int fat_start_up(void)
{
	uint32_t start = 0, i;
	struct nk_file f;

	apps_cluster = 0;
	card.fat_step = 1;
	if (le16(510) != 0xAA55)
		return 1;
	if (!same(SECTOR + 82, "FAT32", 5)) {
		/* a list of partitions: take the first FAT32 one */
		for (i = 446; i < 510 && SECTOR[i + 4] != 0x0B && SECTOR[i + 4] != 0x0C; i += 16)
			;
		card.fat_step = 2;
		if (i >= 510)
			return 1;
		start = le32(i + 8);
		if (card_read(start, SECTOR))
			return 1;
	}
	card.volume = start;
	card.fat_step = 3;
	if (le16(510) != 0xAA55 || !same(SECTOR + 82, "FAT32", 5) || le16(11) != 512 || !SECTOR[13])
		return 1;
	cluster_sectors = card.cluster_size = SECTOR[13];
	fat_start = start + le16(14);
	data_start = fat_start + SECTOR[16] * le32(36);
	root_cluster = le32(44);
	card.fat_step = 4;
	if (!search(root_cluster, "APPS       ", 0, 0, &f))
		return 1;
	apps_cluster = f.cluster;
	card.fat_step = 5;
	while (find_file(&f, 0, "APP", card.apps))
		card.apps++;
	return 0;
}

/* ---- Menu and apps -------------------------------------------------------- */

/* An .APP file: one sector with this at its start, three with the picture (48x48,
 * four bits per dot), then the code. */
struct app_head {
	char magic[4];
	uint16_t api, slot;             /* slot: where the app's own number is kept */
	uint32_t size, memory, sum;     /* of the code */
	char name[12];
	uint16_t palette[16];
};
#define HEAD ((const struct app_head *)SECTOR)

VAR uint16_t best[16] = { 0 };
VAR uint32_t rnd;
VAR uint32_t chosen;

static uint32_t random(void)
{
	rnd ^= rnd << 13;
	rnd ^= rnd >> 17;
	rnd ^= rnd << 5;
	return rnd;
}

static uint32_t held_keys(void) { return held; }

static void forget_keys(void) { queued = 0; }

static void app_text(uint32_t x, uint32_t y, int s, const char *t, uint32_t colour, uint32_t back)
{
	text(x, y, s, t, length(t), colour, back);
}

static void run_app(uint32_t slot)
{
	struct nk nk;

	nk.version = NK_API;
	nk.best = &best[slot & 15];
	nk.screen = select_screen;
	nk.box = round_box;
	nk.text = app_text;
	nk.centred = centred;
	nk.number = number;
	nk.window = window;
	nk.pixel = pixel;
	nk.mix = mix;
	nk.cover = cover;
	nk.wait = wait_ms;
	nk.key = next_key;
	nk.wait_key = wait_key;
	nk.held = held_keys;
	nk.forget_keys = forget_keys;
	nk.random = random;
	nk.find = find_file;
	nk.read = read_file;
	in_menu = 0;
	queued = 0;
	select_screen(0);
	((void (*)(const struct nk *))(APP_AREA | 1))(&nk);
	deselect();
	select_screen(0);
	queued = 0;
	held = ~0u;
}

static int open_app(uint32_t index, struct nk_file *f)
{
	return find_file(f, 0, "APP", index) && read_file(f, SECTOR) == 512 &&
	       same((const uint8_t *)HEAD->magic, "NKAP", 4);
}

enum { TILE_W = 104, TILE_H = 86 };

static void draw_tile(uint32_t index)
{
	uint32_t place = index, x, y, i, j, back = index == chosen ? CHOSEN : TILE, colour;
	uint16_t palette[16];
	struct nk_file f;
	const char *name = "NOT AN APP";
	int good;

	while (place >= 6)
		place -= 6;
	x = place & 1 ? 124 : 12;
	y = 42 + (place >> 1) * 92;
	round_box(x, y, TILE_W, TILE_H, 12, back, BACKDROP);
	good = open_app(index, &f);
	if (good) {
		SECTOR[20 + 8] = 0;             /* room for 8 letters */
		name = HEAD->name;
	} else if (f.cluster) {
		for (i = 8; i && f.name[i - 1] == ' '; i--)
			f.name[i - 1] = 0;
		name = f.name;
	}
	i = length(name) * 12 - 2;
	app_text(x + (TILE_W - i) / 2, y + 65, 2, name, index == chosen ? WHITE : PALE, back);
	if (!good)
		return;
	for (i = 0; i < 16; i++)
		palette[i] = HEAD->palette[i];
	window(x + 28, y + 9, 48, 48);
	for (i = 0; i < 48 * 48; i++) {
		uint32_t a = i % 48, b2 = i / 48;
		int dx, dy;

		if (!(i & 1023) && !read_file(&f, SECTOR))
			for (j = 0; j < 512; j++)
				SECTOR[j] = 0;
		colour = palette[SECTOR[(i & 1023) >> 1] >> (i & 1 ? 0 : 4) & 15];
		dx = 19 - 2 * (int)(a < 47 - a ? a : 47 - a);
		dy = 19 - 2 * (int)(b2 < 47 - b2 ? b2 : 47 - b2);
		pixel(dx > 0 && dy > 0 ? mix(back, colour, cover(dx * dx + dy * dy, 20)) : colour);
	}
}

static void draw_menu(void)
{
	uint32_t first = chosen - chosen % 6, i;

	in_menu = 1;
	clock_minute = 99;
	fill(0, 0, 240, 36, BAR);
	fill(0, 36, 240, 284, BACKDROP);
	app_text(14, 11, 2, "MY APPS", GOLD, BAR);
	show_clock();
	if (!card.apps)
		centred(150, 2, "NO APPS ON CARD", WHITE, BACKDROP);
	for (i = first; i < first + 6 && i < card.apps; i++)
		draw_tile(i);
}

static int load_app(struct nk_file *f, uint32_t *slot)
{
	uint32_t size = HEAD->size, memory = HEAD->memory, sum = HEAD->sum, i;
	uint8_t *to = (uint8_t *)APP_AREA;

	*slot = HEAD->slot;
	if (HEAD->api != NK_API || !size || (size & 3) || memory < size || memory > APP_MAX)
		return 0;
	for (i = 0; i < 3; i++)
		read_file(f, SECTOR);
	for (i = 0; i < APP_MAX; i++)
		to[i] = 0;
	for (i = 0; i < size; i += 512) {
		uint32_t j;

		if (!read_file(f, SECTOR))
			return 0;
		for (j = 0; j < 512 && i + j < size; j++)
			to[i + j] = SECTOR[j];
	}
	for (i = 0; i < size; i += 4)
		sum -= R32(APP_AREA + i);
	return !sum;
}

static void menu(void)
{
	struct nk_file f;
	uint32_t old, slot;
	int k;

	select_screen(0);
	held = ~0u;
	queued = 0;
	if (chosen >= card.apps)
		chosen = 0;
	draw_menu();
	while ((k = wait_key()) != K_END) {
		old = chosen;
		if ((k == K_UP || k == K_0 + 2) && chosen >= 2)
			chosen -= 2;
		if ((k == K_DOWN || k == K_0 + 8) && chosen + 2 < card.apps)
			chosen += 2;
		if ((k == K_LEFT || k == K_0 + 4) && chosen)
			chosen--;
		if ((k == K_RIGHT || k == K_0 + 6) && chosen + 1 < card.apps)
			chosen++;
		if (old / 6 != chosen / 6) {
			draw_menu();
		} else if (old != chosen) {
			draw_tile(old);
			draw_tile(chosen);
		}
		if ((k == K_OK || k == K_0 + 5 || k == K_CALL || k == K_LSOFT) && chosen < card.apps) {
			if (open_app(chosen, &f) && load_app(&f, &slot)) {
				run_app(slot);
			} else {
				round_box(20, 130, 200, 60, 12, 0xA000, BACKDROP);
				centred(153, 2, "CANNOT OPEN IT", WHITE, 0xA000);
				wait_ms(1500);
			}
			draw_menu();
		}
	}
	in_menu = 0;
}

static void run_loaded(void) { run_app(chosen); }

/* Menu and apps get a stack of their own, above everything else. */
static __attribute__((naked, noinline)) void on_stack(void (*f)(void) __attribute__((unused)),
                                                     uint32_t top __attribute__((unused)))
{
	__asm__ volatile(
		"push	{r4, lr}\n"
		"mov	r4, sp\n"
		"mov	sp, r1\n"
		"blx	r0\n"
		"mov	sp, r4\n"
		"pop	{r4, pc}\n");
}

/* The address of the first bad word, or 0 */
static uint32_t memory_test(void)
{
	uint32_t a, k;

	for (k = 0; k < 2; k++) {
		for (a = APP_AREA; a < STACK_TOP; a += 4)
			R32(a) = k ? ~a : a;
		for (a = APP_AREA; a < STACK_TOP; a += 4)
			if (R32(a) != (k ? ~a : a))
				return a;
	}
	return 0;
}

/* ---- Commands from the PC ----------------------------------------------- */

VAR uint8_t b[256] = { 0 }, reply[100] = { 0 };

void payload_main(void)
{
	usbio_t *io;

	R16(FLASH_LIGHT) = 0;
	io = find_usbio();
	while (!io)
		;

	for (;;) {
		uint32_t cmd = io->recv8() & 255, len = io->recv8() & 255;
		uint32_t sum = cmd ^ len, status = OK, out = 0, i, n;

		for (i = 0; i < len; i++) {
			b[i] = io->recv8();
			sum ^= b[i];
		}
		R32(0xA0030008u) = 0x1971;      /* tell the watchdog we are alive */
		if (sum != (uint32_t)(io->recv8() & 255)) {
			status = BAD_CHECKSUM;
			goto answer;
		}

		switch (cmd) {
		case CMD_HELLO:
			reply[0] = 'N'; reply[1] = 'K'; reply[2] = '0'; reply[3] = '4';
			out = 4;
			break;
		case CMD_READ32:
		case CMD_READ16:
			n = be(b, 4);
			n = cmd == CMD_READ32 ? R32(n) : R16(n);
			for (i = 0; i < 4; i++)
				reply[i] = n >> (24 - 8 * i);
			out = 4;
			break;
		case CMD_WRITE:
			n = be(b + 1, 4);
			if (!write_allowed(n))
				status = REFUSED;
			else if (b[0] == 2)
				R16(n) = be(b + 5, 4);
			else
				R32(n) = be(b + 5, 4);
			break;
		case CMD_PLL:
			start_plls();
			break;
		case CMD_LCD:           /* screen, command, data... */
			select_screen(b[0]);
			lcd_cmd(b[1]);
			for (i = 2; i < len; i++)
				lcd_data(b[i]);
			deselect();
			break;
		case CMD_FILL:          /* screen, x, y, width, height, colour */
		case CMD_ROUND:         /* the same, then background and radius */
			select_screen(b[0]);
			if (!fits(be(b + 1, 2), be(b + 3, 2), be(b + 5, 2), be(b + 7, 2)))
				status = REFUSED;
			else
				round_box(be(b + 1, 2), be(b + 3, 2), be(b + 5, 2), be(b + 7, 2),
				          cmd == CMD_ROUND ? b[13] : 0, be(b + 9, 2), be(b + 11, 2));
			deselect();
			break;
		case CMD_TEXT:          /* screen, x, y, scale, colour, background, letters */
			select_screen(b[0]);
			if (len < 11 || !fits(be(b + 1, 2), be(b + 3, 2), (6 * (len - 10) - 1) * b[5], 7 * b[5]))
				status = REFUSED;
			else
				text(be(b + 1, 2), be(b + 3, 2), b[5], (char *)b + 10, len - 10,
				     be(b + 6, 2), be(b + 8, 2));
			deselect();
			break;
		case CMD_KEYS:
			for (i = 0; i < INPUTS; i++) {
				n = R16(inputs[i]);
				reply[2 * i] = n >> 8;
				reply[2 * i + 1] = n;
			}
			out = 2 * INPUTS;
			break;
		case CMD_PROBE:
			/* One harmless screen command (NOP), and the state of the
			 * screen block before it, right after it, and later. */
			for (i = 100000; i && (R16(0xA0450000u) & 1); i--)
				;
			for (i = 0; i < 3; i++) {
				n = R16(0xA0450000u);
				reply[2 * i] = n >> 8;
				reply[2 * i + 1] = n;
				if (i == 0)
					R16(LCD_PORT) = 0;
				if (i == 1)
					spin(50000);
			}
			out = 6;
			break;
		case CMD_PACE:
			pace = be(b, 2);
			break;
		case CMD_OUTER_ID:      /* asks the outer screen what it is */
			R32(LCD_CONFIG) &= ~0x01000000u;
			select_screen(1);
			lcd_cmd(4);
			for (i = 0; i < 4; i++)
				reply[i] = R8(LCD_PORT + 0x30);
			deselect();
			R32(LCD_CONFIG) |= 0x01000000u;
			out = 4;
			break;
		case CMD_OUTER_OFFSET:
			offset_x = b[0];
			offset_y = b[1];
			break;
		case CMD_SPIN:          /* lets the PC measure how fast the chip counts */
			spin(be(b, 4));
			break;
		case CMD_MEMORY_TEST:   /* also tells where the boot ROM's stack is */
			n = memory_test();
			for (i = 0; i < 4; i++) {
				reply[i] = n >> (24 - 8 * i);
				reply[4 + i] = (uint32_t)&io >> (24 - 8 * i);
			}
			out = 8;
			break;
		case CMD_CARD:          /* loops per ms, speed, clock source */
			loops_per_ms = 16 * be(b, 2);
			key_count = 0;
			if (len != 4 || !b[2])
				status = REFUSED;
			else if (!card_start(b[2], b[3]))
				fat_start_up();
			for (i = 0; i < sizeof(card); i++)
				reply[i] = ((uint8_t *)&card)[i];
			out = sizeof(card);
			break;
		case CMD_CARD_OFF:
			card_off();
			break;
		case CMD_APP_DATA:      /* place, bytes: an app that comes over the cable */
			n = be(b, 2);
			if (len < 3 || n + len - 2 > APP_MAX) {
				status = REFUSED;
				break;
			}
			if (!n)
				for (i = 0; i < APP_MAX; i += 4)
					R32(APP_AREA + i) = 0;
			for (i = 2; i < len; i++)
				R8(APP_AREA + n + i - 2) = b[i];
			break;
		case CMD_MENU:
		case CMD_APP_RUN:       /* loops, random, clock, offset, slot, 16 numbers, keys */
			loops_per_ms = 16 * be(b, 2);
			rnd = be(b + 2, 2) | 0x10000;
			clock_flags = b[4];
			clock_offset = be(b + 5, 2);
			clock_minute = 99;
			for (i = 0; i < 16; i++)
				best[i] = be(b + 8 + 2 * i, 2);
			key_list = b + 40;
			key_count = (len - 40) / 3;
			held = ~0u;
			if (len < 43 || clock_offset >= 1440 || (cmd == CMD_MENU && !card_ok)) {
				status = REFUSED;
				break;
			}
			if (cmd == CMD_APP_RUN)
				chosen = b[7];
			on_stack(cmd == CMD_MENU ? menu : run_loaded, STACK_TOP);
			if (cmd == CMD_APP_RUN)
				chosen = 0;
			for (i = 0; i < 16; i++) {
				reply[2 * i] = best[i] >> 8;
				reply[2 * i + 1] = best[i];
			}
			out = 32;
			break;
		default:
			status = UNKNOWN;
		}
answer:
		io->send8(cmd, 1);
		io->send8(status, 1);
		for (i = 0; i < out; i++)
			io->send8(reply[i], 1);
	}
}
