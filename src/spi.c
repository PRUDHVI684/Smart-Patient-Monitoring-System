#include "app_config.h"
#include "lpc2148_regs.h"
#include "board.h"
#include "spi.h"
void spi_init(void)
{
    S0SPCR = 0x20U; /* master, SPI mode 0, 8-bit */
    S0SPCCR = 60U;  /* 15 MHz PCLK / 60 = 250 kHz; even divider >= 8 */
    spi_select(0U);
}
void spi_select(u8 selected) { board_gpio_set(EEPROM_CS_PIN, selected ? 0U : 1U); }
u8 spi_transfer(u8 value)
{
    u32 start = millis();
    S0SPDR = value;
    while ((S0SPSR & 0x80U) == 0U) {
       if ((u32)(millis()-start) > 20UL) break;
    }
    return (u8)S0SPDR;
}

void init_spi(void) { spi_init(); }
