// Clock setup. 8 MHz crystal x9 = 72 MHz core, APB1 36 MHz, APB2 72 MHz, ADC 12 MHz.
#include "rcc.h"

volatile uint32_t g_ms;

// Wait for a flag with a limit. Returns 0, or -1 if it never comes up.
static int wait_set(reg32 *r, uint32_t mask) {
    for (uint32_t t = 0; t < 500000u; t++) if (*r & mask) return 0;
    return -1;
}

// 72 MHz needs two flash wait states. They are set before the switch.
int rcc_init_72mhz(void) {
    RCC->CR |= BIT(16);                                 // HSEON
    if (wait_set(&RCC->CR, BIT(17))) return -1;         // HSERDY

    FLASH_ACR = BIT(4) | 2u;                            // prefetch, 2 wait states

    RCC->CFGR = (0x4u << 8)                             // PPRE1  = /2, APB1 36 MHz (max 36)
              | (0x2u << 14)                            // ADCPRE = /6, 12 MHz (max 14)
              | BIT(16)                                 // PLLSRC = HSE
              | (0x7u << 18);                           // PLLMUL = x9
    RCC->CR |= BIT(24);                                 // PLLON
    if (wait_set(&RCC->CR, BIT(25))) return -1;         // PLLRDY

    RCC->CFGR |= 0x2u;                                  // SW = PLL
    for (uint32_t t = 0; (RCC->CFGR & 0xCu) != 0x8u; t++)   // wait for SWS = PLL
        if (t > 500000u) return -1;

    RCC->APB2ENR |= BIT(0) | BIT(2) | BIT(3) | BIT(4)   // AFIO, GPIOA, GPIOB, GPIOC
                  | BIT(9) | BIT(11) | BIT(12) | BIT(14); // ADC1, TIM1, SPI1, USART1
    RCC->APB1ENR |= BIT(0) | BIT(1) | BIT(21);          // TIM2, TIM3, I2C1
    (void)RCC->APB1ENR;                                 // read back, so the clocks are on before use
    return 0;
}

// 1 ms time base at priority 8.
void systick_init(void) {
    SYST_RVR = SYSCLK_HZ / 1000u - 1u;
    SYST_CVR = 0;
    SCB_SHPR3 = (SCB_SHPR3 & 0x00FFFFFFu) | (8u << 28);
    SYST_CSR = 7;                                       // core clock, interrupt, enable
}

void SysTick_Handler(void) { g_ms++; }
