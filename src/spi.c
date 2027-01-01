// SPI1 master, mode 0, 4.5 MHz. PA4 CS, PA5 SCK, PA6 MISO, PA7 MOSI.
#include "spi.h"
#include "gpio.h"

uint32_t g_spi_errors;

void spi_init(void) {
    GPIOA->BSRR = BIT(4) | BIT(6);              // CS idles high, pull-up on MISO
    gpio_mode(GPIOA, 4, PIN_OUT_PP);
    gpio_mode(GPIOA, 5, PIN_AF_PP);
    gpio_mode(GPIOA, 6, PIN_INPUT_PULL);
    gpio_mode(GPIOA, 7, PIN_AF_PP);
    SPI1->CR1 = BIT(9) | BIT(8)                 // SSM and SSI, chip select in software
              | (3u << 3)                       // 72 MHz / 16 = 4.5 MHz
              | BIT(2);                         // master, CPOL = 0, CPHA = 0, 8 bit, MSB first
    SPI1->CR1 |= BIT(6);                        // SPE
}

void spi_cs(int selected) {
    if (!selected)                              // wait until the last bit has left
        for (uint32_t t = 0; (SPI1->SR & BIT(7)) && t < 10000u; t++) { }
    gpio_write(GPIOA, 4, !selected);
    for (volatile int i = 0; i < 2; i++) { }    // CS high time >= 50 ns
}

// Send one byte and return the byte received. Returns 0xFF on timeout.
uint8_t spi_transfer(uint8_t out) {
    uint32_t t = 0;
    while (!(SPI1->SR & BIT(1))) if (++t > 10000u) { g_spi_errors++; return 0xFF; }  // TXE
    *(volatile uint8_t *)&SPI1->DR = out;
    t = 0;
    while (!(SPI1->SR & BIT(0))) if (++t > 10000u) { g_spi_errors++; return 0xFF; }  // RXNE
    return *(volatile uint8_t *)&SPI1->DR;
}
