#ifndef MENU_H
#define MENU_H
#include "types.h"
void init_menu(void);
void menu(char key, unsigned char interrupt_request);
void menu_display(const measurement_t *measure, unsigned char online);
#endif
