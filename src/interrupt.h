#ifndef INTERRUPT_H
#define INTERRUPT_H
extern volatile unsigned char interrupt_flag;
void init_interrupt(void);
#if defined(__CC_ARM)
void sw_pressed(void) __irq;
#else
void sw_pressed(void);
#endif
unsigned char board_take_config_request(void);
#endif
