// I2C1 master on PB6 (SCL) and PB7 (SDA).
//
// Every wait has a limit, so a missing device gives an error and not a hang.
#include "i2c.h"
#include "gpio.h"

#define SR1_SB   BIT(0)
#define SR1_ADDR BIT(1)
#define SR1_BTF  BIT(2)
#define SR1_RXNE BIT(6)
#define SR1_TXE  BIT(7)
#define SR1_ERR  (BIT(8) | BIT(9) | BIT(10) | BIT(11))  // BERR, ARLO, AF, OVR

uint32_t g_i2c_errors;
static int fast_mode;

static void short_delay(void) { for (volatile int i = 0; i < 60; i++) { } }

// Free the bus, then set up the peripheral for 400 kHz (fast) or 100 kHz.
void i2c_init(int fast) {
    fast_mode = fast;
    I2C1->CR1 = 0;
    // A device may still hold SDA low. Clock it out, then send STOP.
    GPIOB->BSRR = BIT(6) | BIT(7);
    gpio_mode(GPIOB, 6, PIN_OUT_OD);
    gpio_mode(GPIOB, 7, PIN_OUT_OD);
    for (int i = 0; i < 9 && !gpio_read(GPIOB, 7); i++) {
        gpio_write(GPIOB, 6, 0); short_delay();
        gpio_write(GPIOB, 6, 1); short_delay();
    }
    gpio_write(GPIOB, 6, 0); short_delay();
    gpio_write(GPIOB, 7, 0); short_delay();
    gpio_write(GPIOB, 6, 1); short_delay();
    gpio_write(GPIOB, 7, 1); short_delay();
    gpio_mode(GPIOB, 6, PIN_AF_OD);
    gpio_mode(GPIOB, 7, PIN_AF_OD);

    I2C1->CR1 = BIT(15);                        // SWRST also clears a stuck BUSY flag
    I2C1->CR1 = 0;
    I2C1->CR2 = 36;                             // PCLK1 = 36 MHz
    if (fast) { I2C1->CCR = BIT(15) | 30u; I2C1->TRISE = 11; }  // 36 MHz / (3*30) = 400 kHz
    else      { I2C1->CCR = 180u;          I2C1->TRISE = 37; }  // 36 MHz / (2*180) = 100 kHz
    I2C1->CR1 = BIT(0);                         // PE
}

// Release the bus and count the error. A timeout also resets the peripheral.
static int fail(int code) {
    I2C1->CR1 |= BIT(9);                        // STOP releases the bus
    I2C1->SR1 = 0;                              // clear the error flags
    g_i2c_errors++;
    if (code == I2C_TIMEOUT) i2c_init(fast_mode);
    return code;
}

static int wait_flag(uint32_t flag) {
    for (uint32_t t = 0; t < 8000u; t++) {
        uint32_t sr = I2C1->SR1;
        if (sr & SR1_ERR) return (sr & BIT(10)) ? I2C_NACK : I2C_TIMEOUT;
        if (sr & flag) return I2C_OK;
    }
    return I2C_TIMEOUT;
}

// Send START and the address byte.
static int start(uint8_t addr_rw) {
    int e;
    uint32_t t = 0;
    while (I2C1->SR2 & BIT(1)) if (++t > 8000u) return I2C_TIMEOUT;  // BUSY
    I2C1->CR1 |= BIT(8);                        // START
    if ((e = wait_flag(SR1_SB))) return e;
    I2C1->DR = addr_rw;
    return wait_flag(SR1_ADDR);
}

int i2c_write(uint8_t addr7, uint8_t control, const uint8_t *data, uint32_t n) {
    int e = start((uint8_t)(addr7 << 1));
    if (e) return fail(e);
    (void)I2C1->SR2;                            // SR1 then SR2 read clears ADDR
    I2C1->DR = control;
    while (n--) {
        if ((e = wait_flag(SR1_TXE))) return fail(e);
        I2C1->DR = *data++;
    }
    if ((e = wait_flag(SR1_BTF))) return fail(e);   // last byte is on the wire
    I2C1->CR1 |= BIT(9);                        // STOP
    return I2C_OK;
}

int i2c_read_byte(uint8_t addr7, uint8_t *out) {
    int e = start((uint8_t)((addr7 << 1) | 1u));
    if (e) return fail(e);
    I2C1->CR1 &= ~BIT(10);                      // NACK the only byte
    irq_off();                                  // STOP must follow ADDR without delay
    (void)I2C1->SR2;
    I2C1->CR1 |= BIT(9);                        // STOP
    irq_on();
    if ((e = wait_flag(SR1_RXNE))) return fail(e);
    *out = (uint8_t)I2C1->DR;
    return I2C_OK;
}
