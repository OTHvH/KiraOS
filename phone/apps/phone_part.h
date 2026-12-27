/* What an app of ours uses of the phone's own software directly: files that are written,
 * and memory from the pool of its apps (see gameboy/source/phone_memory.h). */
#ifndef PHONE_PART_H
#define PHONE_PART_H
#include <stdint.h>

typedef uint16_t wchar;
#define CARD_DRIVE 'E'
enum { FS_READ_ONLY = 0x100, FS_SHARED = 0x200, FS_EMPTY = 0x20000 /* a new or emptied file */ };
#define fs_open   ((int (*)(const wchar *, uint32_t))0x10036035)
#define fs_close  ((int (*)(int))0x1003603F)
#define fs_write  ((int (*)(int, const void *, uint32_t, uint32_t *))0x10034599)
#define fs_seek   ((int (*)(int, int, int))0x10049EFD)
#define fs_rename ((int (*)(const wchar *, const wchar *))0xF025E633)   /* 0 = done */
#define fs_delete ((int (*)(const wchar *))0xF025FF55)                  /* 0 = done */

/* The third argument is a function that the phone calls before it takes the memory
 * back for one of its own apps. PHONE_NOTHING is one of its own that does nothing. */
enum { KEEP_FREE = 0x20000, OURS = 8 };
#define OURS_1 0x48504B4Eu              /* NKPH */
#define OURS_2 0x4C4F4F50u              /* POOL */
#define PHONE_NOTHING 0x1002D657u
#define phone_alloc   ((uint32_t *(*)(uint32_t size, uint32_t top, uint32_t taken))0xF02C62D9u)
#define phone_free    ((void (*)(void *))0xF02C6631u)
#define phone_largest ((uint32_t (*)(void))0xF02BB641u)
#define PHONE_LIST    (*(uint32_t *volatile *)0xF00D8F6Cu)      /* mark, next, taken, start, .. */
#define PHONE_MARK    0xCACACACAu

/* Is this block of the pool still ours? */
static inline int is_there(const uint32_t *block)
{
	uint32_t *b, n;

	for (n = 0, b = PHONE_LIST; b && b[0] == PHONE_MARK && n < 200; n++, b = (uint32_t *)b[1])
		if (b + 8 == block)
			return block[0] == OURS_1 && block[1] == OURS_2;
	return 0;
}
#endif
