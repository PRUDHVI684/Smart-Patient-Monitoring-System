#ifndef UART_H
#define UART_H
#include "types.h"
void uart_init(void);
void init_uart(void);
void tx_uart(char ch);
void string_uart(const char *s);
void uart_service(void);
u8 uart_get(u8 *c);
void uart_send(const char *s);
void uart_send_n(const char *s, u16 n);
u16 uart_overflow_count(void);
void uart_debug_send(const char *s);
void uart_debug_rx_byte(u8 c);
#endif
