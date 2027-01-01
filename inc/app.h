#ifndef APP_H
#define APP_H
#include "adc.h"
#include "latency.h"
extern adc_values_t g_adc;
extern int g_pwm_manual;                        // -1 = follow the potentiometer
extern uint32_t g_pwm_pct;
extern int g_stream, g_signal_ok, g_alarm;
void bench_start(void);
int  bench_running(void);
int  log_current(const lat_stats_t *s);
void cli_task(void);
#endif
