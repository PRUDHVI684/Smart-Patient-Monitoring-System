#ifndef SETTINGS_H
#define SETTINGS_H
#include "types.h"
void settings_init(void);
const thresholds_t *settings_get(void);
u8 settings_validate(const thresholds_t *s);
u8 settings_apply(const thresholds_t *s);
#endif
