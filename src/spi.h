#ifndef SPI_H
#define SPI_H
#include "types.h"
void spi_init(void);
u8 spi_transfer(u8 value);
void spi_select(u8 selected);
void init_spi(void);
#endif
