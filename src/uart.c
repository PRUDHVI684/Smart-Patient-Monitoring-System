#include "app_config.h"
#include "lpc2148_regs.h"
#include "uart.h"
/* LPC2148 UART0 RX uses VIC channel 6, slot 1 (EINT0 occupies slot 0).
   Bytes are placed in a ring by the ISR even during slower OLED transfers. */
#define RX_RING 1024U
#define RX_MASK (RX_RING - 1U)
static u8 ring[RX_RING];
static volatile u16 head, tail, overflow;
static void store_byte(u8 byte)
{
    u16 next=(u16)((head+1U)&RX_MASK);
    if (next==tail) {overflow++;}
    else {ring[head]=byte;head=next;}
}
#if defined(__CC_ARM)
__irq void uart0_isr(void)
#else
void uart0_isr(void)
#endif
{
    /* Read until RBR is empty. U0LSR also clears read-to-clear line errors. */
    while ((U0LSR & 1U)!=0U) store_byte((u8)U0RBR);
    VICVectAddr=0UL;
}
void uart_init(void)
{
    u32 divisor=(PCLK_HZ+(UART_BAUD*8UL))/(UART_BAUD*16UL);
    U0IER=0U;
    U0LCR=0x83U;
    U0DLL=divisor&0xFFU;
    U0DLM=(divisor>>8)&0xFFU;
    U0LCR=0x03U;
    U0FCR=0x07U; /* RX/TX FIFOs enabled & reset; 1-byte RX IRQ trigger */
    head=tail=overflow=0U;
    VICVectAddr1=(u32)uart0_isr;
    VICVectCntl1=0x20U|6U;
    VICIntSelect &= ~(1UL<<6); /* UART0 is IRQ, not FIQ */
    VICIntEnable=(1UL<<6);
    U0IER=1U; /* RX data available + character-timeout interrupt */
#if UART1_DEBUG_ENABLE
    {
        u32 d=(PCLK_HZ+(UART1_DEBUG_BAUD*8UL))/(UART1_DEBUG_BAUD*16UL);
        U1LCR=0x83U;U1DLL=d&0xFFU;U1DLM=(d>>8)&0xFFU;
        U1LCR=0x03U;U1FCR=0x07U;
    }
#endif
}
/* No polling of RBR in the main loop: only the ISR writes the RX ring. */
void uart_service(void) {}
u8 uart_get(u8 *c)
{
    if(head==tail)return 0U;
    *c=ring[tail];tail=(u16)((tail+1U)&RX_MASK);
    return 1U;
}
void uart_send_n(const char *s,u16 n)
{
    u16 i;
    for(i=0U;i<n;i++) {
        while((U0LSR&(1U<<5))==0U) { }
        U0THR=(u8)s[i];
    }
}
void uart_send(const char *s)
{
    while(*s!='\0') {while((U0LSR&(1U<<5))==0U) { }U0THR=(u8)*s++;}
}
u16 uart_overflow_count(void){return overflow;}

/* Dedicated TX-only serial diagnostics. Never inject log lines into ESP UART0. */
void uart_debug_send(const char *s)
{
#if UART1_DEBUG_ENABLE
    u32 start;
    while(*s) {
        start=0UL;
        while((U1LSR & 0x20U)==0U && ++start<500000UL) { }
        if((U1LSR & 0x20U)==0U)return;
        U1THR=(u8)*s++;
    }
#else
    (void)s;
#endif
}
void uart_debug_rx_byte(u8 c)
{
#if UART1_DEBUG_ENABLE
    /* Best-effort nonblocking echo; drop bytes rather than stall sensor work. */
    if((U1LSR & 0x20U)!=0U) U1THR=c;
#else
    (void)c;
#endif
}

/* Vector ThermoSet-style function names. UART0 is connected to the ESP-01. */
void init_uart(void) { uart_init(); }
void tx_uart(char ch) { while((U0LSR & 0x20U)==0U) { } U0THR=(u8)ch; }
void string_uart(const char *s) { uart_send(s); }
