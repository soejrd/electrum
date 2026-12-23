# The instrument for the Daisy bootloader. All the machines of the desktop build;
# memory map in instrument.lds.
# See README.md. Use an absolute libDaisy path without spaces.
TARGET = md_instrument
BUILD_DIR = build
APP_TYPE = BOOT_QSPI
LIBDAISY_DIR ?= ../../vendor/libDaisy
SYSTEM_FILES_DIR = $(LIBDAISY_DIR)/core
CPP_STANDARD = -std=gnu++17
CPP_SOURCES = main.cpp session.cpp store.cpp ../../src/core/efm_bd.cpp ../../src/core/mono_synth.cpp \
              ../../src/core/fm_stat.cpp ../../src/core/bohm_kick.cpp ../../src/core/track_fx.cpp ../../src/core/tr808.cpp
MACHINES = ../../../reference/machines
C_SOURCES = ../../src/md_voice_instance.c voice_registry.c ../../vendor-src/mono2k/synth.c \
            $(foreach m,bd sd xt cp rs cb hh cy,$(MACHINES)/efm/$(m)/md_efm_$(m).c) \
            $(foreach m,bd sd mt ml ma rs rc cc hh,$(MACHINES)/pi/$(m)/md_pi_$(m).c) \
            $(foreach m,bd b2 sd xt xc cp ch cb cl cy ma rs,$(MACHINES)/trx/$(m)/md_trx_$(m).c)
C_INCLUDES = -I$(MACHINES)/efm/bd -I$(BUILD_DIR) -I../../src -I../../vendor-src/daisysp -I../../vendor-src/daisysp/Utility -I$(MACHINES)/common
OPT = -O2 -fno-math-errno
C_DEFS += -DMD_TRX_B2_SINE_SPLIT
C_DEFS += -DMD_AXI_CODE # core/fast_math.h, instrument.lds
# Cheaper voices where the owner allowed a small change in sound (reference/machines/common/md_sleep.h).
# MD_VOICE_TRIM=0 builds the voices exactly as on the desktop.
MD_VOICE_TRIM ?= 1
C_DEFS += -DMD_VOICE_TRIM=$(MD_VOICE_TRIM)
LDSCRIPT = instrument.lds
G0_IMAGE ?= ../../g0/instrument/build/instrument.bin
$(shell mkdir -p $(BUILD_DIR) && \
  { echo 'alignas(8) static const unsigned char g0_image[]={'; xxd -i < "$(G0_IMAGE)"; echo '};'; } > $(BUILD_DIR)/g0_image.h.new && \
  { cmp -s $(BUILD_DIR)/g0_image.h.new $(BUILD_DIR)/g0_image.h || cp $(BUILD_DIR)/g0_image.h.new $(BUILD_DIR)/g0_image.h; })
include $(SYSTEM_FILES_DIR)/Makefile
