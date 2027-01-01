// The three timers.
//
// TIM1  artificial interrupt load, 40 us every 416.5 us
// TIM2  50 Hz tick for the main loop
// TIM3  2 kHz, LED PWM on channel 3, test edge on channel 4
#include "tim.h"
#include "rcc.h"
#include "gpio.h"

volatile uint32_t g_tick50;
static volatile uint32_t load_cycles = 40u * CYCLES_PER_US;

void tim2_periodic_50hz(void) {
    TIM2->PSC  = 7200u - 1u;                // 72 MHz / 7200 = 10 kHz
    TIM2->ARR  = 200u - 1u;                 // 10 kHz / 200  = 50 Hz
    TIM2->EGR  = 1;                         // load the prescaler now
    TIM2->SR   = 0;
    TIM2->DIER = 1;                         // update interrupt
    nvic_priority(IRQ_TIM2, 5);
    nvic_enable(IRQ_TIM2);
    TIM2->CR1  = 1;
}

void TIM2_IRQHandler(void) { TIM2->SR = ~1u; g_tick50++; }

// Both channels share one counter. The latency code reads it as its clock.
void tim3_pwm_init(void) {
    gpio_mode(GPIOB, 0, PIN_AF_PP);
    gpio_mode(GPIOB, 1, PIN_AF_PP);
    TIM3->PSC   = 0;
    TIM3->ARR   = PWM_PERIOD - 1u;
    TIM3->CCR3  = 0;
    TIM3->CCR4  = STIM_CCR;
    TIM3->CCMR2 = (6u << 4)  | BIT(3)       // CH3, PWM mode 1, preload
                | (7u << 12) | BIT(11);     // CH4, PWM mode 2, rises at CNT = CCR4
    TIM3->CCER  = BIT(8) | BIT(12);         // enable both outputs
    TIM3->EGR   = 1;
    TIM3->CR1   = BIT(7) | 1u;              // ARPE, CEN
}

void pwm_set_percent(uint32_t pct) {
    if (pct > 100) pct = 100;
    TIM3->CCR3 = pct * (PWM_PERIOD / 100u);
}

// 29989 is prime and shares no factor with the 36000-cycle test period. The load
// therefore drifts past the test edge instead of always meeting it at one point.
void tim1_load_init(void) {
    TIM1->PSC = 0;
    TIM1->ARR = 29989u - 1u;
    TIM1->EGR = 1;
    TIM1->SR  = 0;
    nvic_priority(IRQ_TIM1_UP, 4);
    nvic_enable(IRQ_TIM1_UP);
}

// Start or stop the load. The counter stays at 0 while the load is off.
void tim1_load_enable(int on) {
    TIM1->SR = 0;
    TIM1->DIER = on ? 1u : 0u;
    TIM1->CR1  = on ? 1u : 0u;
    if (!on) TIM1->CNT = 0;
}

void tim1_load_us(uint32_t us) { load_cycles = us * CYCLES_PER_US; }
uint32_t tim1_load_get(void)   { return load_cycles / CYCLES_PER_US; }

// Keep the CPU busy until the counter reaches the load length. If the load was
// switched off just before this runs, return at once.
void TIM1_UP_IRQHandler(void) {
    TIM1->SR = ~1u;
    while ((TIM1->CR1 & 1u) && TIM1->CNT < load_cycles) { }
}
