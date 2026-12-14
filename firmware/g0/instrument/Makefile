# Panel MCU (STM32G0B1RCT6) program of the instrument. See README.md.
GCC_PATH ?= ../../vendor/arm-gnu-toolchain-15.3.rel2/bin
CC = "$(GCC_PATH)/arm-none-eabi-gcc"
CFLAGS = -mcpu=cortex-m0plus -mthumb -O2 -g -std=gnu11 -Wall -Wextra -Werror -ffreestanding \
         -ffunction-sections -nostartfiles -nostdlib
build/instrument.bin: main.c display.c $(wildcard ../common/*.h) ../common/link.ld $(wildcard ../../../simulator/display/*.h) ../../../simulator/display/source.c Makefile
	mkdir -p build
	$(CC) $(CFLAGS) -Wno-unused-function -c display.c -o build/display.o
	$(CC) $(CFLAGS) -T ../common/link.ld -Wl,--gc-sections,-Map=build/instrument.map main.c build/display.o -lm -lc -lgcc -o build/instrument.elf
	"$(GCC_PATH)/arm-none-eabi-objcopy" -O binary build/instrument.elf $@
	"$(GCC_PATH)/arm-none-eabi-size" build/instrument.elf
clean:
	rm -rf build
.PHONY: clean
