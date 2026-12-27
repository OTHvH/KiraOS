/* In place of phone/apps/phone_part.h and phone/gameboy/phone_memory.h: the same
 * functions, that are addresses in the phone's software there. */
#ifndef PHONE_PART_H
#define PHONE_PART_H
#include <stdint.h>
typedef uint16_t wchar;
typedef void taken_fn(void *block);
#define CARD_DRIVE 'E'
enum { FS_READ_ONLY = 0x100, FS_SHARED = 0x200, FS_EMPTY = 0x20000, KEEP_FREE = 0x20000, OURS = 8 };
#define OURS_1 0x48504B4Eu
#define OURS_2 0x4C4F4F50u
#define PHONE_NOTHING 0
#define JS(name) __attribute__((import_module("env"), import_name(#name)))
JS(open) int fs_open(const wchar *path, uint32_t how);
JS(shut) int fs_close(int h);
JS(read) int fs_read(int h, void *to, uint32_t n, uint32_t *done);
JS(write) int fs_write(int h, const void *from, uint32_t n, uint32_t *done);
JS(seek) int fs_seek(int h, int at, int from);
JS(rename) int fs_rename(const wchar *from, const wchar *to);
JS(delete) int fs_delete(const wchar *path);

/* As much as the phone's pool has when nothing else is open */
void *web_alloc(uint32_t n);
void web_free(void *);
uint32_t web_largest(void);
#define phone_alloc(n, top, taken) ((uint32_t *)web_alloc(n))
#define phone_free web_free
#define phone_largest web_largest
static inline int is_there(const uint32_t *block) { return !!block; }

struct link { uint32_t mark, taken, play; int game; };
#define LINKED 0x4B4E494Cu
static inline uint32_t memory_largest(void) { return web_largest(); }
static inline void *memory_get(uint32_t n, taken_fn *taken) { (void)taken; return web_alloc(n); }
#endif
