#include "app_config.h"
#include "i2c.h"
#include "board.h"
#include "max30102.h"
#define REG_INT_STATUS 0x00U
#define REG_WR 0x04U
#define REG_OVF 0x05U
#define REG_RD 0x06U
#define REG_DATA 0x07U
#define REG_FIFO 0x08U
#define REG_MODE 0x09U
#define REG_SPO2 0x0AU
#define REG_RED_PA 0x0CU
#define REG_IR_PA 0x0DU
#define REG_ID 0xFFU
static u8 wr(u8 reg,u8 val) { u8 b[2]; b[0]=reg;b[1]=val;return i2c_write(SENSOR_I2C_ADDR,b,2U); }
static u8 rd(u8 reg,u8 *val) {return i2c_read_reg(SENSOR_I2C_ADDR,reg,val,1U);}
u8 max30102_init(void)
{
    u8 id=0U;
    if (!rd(REG_ID,&id) || id!=0x15U) return 0U;
    if (!wr(REG_MODE,0x40U)) return 0U; /* soft reset */
    delay_ms(10UL);
    if (!wr(REG_WR,0U) || !wr(REG_OVF,0U) || !wr(REG_RD,0U)) return 0U;
    if (!wr(REG_FIFO,0x10U)) return 0U; /* FIFO rollover, no averaging */
    if (!wr(REG_SPO2,0x23U)) return 0U; /* 4096 nA, 50 sps, 411 us */
    if (!wr(REG_RED_PA,0x24U) || !wr(REG_IR_PA,0x24U)) return 0U;
    return wr(REG_MODE,0x03U); /* SpO2 mode: RED + IR */
}
u8 max30102_poll(ppg_cb_t on_sample)
{
    u8 wr_ptr,rd_ptr,overflow;
    u8 buffer[6];
    u8 count,i;
    if (!rd(REG_WR,&wr_ptr)||!rd(REG_RD,&rd_ptr)||!rd(REG_OVF,&overflow)) return 0U;
    if (overflow) {
        /* Oldest samples lost: discard discontinuous data. */
        wr(REG_WR,0U); wr(REG_RD,0U); wr(REG_OVF,0U);
        return 0U;
    }
    count=(u8)((wr_ptr-rd_ptr)&31U);
    for (i=0U;i<count;i++) {
        u32 red,ir;
        if (!i2c_read_reg(SENSOR_I2C_ADDR,REG_DATA,buffer,6U)) return 0U;
        red=(((u32)buffer[0]<<16)|((u32)buffer[1]<<8)|buffer[2])&0x3FFFFUL;
        ir =(((u32)buffer[3]<<16)|((u32)buffer[4]<<8)|buffer[5])&0x3FFFFUL;
        on_sample(red,ir);
    }
    return 1U;
}

void init_max30102(void) { (void)max30102_init(); }
