#ifndef FLASHLOG_H
#define FLASHLOG_H
#include "regs.h"
typedef struct {                                // 32 bytes, 8 records per flash page
    uint16_t magic; uint8_t scenario, reserved;
    uint32_t seq, uptime_ms, samples;
    uint16_t min, avg, max, deadline;           // CPU cycles
    uint32_t misses;
    uint16_t pot_mv; uint8_t light_pct, crc;
} log_record_t;
extern uint32_t g_flash_id;                     // JEDEC ID, W25Q32 = EF4016
extern uint32_t g_log_saved, g_log_failed;      // verified and failed since reset
int  flashlog_init(void);
int  flashlog_present(void);
int  flashlog_push(const log_record_t *r);      // queue a record, 0 = queue full
void flashlog_task(void);                       // one non-blocking step
int  flashlog_idle(void);
uint32_t flashlog_next_seq(void);
int  flashlog_read(uint32_t back, log_record_t *r); // back = 0 is the newest, returns 1 if valid
void flashlog_erase_all(void);
#endif
