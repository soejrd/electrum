# Panel MCU (STM32G0B1RCT6) light show and button test. See README.md.
GCC_PATH ?= ../../vendor/arm-gnu-toolchain-15.3.rel2/bin
CC = "$(GCC_PATH)/arm-none-eabi-gcc"
CFLAGS = -mcpu=cortex-m0plus -mthumb -O2 -g -std=gnu11 -Wall -Wextra -Werror -ffreestanding \
         -ffunction-sections -nostartfiles -nostdlib
build/light_show.bin: main.c ../common/panel.h ../common/link.ld Makefile
	mkdir -p build
	$(CC) $(CFLAGS) -T ../common/link.ld -Wl,--gc-sections,-Map=build/light_show.map main.c -lm -lc -lgcc -o build/light_show.elf
	"$(GCC_PATH)/arm-none-eabi-objcopy" -O binary build/light_show.elf $@
	"$(GCC_PATH)/arm-none-eabi-size" build/light_show.elf
clean:
	rm -rf build
.PHONY: clean
