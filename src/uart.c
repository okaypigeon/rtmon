// Interrupt-driven USART1, with a line buffer in and a ring buffer out.
#include "uart.h"
#include "gpio.h"
#include "rcc.h"

#define TX_SIZE 1024u                           // power of two
#define LINE_MAX 32u
static char tx_buf[TX_SIZE];
static volatile uint32_t tx_head, tx_tail;
static char line[LINE_MAX];
static volatile uint32_t line_len, line_ready;

void uart_init(void) {
    GPIOA->BSRR = BIT(10);                      // pull-up, RX idles high if unplugged
    gpio_mode(GPIOA, 9, PIN_AF_PP);
    gpio_mode(GPIOA, 10, PIN_INPUT_PULL);
    USART1->BRR = SYSCLK_HZ / 115200u;          // 625 = 39.0625 x 16
    USART1->CR1 = BIT(13) | BIT(5) | BIT(3) | BIT(2);   // UE, RXNEIE, TE, RE
    nvic_priority(IRQ_USART1, 7);
    nvic_enable(IRQ_USART1);
}

// Receiving collects one line and ignores input until the main loop releases it.
// Transmitting sends the next byte, and turns the interrupt off when none is left.
void USART1_IRQHandler(void) {
    uint32_t sr = USART1->SR;
    if (sr & (BIT(5) | BIT(3))) {               // RXNE or overrun, reading DR clears both
        char c = (char)USART1->DR;
        if (!line_ready && (sr & BIT(5)) && !(sr & (BIT(1) | BIT(2)))) {
            if (c == '\r' || c == '\n') {
                if (line_len) { line[line_len] = 0; line_ready = 1; }
            } else if (c == 8 || c == 127) {
                if (line_len) line_len--;
            } else if (c >= ' ' && c < 127 && line_len < LINE_MAX - 1u) {
                line[line_len++] = c;
            }
        }
    }
    if ((USART1->CR1 & BIT(7)) && (USART1->SR & BIT(7))) {      // TXE
        if (tx_tail != tx_head) USART1->DR = (uint8_t)tx_buf[tx_tail++ & (TX_SIZE - 1u)];
        else USART1->CR1 &= ~BIT(7);            // nothing left, TXEIE off
    }
}

char *uart_get_line(void) { return line_ready ? line : 0; }
void uart_line_done(void) { line_len = 0; line_ready = 0; }
uint32_t uart_tx_free(void) { return TX_SIZE - (tx_head - tx_tail); }

// Queue one character. If the buffer stays full it is dropped, so a stuck
// transmitter cannot block the main loop for good.
void put_c(char c) {
    for (uint32_t t = 0; uart_tx_free() == 0; t++) if (t > 200000u) return;
    tx_buf[tx_head & (TX_SIZE - 1u)] = c;
    irq_off();                                  // CR1 is also modified in the ISR
    tx_head++;
    USART1->CR1 |= BIT(7);
    irq_on();
}

void put_s(const char *s) { while (*s) { if (*s == '\n') put_c('\r'); put_c(*s++); } }

char *fmt_u(char *p, uint32_t v) {
    char d[10]; int n = 0;
    do { d[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) *p++ = d[--n];
    *p = 0;
    return p;
}

char *fmt_us(char *p, uint32_t cycles) {        // two decimals, rounded
    uint32_t h = (cycles * 100u + CYCLES_PER_US / 2u) / CYCLES_PER_US;
    p = fmt_u(p, h / 100u);
    *p++ = '.'; *p++ = (char)('0' + h / 10u % 10u); *p++ = (char)('0' + h % 10u);
    *p = 0;
    return p;
}

void put_u(uint32_t v)   { char b[12]; fmt_u(b, v);  put_s(b); }
void put_us(uint32_t cy) { char b[16]; fmt_us(b, cy); put_s(b); }
void put_hex(uint32_t v, int digits) { while (digits--) put_c("0123456789ABCDEF"[(v >> (digits * 4)) & 15u]); }
