# Standalone internal-flash image; use an absolute libDaisy path without spaces.
TARGET = md_seed_audio_test
LIBDAISY_DIR ?= ../../vendor/libDaisy
SYSTEM_FILES_DIR = $(LIBDAISY_DIR)/core
CPP_STANDARD = -std=gnu++17
CPP_SOURCES = main.cpp ../../src/core/engine.cpp ../../src/core/efm_bd.cpp \
              ../../src/core/track_fx.cpp ../../vendor-src/daisysp/Filters/svf.cpp
C_SOURCES = ../../src/md_voice_instance.c ../../src/md_voice_registry_minimal.c \
            ../../../reference/machines/efm/bd/md_efm_bd.c
C_INCLUDES = -I../../src -I../../vendor-src/daisysp -I../../vendor-src/daisysp/Utility \
             -I../../../reference/machines/common -I../../../reference/machines/efm/bd
include $(SYSTEM_FILES_DIR)/Makefile
