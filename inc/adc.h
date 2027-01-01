#ifndef ADC_H
#define ADC_H
#include "regs.h"
// Percentages are of full scale. The light value is not calibrated in lux.
typedef struct { uint32_t pot_mv, pot_pct, ldr_mv, light_pct, vdda_mv; int ok; } adc_values_t;
void adc_init(void);
void adc_sample(adc_values_t *v);
#endif
