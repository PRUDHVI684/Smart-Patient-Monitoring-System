#include <LPC21xx.h>
#include "interrupt.h"
#include "board.h"
/* EINT0 switch: P0.16, same as your ThermoSet project. */
static unsigned long last_interrupt_time;
void init_interrupt(void)
{
    PINSEL1 = (PINSEL1 & ~3UL) | 1UL;
    EXTMODE |= 1UL;
    EXTPOLAR &= ~1UL;
    EXTINT = 1UL;
    VICIntSelect &= ~(1UL << 14);
    VICVectAddr0 = (unsigned long)sw_pressed;
    VICVectCntl0 = 0x20UL | 14UL;
    VICIntEnable = 1UL << 14;
    interrupt_flag = 0;
    last_interrupt_time = 0;
}
#if defined(__CC_ARM)
void sw_pressed(void) __irq
#else
void sw_pressed(void)
#endif
{
    unsigned long now = millis();
    /* Debounce + discard interrupt bounce. Set flag only; no work in ISR. */
    if ((unsigned long)(now - last_interrupt_time) >= 150UL)
        interrupt_flag = 1;
    last_interrupt_time = now;
    EXTINT = 1UL;
    VICVectAddr = 0;
}
unsigned char board_take_config_request(void)
{
    unsigned char result = interrupt_flag;
    interrupt_flag = 0;
    return result;
}
