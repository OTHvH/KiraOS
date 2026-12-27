/* See loader.s. */
#include <stdint.h>

#define R32(a) (*(volatile uint32_t *)(a))
#define fs_open  ((int (*)(const uint16_t *, uint32_t))0x10036035)
#define fs_close ((int (*)(int))0x1003603F)
#define fs_read  ((int (*)(int, void *, uint32_t, uint32_t *))0x100322D5)

enum { SYSTEM = 0xF03D8000u, LIMIT = 0xF03EEA00u, SHOW = 0xF0261BBCu, MARK = 0x31534B4E /* NKS1 */ };

/* The file is our system, then the mark and a number that makes the sum come out as 0. */
static int read_system(void)
{
	static const uint16_t name[] = u"E:\\APPS\\SYSTEM.BIN";
	uint32_t *p = (uint32_t *)SYSTEM, *end, got = 0, sum = 0;
	int f = fs_open(name, 0x100);           /* only for reading */

	if (f < 0)
		return 0;
	if (fs_read(f, p, LIMIT - SYSTEM, &got) < 0)
		got = 0;
	fs_close(f);
	if (got < 0x1000 || (got & 3))
		return 0;
	end = p + got / 4;
	if (end[-2] != MARK)
		return 0;
	while (p < end)
		sum = (sum << 5 | sum >> 27) + *p++;
	if (sum)
		return 0;
	for (p = end - 2; p < (uint32_t *)LIMIT; p++)
		*p = 0;
	return 1;
}

int load(void)
{
	uint32_t screen = R32(0xF010A5CC);

	/* only at a normal start: its two films, or the first screen; not while charging */
	if (screen != 0x816B && screen != 0x8167 && screen != 0x6CF0)
		return 0;
	/* a slow card, or no card yet: again with the next picture, for as long as it takes */
	if (!read_system())
		return 0;
	R32(SHOW) = 0xB089B5FF;                 /* as the phone had it */
	R32(SHOW + 4) = 0x9E169F17;
	R32(SHOW + 8) = 0x001C0005;
	R32(0xA0530004) = 0x13;
	((void (*)(void))(SYSTEM + 1))();
	return 1;
}
