// The registers this project uses, written from ST's RM0008 and PM0056.
#ifndef REGS_H
#define REGS_H
#include <stdint.h>

typedef volatile uint32_t reg32;

typedef struct { reg32 CR, CFGR, CIR, APB2RSTR, APB1RSTR, AHBENR, APB2ENR, APB1ENR, BDCR, CSR; } RCC_t;
typedef struct { reg32 CRL, CRH, IDR, ODR, BSRR, BRR, LCKR; } GPIO_t;
typedef struct { reg32 EVCR, MAPR, EXTICR[4]; } AFIO_t;
typedef struct { reg32 IMR, EMR, RTSR, FTSR, SWIER, PR; } EXTI_t;
typedef struct { reg32 CR1, CR2, SMCR, DIER, SR, EGR, CCMR1, CCMR2, CCER, CNT, PSC, ARR,
                       RCR, CCR1, CCR2, CCR3, CCR4, BDTR, DCR, DMAR; } TIM_t;
typedef struct { reg32 SR, CR1, CR2, SMPR1, SMPR2, JOFR[4], HTR, LTR, SQR1, SQR2, SQR3, JSQR, JDR[4], DR; } ADC_t;
typedef struct { reg32 CR1, CR2, OAR1, OAR2, DR, SR1, SR2, CCR, TRISE; } I2C_t;
typedef struct { reg32 CR1, CR2, SR, DR; } SPI_t;
typedef struct { reg32 SR, DR, BRR, CR1, CR2, CR3, GTPR; } USART_t;

#define RCC     ((RCC_t   *)0x40021000u)
#define GPIOA   ((GPIO_t  *)0x40010800u)
#define GPIOB   ((GPIO_t  *)0x40010C00u)
#define GPIOC   ((GPIO_t  *)0x40011000u)
#define AFIO    ((AFIO_t  *)0x40010000u)
#define EXTI    ((EXTI_t  *)0x40010400u)
#define TIM1    ((TIM_t   *)0x40012C00u)
#define TIM2    ((TIM_t   *)0x40000000u)
#define TIM3    ((TIM_t   *)0x40000400u)
#define ADC1    ((ADC_t   *)0x40012400u)
#define I2C1    ((I2C_t   *)0x40005400u)
#define SPI1    ((SPI_t   *)0x40013000u)
#define USART1  ((USART_t *)0x40013800u)

#define FLASH_ACR   (*(reg32 *)0x40022000u)
#define FLASH_KB    (*(volatile uint16_t *)0x1FFFF7E0u)   // flash size from the factory

// Cortex-M3 core peripherals
#define SYST_CSR    (*(reg32 *)0xE000E010u)
#define SYST_RVR    (*(reg32 *)0xE000E014u)
#define SYST_CVR    (*(reg32 *)0xE000E018u)
#define NVIC_ISER   ((reg32 *)0xE000E100u)
#define NVIC_ICER   ((reg32 *)0xE000E180u)
#define NVIC_ICPR   ((reg32 *)0xE000E280u)
#define NVIC_IPR    ((volatile uint8_t *)0xE000E400u)
#define SCB_SHPR3   (*(reg32 *)0xE000ED20u)

// Interrupt numbers (RM0008 vector table)
enum { IRQ_EXTI2 = 8, IRQ_TIM1_UP = 25, IRQ_TIM2 = 28, IRQ_USART1 = 37, IRQ_EXTI15_10 = 40 };

#define BIT(n) (1u << (n))

static inline void nvic_priority(int irq, uint8_t level) { NVIC_IPR[irq] = (uint8_t)(level << 4); }
static inline void nvic_enable(int irq)  { NVIC_ISER[irq >> 5] = BIT(irq & 31); }
static inline void nvic_disable(int irq) {
    NVIC_ICER[irq >> 5] = BIT(irq & 31);
    __asm volatile ("dsb\n isb" ::: "memory");
}
static inline void irq_off(void) { __asm volatile ("cpsid i" ::: "memory"); }
static inline void irq_on(void)  { __asm volatile ("cpsie i" ::: "memory"); }
#endif
