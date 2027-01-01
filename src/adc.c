// Reads the potentiometer on PA0, the light sensor on PA1 and the internal reference.
#include "adc.h"
#include "rcc.h"
#include "gpio.h"

// Power up, calibrate, and select software start.
void adc_init(void) {
    gpio_mode(GPIOA, 0, PIN_ANALOG);
    gpio_mode(GPIOA, 1, PIN_ANALOG);
    ADC1->SMPR2 = 7u | (7u << 3);               // 239.5 cycles on channels 0 and 1
    ADC1->SMPR1 = 7u << 21;                     // 239.5 cycles on channel 17
    ADC1->CR2 = BIT(23) | BIT(0);               // TSVREFE, ADON (power up)
    uint32_t t0 = g_ms;
    while (g_ms - t0 < 2) { }                   // let the ADC settle after power up
    ADC1->CR2 |= BIT(3);                        // RSTCAL
    for (uint32_t t = 0; (ADC1->CR2 & BIT(3)) && t < 100000u; t++) { }
    ADC1->CR2 |= BIT(2);                        // CAL
    for (uint32_t t = 0; (ADC1->CR2 & BIT(2)) && t < 100000u; t++) { }
    ADC1->CR2 |= (7u << 17) | BIT(20);          // EXTSEL = SWSTART, EXTTRIG
}

// One conversion. Returns 0 to 4095, or -1 on timeout.
static int adc_read(uint32_t channel) {
    ADC1->SQR1 = 0;                             // one conversion
    ADC1->SQR3 = channel;
    ADC1->SR = 0;
    ADC1->CR2 |= BIT(22);                       // SWSTART
    for (uint32_t t = 0; t < 20000u; t++)
        if (ADC1->SR & BIT(1)) return (int)(ADC1->DR & 0xFFFu);   // EOC
    return -1;
}

// Mean of four conversions, or -1 if any of them fails.
static int adc_average(uint32_t channel) {
    int sum = 0;
    for (int i = 0; i < 4; i++) { int r = adc_read(channel); if (r < 0) return -1; sum += r; }
    return sum / 4;
}

// Convert to millivolts. VDDA is estimated from the internal reference, nominally
// 1.20 V. If the estimate is out of range, 3300 mV is used.
void adc_sample(adc_values_t *v) {
    int ref = adc_average(17), pot = adc_average(0), ldr = adc_average(1);
    v->ok = ref > 0 && pot >= 0 && ldr >= 0;
    if (!v->ok) return;
    uint32_t vdda = 1200u * 4095u / (uint32_t)ref;
    if (vdda < 2700 || vdda > 3700) vdda = 3300;
    v->vdda_mv   = vdda;
    v->pot_mv    = (uint32_t)pot * vdda / 4095u;
    v->ldr_mv    = (uint32_t)ldr * vdda / 4095u;
    v->pot_pct   = ((uint32_t)pot * 100u + 2047u) / 4095u;
    v->light_pct = ((uint32_t)ldr * 100u + 2047u) / 4095u;
}
