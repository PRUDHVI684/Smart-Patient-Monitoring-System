#include <LPC21xx.h>
#include "app_config.h"
#include "board.h"

/* The ThermoSet Keil/Startup.s sets PLL to 60 MHz and VPB/PCLK to 15 MHz.
   Do not initialize the PLL a second time in main.c. */
volatile unsigned char interrupt_flag = 0;

void init_board(void)
{
    /* Exact legacy ThermoSet clock setup: 12 MHz crystal, 60 MHz CPU, 15 MHz PCLK. */
    VPBDIV = 0; /* PCLK = CCLK / 4 */
    T0TCR = 2;
    T0PR = (PCLK_HZ / 1000UL) - 1UL;
    T0TC = 0;
    T0TCR = 1;

    /* UART0 TX/RX P0.0/P0.1, I2C0 SCL/SDA P0.2/P0.3,
       SPI0 SCK/MISO/MOSI P0.4/P0.5/P0.6, P0.7 chip select GPIO. */
    PINSEL0 = (PINSEL0 & ~0x00003FFFUL) | 0x00001555UL;
    PINSEL0 &= ~(3UL << 14);
#if UART1_DEBUG_ENABLE
    PINSEL0 = (PINSEL0 & ~(3UL << 16)) | (1UL << 16); /* P0.8 TXD1 */
#endif
    /* P0.18 status LED, P0.30 buzzer: same buzzer pin as ThermoSet. */
    PINSEL1 &= ~((3UL << 4) | (3UL << 28));
    IODIR0 |= (1UL << EEPROM_CS_PIN) | (1UL << LED_PIN) | (1UL << BUZZER_PIN);
    IOSET0 = 1UL << EEPROM_CS_PIN;
    board_alert_led(0);
    board_alert_buzzer(0);
}
void board_init(void) { init_board(); }
u32 millis(void) { return T0TC; }
void delay_ms(u32 ms)
{
    unsigned long start = millis();
    while ((unsigned long)(millis() - start) < ms) { }
}
void board_gpio_set(u8 pin, u8 high)
{
    if (high) IOSET0 = 1UL << pin;
    else IOCLR0 = 1UL << pin;
}
u8 board_gpio_read(u8 pin)
{ return (unsigned char)((IOPIN0 >> pin) & 1UL); }

void board_alert_buzzer(u8 on)
{
    if (on) board_gpio_set(BUZZER_PIN, (unsigned char)BUZZER_ACTIVE_HIGH);
    else board_gpio_set(BUZZER_PIN, (unsigned char)!BUZZER_ACTIVE_HIGH);
}
void board_alert_led(u8 on)
{
    if (on) board_gpio_set(LED_PIN, (unsigned char)LED_ACTIVE_HIGH);
    else board_gpio_set(LED_PIN, (unsigned char)!LED_ACTIVE_HIGH);
}
void board_buzzer_startup_test(void)
{
#if BUZZER_STARTUP_TEST
    board_alert_buzzer(1); board_alert_led(1);
    delay_ms(350);
    board_alert_buzzer(0); board_alert_led(0);
#endif
}
