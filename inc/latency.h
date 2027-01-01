#ifndef LATENCY_H
#define LATENCY_H
#include "regs.h"
// No load, load with EXTI2 above it, load with EXTI2 below it.
enum { SC_IDLE, SC_LOAD_HIGH, SC_LOAD_LOW, SC_COUNT };
// min, max and sum are in CPU cycles.
typedef struct { uint32_t count, min, max, misses; uint64_t sum; } lat_stats_t;
extern uint32_t g_scenario;
extern uint32_t g_resets;                       // how many times the statistics were cleared
extern volatile uint32_t g_deadline;            // CPU cycles, 5 us by default
void latency_init(void);
void latency_set_scenario(uint32_t s);          // also clears the statistics
void latency_reset(void);
void latency_get(lat_stats_t *out);
uint32_t latency_avg(const lat_stats_t *s);
uint32_t latency_jitter(const lat_stats_t *s);  // difference between max and min
const char *scenario_name(uint32_t s);
#endif
