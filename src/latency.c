// Interrupt response time, counted in 72 MHz timer cycles.
//
// TIM3 channel 4 raises PB1 when the counter reaches 18000. A jumper carries
// the edge to PA2 (EXTI2), and the handler reads the same counter on entry.
// The difference is the response time. One cycle is 13.9 ns.
#include "latency.h"
#include "tim.h"
#include "gpio.h"
#include "rcc.h"

uint32_t g_scenario;
uint32_t g_resets;                              // how many times the statistics were cleared
volatile uint32_t g_deadline = 5u * CYCLES_PER_US;
static volatile lat_stats_t st;

// Read the counter first. Anything done before that would add to the result.
// If the counter has wrapped, one period is added back, so the result is valid
// for responses shorter than 500 us.
void EXTI2_IRQHandler(void) {
    uint32_t now = TIM3->CNT;
    EXTI->PR = BIT(2);
    uint32_t d = now >= STIM_CCR ? now - STIM_CCR : now + PWM_PERIOD - STIM_CCR;
    st.count++;
    st.sum += d;
    if (d < st.min) st.min = d;
    if (d > st.max) st.max = d;
    if (d > g_deadline) st.misses++;
}

static void clear_stats(void) { st.count = st.max = st.misses = 0; st.sum = 0; st.min = 0xFFFFFFFFu; }

// Clear the statistics and drop any edge that is still pending.
void latency_reset(void) {
    nvic_disable(IRQ_EXTI2);
    clear_stats();
    g_resets++;
    EXTI->PR = BIT(2);
    NVIC_ICPR[0] = BIT(IRQ_EXTI2);
    nvic_enable(IRQ_EXTI2);
}

// Scenarios 1 and 2 run the same load and differ only in the EXTI2 priority.
// At 0 it preempts the load interrupt (priority 4). At 15 it waits for the load
// and for every other interrupt in the program.
void latency_set_scenario(uint32_t s) {
    nvic_disable(IRQ_EXTI2);
    g_scenario = s;
    nvic_priority(IRQ_EXTI2, s == SC_LOAD_LOW ? 15 : 0);
    tim1_load_enable(s != SC_IDLE);
    gpio_write(GPIOB, LED_LOAD, s != SC_IDLE);
    latency_reset();
}

// Route PA2 to EXTI2, rising edge, and start without load.
void latency_init(void) {
    GPIOA->BRR = BIT(2);                        // pull-down, so a missing jumper reads as no signal
    gpio_mode(GPIOA, 2, PIN_INPUT_PULL);
    AFIO->EXTICR[0] &= ~(0xFu << 8);            // EXTI2 = port A
    EXTI->RTSR |= BIT(2);
    EXTI->IMR  |= BIT(2);
    latency_set_scenario(SC_IDLE);
}

// Copy the statistics with interrupts off. Wait until no test edge is due within
// 8 us, because the copy would otherwise delay the response being measured.
void latency_get(lat_stats_t *out) {
    for (;;) {
        irq_off();
        uint32_t c = TIM3->CNT;
        if (c < STIM_CCR - 600u || c > STIM_CCR + 100u) break;
        irq_on();
    }
    out->count = st.count; out->min = st.min; out->max = st.max;
    out->misses = st.misses; out->sum = st.sum;
    irq_on();
    if (!out->count) out->min = 0;
}

uint32_t latency_avg(const lat_stats_t *s)    { return s->count ? (uint32_t)(s->sum / s->count) : 0; }
uint32_t latency_jitter(const lat_stats_t *s) { return s->max - s->min; }

const char *scenario_name(uint32_t s) {
    static const char *const n[SC_COUNT] = { "NO LOAD", "LOAD, HIGH PRIO", "LOAD, LOW PRIO" };
    return s < SC_COUNT ? n[s] : "?";
}
