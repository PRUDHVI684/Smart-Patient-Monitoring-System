#include "settings.h"
#include "spi.h"
#include "board.h"
/* Two 128-byte-slot records, CRC32; torn EEPROM writes preserve prior slot. */
#define MAGIC 0x43415245UL
#define RECORD_LENGTH 16U
static thresholds_t active;
static u8 slot;
static void put32(u8 *p,u32 v)
{p[0]=(u8)v;p[1]=(u8)(v>>8);p[2]=(u8)(v>>16);p[3]=(u8)(v>>24);}
static u32 get32(const u8 *p)
{return (u32)p[0]|((u32)p[1]<<8)|((u32)p[2]<<16)|((u32)p[3]<<24);}
static u32 crc32(const u8 *p,u8 len)
{
    u32 crc=0xFFFFFFFFUL;u8 i,j;
    for(i=0U;i<len;i++) {crc^=p[i];for(j=0U;j<8U;j++)
        crc=(crc>>1)^((crc&1UL)?0xEDB88320UL:0UL);}
    return ~crc;
}
static void pack(u8 *p,const thresholds_t *s)
{
    put32(p,MAGIC);p[4]=s->hr_low;p[5]=s->hr_high;p[6]=s->spo2_low;p[7]=1U;
    put32(p+8,s->version);put32(p+12,crc32(p,12U));
}
static void eeprom_read(u16 addr,u8 *data,u8 length)
{
    u8 i;
    spi_select(1U);spi_transfer(0x03U);spi_transfer((u8)(addr>>8));spi_transfer((u8)addr);
    for(i=0U;i<length;i++)data[i]=spi_transfer(0xFFU);
    spi_select(0U);
}
static u8 eeprom_write(u16 addr,const u8 *data,u8 length)
{
    u8 i,status;u32 start;
    spi_select(1U);spi_transfer(0x06U);spi_select(0U); /* WREN */
    /* WEL must assert; otherwise WP pin or module wiring may be wrong. */
    spi_select(1U);spi_transfer(0x05U);status=spi_transfer(0xFFU);spi_select(0U);
    if((status & 0x02U)==0U)return 0U;
    spi_select(1U);spi_transfer(0x02U);spi_transfer((u8)(addr>>8));spi_transfer((u8)addr);
    for(i=0U;i<length;i++)spi_transfer(data[i]);
    spi_select(0U);
    start=millis();
    do {
        spi_select(1U);spi_transfer(0x05U);status=spi_transfer(0xFFU);spi_select(0U);
        if((status&1U)==0U)return 1U;
    }while((u32)(millis()-start)<30UL);
    return 0U;
}
u8 settings_validate(const thresholds_t *s)
{
    return (u8)(s->hr_low>=30U && s->hr_low<=130U &&
                s->hr_high>=60U && s->hr_high<=220U &&
                s->hr_high>=s->hr_low+10U &&
                s->spo2_low>=70U && s->spo2_low<=99U);
}
static u8 unpack(const u8 *p,thresholds_t *s)
{
    if(get32(p)!=MAGIC || p[7]!=1U || get32(p+12)!=crc32(p,12U)) return 0U;
    s->hr_low=p[4];s->hr_high=p[5];s->spo2_low=p[6];s->version=get32(p+8);
    return settings_validate(s);
}
void settings_init(void)
{
    u8 a[RECORD_LENGTH],b[RECORD_LENGTH],va,vb;
    thresholds_t ta,tb;
    eeprom_read(0U,a,RECORD_LENGTH);eeprom_read(128U,b,RECORD_LENGTH);
    va=unpack(a,&ta);vb=unpack(b,&tb);
    if(va && (!vb || (s32)(ta.version-tb.version)>0)) {active=ta;slot=0U;}
    else if(vb) {active=tb;slot=1U;}
    else {active.hr_low=50U;active.hr_high=100U;active.spo2_low=94U;active.version=0UL;slot=1U;}
}
const thresholds_t *settings_get(void) { return &active; }
u8 settings_apply(const thresholds_t *s)
{
    u8 record[RECORD_LENGTH],verify[RECORD_LENGTH],next;
    thresholds_t t;
    if(!settings_validate(s) || (s32)(s->version-active.version)<=0) return 0U;
    pack(record,s);next=(u8)(slot^1U);
    if(!eeprom_write((u16)(next ? 128U : 0U),record,RECORD_LENGTH))return 0U;
    eeprom_read((u16)(next ? 128U : 0U),verify,RECORD_LENGTH);
    if(!unpack(verify,&t) || t.version!=s->version)return 0U;
    active=t;slot=next;return 1U;
}
