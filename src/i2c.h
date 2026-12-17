#ifndef I2C_H
#define I2C_H
#include "types.h"
void i2c_init(void);
u8 i2c_write(u8 address, const u8 *data, u16 length);
u8 i2c_read_reg(u8 address, u8 reg, u8 *data, u16 length);
void init_i2c(void);
#endif
