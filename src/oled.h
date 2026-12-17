#ifndef OLED_H
#define OLED_H
#include "types.h"
u8 oled_init(void);
void oled_clear(void);
void oled_line(u8 line, const char *text);
void oled_flush(void);
void init_oled(void);
#endif
