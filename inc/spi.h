#ifndef SPI_H
#define SPI_H
#include "regs.h"
extern uint32_t g_spi_errors;
void    spi_init(void);
void    spi_cs(int selected);
uint8_t spi_transfer(uint8_t out);
#endif
