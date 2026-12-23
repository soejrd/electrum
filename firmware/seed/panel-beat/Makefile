# Panel beats for the Daisy bootloader (runs from QSPI, hot code in ITCM, tables in
# SDRAM). See README.md. Use an absolute libDaisy path without spaces.
TARGET = md_panel_beat
# make PROFILE=1: time each stage and print it every 10 s (own folder, build-profile/).
PROFILE ?= 0
BUILD_DIR = build
ifeq ($(PROFILE),1)
override BUILD_DIR = build-profile
C_DEFS += -DBEAT_PROFILE=1
endif
APP_TYPE = BOOT_QSPI
LIBDAISY_DIR ?= ../../vendor/libDaisy
SYSTEM_FILES_DIR = $(LIBDAISY_DIR)/core
CPP_STANDARD = -std=gnu++17
CPP_SOURCES = main.cpp ../../src/core/engine.cpp ../../src/core/efm_bd.cpp ../../src/core/track_fx.cpp
MACHINES = ../../../reference/machines
C_SOURCES = ../../src/md_voice_instance.c md_voice_registry_panel.c \
            $(foreach m,bd sd hh xt,$(MACHINES)/efm/$(m)/md_efm_$(m).c) \
            $(foreach m,bd sd ma mt,$(MACHINES)/pi/$(m)/md_pi_$(m).c) \
            $(foreach m,bd sd cp ch cb cl cy ma rs xt,$(MACHINES)/trx/$(m)/md_trx_$(m).c)
C_INCLUDES = -I$(MACHINES)/efm/bd -I$(BUILD_DIR) -I../../src -I../../vendor-src/daisysp -I../../vendor-src/daisysp/Utility -I$(MACHINES)/common
OPT = -O2 -fno-math-errno
# Read the TRX sine from internal RAM (filled in main.cpp); from SDRAM nearly every
# read misses the cache and costs about 200 cycles.
C_DEFS += -DMD_TRX_B2_SINE_SPLIT
C_DEFS += -DMD_AXI_CODE # core/fast_math.h: the drive has no room in ITCM
# Cheaper voices where the owner allowed a small change in sound (reference/machines/common/md_sleep.h).
# MD_VOICE_TRIM=0 builds the voices exactly as on the desktop.
MD_VOICE_TRIM ?= 1
C_DEFS += -DMD_VOICE_TRIM=$(MD_VOICE_TRIM)
# The sixteen-track bench memory map, with this program's player as the hot code.
LDSCRIPT = $(BUILD_DIR)/panel_beat.lds
G0_IMAGE ?= ../../g0/diagnosis/build/diagnosis.bin
$(shell mkdir -p $(BUILD_DIR) && sed 's/\.text\._ZN10FixedSends\*/.text.panel_audio .text._ZN10FixedSends*/; s/_ZN9AudioTest\*/_ZN10BeatPlayer*/; s/_ZN9AudioTestC2\*/_ZN10BeatPlayerC2*/; s/_ZN9AudioTest5TrackC2\*/_ZN10BeatPlayer5TrackC2*/; s/_ZN9AudioTest4init\*/_ZN10BeatPlayer4init*/' ../audio-test/bench16_qspi.lds > $(BUILD_DIR)/panel_beat.lds && \
  { echo 'alignas(8) static const unsigned char g0_image[]={'; xxd -i < "$(G0_IMAGE)"; echo '};'; } > $(BUILD_DIR)/g0_image.h.new && \
  { cmp -s $(BUILD_DIR)/g0_image.h.new $(BUILD_DIR)/g0_image.h || cp $(BUILD_DIR)/g0_image.h.new $(BUILD_DIR)/g0_image.h; })
include $(SYSTEM_FILES_DIR)/Makefile
