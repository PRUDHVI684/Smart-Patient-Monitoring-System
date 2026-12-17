#ifndef ESP01_H
#define ESP01_H
#include "types.h"
void init_esp01(void);
void esp01_task(void);
void esp01_set_patient(const measurement_t *m);
unsigned char esp01_online(void);
const char *esp01_status_text(void);
#endif

