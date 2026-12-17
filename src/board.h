#ifndef BOARD_H
#define BOARD_H
#include "types.h"
void board_init(void);
void init_board(void);
u32 millis(void);
void delay_ms(u32 ms);
void board_gpio_set(u8 pin, u8 high);
u8 board_gpio_read(u8 pin);
u8 board_take_config_request(void);
void board_alert_buzzer(u8 on);
void board_alert_led(u8 on);
void board_buzzer_startup_test(void);
#endif
