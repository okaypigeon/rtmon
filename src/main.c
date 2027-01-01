// RTMON measures interrupt response time on an STM32F103, without HAL or RTOS.
//
// PB1 to PA2    white jumper, carries the test signal
// PA0           potentiometer
// PA1           light sensor
// PA4 to PA7    SPI1 flash, CS SCK MISO MOSI
// PA9 and PA10  USART1, TX RX, 115200 8N1
// PB0           green LED, PWM
// PB6 and PB7   I2C1 display, SCL SDA
// PB8           red LED, a response was late
// PB9           yellow LED, the load is on
// PB12          button, next scenario
// PB13          button, run the benchmark
#include "rcc.h"
#include "gpio.h"
#include "tim.h"
#include "adc.h"
#include "i2c.h"
#include "spi.h"
#include "uart.h"
#include "oled.h"
#include "flashlog.h"
#include "app.h"

adc_values_t g_adc;
int g_pwm_manual = -1, g_stream, g_signal_ok, g_alarm;
uint32_t g_pwm_pct;

// The benchmark runs the three scenarios for about one second each.
static int bench_step = -1;
static uint32_t bench_t0, bench_restore;
static lat_stats_t bench_result[SC_COUNT];

int bench_running(void) { return bench_step >= 0; }

void bench_start(void) {
    if (bench_running()) return;
    if (!g_signal_ok) { put_s("ERROR, no test signal, check the jumper from PB1 to PA2\n"); return; }
    put_s("Benchmark, 3 scenarios, 1 s each\n");
    bench_restore = g_scenario;
    bench_step = 0;
    bench_t0 = g_ms;
    latency_set_scenario(0);
}

static uint16_t clamp16(uint32_t v) { return (uint16_t)(v > 0xFFFFu ? 0xFFFFu : v); }

// Queue the statistics for the flash log. Returns 0 if there is nothing to save
// or no room for it.
int log_current(const lat_stats_t *s) {
    log_record_t r = {0};
    if (!s->count) return 0;
    r.scenario = (uint8_t)g_scenario; r.uptime_ms = g_ms; r.samples = s->count;
    r.min = clamp16(s->min); r.avg = clamp16(latency_avg(s)); r.max = clamp16(s->max);
    r.deadline = clamp16(g_deadline); r.misses = s->misses;
    r.pot_mv = (uint16_t)g_adc.pot_mv; r.light_pct = (uint8_t)g_adc.light_pct;
    return flashlog_push(&r);
}

// Move to the next scenario when its second is over. Print the table at the end.
static void bench_task(void) {
    if (!bench_running() || g_ms - bench_t0 < 1000) return;
    latency_get(&bench_result[bench_step]);
    log_current(&bench_result[bench_step]);
    bench_t0 = g_ms;
    if (++bench_step < SC_COUNT) { latency_set_scenario((uint32_t)bench_step); return; }
    bench_step = -1;
    latency_set_scenario(bench_restore);
    put_s("\nScenario (us)        min     avg     max  jitter   missed\n");
    for (uint32_t i = 0; i < SC_COUNT; i++) {
        const lat_stats_t *s = &bench_result[i];
        uint32_t v[4] = { s->min, latency_avg(s), s->max, latency_jitter(s) };
        const char *n = scenario_name(i);
        int w = 0;
        put_s(n);
        while (n[w]) w++;
        while (w++ < 16) put_c(' ');
        if (!s->count) { put_s("    NO SIGNAL\n"); continue; }
        for (int k = 0; k < 4; k++) {
            char b[16]; int len = (int)(fmt_us(b, v[k]) - b);
            while (len++ < 8) put_c(' ');
            put_s(b);
        }
        put_s("   "); put_u(s->misses); put_c('/'); put_u(s->count); put_s("\n");
    }
}

// OLED page
static char *copy(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }

static void draw(void) {
    lat_stats_t s; char b[32], *p;
    latency_get(&s);
    oled_clear();
    p = b; *p++ = ' ';
    p = copy(p, bench_running() ? "BENCHMARK" : "RT MONITOR 72MHZ");
    while (p < b + 21) *p++ = ' ';
    *p = 0;
    oled_text(0, 0, b, 1, 1);
    oled_text(0, 1, scenario_name(g_scenario), 1, 0);
    if (!g_signal_ok) {
        oled_text(0, 3, "NO SIGNAL", 2, 0);
        oled_text(0, 5, "CHECK PB1-PA2 WIRE", 1, 0);
    } else {
        oled_text(0, 2, "MAX", 1, 0);
        p = fmt_us(b, s.max); copy(p, "us");
        oled_text(4, 2, b, 2, 0);
        p = copy(b, "AVG "); p = fmt_us(p, latency_avg(&s)); p = copy(p, " MIN "); fmt_us(p, s.min);
        oled_text(0, 4, b, 1, 0);
        p = copy(b, "MISS "); p = fmt_u(p, s.misses); p = copy(p, " >"); p = fmt_u(p, g_deadline / CYCLES_PER_US); copy(p, "us");
        oled_text(0, 5, b, 1, g_alarm);
    }
    p = copy(b, "PWM "); p = fmt_u(p, g_pwm_pct); p = copy(p, "% LIGHT "); p = fmt_u(p, g_adc.light_pct); copy(p, "%");
    oled_text(0, 6, b, 1, 0);
    p = copy(b, "FLASH ");
    if (!flashlog_present()) copy(p, "NOT FOUND");
    else { p = copy(p, g_log_failed ? "ERROR " : "OK  LOG #"); fmt_u(p, g_log_failed ? g_log_failed : flashlog_next_seq() - 1); }
    oled_text(0, 7, b, 1, 0);
    oled_show();
}

// Inputs and PWM, 50 times per second.
static void control_task(void) {
    uint32_t pressed = buttons_update();
    if ((pressed & 1u) && !bench_running()) latency_set_scenario((g_scenario + 1) % SC_COUNT);
    if (pressed & 2u) bench_start();
    adc_sample(&g_adc);
    uint32_t want = g_pwm_manual >= 0 ? (uint32_t)g_pwm_manual : g_adc.pot_pct;
    g_pwm_pct = want;
    pwm_set_percent(want);
}

// Signal check, alarm LED and display, 5 times per second.
// If no new samples arrive between two calls, the jumper is probably missing.
static void monitor_task(void) {
    static uint32_t last_count, last_miss, last_reset, alarm_until;
    static int dim;
    lat_stats_t s;
    latency_get(&s);
    int cleared = g_resets != last_reset;       // the old counts no longer apply
    if (cleared) { last_reset = g_resets; last_count = last_miss = 0; }
    if (s.count || !cleared) g_signal_ok = s.count != last_count;
    last_count = s.count;
    if (s.misses > last_miss) alarm_until = g_ms + 600;
    last_miss = s.misses;
    g_alarm = (int32_t)(alarm_until - g_ms) > 0;
    gpio_write(GPIOB, LED_ALARM, g_alarm);
    if (g_adc.light_pct < 15) dim = 1; else if (g_adc.light_pct > 25) dim = 0;
    oled_contrast(dim ? 0x10 : 0xCF);           // darker room, dimmer display
    if (!oled_busy()) draw();
}

static void telemetry_task(void) {              // heartbeat and optional CSV line, once per second
    lat_stats_t s;
    GPIOC->ODR ^= BIT(13);
    if (!g_stream) return;
    latency_get(&s);
    put_s("T,"); put_u(g_ms / 1000); put_c(','); put_u(g_scenario);
    put_c(','); put_us(s.min); put_c(','); put_us(latency_avg(&s));
    put_c(','); put_us(s.max); put_c(','); put_u(s.misses);
    put_c(','); put_u(g_adc.pot_mv); put_c(','); put_u(g_adc.light_pct); put_s("\n");
}

__attribute__((noinline)) void idle_hook(void) { __asm volatile ("nop"); }

int main(void) {
    int clock_error = rcc_init_72mhz();
    if (clock_error) {                          // no crystal, blink PC13 fast forever
        RCC->APB2ENR |= BIT(4);
        gpio_mode(GPIOC, 13, PIN_OUT_PP);
        for (;;) { GPIOC->ODR ^= BIT(13); for (volatile int i = 0; i < 60000; i++) { } }
    }
    systick_init();
    board_gpio_init();
    uart_init();
    adc_init();
    i2c_init(1);
    spi_init();
    tim3_pwm_init();
    tim1_load_init();
    latency_init();
    tim2_periodic_50hz();

    put_s("\nRTMON, interrupt response monitor\nMCU flash "); put_u(FLASH_KB);
    put_s(" KB, SYSCLK 72 MHz (HSE + PLL)\n");
    put_s(flashlog_init() == 0 ? "SPI flash OK, ID 0x" : "SPI flash NOT FOUND, ID 0x"); put_hex(g_flash_id, 6);
    put_s("\nType HELP for the commands.\n");

    uint32_t tick = g_tick50, n = 0;
    for (;;) {                                  // the timed tasks below follow the TIM2 tick
        idle_hook();
        cli_task();
        bench_task();
        flashlog_task();
        oled_task();
        if (g_tick50 == tick) continue;
        tick = g_tick50;
        n++;
        control_task();
        if (n % 10 == 0) monitor_task();
        if (n % 50 == 0) telemetry_task();
    }
}
