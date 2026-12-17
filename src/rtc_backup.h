#ifndef RTC_BACKUP_H
#define RTC_BACKUP_H
#include "types.h"
typedef struct { u16 year; u8 month; u8 day; } rtc_date_t;
/* Calendar EEPROM slots at 256 and 384; no conflict with threshold slots. */
u8 rtc_backup_load(rtc_date_t *date);
u8 rtc_backup_save(const rtc_date_t *date);
#endif
