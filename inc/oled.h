#ifndef OLED_H
#define OLED_H
#include "regs.h"
extern int g_oled_ok;
void oled_task(void);                           // sends at most one 128-byte page per call
void oled_clear(void);
void oled_text(int col, int row, const char *s, int size, int invert); // 6x8 cells, size 1 or 2
void oled_show(void);                           // mark the frame as ready to send
int  oled_busy(void);
void oled_contrast(uint8_t level);
#endif
