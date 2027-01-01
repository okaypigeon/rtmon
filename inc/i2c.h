#ifndef I2C_H
#define I2C_H
#include "regs.h"
enum { I2C_OK = 0, I2C_TIMEOUT = -1, I2C_NACK = -2 };
extern uint32_t g_i2c_errors;
void i2c_init(int fast);                        // 1 = 400 kHz, 0 = 100 kHz
// Both return 0 on success. A write starts with the control byte.
int  i2c_write(uint8_t addr7, uint8_t control, const uint8_t *data, uint32_t n);
int  i2c_read_byte(uint8_t addr7, uint8_t *out);
#endif
