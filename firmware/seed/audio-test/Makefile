# Bench beat image for the Daisy bootloader (extdfu, flashed once; see README).
# BOOT_QSPI: the TRX tables (~600 KB) exceed the 480 KB SRAM app region, so the
# image executes from QSPI; bench_qspi.lds moves the hot code and tables into fast RAM. Use an absolute libDaisy path without spaces.
TARGET = md_seed_audio_test
APP_TYPE ?= BOOT_QSPI
LDSCRIPT = bench_qspi.lds
LIBDAISY_DIR ?= ../../vendor/libDaisy
SYSTEM_FILES_DIR = $(LIBDAISY_DIR)/core
CPP_STANDARD = -std=gnu++17
CPP_SOURCES = main.cpp ../../src/core/engine.cpp ../../src/core/efm_bd.cpp
TRX = ../../../reference/machines/trx
C_SOURCES = ../../src/md_voice_instance.c md_voice_registry_beat.c \
            $(TRX)/bd/md_trx_bd.c $(TRX)/sd/md_trx_sd.c $(TRX)/cp/md_trx_cp.c \
            $(TRX)/ch/md_trx_ch.c
C_INCLUDES = -I../../src -I../../vendor-src/daisysp -I../../vendor-src/daisysp/Utility \
             -I../../../reference/machines/common
# Profile log port: 0 = carrier J1 (Seed USB_HS pins), 1 = Seed micro-USB.
BENCH_LOG_INTERNAL ?= 0
C_DEFS += -DBENCH_LOG_INTERNAL=$(BENCH_LOG_INTERNAL)
include $(SYSTEM_FILES_DIR)/Makefile
