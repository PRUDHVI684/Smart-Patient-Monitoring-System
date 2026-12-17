#ifndef UI_H
#define UI_H
#include "types.h"
void ui_init(void);
void ui_process(char key,u8 config_event);
void ui_draw(const measurement_t *m,u8 online);
#endif
