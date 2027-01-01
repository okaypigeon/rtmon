#ifndef TIM_H
#define TIM_H
#include "regs.h"
#define PWM_PERIOD 36000u           // TIM3 ticks at 72 MHz, 2 kHz
#define STIM_CCR   18000u           // the test edge rises at this TIM3 count
extern volatile uint32_t g_tick50;  // incremented by the 50 Hz TIM2 interrupt
void tim2_periodic_50hz(void);
void tim3_pwm_init(void);           // CH3 PB0 = LED dimming, CH4 PB1 = test edge
void pwm_set_percent(uint32_t pct);
void tim1_load_init(void);
void tim1_load_enable(int on);
void tim1_load_us(uint32_t us);     // length of each load interrupt
uint32_t tim1_load_get(void);
#endif
