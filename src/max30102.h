#ifndef MAX30102_H
#define MAX30102_H
#include "types.h"
typedef void (*ppg_cb_t)(u32 red, u32 ir);
u8 max30102_init(void);
u8 max30102_poll(ppg_cb_t on_sample);
void init_max30102(void);
#endif
