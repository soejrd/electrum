# Panel MCU (STM32G0B1RCT6) diagnosis screens, button test and light show. See README.md.
GCC_PATH ?= ../../vendor/arm-gnu-toolchain-15.3.rel2/bin
CC = "$(GCC_PATH)/arm-none-eabi-gcc"
CFLAGS = -mcpu=cortex-m0plus -mthumb -O2 -g -std=gnu11 -Wall -Wextra -Werror -ffreestanding \
         -ffunction-sections -nostartfiles -nostdlib
build/diagnosis.bin: main.c screens.c screens.h ../common/beats.h ../common/oled.h ../common/store.h $(wildcard ../../../simulator/display/*.h) ../../../simulator/display/source.c ../common/panel.h ../common/link.ld Makefile
	mkdir -p build
	$(CC) $(CFLAGS) -Wno-unused-function -c screens.c -o build/screens.o
	$(CC) $(CFLAGS) -T ../common/link.ld -Wl,--gc-sections,-Map=build/diagnosis.map main.c build/screens.o -lm -lc -lgcc -o build/diagnosis.elf
	"$(GCC_PATH)/arm-none-eabi-objcopy" -O binary build/diagnosis.elf $@
	"$(GCC_PATH)/arm-none-eabi-size" build/diagnosis.elf
clean:
	rm -rf build
# Mac preview of every screen, as a PGM image.
preview:
	mkdir -p build
	cc -std=gnu11 -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined preview.c screens.c -o build/preview
	build/preview > build/preview.pgm
.PHONY: clean preview
