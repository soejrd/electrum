# Bench beat image for the Daisy bootloader (extdfu, flashed once; see README).
# BOOT_QSPI: the TRX tables (~600 KB) exceed the 480 KB SRAM app region, so the
# image executes from QSPI; bench_qspi.lds moves the hot code and tables into fast RAM. Use an absolute libDaisy path without spaces.
# BENCH_TRACKS=16 builds the sixteen-track stress kit instead (V01 load):
# its own linker script, registry and build directory (build16/).
BENCH_TRACKS ?= 5
APP_TYPE ?= BOOT_QSPI
LIBDAISY_DIR ?= ../../vendor/libDaisy
SYSTEM_FILES_DIR = $(LIBDAISY_DIR)/core
CPP_STANDARD = -std=gnu++17
CPP_SOURCES = main.cpp ../../src/core/engine.cpp ../../src/core/efm_bd.cpp ../../src/core/track_fx.cpp
MACHINES = ../../../reference/machines
TRX = $(MACHINES)/trx
ifeq ($(BENCH_TRACKS),16)
TARGET = md_seed_bench16
LDSCRIPT = bench16_qspi.lds
override BUILD_DIR = build16
C_SOURCES = ../../src/md_voice_instance.c md_voice_registry_bench16.c \
            $(foreach m,bd sd cp ch cb cl cy ma rs xt b2,$(TRX)/$(m)/md_trx_$(m).c) \
            $(MACHINES)/efm/hh/md_efm_hh.c \
            $(foreach m,bd sd mt,$(MACHINES)/pi/$(m)/md_pi_$(m).c)
else ifeq ($(BENCH_TRACKS),5)
TARGET = md_seed_audio_test
LDSCRIPT = bench_qspi.lds
C_SOURCES = ../../src/md_voice_instance.c md_voice_registry_beat.c \
            $(TRX)/bd/md_trx_bd.c $(TRX)/sd/md_trx_sd.c $(TRX)/cp/md_trx_cp.c \
            $(TRX)/ch/md_trx_ch.c
else
$(error BENCH_TRACKS must be 5 or 16)
endif
C_INCLUDES = -I../../src -I../../vendor-src/daisysp -I../../vendor-src/daisysp/Utility \
             -I../../../reference/machines/common
# Profile log port: 0 = carrier J1 (Seed USB_HS pins), 1 = Seed micro-USB.
BENCH_LOG_INTERNAL ?= 0
C_DEFS += -DBENCH_LOG_INTERNAL=$(BENCH_LOG_INTERNAL) -DBENCH_TRACKS=$(BENCH_TRACKS)
ifeq ($(BENCH_TRACKS),16)
C_DEFS += -DMD_TRX_B2_SINE_SPLIT
endif
# make BENCH_CHAIN=0: voices, Amp and sends only (the ramp then reaches more tracks).
ifdef BENCH_CHAIN
C_DEFS += -DBENCH_CHAIN=$(BENCH_CHAIN)
endif
# make BENCH_BLOCK=64: render 64 engine frames at a time (callback 66 frames).
ifdef BENCH_BLOCK
C_DEFS += -DBENCH_BLOCK=$(BENCH_BLOCK)
endif
# make BENCH_LISTEN=1 (with BENCH_TRACKS=16): four tracks, filter on/off per bar.
ifdef BENCH_LISTEN
C_DEFS += -DBENCH_LISTEN=$(BENCH_LISTEN)
endif
# sqrtf etc. as single FPU instructions, without the errno branch (no code reads errno).
OPT = -O2 -fno-math-errno
include $(SYSTEM_FILES_DIR)/Makefile
