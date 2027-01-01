#ifndef UART_H
#define UART_H
#include "regs.h"
void uart_init(void);                           // USART1, 115200 8N1, PA9 TX, PA10 RX
char *uart_get_line(void);                      // complete command line, or 0
void uart_line_done(void);                      // release the line buffer
uint32_t uart_tx_free(void);
void put_c(char c);
void put_s(const char *s);
void put_u(uint32_t v);
void put_hex(uint32_t v, int digits);
void put_us(uint32_t cycles);                   // CPU cycles printed as microseconds
char *fmt_u(char *p, uint32_t v);               // number to text, returns the end
char *fmt_us(char *p, uint32_t cycles);
#endif
