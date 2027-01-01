// Pin setup, LEDs and the two push buttons on EXTI lines 12 and 13.
#include "gpio.h"

// Each pin has a 4-bit field. CRL holds pins 0 to 7, CRH holds pins 8 to 15.
void gpio_mode(GPIO_t *port, int pin, uint32_t mode) {
    reg32 *cr = pin < 8 ? &port->CRL : &port->CRH;
    int shift = (pin & 7) * 4;
    *cr = (*cr & ~(0xFu << shift)) | (mode << shift);
}

void board_gpio_init(void) {
    gpio_mode(GPIOC, 13, PIN_OUT_PP);               // on-board LED, active low
    gpio_write(GPIOC, 13, 1);
    gpio_write(GPIOB, LED_ALARM, 0);
    gpio_write(GPIOB, LED_LOAD, 0);
    gpio_mode(GPIOB, LED_ALARM, PIN_OUT_PP);
    gpio_mode(GPIOB, LED_LOAD, PIN_OUT_PP);

    GPIOB->BSRR = BIT(BTN_SCENARIO) | BIT(BTN_BENCH);   // ODR = 1 selects pull-up
    gpio_mode(GPIOB, BTN_SCENARIO, PIN_INPUT_PULL);
    gpio_mode(GPIOB, BTN_BENCH, PIN_INPUT_PULL);

    AFIO->EXTICR[3] = (AFIO->EXTICR[3] & ~0xFFu) | 0x11u;   // EXTI12, EXTI13 = port B
    EXTI->FTSR |= BIT(12) | BIT(13);                // falling edge, button to GND
    EXTI->PR    = BIT(12) | BIT(13);
    EXTI->IMR  |= BIT(12) | BIT(13);
    nvic_priority(IRQ_EXTI15_10, 6);
    nvic_enable(IRQ_EXTI15_10);
}

static volatile uint32_t edge_seen;                 // set by the ISR, one bit per line

void EXTI15_10_IRQHandler(void) {
    uint32_t p = EXTI->PR & (BIT(12) | BIT(13));
    EXTI->PR = p;                                   // write 1 to clear
    edge_seen |= p;
}

// Debounce. A press counts after an EXTI edge and two 20 ms ticks at low level.
// The button is ready again once the pin has been high for more than two ticks.
uint32_t buttons_update(void) {
    static uint8_t low[2], high[2], held[2];
    uint32_t pressed = 0;
    for (int i = 0; i < 2; i++) {
        uint32_t line = BIT(BTN_SCENARIO + i);
        if (GPIOB->IDR & line) {
            low[i] = 0;
            if (high[i] < 2) high[i]++;
            else { held[i] = 0; irq_off(); edge_seen &= ~line; irq_on(); }
        } else {
            high[i] = 0;
            if (low[i] < 2) low[i]++;
            if (low[i] == 2 && !held[i] && (edge_seen & line)) { held[i] = 1; pressed |= BIT(i); }
        }
    }
    return pressed;
}
