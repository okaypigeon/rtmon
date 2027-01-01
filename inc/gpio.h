#ifndef GPIO_H
#define GPIO_H
#include "regs.h"
// CNF and MODE bits for CRL and CRH
enum { PIN_ANALOG = 0x0, PIN_INPUT_PULL = 0x8, PIN_OUT_PP = 0x2, PIN_OUT_OD = 0x6,
       PIN_AF_PP = 0xB, PIN_AF_OD = 0xF, PIN_INPUT_FLOAT = 0x4 };
#define BTN_SCENARIO 12     // PB12
#define BTN_BENCH    13     // PB13
#define LED_ALARM    8      // PB8 red
#define LED_LOAD     9      // PB9 yellow
void gpio_mode(GPIO_t *port, int pin, uint32_t mode);
static inline void gpio_write(GPIO_t *p, int pin, int v) { p->BSRR = v ? BIT(pin) : BIT(pin + 16); }
static inline int  gpio_read(GPIO_t *p, int pin) { return (p->IDR >> pin) & 1u; }
void board_gpio_init(void);
uint32_t buttons_update(void);      // call at 50 Hz, returns a bit mask of new presses
#endif
