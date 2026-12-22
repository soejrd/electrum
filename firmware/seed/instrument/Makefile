# The instrument for the Daisy bootloader. Same voices and memory map as ../panel-beat.
# See README.md. Use an absolute libDaisy path without spaces.
TARGET = md_instrument
BUILD_DIR = build
APP_TYPE = BOOT_QSPI
LIBDAISY_DIR ?= ../../vendor/libDaisy
SYSTEM_FILES_DIR = $(LIBDAISY_DIR)/core
CPP_STANDARD = -std=gnu++17
CPP_SOURCES = main.cpp session.cpp store.cpp ../../src/core/engine.cpp ../../src/core/efm_bd.cpp ../../src/core/track_fx.cpp
MACHINES = ../../../reference/machines
C_SOURCES = ../../src/md_voice_instance.c voice_registry.c \
            $(foreach m,bd sd hh xt,$(MACHINES)/efm/$(m)/md_efm_$(m).c) \
            $(foreach m,bd sd ma mt,$(MACHINES)/pi/$(m)/md_pi_$(m).c) \
            $(foreach m,bd sd cp ch cb cl cy ma rs xt,$(MACHINES)/trx/$(m)/md_trx_$(m).c)
C_INCLUDES = -I$(MACHINES)/efm/bd -I$(BUILD_DIR) -I../../src -I../../vendor-src/daisysp -I../../vendor-src/daisysp/Utility -I$(MACHINES)/common
OPT = -O2 -fno-math-errno
C_DEFS += -DMD_TRX_B2_SINE_SPLIT
# Cheaper voices where the owner allowed a small change in sound (reference/machines/common/md_sleep.h).
# MD_VOICE_TRIM=0 builds the voices exactly as on the desktop.
MD_VOICE_TRIM ?= 1
C_DEFS += -DMD_VOICE_TRIM=$(MD_VOICE_TRIM)
# The program ends below 0x90500000; the 3 MB above it hold the projects (flash_writer.h).
LDSCRIPT = $(BUILD_DIR)/instrument.lds
G0_IMAGE ?= ../../g0/instrument/build/instrument.bin
$(shell mkdir -p $(BUILD_DIR) && sed 's/LENGTH = 7936K/LENGTH = 4864K/; s/\.text\._ZN10BenchSends\*/.text.flash_operation .text.panel_audio .text._ZN10BenchSends*/; s/_ZN9AudioTest\*/_ZN10BeatPlayer*/; s/_ZN9AudioTestC2\*/_ZN10BeatPlayerC2*/; s/_ZN9AudioTest5TrackC2\*/_ZN10BeatPlayer5TrackC2*/; s/_ZN9AudioTest4init\*/_ZN10BeatPlayer4init*/' ../audio-test/bench16_qspi.lds > $(BUILD_DIR)/instrument.lds && \
  { echo 'alignas(8) static const unsigned char g0_image[]={'; xxd -i < "$(G0_IMAGE)"; echo '};'; } > $(BUILD_DIR)/g0_image.h.new && \
  { cmp -s $(BUILD_DIR)/g0_image.h.new $(BUILD_DIR)/g0_image.h || cp $(BUILD_DIR)/g0_image.h.new $(BUILD_DIR)/g0_image.h; })
include $(SYSTEM_FILES_DIR)/Makefile
