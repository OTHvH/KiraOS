/*
 * Screens, keys and Snake for an MT6260 phone. It runs from the chip's
 * internal RAM only, and is gone when the battery is taken out.
 *
 * It cannot change the phone's storage: there is no flash code here, and the
 * register write command only accepts the small list of blocks in
 * write_allowed(), which leaves out the flash and its controller. It also
 * leaves out the current source of the camera light (0xA0700C10), which is
 * switched off as the very first step.
 *
 * The way the USB routines in the chip's boot ROM are found comes from the
 * public domain payload in https://github.com/ilyakurdyukov/mediatek_flash.
 *
 * Request:  command, length, data..., XOR of all bytes before it
 * Reply:    command, status (0 = OK), then a fixed number of data bytes
 */
#include <stdint.h>

#define R8(a)  (*(volatile uint8_t *)(a))
#define R16(a) (*(volatile uint16_t *)(a))
#define R32(a) (*(volatile uint32_t *)(a))

#define FLASH_LIGHT 0xA0700C10u
#define LCD_CONFIG  0xA0450028u
#define LCD_PORT    0xA0450F80u         /* main; the outer screen is at +0x20 */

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
       CMD_SPIN, CMD_GAME, CMD_OUTER_OFFSET, CMD_ROUND };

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
	const uint8_t *g = font[ch >= ' ' && ch <= 'Z' ? ch - ' ' : 0];
	int r, c, i, j;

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

/* Text in the middle of the main screen. */
static void centred(uint32_t y, int s, const char *t, uint32_t colour, uint32_t back)
{
	uint32_t n = 0;

	while (t[n])
		n++;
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

enum { UP, RIGHT, DOWN, LEFT, SELECT, PAUSE, EXIT };

VAR const uint8_t *key_list;            /* action, input * 16 + bit (bit 15: level at rest) */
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
	for (a = 0; a <= EXIT; a++)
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

/* ---- Clock on the outer screen ----------------------------------------- */

VAR uint32_t clock_on, clock_offset, clock_minute;

static void show_clock(void)
{
	uint32_t m = R16(0xA0710034u) & 63, t, h = 0;

	if (!clock_on || m == clock_minute)
		return;
	clock_minute = m;
	t = (R16(0xA0710038u) & 31) * 60 + m + clock_offset;
	while (t >= 1440)
		t -= 1440;
	while (t >= 60) {
		t -= 60;
		h++;
	}
	select_screen(1);
	number(6, 40, 4, h, 2, '0', 0xFFFF, 0);
	number(78, 40, 4, t, 2, '0', 0xFFFF, 0);
	deselect();
	select_screen(0);
}

/* ---- Snake ------------------------------------------------------------- */

enum { COLS = 15, ROWS = 18, CELL = 16, TOP = 32, STEPS = 8, NONE = 0xFFFF };

enum { LAWN1 = 0xAEAA, LAWN2 = 0xA689, BAR = 0x4BA5, PANEL = 0x2A45,
       BODY = 0x43BD, LIGHT = 0x751F, DARK = 0x2A36, WHITE = 0xFFFF, BLACK = 0x0000,
       APPLE = 0xE8E4, STEM = 0x71E3, LEAF = 0x3DA6, GOLD = 0xFE60 };

/* Body squares: 0x80 | direction to the next piece << 2 | direction to the one before */
VAR uint8_t grid[ROWS * COLS] = { 0 };
VAR uint32_t old_head, head, old_tail, tail;   /* squares */
VAR uint32_t heading, step, growing, moving;
VAR uint32_t food, bonus, bonus_left, rnd;

static const int8_t dir_x[4] = { 0, 1, 0, -1 }, dir_y[4] = { -1, 0, 1, 0 };

static uint32_t square_at(uint32_t c, uint32_t d)
{
	int y = 0, x = c;

	while (x >= COLS) {
		x -= COLS;
		y++;
	}
	x += dir_x[d];
	y += dir_y[d];
	x = x < 0 ? COLS - 1 : x == COLS ? 0 : x;
	y = y < 0 ? ROWS - 1 : y == ROWS ? 0 : y;
	return y * COLS + x;
}

static int sq(int v) { return v * v; }

/* Squared distance from (x, y) to the line from a to b along direction d. */
static int line_distance(int x, int y, uint32_t d, int a, int b)
{
	int along = x * dir_x[d] + y * dir_y[d], side = x * dir_y[d] - y * dir_x[d];

	along = along < a ? along - a : along > b ? along - b : 0;
	return along * along + side * side;
}

/* Draws one square. All distances are in half pixels from its middle, so a
 * square reaches from -16 to 16 and the next one's middle is 32 away. */
static void draw_square(uint32_t c)
{
	uint32_t row = 0, col = c, g = grid[c], lawn;
	int d0 = -1, d1 = -1, a0 = 0, b0 = 32, a1 = 0, b1 = 32, hx = 99, hy = 99;
	int x, y, s = 4 * step;

	while (col >= COLS) {
		col -= COLS;
		row++;
	}
	lawn = (row + col) & 1 ? LAWN1 : LAWN2;
	if (g) {
		d0 = g & 3;                             /* towards the tail */
		d1 = g >> 2 & 3;                        /* towards the head */
		if (c == head) {
			d1 = -1;
			a0 = 32 - s;
			hx = dir_x[d0] * a0;
			hy = dir_y[d0] * a0;
		} else if (c == old_head) {
			b1 = s;
			hx = dir_x[d1] * s;
			hy = dir_y[d1] * s;
		}
		if (c == old_tail && moving) {
			d0 = -1;
			a1 = s;
		} else if (c == tail) {
			if (moving)
				b0 = 32 - s;
			else
				d0 = -1;
		}
	}
	window(col * CELL, TOP + row * CELL, CELL, CELL);
	for (y = -15; y < 16; y += 2)
		for (x = -15; x < 16; x += 2) {
			uint32_t p = lawn;

			if (g) {
				int d = 9999, e;

				if (d0 >= 0)
					d = line_distance(x, y, d0, a0, b0);
				if (d1 >= 0 && (e = line_distance(x, y, d1, a1, b1)) < d)
					d = e;
				if (d < 169) {
					uint32_t skin = d > 110 ? DARK : d > 60 ? BODY : mix(LIGHT, BODY, d >> 1);

					if (d < 60 && sq(x) + sq(y) < 26)
						skin = BODY;            /* a spot on every piece */
					p = mix(p, skin, cover(d, 12));
				}
				d = sq(x - hx) + sq(y - hy);
				if (d < 225) {
					int fx = dir_x[heading], fy = dir_y[heading];
					int fwd = (x - hx) * fx + (y - hy) * fy;
					int side = (x - hx) * fy - (y - hy) * fx;

					p = mix(p, d > 150 ? DARK : d > 90 ? BODY : LIGHT, cover(d, 14));
					side = side < 0 ? -side : side;
					e = sq(fwd - 3) + sq(side - 7);
					p = mix(p, WHITE, cover(e, 5));
					e = sq(fwd - 5) + sq(side - 7);
					if (e < 8)
						p = BLACK;
				}
			} else if (c == food) {
				p = mix(p, mix(APPLE, BLACK, (x + y + 28) >> 3), cover(sq(x) + sq(y - 3), 12));
				if (sq(x + 5) + sq(y + 1) < 8)
					p = mix(APPLE, WHITE, 22);
				if (x >= -1 && x <= 1 && y < -6)
					p = STEM;
				if (sq(x - 6) + 3 * sq(y + 12) < 28)
					p = LEAF;
			} else if (c == bonus) {
				int d = sq(x) + sq(y), size = bonus_left & 1 ? 13 : 11;

				p = mix(p, d < 40 ? 0xFFF6 : GOLD, cover(d, size));
				if (d > sq(size - 4) && d < sq(size - 2))
					p = 0xC460;
			}
			pixel(p);
		}
}

static void draw_field(void)
{
	uint32_t c;

	for (c = 0; c < ROWS * COLS; c++)
		draw_square(c);
}

static uint32_t free_square(void)
{
	uint32_t c;

	do {
		rnd ^= rnd << 13;
		rnd ^= rnd >> 17;
		rnd ^= rnd << 5;
		c = rnd & 511;
	} while (c >= ROWS * COLS || grid[c] || c == food || c == bonus);
	return c;
}

/* A resting snake of n pieces that ends in square c and looks to the right. */
static void place_snake(uint32_t c, uint32_t n)
{
	uint32_t i;

	for (i = 0; i < ROWS * COLS; i++)
		grid[i] = 0;
	for (i = 0; i < n; i++)
		grid[c - i] = 0x80 | RIGHT << 2 | LEFT;
	old_head = c - 1;
	head = c;
	old_tail = tail = c - n + 1;
	heading = RIGHT;
	step = STEPS;
	moving = 0;
}

static void show_bar(uint32_t score, uint32_t level, uint32_t best)
{
	number(28, 5, 3, score, score > 99 ? 3 : score > 9 ? 2 : 1, ' ', WHITE, BAR);
	number(120, 9, 2, level, 1, ' ', GOLD, BAR);
	number(196, 9, 2, best, 3, ' ', WHITE, BAR);
}

/* Waits for a key; gives up after three minutes. */
static int wait_key(void)
{
	uint32_t quarter;
	int k = -1;

	for (quarter = 0; k < 0 && quarter < 720; quarter++) {
		wait_ms(250);
		show_clock();
		k = next_key();
	}
	return k < 0 ? EXIT : k;
}

static void panel(const char *title, uint32_t colour)
{
	round_box(20, 104, 200, 130, 12, PANEL, LAWN2);
	centred(118, 3, title, colour, PANEL);
}

static void snake(uint32_t *best, uint32_t *score, uint32_t *speed)
{
	uint32_t apples, level, bar, i;
	int k;

	select_screen(0);
	for (;;) {
		/* Start picture */
		food = 14 * COLS + 11;
		bonus = NONE;
		place_snake(14 * COLS + 8, 6);
		fill(0, 0, 240, TOP, BAR);
		text(92, 9, 2, "LV", 2, WHITE, BAR);
		text(144, 9, 2, "BEST", 4, WHITE, BAR);
		round_box(6, 9, 16, 16, 8, APPLE, BAR);
		show_bar(*score, *speed, *best);
		draw_field();
		panel("SNAKE", GOLD);
		centred(154, 2, "5 OR OK: PLAY", WHITE, PANEL);
		centred(180, 2, "< > SPEED", WHITE, PANEL);
		centred(206, 2, "RED KEY: STOP", WHITE, PANEL);
		while ((k = wait_key()) != SELECT) {
			if (k == EXIT)
				return;
			if ((k == RIGHT || k == UP) && *speed < 9)
				++*speed;
			if ((k == LEFT || k == DOWN) && *speed > 1)
				--*speed;
			show_bar(*score, *speed, *best);
		}

		*score = apples = 0;
		level = *speed;
		food = NONE;
		place_snake(9 * COLS + 5, 4);
		food = free_square();
		growing = 0;
		bar = 0;
		fill(28, 5, 53, 21, BAR);
		show_bar(0, level, *best);
		draw_field();
		queued = 0;
		wait_ms(400);

		for (;;) {
			uint32_t next, t0, ate = 0;

			k = next_key();
			if (k == EXIT)
				return;
			if (k == PAUSE) {
				centred(300, 2, "PAUSE", BLACK, LAWN1);
				k = wait_key();
				if (k == EXIT)
					return;
				for (i = 16 * COLS; i < ROWS * COLS; i++)
					draw_square(i);
			}
			if (k >= UP && k <= LEFT && (uint32_t)k != (heading ^ 2))
				heading = k;

			next = square_at(head, heading);
			if (grid[next])
				break;
			/* The old head becomes body, and the snake moves on. */
			grid[head] = 0x80 | heading << 2 | (grid[head] & 3);
			grid[next] = 0x80 | heading << 2 | (heading ^ 2);
			old_head = head;
			head = next;
			moving = !growing;
			t0 = tail;
			old_tail = tail;
			if (moving)
				tail = square_at(tail, grid[tail] >> 2 & 3);
			growing = 0;
			if (next == food) {
				ate = 1;
				food = NONE;
			} else if (next == bonus) {
				ate = 5;
				bonus = NONE;
				bonus_left = 0;
			}

			for (step = 1; step <= STEPS; step++) {
				draw_square(old_head);
				draw_square(head);
				if (moving) {
					draw_square(t0);
					draw_square(tail);
				}
				wait_ms(26 - 2 * level - (level > 5 ? level - 5 : 0));
			}
			step = STEPS;
			if (moving) {
				grid[t0] = 0;
				old_tail = tail;
				moving = 0;
				draw_square(t0);
				draw_square(tail);
			}

			if (ate) {
				growing = 1;
				*score += ate;
				if (*score > *best)
					*best = *score;
				if (ate == 1) {
					apples++;
					food = free_square();
					draw_square(food);
					if (apples % 5 == 0) {
						if (level < 9)
							level++;
						if (bonus == NONE) {
							bonus = free_square();
							bonus_left = 40;
						}
					}
				}
				show_bar(*score, level, *best);
			}
			/* The golden coin stays for 40 moves; a line shows the rest. */
			if (bonus_left) {
				if (!--bonus_left) {
					next = bonus;
					bonus = NONE;
					draw_square(next);
				} else {
					draw_square(bonus);
				}
			}
			if (bar != bonus_left * 6) {
				bar = bonus_left * 6;
				if (bar)
					fill(0, 29, bar, 3, GOLD);
				if (bar < 240)
					fill(bar, 29, 240 - bar, 3, BAR);
			}
			if (*score > 200)
				break;          /* the lawn is nearly full */
			show_clock();
		}
		for (i = 0; i < 6; i++) {       /* the snake blinks */
			old_head = head;
			step = STEPS;
			fill(0, 29, 240, 3, i & 1 ? BAR : APPLE);
			wait_ms(120);
		}
		panel("GAME OVER", WHITE);
		centred(154, 2, "YOUR SCORE", LAWN1, PANEL);
		number(96, 178, 3, *score, 3, ' ', GOLD, PANEL);
		centred(210, 2, "OK: AGAIN", WHITE, PANEL);
		queued = 0;
		wait_ms(500);
		queued = 0;
		do {
			k = wait_key();
			if (k == EXIT)
				return;
		} while (k != SELECT);
	}
}

/* ---- Commands from the PC ----------------------------------------------- */

VAR uint8_t b[256] = { 0 }, reply[40] = { 0 };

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
			reply[0] = 'N'; reply[1] = 'K'; reply[2] = '0'; reply[3] = '3';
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
		case CMD_GAME: {
			uint32_t best = be(b + 4, 2), score = 0, speed = b[6];

			loops_per_ms = 16 * be(b, 2);
			rnd = be(b + 2, 2) | 0x10000;
			clock_on = b[7];
			clock_offset = be(b + 8, 2);
			clock_minute = 99;
			key_list = b + 10;
			key_count = (len - 10) / 3;
			held = ~0u;
			queued = 0;
			if (len < 13 || speed < 1 || speed > 9 || clock_offset >= 1440) {
				status = REFUSED;
				break;
			}
			snake(&best, &score, &speed);
			reply[0] = best >> 8; reply[1] = best;
			reply[2] = score >> 8; reply[3] = score;
			reply[4] = speed;
			out = 5;
			break;
		}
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
