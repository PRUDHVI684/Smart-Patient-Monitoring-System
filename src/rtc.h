#ifndef RTC_H
#define RTC_H
#include "types.h"
void rtc_init(void);
void init_rtc(void);
void get_info(int *s,int *m,int *h,int *d,int *mo,int *y,int *w);
void set_time_info(int *s,int *m,int *h);
void set_date_info(int *d,int *mo,int *y);
void rtc_get(rtc_time_t *t);
u8 rtc_set(const rtc_time_t *t);
u8 rtc_backup_failed(void); /* 1 if date could not be persisted */
void rtc_backup_task(void); /* saves calendar when day changes */
#endif
