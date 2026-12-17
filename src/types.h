#ifndef APP_TYPES_H
#define APP_TYPES_H
#include <stdint.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int32_t s32;
typedef struct {
    u8 hr_low;
    u8 hr_high;
    u8 spo2_low;
    u32 version;
} thresholds_t;
typedef struct {
    u16 hr;
    u8 spo2;
    u8 valid;
    u8 finger;
    u32 sample_time_ms;
} measurement_t;
typedef struct {
    u16 year;
    u8 month, day, hour, minute, second;
    u8 valid;
} rtc_time_t;
#endif
