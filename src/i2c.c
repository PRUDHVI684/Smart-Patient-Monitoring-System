#include "app_config.h"
#include "lpc2148_regs.h"
#include "board.h"
#include "i2c.h"
#define AA 0x04U
#define SI 0x08U
#define STO 0x10U
#define STA 0x20U
#define I2EN 0x40U
static u8 wait_status(u8 expected)
{
    u32 t = millis();
    while ((I2C0CONSET & SI) == 0U) {
        if ((u32)(millis() - t) > 25UL) return 0U;
    }
    return (u8)(I2C0STAT == expected);
}
static void stop_bus(void) { I2C0CONSET = STO; I2C0CONCLR = SI | STA | AA; }
static u8 start_bus(u8 repeated)
{
    I2C0CONSET = STA;
    I2C0CONCLR = SI;
    if (!wait_status(repeated ? 0x10U : 0x08U)) return 0U;
    I2C0CONCLR = STA;
    return 1U;
}
static u8 write_byte(u8 value, u8 expected)
{
    I2C0DAT = value;
    I2C0CONCLR = SI;
    return wait_status(expected);
}
void i2c_init(void)
{
    u32 period = PCLK_HZ / I2C_HZ;
    I2C0CONCLR = I2EN | STA | SI | AA;
    I2C0SCLH = period / 2UL;
    I2C0SCLL = period - (period / 2UL);
    I2C0CONSET = I2EN;
}
u8 i2c_write(u8 address, const u8 *data, u16 length)
{
    u16 i;
    if (!start_bus(0U)) goto fail;
    if (!write_byte((u8)(address<<1), 0x18U)) goto fail;
    for (i=0U;i<length;i++) if (!write_byte(data[i], 0x28U)) goto fail;
    stop_bus(); return 1U;
fail: stop_bus(); return 0U;
}
u8 i2c_read_reg(u8 address, u8 reg, u8 *data, u16 length)
{
    u16 i;
    if (length == 0U) return 0U;
    if (!start_bus(0U)) goto fail;
    if (!write_byte((u8)(address<<1), 0x18U)) goto fail;
    if (!write_byte(reg, 0x28U)) goto fail;
    if (!start_bus(1U)) goto fail;
    if (!write_byte((u8)((address<<1)|1U), 0x40U)) goto fail;
    for (i=0U;i<length;i++) {
        if (i+1U < length) I2C0CONSET = AA;
        else I2C0CONCLR = AA;
        I2C0CONCLR = SI;
        if (!wait_status((i+1U<length) ? 0x50U : 0x58U)) goto fail;
        data[i] = (u8)I2C0DAT;
    }
    stop_bus(); return 1U;
fail: stop_bus(); return 0U;
}

void init_i2c(void) { i2c_init(); }
