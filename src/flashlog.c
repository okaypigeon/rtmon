// Circular log in the first 64 KB of a W25Q32 flash chip.
//
// Erasing and programming take milliseconds, so the log task does one step per
// call and returns while the chip is busy. Every record is read back.
#include "flashlog.h"
#include "spi.h"

#define MAGIC   0x5254u
#define SECTOR  4096u
#define SLOTS   (65536u / sizeof(log_record_t))
#define PER_SECTOR (SECTOR / sizeof(log_record_t))
#define QUEUE   8u

uint32_t g_flash_id, g_log_saved, g_log_failed;
static log_record_t queue[QUEUE];
static uint32_t q_head, q_tail, next_slot, next_seq = 1;
static int sector_ready, verify_pending, erase_request;

static void command(uint8_t op, uint32_t addr) {
    spi_cs(1);
    spi_transfer(op);
    spi_transfer((uint8_t)(addr >> 16)); spi_transfer((uint8_t)(addr >> 8)); spi_transfer((uint8_t)addr);
}

static void read_bytes(uint32_t addr, void *out, uint32_t n) {
    uint8_t *p = out;
    command(0x03, addr);
    while (n--) *p++ = spi_transfer(0xFF);
    spi_cs(0);
}

static int flash_busy(void) {
    spi_cs(1); spi_transfer(0x05);
    uint8_t s = spi_transfer(0xFF);
    spi_cs(0);
    return s & 1;
}

static void write_enable(void) { spi_cs(1); spi_transfer(0x06); spi_cs(0); }

// CRC-8, polynomial 0x31, start value 0xFF.
static uint8_t crc8(const void *data, uint32_t n) {
    const uint8_t *p = data; uint8_t c = 0xFF;
    while (n--) { c ^= *p++; for (int i = 0; i < 8; i++) c = (uint8_t)((c & 0x80) ? (c << 1) ^ 0x31 : c << 1); }
    return c;
}

int flashlog_present(void) {                    // any Winbond W25Qxx
    return (g_flash_id >> 8) == 0xEF40u || (g_flash_id >> 8) == 0xEF70u;
}

// Read the chip ID, then find the newest record and continue after it.
int flashlog_init(void) {
    spi_cs(1); spi_transfer(0xAB); spi_cs(0);   // wake up, in case it was powered down
    spi_cs(1); spi_transfer(0x9F);
    g_flash_id  = (uint32_t)spi_transfer(0xFF) << 16;
    g_flash_id |= (uint32_t)spi_transfer(0xFF) << 8;
    g_flash_id |= spi_transfer(0xFF);
    spi_cs(0);
    if (!flashlog_present()) return -1;
    for (uint32_t t = 0; flash_busy() && t < 200000u; t++) { }

    uint32_t best = 0;
    for (uint32_t i = 0; i < SLOTS; i++) {
        struct { uint16_t magic, sc; uint32_t seq; } h;
        read_bytes(i * sizeof(log_record_t), &h, sizeof h);
        if (h.magic == MAGIC && h.seq != 0xFFFFFFFFu && h.seq > best) { best = h.seq; next_slot = (i + 1) % SLOTS; }
    }
    next_seq = best + 1;
    sector_ready = best && (next_slot % PER_SECTOR) != 0;
    return 0;
}

uint32_t flashlog_next_seq(void) { return next_seq + (q_head - q_tail); }
int flashlog_idle(void) { return q_head == q_tail && !erase_request; }

int flashlog_push(const log_record_t *r) {
    if (!flashlog_present() || q_head - q_tail >= QUEUE) return 0;
    log_record_t *q = &queue[q_head % QUEUE];
    *q = *r;
    q->magic = MAGIC; q->reserved = 0; q->seq = flashlog_next_seq();
    q->crc = crc8(q, sizeof *q - 1);
    q_head++;
    return 1;
}

void flashlog_erase_all(void) { if (flashlog_present()) erase_request = 1; }

// Each call does one step. It verifies or programs a record, or starts an erase.
void flashlog_task(void) {
    if (flashlog_idle() || flash_busy()) return;
    uint32_t addr = next_slot * sizeof(log_record_t);
    log_record_t *q = &queue[q_tail % QUEUE];

    if (verify_pending) {                       // programming is done, read back and compare
        log_record_t r;
        read_bytes(addr, &r, sizeof r);
        int same = 1;
        for (uint32_t i = 0; i < sizeof r; i++) if (((uint8_t *)&r)[i] != ((uint8_t *)q)[i]) same = 0;
        if (same) g_log_saved++; else g_log_failed++;
        verify_pending = 0;
        next_seq = q->seq + 1;
        q_tail++;
        next_slot = (next_slot + 1) % SLOTS;
        if (next_slot % PER_SECTOR == 0) sector_ready = 0;
    } else if (erase_request) {
        write_enable();
        command(0xD8, 0); spi_cs(0);            // 64 KB block erase
        erase_request = 0; next_slot = 0; sector_ready = 1;
    } else if (!sector_ready) {
        write_enable();
        command(0x20, addr & ~(SECTOR - 1u)); spi_cs(0);    // 4 KB sector erase
        sector_ready = 1;
    } else {
        write_enable();
        command(0x02, addr);                    // page program, never crosses a page
        for (uint32_t i = 0; i < sizeof *q; i++) spi_transfer(((uint8_t *)q)[i]);
        spi_cs(0);
        verify_pending = 1;
    }
}

int flashlog_read(uint32_t back, log_record_t *r) {
    if (!flashlog_present() || back >= SLOTS) return 0;
    read_bytes(((next_slot + SLOTS - 1u - back) % SLOTS) * sizeof *r, r, sizeof *r);
    return r->magic == MAGIC && r->crc == crc8(r, sizeof *r - 1);
}
