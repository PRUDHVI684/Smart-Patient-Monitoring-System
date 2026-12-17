#ifndef KEYPAD_DEFINES_H
#define KEYPAD_DEFINES_H
/* Identical row/column physical layout to ThermoSet Connect. */
#define R0 16
#define R1 17
#define R2 18
#define R3 19
#define C0 20
#define C1 21
#define C2 22
#define C3 23
void init_keypad(void);
char col_stat(void);
char key_val(void);
char keypad_poll(void);
#endif
