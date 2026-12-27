#ifndef PIP_H
#define PIP_H
#include <stdint.h>
enum { PIP_LEFT = 1, PIP_RIGHT = 2, PIP_JUMP = 4 };
enum { PIP_PLAYING, PIP_FELL, PIP_WON };
int pip_init(const uint8_t *block, int level, int lit);   /* 0 = not a level */
int pip_lit(void);
int pip_step(int keys);
void pip_draw(uint16_t *pixels);
void pip_draw_rows(uint16_t *pixels, int y0, int n);
int pip_lanterns_left(void);
int pip_x(void);
int pip_y(void);
void *pip_state(int *size);
#endif
