// Runs the firmware's command and benchmark code on a PC.
//
// The registers are plain variables. This checks the logic only, not the timing
// or the hardware.
#include <stdio.h>
#include <string.h>

#define main firmware_main
#include "main.c"
#undef main

RCC_t f_RCC; GPIO_t f_GPIOA, f_GPIOB, f_GPIOC; AFIO_t f_AFIO; EXTI_t f_EXTI;
TIM_t f_TIM1, f_TIM2, f_TIM3; ADC_t f_ADC1; I2C_t f_I2C1; SPI_t f_SPI1; USART_t f_USART1;
uint32_t f_FLASH_ACR, f_SYST[3], f_ISER[8], f_ICER[8], f_ICPR[8], f_SHPR3;
uint16_t f_FLASH_KB = 32; uint8_t f_IPR[64];

// Drivers that this test does not need. The SPI flash looks disconnected.
volatile uint32_t g_ms;
uint32_t g_i2c_errors, g_spi_errors;
int g_oled_ok;
int  rcc_init_72mhz(void) { return 0; }
void systick_init(void) { }
void adc_init(void) { }
void adc_sample(adc_values_t *v) { (void)v; }
void i2c_init(int f) { (void)f; }
int  i2c_read_byte(uint8_t a, uint8_t *o) { (void)a; (void)o; return I2C_NACK; }
void spi_init(void) { }
void spi_cs(int s) { (void)s; }
uint8_t spi_transfer(uint8_t o) { (void)o; return 0xFF; }
void oled_task(void) { }
void oled_clear(void) { }
void oled_text(int c, int r, const char *s, int z, int i) { (void)c; (void)r; (void)s; (void)z; (void)i; }
void oled_show(void) { }
int  oled_busy(void) { return 0; }
void oled_contrast(uint8_t l) { (void)l; }

void EXTI2_IRQHandler(void);
void USART1_IRQHandler(void);

static char out[16384];
static int failed;

static void drain(void) {                       // empty the transmit buffer
    size_t n = strlen(out);
    while (f_USART1.CR1 & BIT(7)) {
        f_USART1.SR = BIT(7);
        f_USART1.DR = 0x100;
        USART1_IRQHandler();
        if (f_USART1.DR != 0x100 && n < sizeof out - 1) out[n++] = (char)f_USART1.DR;
    }
    out[n] = 0;
}

static const char *send(const char *cmd) {      // feed a command through the receive interrupt
    out[0] = 0;
    for (const char *p = cmd; ; p++) {
        f_USART1.SR = BIT(5);
        f_USART1.DR = (uint8_t)(*p ? *p : '\r');
        USART1_IRQHandler();
        if (!*p) break;
    }
    cli_task();
    drain();
    return out;
}

static void edges(int n) {                      // n samples of 0.5 us each
    while (n--) { f_TIM3.CNT = STIM_CCR + 36; EXTI2_IRQHandler(); }
    f_TIM3.CNT = 0;
}

static void check(const char *name, int ok) {
    printf("%s  %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok) failed++;
}

static const char *run_bench(const char *in_the_middle) {
    static char mid[2048];
    mid[0] = 0;
    send("RUN");
    for (int i = 0; i < SC_COUNT; i++) {
        edges(500);
        if (i == 1 && in_the_middle) strcpy(mid, send(in_the_middle));
        edges(500);
        g_ms += 1000;
        out[0] = 0;
        bench_task();
        drain();
    }
    return mid;
}

static int count_of(const char *needle) {
    int n = 0;
    for (const char *p = out; (p = strstr(p, needle)); p += strlen(needle)) n++;
    return n;
}

int main(void) {
    uart_init();
    latency_init();
    g_signal_ok = 1;

    check("HELP answers", strstr(send("HELP"), "Commands") != 0);
    check("an unknown command is rejected", strstr(send("ABC"), "unknown command") != 0);
    check("SET 401 is rejected", strstr(send("SET 401"), "out of range") != 0);
    check("MODE 2 works", strstr(send("mode 2"), "LOAD, LOW PRIO") != 0 && g_scenario == SC_LOAD_LOW);
    send("MODE 0");

    edges(10);
    check("RESET clears the statistics when idle", strstr(send("RESET"), "OK, statistics cleared") != 0);
    lat_stats_t s;
    latency_get(&s);
    check("the count is 0 after RESET", s.count == 0);

    f_TIM3.CNT = 100;                           // the counter has wrapped
    EXTI2_IRQHandler();
    latency_get(&s);
    check("a response after the counter wraps is measured correctly", s.max == PWM_PERIOD - STIM_CCR + 100);

    latency_reset();
    f_TIM3.CNT = STIM_CCR + 360;                // 5.00 us, exactly at the limit
    EXTI2_IRQHandler();
    latency_get(&s);
    int late_at_limit = (int)s.misses;
    f_TIM3.CNT = STIM_CCR + 361;
    EXTI2_IRQHandler();
    latency_get(&s);
    check("only a response above the limit counts as late", late_at_limit == 0 && s.misses == 1);
    f_TIM3.CNT = 0;

    run_bench(0);
    check("an undisturbed benchmark keeps all samples", count_of("0/1000") == 3);
    check("the previous mode returns after a benchmark", g_scenario == SC_IDLE && !bench_running());

    const char *m = run_bench("RESET");
    check("RESET during a benchmark answers BUSY", strstr(m, "BUSY") != 0);
    check("RESET during a benchmark loses no samples", count_of("0/1000") == 3);

    m = run_bench("RUN");
    check("RUN during a benchmark answers BUSY", strstr(m, "BUSY") != 0);
    check("RUN during a benchmark loses no samples", count_of("0/1000") == 3);

    m = run_bench("MODE 0");
    check("MODE during a benchmark answers BUSY", strstr(m, "BUSY") != 0);
    check("STATUS works during a benchmark", strstr(run_bench("STATUS"), "Uptime") != 0 && count_of("0/1000") == 3);

    send("MODE 0");
    monitor_task();
    edges(400);
    monitor_task();
    send("MODE 1");
    edges(400);                                 // the same count as before the change
    monitor_task();
    check("a mode change does not look like a missing signal", g_signal_ok);
    send("MODE 0");
    monitor_task();                             // called before the first new sample
    check("the signal state survives a reset with no samples yet", g_signal_ok);
    monitor_task();
    check("a missing signal is detected", !g_signal_ok);

    g_signal_ok = 1;
    out[0] = 0;
    send("RUN");
    for (int i = 0; i < SC_COUNT; i++) {        // the jumper comes off after the first mode
        if (i == 0) edges(1000);
        g_ms += 1000;
        out[0] = 0;
        bench_task();
        drain();
    }
    check("a benchmark mode without samples shows NO SIGNAL", count_of("NO SIGNAL") == 2 && count_of("0/1000") == 1);

    check("ERASE with an argument is rejected", strstr(send("ERASE no"), "no argument") != 0);
    check("ERASE alone is still recognized", strstr(send("erase"), "flash not found") != 0);

    printf("%d checks failed\n", failed);
    return failed != 0;
}
