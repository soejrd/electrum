# Seed program that loads the panel MCU (STM32G0B1) over the panel UART. See README.md.
# Runs from SRAM under the Daisy bootloader; use an absolute libDaisy path without spaces.
TARGET = md_g0_flasher
APP_TYPE = BOOT_SRAM
LIBDAISY_DIR ?= ../../vendor/libDaisy
SYSTEM_FILES_DIR = $(LIBDAISY_DIR)/core
CPP_STANDARD = -std=gnu++17
CPP_SOURCES = main.cpp
G0_IMAGE ?= ../../g0/led-test/build/led_test.bin
C_INCLUDES = -Ibuild
$(shell mkdir -p build && { echo 'alignas(8) static const unsigned char g0_image[]={'; xxd -i < "$(G0_IMAGE)"; echo '};'; } > build/g0_image.h.new && \
  { cmp -s build/g0_image.h.new build/g0_image.h || cp build/g0_image.h.new build/g0_image.h; })
include $(SYSTEM_FILES_DIR)/Makefile
