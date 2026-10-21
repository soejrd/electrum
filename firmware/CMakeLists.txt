# SPDX-License-Identifier: MIT
# MD controller voice UGens - standalone SuperCollider plugin.
#
# Builds one .scx/.so containing the md_voice C voices and their UGen wrappers.
# The reference voice sources are compiled as-is; this project only adds the
# host adapter (src/md_voice_instance.*) and the UGen glue (src/md_voice_ugen.cpp).
cmake_minimum_required(VERSION 3.16)
project(md_voices LANGUAGES C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# ---------------------------------------------------------------------------
# SuperCollider headers.
#
# Point SC_SOURCE_DIR at a SuperCollider checkout (firmware/vendor/supercollider
# by default) or set SC_INCLUDE_DIR to a directory containing plugin_interface/.
# ---------------------------------------------------------------------------
set(MD_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")
set(SC_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/supercollider" CACHE PATH
    "SuperCollider source tree (for plugin_interface headers)")

if(NOT SC_INCLUDE_DIR)
    if(EXISTS "${SC_SOURCE_DIR}/include/plugin_interface/SC_PlugIn.h")
        if(EXISTS "${SC_SOURCE_DIR}/common/SC_AllocPool.h")
            # Building from a source checkout: the plugin ABI headers need the
            # common/ include root as well.
            set(SC_INCLUDE_DIR "${SC_SOURCE_DIR}/include/plugin_interface"
                               "${SC_SOURCE_DIR}/include/common"
                               "${SC_SOURCE_DIR}/include"
                               "${SC_SOURCE_DIR}/common")
        else()
            set(SC_INCLUDE_DIR "${SC_SOURCE_DIR}/include")
        endif()
    endif()
endif()

if(NOT SC_INCLUDE_DIR)
    message(FATAL_ERROR
        "SuperCollider headers not found.\n"
        "  Set SC_SOURCE_DIR to a SuperCollider checkout, or SC_INCLUDE_DIR to a\n"
        "  directory containing plugin_interface/SC_PlugIn.h.\n"
        "  See firmware/README.md for the vendor/supercollider setup.")
endif()

set(MD_VOICE_INCLUDES
    "${MD_ROOT}/reference/machines/common"
    "${MD_ROOT}/reference/machines/efm"
    "${MD_ROOT}/reference/machines/efm/bd"
    "${MD_ROOT}/reference/machines/efm/cb"
    "${MD_ROOT}/reference/machines/efm/cp"
    "${MD_ROOT}/reference/machines/efm/cy"
    "${MD_ROOT}/reference/machines/efm/hh"
    "${MD_ROOT}/reference/machines/efm/rs"
    "${MD_ROOT}/reference/machines/efm/sd"
    "${MD_ROOT}/reference/machines/efm/xt"
    "${MD_ROOT}/reference/machines/pi"
    "${MD_ROOT}/reference/machines/pi/rc"
    "${MD_ROOT}/reference/machines/pi/bd"
    "${MD_ROOT}/reference/machines/pi/ma"
    "${MD_ROOT}/reference/machines/trx"
    "${MD_ROOT}/reference/machines/trx/b2"
    "${MD_ROOT}/reference/machines/trx/ch"
    "${MD_ROOT}/reference/machines/trx/cp"
    "${MD_ROOT}/reference/machines/trx/oh"
    "${MD_ROOT}/reference/machines/trx/sd"
)

# Buildable voices only. EFM/PI-MA/TRX-CH compiles against the checked-in tree
# alone; TRX-SD additionally includes the private boot tables under the
# untracked reference/out directory (see voices.json). See firmware/voices.json
# and firmware/docs/dependency-audit.md.
set(MD_VOICE_SOURCES
    "${MD_ROOT}/reference/machines/efm/bd/md_efm_bd.c"
    "${MD_ROOT}/reference/machines/efm/cb/md_efm_cb.c"
    "${MD_ROOT}/reference/machines/efm/cp/md_efm_cp.c"
    "${MD_ROOT}/reference/machines/efm/cy/md_efm_cy.c"
    "${MD_ROOT}/reference/machines/efm/hh/md_efm_hh.c"
    "${MD_ROOT}/reference/machines/efm/rs/md_efm_rs.c"
    "${MD_ROOT}/reference/machines/efm/sd/md_efm_sd.c"
    "${MD_ROOT}/reference/machines/efm/xt/md_efm_xt.c"
    "${MD_ROOT}/reference/machines/pi/ma/md_pi_ma.c"
    "${MD_ROOT}/reference/machines/trx/ch/md_trx_ch.c"   # TRX-CH + TRX-OH
    "${MD_ROOT}/reference/machines/trx/sd/md_trx_sd.c"   # TRX-SD (needs reference/out)
)

add_library(MDVoices MODULE
    src/md_voice_registry.c
    src/md_voice_instance.c
    src/md_voice_ugen.cpp
    ${MD_VOICE_SOURCES}
)

target_include_directories(MDVoices PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    ${MD_VOICE_INCLUDES}
    ${SC_INCLUDE_DIR}
)

target_compile_options(MDVoices PRIVATE
    -Wall -Wextra -Wno-unused-parameter
    $<$<COMPILE_LANGUAGE:C>:-Wno-unused-function>
)

# The voices and the adapter are C99 that must not pull libm: the ABI provides
# its own sin/exp. Link nothing but the C++ runtime and the system loader.
if(APPLE)
    set_target_properties(MDVoices PROPERTIES SUFFIX ".scx")
elseif(UNIX)
    set_target_properties(MDVoices PROPERTIES SUFFIX ".so")
    target_link_libraries(MDVoices PRIVATE m)
endif()

# ---------------------------------------------------------------------------
# Native reference harness. Renders the same voices through the same adapter
# without SuperCollider, for the direct-vs-wrapped comparison.
# ---------------------------------------------------------------------------
add_executable(md_render
    tools/md_render.c
    src/md_voice_registry.c
    src/md_voice_instance.c
    ${MD_VOICE_SOURCES}
)
target_include_directories(md_render PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    ${MD_VOICE_INCLUDES}
)
if(UNIX AND NOT APPLE)
    target_link_libraries(md_render PRIVATE m)
endif()

# ---------------------------------------------------------------------------
# Capacity/benchmark harness (no SuperCollider runtime required).
# ---------------------------------------------------------------------------
add_executable(md_bench
    tools/md_bench.c
    src/md_voice_registry.c
    src/md_voice_instance.c
    ${MD_VOICE_SOURCES}
)
target_include_directories(md_bench PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    ${MD_VOICE_INCLUDES}
)
if(UNIX AND NOT APPLE)
    target_link_libraries(md_bench PRIVATE m)
endif()

# ---------------------------------------------------------------------------
# Per-hit lock/latch checks (no SuperCollider runtime required).
# ---------------------------------------------------------------------------
add_executable(md_lock_test
    tests/md_lock_test.c
    src/md_voice_registry.c
    src/md_voice_instance.c
    ${MD_VOICE_SOURCES}
)
target_include_directories(md_lock_test PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    ${MD_VOICE_INCLUDES}
)
if(UNIX AND NOT APPLE)
    target_link_libraries(md_lock_test PRIVATE m)
endif()

if(NOT MD_PLUGIN_INSTALL_DIR)
    set(MD_PLUGIN_INSTALL_DIR "~/.local/share/SuperCollider/Extensions" CACHE PATH
        "Where `make install` copies MDVoices.scx")
endif()

install(TARGETS MDVoices
    LIBRARY DESTINATION "${MD_PLUGIN_INSTALL_DIR}"
    RUNTIME DESTINATION "${MD_PLUGIN_INSTALL_DIR}"
)
