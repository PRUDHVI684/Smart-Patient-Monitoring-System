#include "app_config.h"
#include "lpc2148_regs.h"
#include "rtc.h"
#include "rtc_backup.h"
#include "board.h"
/* RTC calendar persists in dedicated AT25LC512 slots when hardware backup is absent.
   The EEPROM stores a date, NOT elapsed seconds while the board is off. */
static u8 rtc_has_been_set;
static u8 rtc_save_failure;
static rtc_date_t last_backed_date;
static u8 backed_date_valid;
static u32 last_date_check;
static u8 leap(u16 year)
{return (u8)(((year%4U)==0U && (year%100U)!=0U)||(year%400U)==0U);}
static u8 days_in_month(u16 year,u8 month)
{
    static const u8 days[12]={31,28,31,30,31,30,31,31,30,31,30,31};
    if(month<1U || month>12U)return 0U;
    return (u8)(days[month-1U]+((month==2U && leap(year))?1U:0U));
}
static u8 valid_date(u16 year,u8 month,u8 day)
{return (u8)(year>=2024U && year<=2099U && month>=1U && month<=12U &&
        day>=1U && day<=days_in_month(year,month));}
static u8 valid_hardware_date(void)
{return (u8)(valid_date((u16)YEAR,(u8)MONTH,(u8)DOM) &&
        HOUR<24UL && MIN<60UL && SEC<60UL);}
static u32 date_number(rtc_date_t d)
{return (u32)d.year*10000UL+(u32)d.month*100UL+d.day;}
static rtc_date_t read_date(void)
{rtc_date_t d;d.year=(u16)YEAR;d.month=(u8)MONTH;d.day=(u8)DOM;return d;}
static u16 day_of_year(u16 year,u8 month,u8 day)
{
    u16 value=day;u8 m;
    for(m=1U;m<month;m++)value=(u16)(value+days_in_month(year,m));
    return value;
}
static u8 day_of_week(u16 year,u8 month,u8 day)
{
    static const u8 offsets[12]={0,3,2,5,0,3,5,1,4,6,2,4};
    u32 y=year;
    if(month<3U)y--;
    return (u8)((y+y/4UL-y/100UL+y/400UL+offsets[month-1U]+day)%7UL);
}
static void write_calendar(const rtc_date_t *d)
{
    /* Preserve hour/minute/second when restoring a damaged date. */
    u32 was_enabled=CCR&1UL;
    CCR &= ~1UL;
    YEAR=d->year;MONTH=d->month;DOM=d->day;
    DOW=day_of_week(d->year,d->month,d->day);
    DOY=day_of_year(d->year,d->month,d->day);
    if(was_enabled)CCR|=1UL;
}
void rtc_init(void)
{
    u8 hw_valid;
    rtc_date_t hw_date,backup;
    u32 source,old_ccr;
    /* Enable RTC APB access before reading/writing calendar registers. */
    PCONP |= 1UL<<9;
    hw_valid=valid_hardware_date();
    hw_date=read_date();
    old_ccr=CCR;
#if RTC_USE_EXTERNAL_32K
    source=0x10UL;
#else
    source=0UL;
#endif
    if(!hw_valid || ((old_ccr^source)&0x10UL)!=0UL)
        CCR=source|0x02UL;
#if !RTC_USE_EXTERNAL_32K
    PREINT=(PCLK_HZ/32768UL)-1UL;
    PREFRAC=PCLK_HZ-((PREINT+1UL)*32768UL);
#endif
    CIIR=0UL;AMR=0xFFUL;ILR=3UL;
    CCR=source|1UL;
    backed_date_valid=rtc_backup_load(&backup);
    rtc_save_failure=0U;
    if(backed_date_valid) {
        last_backed_date=backup;
        if(!hw_valid || date_number(hw_date)<date_number(backup)) {
            /* If hardware date was lost, recover date but do not modify valid time. */
            write_calendar(&backup);
            if(HOUR>23UL || MIN>59UL || SEC>59UL) {
                HOUR=0UL;MIN=0UL;SEC=0UL;
            }
            hw_valid=1U;
        }
    }
    rtc_has_been_set=hw_valid;
    last_date_check=millis();
    /* Upgrade older firmware: save a valid RTC calendar into EEPROM. */
    if(hw_valid && (!backed_date_valid ||
        date_number(hw_date)>date_number(last_backed_date))) {
        rtc_date_t d=read_date();
        if(rtc_backup_save(&d)){last_backed_date=d;backed_date_valid=1U;}
        else rtc_save_failure=1U;
    }
}
void rtc_get(rtc_time_t *t)
{
    u32 start,finish;
    do {
        start=SEC;
        t->year=(u16)YEAR;t->month=(u8)MONTH;t->day=(u8)DOM;
        t->hour=(u8)HOUR;t->minute=(u8)MIN;
        finish=SEC;
    }while(start!=finish);
    t->second=(u8)start;
    t->valid=(u8)(rtc_has_been_set &&
        valid_date(t->year,t->month,t->day) &&
        t->hour<24U && t->minute<60U && t->second<60U);
}
u8 rtc_set(const rtc_time_t *t)
{
    rtc_date_t d;
    rtc_save_failure=0U;
    if(!valid_date(t->year,t->month,t->day) ||
       t->hour>23U || t->minute>59U || t->second>59U)return 0U;
    d.year=t->year;d.month=t->month;d.day=t->day;
    /* For power-cycle persistence, confirm EEPROM before changing RTC. */
    if(!rtc_backup_save(&d)){rtc_save_failure=1U;return 0U;}
    last_backed_date=d;backed_date_valid=1U;
    CCR &= ~1UL;
    YEAR=t->year;MONTH=t->month;DOM=t->day;
    DOW=day_of_week(t->year,t->month,t->day);
    DOY=day_of_year(t->year,t->month,t->day);
    HOUR=t->hour;MIN=t->minute;SEC=t->second;
    CCR |= 1UL;
    rtc_has_been_set=1U;
    return 1U;
}
u8 rtc_backup_failed(void){return rtc_save_failure;}
void rtc_backup_task(void)
{
    rtc_time_t now;rtc_date_t d;
    if((u32)(millis()-last_date_check)<RTC_BACKUP_CHECK_MS)return;
    last_date_check=millis();
    rtc_get(&now);
    if(!now.valid)return;
    d.year=now.year;d.month=now.month;d.day=now.day;
    /* One EEPROM update at day rollover, plus retry after a previous failure. */
    if(!backed_date_valid || date_number(d)>date_number(last_backed_date)) {
        if(rtc_backup_save(&d)) {
            last_backed_date=d;backed_date_valid=1U;rtc_save_failure=0U;
        } else rtc_save_failure=1U;
    }
}
void init_rtc(void){rtc_init();}
void get_info(int *s,int *m,int *h,int *d,int *mo,int *y,int *w)
{
    rtc_time_t t;rtc_get(&t);
    *s=t.second;*m=t.minute;*h=t.hour;*d=t.day;
    *mo=t.month;*y=t.year;*w=(int)DOW;
}
void set_time_info(int *s,int *m,int *h)
{
    rtc_time_t t;rtc_get(&t);
    t.second=(u8)*s;t.minute=(u8)*m;t.hour=(u8)*h;
    (void)rtc_set(&t);
}
void set_date_info(int *d,int *mo,int *y)
{
    rtc_time_t t;rtc_get(&t);
    t.day=(u8)*d;t.month=(u8)*mo;t.year=(u16)*y;
    (void)rtc_set(&t);
}
