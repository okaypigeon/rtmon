// Text commands over USART1. HELP prints the list.
#include "app.h"
#include "uart.h"
#include "tim.h"
#include "rcc.h"
#include "i2c.h"
#include "spi.h"
#include "oled.h"
#include "flashlog.h"

static uint32_t dump_left, dump_index;

// Match the first word, ignoring case. *arg is set to the text after it.
static int is_cmd(const char *s, const char *name, const char **arg) {
    while (*name) { char c = *s++; if (c >= 'a' && c <= 'z') c = (char)(c - 32); if (c != *name++) return 0; }
    if (*s && *s != ' ') return 0;
    while (*s == ' ') s++;
    *arg = s;
    return 1;
}

// Parse a decimal number of up to 5 digits. Returns 1 if it is valid.
static int number(const char *s, uint32_t *v) {
    uint32_t n = 0; int d = 0;
    while (*s >= '0' && *s <= '9' && d < 6) { n = n * 10 + (uint32_t)(*s++ - '0'); d++; }
    while (*s == ' ') s++;
    if (!d || d > 5 || *s) return 0;
    *v = n;
    return 1;
}

static void print_help(void) {
    put_s("Commands\n"
          "  STATUS        system and latency report\n"
          "  RUN           compare the 3 scenarios and log them\n"
          "  MODE <0..2>   0 no load, 1 load and high prio, 2 load and low prio\n"
          "  SET <us>      response deadline, 1 to 400 us\n"
          "  LOAD <us>     length of the load interrupt, 5 to 200 us\n"
          "  PWM <0..100>  LED brightness, PWM AUTO follows the potentiometer\n"
          "  RESET         clear the statistics\n"
          "  LOG, DUMP, ERASE   save, list or erase flash records\n"
          "  I2C           read the OLED status byte over I2C\n"
          "  STREAM        telemetry once per second, on or off\n");
}

static void print_status(void) {
    lat_stats_t s;
    latency_get(&s);
    put_s("STATUS\nUptime    "); put_u(g_ms / 1000); put_s(" s\nClock     ");
    put_s((RCC->CFGR & 0xCu) == 0x8u && (RCC->CFGR & BIT(16)) ? "72 MHz, PLL from 8 MHz HSE" : "NOT 72 MHz");
    put_s("  CFGR=0x"); put_hex(RCC->CFGR, 8);
    put_s("\nMCU flash "); put_u(FLASH_KB); put_s(" KB\nScenario  ");
    put_u(g_scenario); put_s(" ("); put_s(scenario_name(g_scenario));
    put_s(")\nLatency   ");
    if (!g_signal_ok) put_s("NO TEST SIGNAL, check the jumper from PB1 to PA2");
    else {
        put_s("min "); put_us(s.min); put_s("  avg "); put_us(latency_avg(&s)); put_s("  max "); put_us(s.max);
        put_s("  jitter "); put_us(latency_jitter(&s)); put_s(" us");
    }
    put_s("\nDeadline  "); put_us(g_deadline); put_s(" us, missed "); put_u(s.misses); put_s(" of "); put_u(s.count);
    put_s("\nPot       "); put_u(g_adc.pot_mv); put_s(" mV ("); put_u(g_adc.pot_pct); put_s("%)\nLight     ");
    put_u(g_adc.light_pct);
    put_s("% ("); put_u(g_adc.ldr_mv); put_s(" mV)\nVDDA      "); put_u(g_adc.vdda_mv);
    put_s(" mV\nPWM       "); put_u(g_pwm_pct); put_s(g_pwm_manual < 0 ? "% (auto)" : "% (manual)");
    put_s("\nOLED      "); put_s(g_oled_ok ? "OK" : "NOT FOUND"); put_s(", I2C errors "); put_u(g_i2c_errors);
    put_s("\nSPI flash "); put_s(flashlog_present() ? "OK" : "NOT FOUND"); put_s(", ID 0x"); put_hex(g_flash_id, 6);
    put_s(", saved "); put_u(g_log_saved); put_s(", failed "); put_u(g_log_failed); put_s("\n");
}

// Print one record per call, and only when it fits in the transmit buffer.
static void dump_step(void) {
    log_record_t r;
    if (!dump_left || uart_tx_free() < 200 || !flashlog_idle()) return;
    if (!flashlog_read(dump_index++, &r)) { dump_left = 0; put_s("(end of log)\n"); return; }
    put_c('#'); put_u(r.seq); put_s("  t="); put_u(r.uptime_ms / 1000); put_s("s  "); put_s(scenario_name(r.scenario));
    put_s("  min "); put_us(r.min); put_s(" avg "); put_us(r.avg); put_s(" max "); put_us(r.max);
    put_s(" us  missed "); put_u(r.misses); put_c('/'); put_u(r.samples); put_s("\n");
    if (!--dump_left) put_s("(end of list)\n");
}

// Run one command, if a full line has arrived.
void cli_task(void) {
    const char *a; uint32_t v;
    dump_step();
    char *s = uart_get_line();
    if (!s) return;
    while (*s == ' ') s++;
    put_s("> "); put_s(s); put_s("\n");

    if (is_cmd(s, "HELP", &a) || is_cmd(s, "?", &a)) print_help();
    else if (is_cmd(s, "STATUS", &a)) print_status();
    else if (bench_running() && (is_cmd(s, "RESET", &a) || is_cmd(s, "RUN", &a)))
        put_s("BUSY, benchmark is running\n");      // either one would spoil the running test
    else if (is_cmd(s, "RESET", &a)) { latency_reset(); put_s("OK, statistics cleared\n"); }
    else if (is_cmd(s, "RUN", &a)) bench_start();
    else if (is_cmd(s, "STREAM", &a)) {
        g_stream = !g_stream;
        put_s(g_stream ? "OK, stream on\n" : "OK, stream off\n");
    }
    else if (is_cmd(s, "I2C", &a)) {
        uint8_t b;
        if (g_oled_ok && i2c_read_byte(0x3C, &b) == I2C_OK) { put_s("OK, OLED status 0x"); put_hex(b, 2); put_s("\n"); }
        else put_s("ERROR, no answer from the OLED\n");
    }
    else if (is_cmd(s, "LOG", &a)) {
        lat_stats_t st; latency_get(&st);
        put_s(log_current(&st) ? "OK, record queued\n" : "ERROR, no data or no flash\n");
    }
    else if (is_cmd(s, "DUMP", &a)) {
        if (flashlog_present()) { dump_left = 12; dump_index = 0; }
        else put_s("ERROR, flash not found\n");
    }
    else if (is_cmd(s, "ERASE", &a)) {
        if (*a) put_s("ERROR, ERASE takes no argument\n");
        else {
            flashlog_erase_all();
            put_s(flashlog_present() ? "OK, erasing the log\n" : "ERROR, flash not found\n");
        }
    }
    else if (is_cmd(s, "MODE", &a) || is_cmd(s, "SET", &a) || is_cmd(s, "LOAD", &a)) {
        char c = (char)(s[0] & ~0x20);
        int ok = number(a, &v);
        if (bench_running()) put_s("BUSY, benchmark is running\n");
        else if (ok && c == 'M' && v < SC_COUNT) {
            latency_set_scenario(v);
            put_s("OK, "); put_s(scenario_name(v)); put_s("\n");
        }
        else if (ok && c == 'S' && v >= 1 && v <= 400) {
            g_deadline = v * CYCLES_PER_US;
            latency_reset();
            put_s("OK, deadline "); put_u(v); put_s(" us\n");
        }
        else if (ok && c == 'L' && v >= 5 && v <= 200) {
            tim1_load_us(v);
            latency_reset();
            put_s("OK, load "); put_u(v); put_s(" us\n");
        }
        else put_s("ERROR, value out of range (see HELP)\n");
    }
    else if (is_cmd(s, "PWM", &a)) {
        const char *b;
        if (is_cmd(a, "AUTO", &b)) { g_pwm_manual = -1; put_s("OK, PWM follows the potentiometer\n"); }
        else if (number(a, &v) && v <= 100) { g_pwm_manual = (int)v; put_s("OK, PWM "); put_u(v); put_s("%\n"); }
        else put_s("ERROR, use PWM 0 to 100 or PWM AUTO\n");
    }
    else put_s("ERROR, unknown command (try HELP)\n");
    uart_line_done();
}
