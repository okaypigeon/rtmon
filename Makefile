CC = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
CFLAGS = -mcpu=cortex-m3 -mthumb -O2 -std=gnu11 -ffreestanding -fno-tree-loop-distribute-patterns \
         -ffunction-sections -fdata-sections -Wall -Wextra -Iinc
SRC = $(wildcard src/*.c)

all: rtmon.hex rtmon.bin

rtmon.elf: $(SRC) $(wildcard inc/*.h) link.ld
	$(CC) $(CFLAGS) $(SRC) -nostdlib -Wl,--gc-sections -Wl,-Map=rtmon.map -T link.ld -lgcc -o $@
	arm-none-eabi-size $@

rtmon.hex: rtmon.elf
	$(OBJCOPY) -O ihex $< $@

rtmon.bin: rtmon.elf
	$(OBJCOPY) -O binary $< $@

clean:
	rm -f rtmon.elf rtmon.hex rtmon.bin rtmon.map

.PHONY: all clean
