// Vector table and reset handler, written without a vendor startup file.
#include "regs.h"

extern uint32_t _estack, _sidata, _sdata, _edata, _sbss, _ebss;
int main(void);

// First code to run. Sets up RAM the way C expects it, then calls main.
void Reset_Handler(void) {
    uint32_t *src = &_sidata, *dst = &_sdata;
    while (dst < &_edata) *dst++ = *src++;      // initial values from flash
    for (dst = &_sbss; dst < &_ebss; ) *dst++ = 0;  // clear .bss
    main();
    for (;;) { }
}

// On an unexpected exception, stop with the on-board LED (PC13) lit.
void Default_Handler(void) {
    RCC->APB2ENR |= BIT(4);
    GPIOC->CRH = (GPIOC->CRH & ~(0xFu << 20)) | (0x2u << 20);
    GPIOC->BRR = BIT(13);
    for (;;) { }
}

#define WEAK __attribute__((weak, alias("Default_Handler")))
void NMI_Handler(void) WEAK;            void HardFault_Handler(void) WEAK;
void MemManage_Handler(void) WEAK;      void BusFault_Handler(void) WEAK;
void UsageFault_Handler(void) WEAK;     void SVC_Handler(void) WEAK;
void PendSV_Handler(void) WEAK;         void SysTick_Handler(void) WEAK;
void EXTI2_IRQHandler(void) WEAK;       void TIM1_UP_IRQHandler(void) WEAK;
void TIM2_IRQHandler(void) WEAK;        void USART1_IRQHandler(void) WEAK;
void EXTI15_10_IRQHandler(void) WEAK;

typedef void (*vector_t)(void);
__attribute__((section(".isr_vector"), used))
const vector_t vector_table[16 + 43] = {
    (vector_t)&_estack, Reset_Handler, NMI_Handler, HardFault_Handler,
    MemManage_Handler, BusFault_Handler, UsageFault_Handler, 0, 0, 0, 0,
    SVC_Handler, Default_Handler, 0, PendSV_Handler, SysTick_Handler,
    // IRQ 0 to 42. Unused ones go to the default handler.
    [16 ... 23] = Default_Handler,  [16 + IRQ_EXTI2]     = EXTI2_IRQHandler,
    [25 ... 40] = Default_Handler,  [16 + IRQ_TIM1_UP]   = TIM1_UP_IRQHandler,
    [42 ... 43] = Default_Handler,  [16 + IRQ_TIM2]      = TIM2_IRQHandler,
    [45 ... 52] = Default_Handler,  [16 + IRQ_USART1]    = USART1_IRQHandler,
    [54 ... 55] = Default_Handler,  [16 + IRQ_EXTI15_10] = EXTI15_10_IRQHandler,
    [57 ... 58] = Default_Handler,
};

// The compiler may emit calls to these even without a C library.
void *memcpy(void *d, const void *s, unsigned n) { uint8_t *a = d; const uint8_t *b = s; while (n--) *a++ = *b++; return d; }
void *memset(void *d, int c, unsigned n) { uint8_t *a = d; while (n--) *a++ = (uint8_t)c; return d; }
