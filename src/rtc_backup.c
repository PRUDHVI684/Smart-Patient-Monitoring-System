#include "rtc_backup.h"
#include "spi.h"
#include "board.h"
/* AT25LC512: two CRC-protected calendar records. 16 bytes each, one page each.
   EEPROM addresses 256/384; threshold storage already uses 0/128. */
#define DATE_MAGIC 0x44415445UL
#define DATE_LENGTH 16U
#define DATE_SLOT0 256U
#define DATE_SLOT1 384U
static void put32(u8 *p,u32 value)
{p[0]=(u8)value;p[1]=(u8)(value>>8);p[2]=(u8)(value>>16);p[3]=(u8)(value>>24);}
static u32 get32(const u8 *p)
{return (u32)p[0]|((u32)p[1]<<8)|((u32)p[2]<<16)|((u32)p[3]<<24);}
static u32 check32(const u8 *p,u8 len)
{
    u32 crc=0xFFFFFFFFUL;u8 i,j;
    for(i=0U;i<len;i++) {
        crc^=p[i];
        for(j=0U;j<8U;j++)crc=(crc>>1)^((crc&1UL)?0xEDB88320UL:0UL);
    }
    return ~crc;
}
static u8 date_valid(const rtc_date_t *d)
{
    static const u8 month_days[12]={31,28,31,30,31,30,31,31,30,31,30,31};
    u8 maxday;
    if(d->year<2024U || d->year>2099U || d->month==0U || d->month>12U)return 0U;
    maxday=month_days[d->month-1U];
    if(d->month==2U && d->year%4U==0U &&
       (d->year%100U!=0U || d->year%400U==0U))maxday++;
    return (u8)(d->day>=1U && d->day<=maxday);
}
static void eeprom_read(u16 addr,u8 *buffer,u8 length)
{
    u8 i;
    spi_select(1U);spi_transfer(0x03U);spi_transfer((u8)(addr>>8));spi_transfer((u8)addr);
    for(i=0U;i<length;i++)buffer[i]=spi_transfer(0xFFU);
    spi_select(0U);
}
static u8 eeprom_write(u16 addr,const u8 *buffer,u8 length)
{
    u32 start;u8 i,status;
    spi_select(1U);spi_transfer(0x06U);spi_select(0U);
    spi_select(1U);spi_transfer(0x05U);status=spi_transfer(0xFFU);spi_select(0U);
    if((status&0x02U)==0U)return 0U;
    spi_select(1U);spi_transfer(0x02U);spi_transfer((u8)(addr>>8));spi_transfer((u8)addr);
    for(i=0U;i<length;i++)spi_transfer(buffer[i]);
    spi_select(0U);
    start=millis();
    do {
        spi_select(1U);spi_transfer(0x05U);status=spi_transfer(0xFFU);spi_select(0U);
        if((status&1U)==0U)return 1U;
    }while((u32)(millis()-start)<30UL);
    return 0U;
}
static u8 unpack(const u8 *buffer,rtc_date_t *date,u32 *version)
{
    if(get32(buffer)!=DATE_MAGIC || get32(buffer+12)!=check32(buffer,12U))return 0U;
    date->year=(u16)buffer[8]|((u16)buffer[9]<<8);
    date->month=buffer[10];date->day=buffer[11];
    *version=get32(buffer+4);
    return date_valid(date);
}
static u8 latest(rtc_date_t *date,u32 *version,u8 *slot)
{
    rtc_date_t a,b;u32 va=0UL,vb=0UL;u8 gooda,goodb;
    u8 ra[DATE_LENGTH],rb[DATE_LENGTH];
    eeprom_read(DATE_SLOT0,ra,DATE_LENGTH);
    eeprom_read(DATE_SLOT1,rb,DATE_LENGTH);
    gooda=unpack(ra,&a,&va);goodb=unpack(rb,&b,&vb);
    if(gooda && (!goodb || (s32)(va-vb)>0)) {
        *date=a;*version=va;*slot=0U;return 1U;
    }
    if(goodb){*date=b;*version=vb;*slot=1U;return 1U;}
    return 0U;
}
u8 rtc_backup_load(rtc_date_t *date)
{u32 version=0UL;u8 slot=0U;return latest(date,&version,&slot);}
u8 rtc_backup_save(const rtc_date_t *date)
{
    u8 record[DATE_LENGTH],verify[DATE_LENGTH],slot=1U,target;
    u32 version=0UL,read_version;
    rtc_date_t previous,read_date;
    u16 address;
    if(!date_valid(date))return 0U;
    if(!latest(&previous,&version,&slot)){version=0UL;slot=1U;}
    target=(u8)(slot^1U);
    address=(u16)(target ? DATE_SLOT1 : DATE_SLOT0);
    put32(record,DATE_MAGIC);put32(record+4,version+1UL);
    record[8]=(u8)date->year;record[9]=(u8)(date->year>>8);
    record[10]=date->month;record[11]=date->day;
    put32(record+12,check32(record,12U));
    if(!eeprom_write(address,record,DATE_LENGTH))return 0U;
    eeprom_read(address,verify,DATE_LENGTH);
    return (u8)(unpack(verify,&read_date,&read_version) &&
        read_version==version+1UL && read_date.year==date->year &&
        read_date.month==date->month && read_date.day==date->day);
}
