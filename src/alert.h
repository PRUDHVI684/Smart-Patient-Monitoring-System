#ifndef ALERT_H
#define ALERT_H
#include "types.h"
typedef struct {u8 active;u8 hr_code;u8 spo2_code;} alert_state_t;
void alert_init(void);
void alert_update(const measurement_t *m,const thresholds_t *s);
const alert_state_t *alert_get(void);
void alert_outputs(void);
#endif
