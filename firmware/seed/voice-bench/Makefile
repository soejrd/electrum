# Voice bench for the Daisy bootloader: every MD and MONO2K/FM+ voice in turn, with its share of the
# audio time. See README.md. Use an absolute libDaisy path without spaces.
TARGET = md_voice_bench
BUILD_DIR = build
APP_TYPE = BOOT_QSPI
LIBDAISY_DIR ?= ../../vendor/libDaisy
SYSTEM_FILES_DIR = $(LIBDAISY_DIR)/core
CPP_STANDARD = -std=gnu++17
CPP_SOURCES = main.cpp
MACHINES = ../../../reference/machines
C_SOURCES = $(foreach m,bd sd xt cp rs cb ch cy ma cl xc b2,$(MACHINES)/trx/$(m)/md_trx_$(m).c) \
            $(foreach m,bd sd xt cp rs cb hh cy,$(MACHINES)/efm/$(m)/md_efm_$(m).c) \
            $(foreach m,bd sd mt ml ma rs rc cc hh,$(MACHINES)/pi/$(m)/md_pi_$(m).c) \
            ../../src/md_voice_mono2k.c ../../vendor-src/mono2k/synth.c
C_INCLUDES = -I$(MACHINES)/efm/bd -I../../src -I$(MACHINES)/common -I$(MACHINES)
OPT = -O2 -fno-math-errno
# Read the TRX sine from internal RAM (filled in main.cpp), as the instrument does.
C_DEFS += -DMD_TRX_B2_SINE_SPLIT
# Cheaper voices where the owner allowed a small change in sound (reference/machines/common/md_sleep.h).
# MD_VOICE_TRIM=0 builds the voices exactly as on the desktop.
MD_VOICE_TRIM ?= 1
C_DEFS += -DMD_VOICE_TRIM=$(MD_VOICE_TRIM)
LDSCRIPT = voice_bench.lds
include $(SYSTEM_FILES_DIR)/Makefile
