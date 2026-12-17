#ifndef PPG_H
#define PPG_H
#include "types.h"
void ppg_init(void);
void ppg_add_sample(u32 red,u32 ir);
void ppg_get(measurement_t *m);
void ppg_invalidate(void);
void init_ppg(void);
#endif
