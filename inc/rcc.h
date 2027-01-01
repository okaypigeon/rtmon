#ifndef RCC_H
#define RCC_H
#include "regs.h"
#define SYSCLK_HZ 72000000u
#define CYCLES_PER_US 72u
extern volatile uint32_t g_ms;      // milliseconds since reset
int  rcc_init_72mhz(void);          // 0 = OK, -1 = crystal or PLL failed
void systick_init(void);
#endif
