# SPDX-License-Identifier: MIT
# Electrum voice UGens - standalone SuperCollider plugin.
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

option(MD_BUILD_SC_PLUGIN "Build the SuperCollider reference plugin" ON)
set(MD_VOICE_SET "ALL" CACHE STRING "Voice set: ALL, PANEL (BD/SD), or EFM_BD (no private tables)")
set_property(CACHE MD_VOICE_SET PROPERTY STRINGS ALL PANEL EFM_BD MDKIT)
set(MD_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")
if(NOT MD_VOICE_SET STREQUAL "ALL" AND NOT MD_VOICE_SET STREQUAL "EFM_BD" AND NOT MD_VOICE_SET STREQUAL "PANEL" AND NOT MD_VOICE_SET STREQUAL "MDKIT")
    message(FATAL_ERROR "MD_VOICE_SET must be ALL, PANEL or EFM_BD")
endif()
if(MD_BUILD_SC_PLUGIN AND NOT MD_VOICE_SET STREQUAL "ALL")
    message(FATAL_ERROR "The generated SC classes require ALL voices; use MD_BUILD_SC_PLUGIN=OFF for EFM_BD")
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
# untracked reference/out directory.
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

if(MD_VOICE_SET STREQUAL "MDKIT")
    include(mdkit.cmake)
elseif(MD_VOICE_SET STREQUAL "EFM_BD")
    set(MD_VOICE_SOURCES "${MD_ROOT}/reference/machines/efm/bd/md_efm_bd.c")
    set(MD_REGISTRY src/md_voice_registry_minimal.c)
elseif(MD_VOICE_SET STREQUAL "PANEL")
    set(MD_VOICE_SOURCES "${MD_ROOT}/reference/machines/efm/bd/md_efm_bd.c" "${MD_ROOT}/reference/machines/efm/sd/md_efm_sd.c")
    set(MD_REGISTRY src/md_voice_registry_panel.c)
else()
    set(MD_REGISTRY src/md_voice_registry.c)
endif()

add_library(md_voices STATIC ${MD_REGISTRY} src/md_voice_instance.c ${MD_VOICE_SOURCES})
target_include_directories(md_voices PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src" ${MD_VOICE_INCLUDES})
target_compile_options(md_voices PRIVATE -Wall -Wextra -Wno-unused-parameter -Wno-unused-function)
if(UNIX AND NOT APPLE)
    target_link_libraries(md_voices PUBLIC m)
endif()

if(MD_BUILD_SC_PLUGIN)
    set(SC_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/supercollider" CACHE PATH "SuperCollider source tree")
    if(NOT SC_INCLUDE_DIR AND EXISTS "${SC_SOURCE_DIR}/include/plugin_interface/SC_PlugIn.h")
        set(SC_INCLUDE_DIR "${SC_SOURCE_DIR}/include/plugin_interface"
            "${SC_SOURCE_DIR}/include/common" "${SC_SOURCE_DIR}/include" "${SC_SOURCE_DIR}/common")
    endif()
    if(NOT SC_INCLUDE_DIR)
        message(FATAL_ERROR "SuperCollider headers not found. Set SC_SOURCE_DIR/SC_INCLUDE_DIR, or MD_BUILD_SC_PLUGIN=OFF.")
    endif()
    add_library(MDVoices MODULE src/md_voice_ugen.cpp)
    target_link_libraries(MDVoices PRIVATE md_voices)
    target_include_directories(MDVoices PRIVATE ${SC_INCLUDE_DIR})
    target_compile_options(MDVoices PRIVATE -Wall -Wextra -Wno-unused-parameter)
    if(APPLE)
        set_target_properties(MDVoices PROPERTIES SUFFIX ".scx")
    elseif(UNIX)
        set_target_properties(MDVoices PROPERTIES SUFFIX ".so")
    endif()
    set(MD_PLUGIN_INSTALL_DIR "~/.local/share/SuperCollider/Extensions" CACHE PATH "SC plugin install directory")
    install(TARGETS MDVoices LIBRARY DESTINATION "${MD_PLUGIN_INSTALL_DIR}" RUNTIME DESTINATION "${MD_PLUGIN_INSTALL_DIR}")
endif()

add_executable(md_render tools/md_render.c)
target_link_libraries(md_render PRIVATE md_voices)
add_executable(md_bench tools/md_bench.c)
target_link_libraries(md_bench PRIVATE md_voices)

add_library(md_core STATIC src/core/track_fx.cpp vendor-src/daisysp/Filters/svf.cpp src/core/pattern.cpp src/core/project.cpp src/core/engine.cpp src/core/efm_bd.cpp src/core/fm_stat.cpp src/core/mono_synth.cpp src/core/bohm_kick.cpp src/core/tr808.cpp vendor-src/mono2k/synth.c src/md_voice_mono2k.c)
target_link_libraries(md_core PUBLIC md_voices)
target_include_directories(md_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/vendor-src/daisysp" "${CMAKE_CURRENT_SOURCE_DIR}/vendor-src/daisysp/Utility")
target_include_directories(md_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_options(md_core PRIVATE -Wall -Wextra -Wpedantic)
add_executable(md_core_render tools/md_core_render.cpp)
target_link_libraries(md_core_render PRIVATE md_core)
add_executable(drive_measure tools/drive_measure.cpp seed/instrument/store.cpp)
target_link_libraries(drive_measure PRIVATE md_core)

include(CTest)
if(BUILD_TESTING)
    add_executable(dsp56k_test tests/dsp56k_test.c)
    target_include_directories(dsp56k_test PRIVATE "${MD_ROOT}/reference/machines/common")
    add_test(NAME dsp56k COMMAND dsp56k_test)
    add_executable(efm_sine_test tests/efm_sine_test.c)
    target_include_directories(efm_sine_test PRIVATE "${MD_ROOT}/reference/machines/common")
    add_test(NAME efm_sine COMMAND efm_sine_test)
    add_executable(stm32_rom_test tests/stm32_rom_test.cpp)
    target_compile_options(stm32_rom_test PRIVATE -UNDEBUG)
    add_test(NAME stm32_rom COMMAND stm32_rom_test)
    add_executable(md_core_test tests/md_core_test.cpp)
    target_link_libraries(md_core_test PRIVATE md_core)
    add_test(NAME core COMMAND md_core_test)
    if(MD_VOICE_SET STREQUAL "ALL")
        add_executable(md_lock_test tests/md_lock_test.c)
        target_link_libraries(md_lock_test PRIVATE md_voices)
        add_test(NAME voice_locks COMMAND md_lock_test)
    endif()
endif()

if(MD_VOICE_SET STREQUAL "MDKIT")
    add_library(md_live SHARED tools/md_live.cpp)
    target_link_libraries(md_live PRIVATE md_core)
    if(APPLE)
        target_link_libraries(md_live PRIVATE "-framework AudioToolbox" "-framework CoreFoundation")
    endif()
    target_compile_options(md_live PRIVATE -Wall -Wextra -Wpedantic)
endif()
if(BUILD_TESTING)
    add_executable(bohm_kick_test tests/bohm_kick_test.cpp)
    target_link_libraries(bohm_kick_test PRIVATE md_core)
    target_compile_options(bohm_kick_test PRIVATE -UNDEBUG)
    add_test(NAME bohm_kick COMMAND bohm_kick_test)
    add_executable(tr808_test tests/tr808_test.cpp)
    target_link_libraries(tr808_test PRIVATE md_core)
    target_compile_options(tr808_test PRIVATE -UNDEBUG)
    add_test(NAME tr808 COMMAND tr808_test)
    add_executable(fm_stat_test tests/fm_stat_test.cpp)
    target_link_libraries(fm_stat_test PRIVATE md_core)
    add_test(NAME fm_stat COMMAND fm_stat_test)
endif()

set(MD_8W8_REFERENCE_DIR "" CACHE PATH "Optional pinned 8W8 checkout for float-port parity")
if(BUILD_TESTING AND MD_8W8_REFERENCE_DIR)
    add_executable(tr808_upstream_test tests/tr808_upstream_test.cpp tests/tr808_reference.cpp)
    set_source_files_properties(tests/tr808_reference.cpp PROPERTIES INCLUDE_DIRECTORIES "${MD_8W8_REFERENCE_DIR}/src/dsp")
    target_compile_options(tr808_upstream_test PRIVATE -UNDEBUG)
    target_link_libraries(tr808_upstream_test PRIVATE md_core)
    add_test(NAME tr808_upstream_parity COMMAND tr808_upstream_test)
endif()

set(MD_MONO2K_REFERENCE_DIR "" CACHE PATH "Optional pinned MONO2K checkout for oscillator parity")
if(BUILD_TESTING AND MD_MONO2K_REFERENCE_DIR)
    add_executable(fm_upstream_test tests/fm_stat_test.cpp tests/mono2k_stat_reference.c)
    target_include_directories(fm_upstream_test PRIVATE "${MD_MONO2K_REFERENCE_DIR}/firmware/src" "${MD_MONO2K_REFERENCE_DIR}/firmware/gen")
    target_compile_definitions(fm_upstream_test PRIVATE MD_UPSTREAM_REFERENCE)
    set_target_properties(fm_upstream_test PROPERTIES C_STANDARD 11)
    target_link_libraries(fm_upstream_test PRIVATE md_core)
    add_test(NAME fm_upstream_parity COMMAND fm_upstream_test)
endif()

if(BUILD_TESTING AND MD_VOICE_SET STREQUAL "MDKIT")
    add_executable(controller_test tests/controller_test.cpp)
    target_link_libraries(controller_test PRIVATE md_core)
    target_compile_options(controller_test PRIVATE -UNDEBUG)
    add_test(NAME controller COMMAND controller_test)
    add_executable(trx_math_test tests/trx_math_test.c)
    target_include_directories(trx_math_test PRIVATE
        "${MD_ROOT}/reference/machines/common" "${MD_ROOT}/reference/machines/trx/ch")
    target_compile_options(trx_math_test PRIVATE -UNDEBUG)
    add_test(NAME trx_math COMMAND trx_math_test)
    # Voices that sleep between hits against the same voices built always-running.
    set(SLEEPING trx_bd trx_sd trx_cp trx_ch trx_cb trx_cl trx_ma trx_rs trx_cy trx_xt efm_bd efm_sd efm_hh efm_xt efm_cb efm_cp efm_rs efm_cy trx_xc trx_b2
        pi_bd pi_sd pi_ma pi_mt pi_rs pi_ml pi_rc pi_cc pi_hh)
    set(SLEEPING_SOURCES)
    set(AWAKE_NAMES md_voice_trx_oh=md_voice_trx_oh_awake) # TRX-OH is in md_trx_ch.c
    foreach(voice IN LISTS SLEEPING)
        string(REPLACE "_" "/" path ${voice})
        list(APPEND SLEEPING_SOURCES "${MD_ROOT}/reference/machines/${path}/md_${voice}.c")
        list(APPEND AWAKE_NAMES md_voice_${voice}=md_voice_${voice}_awake md_${voice}_seed=md_${voice}_seed_awake)
    endforeach()
    add_library(voices_awake OBJECT ${SLEEPING_SOURCES})
    target_compile_definitions(voices_awake PRIVATE MD_VOICE_SLEEP=0 ${AWAKE_NAMES})
    add_executable(voice_sleep_test tests/voice_sleep_test.c ${SLEEPING_SOURCES} $<TARGET_OBJECTS:voices_awake>)
    target_compile_definitions(voice_sleep_test PRIVATE MD_VOICE_SLEEP_COUNT)
    if(NOT MSVC)
        target_link_libraries(voice_sleep_test PRIVATE m)
    endif()
    foreach(target voices_awake voice_sleep_test)
        target_include_directories(${target} PRIVATE "${MD_ROOT}/reference/machines" "${MD_ROOT}/reference/machines/common" src)
    endforeach()
    add_test(NAME voice_sleep COMMAND voice_sleep_test)
    # Trimmed voices (MD_VOICE_TRIM=1, as on the Seed) against the desktop build.
    set(TRIMMED trx_ch trx_cy trx_b2 efm_bd efm_cy pi_bd pi_sd pi_mt pi_ml pi_rs pi_rc pi_cc pi_hh)
    set(TRIMMED_SOURCES)
    set(TRIM_NAMES md_voice_trx_oh=md_voice_trx_oh_trim) # TRX-OH is in md_trx_ch.c
    foreach(voice IN LISTS TRIMMED)
        string(REPLACE "_" "/" path ${voice})
        list(APPEND TRIMMED_SOURCES "${MD_ROOT}/reference/machines/${path}/md_${voice}.c")
        list(APPEND TRIM_NAMES md_voice_${voice}=md_voice_${voice}_trim md_${voice}_seed=md_${voice}_seed_trim)
    endforeach()
    add_library(voices_trim OBJECT ${TRIMMED_SOURCES})
    target_compile_definitions(voices_trim PRIVATE MD_VOICE_TRIM=1 ${TRIM_NAMES})
    add_executable(voice_trim_test tests/voice_trim_test.c ${TRIMMED_SOURCES} $<TARGET_OBJECTS:voices_trim>)
    if(NOT MSVC)
        target_link_libraries(voice_trim_test PRIVATE m)
    endif()
    foreach(target voices_trim voice_trim_test)
        target_include_directories(${target} PRIVATE "${MD_ROOT}/reference/machines" "${MD_ROOT}/reference/machines/common" src)
    endforeach()
    add_test(NAME voice_trim COMMAND voice_trim_test)
    add_executable(md_voices_regression_test tests/md_voices_test.cpp)
    target_link_libraries(md_voices_regression_test PRIVATE md_core)
    target_compile_options(md_voices_regression_test PRIVATE -UNDEBUG)
    add_test(NAME md_voices_regression COMMAND md_voices_regression_test)
    add_executable(ui_catalog_test tests/ui_catalog_test.cpp)
    target_link_libraries(ui_catalog_test PRIVATE md_core)
    target_compile_options(ui_catalog_test PRIVATE -UNDEBUG)
    add_test(NAME ui_catalog COMMAND ui_catalog_test)
endif()

if(BUILD_TESTING)
    add_executable(mono_synth_test tests/mono_synth_test.cpp)
    target_link_libraries(mono_synth_test PRIVATE md_core)
    target_compile_options(mono_synth_test PRIVATE -UNDEBUG)
    add_test(NAME mono_synth COMMAND mono_synth_test)
    add_executable(m2k_voice_test tests/m2k_voice_test.cpp)
    target_link_libraries(m2k_voice_test PRIVATE md_core)
    target_compile_options(m2k_voice_test PRIVATE -UNDEBUG)
    add_test(NAME m2k_voice COMMAND m2k_voice_test)
    if(MD_MONO2K_REFERENCE_DIR)
        add_executable(mono_upstream_test tests/mono_synth_test.cpp tests/mono2k_stat_reference.c)
        target_include_directories(mono_upstream_test PRIVATE "${MD_MONO2K_REFERENCE_DIR}/firmware/src" "${MD_MONO2K_REFERENCE_DIR}/firmware/gen")
        target_compile_definitions(mono_upstream_test PRIVATE MD_UPSTREAM_REFERENCE)
        target_compile_options(mono_upstream_test PRIVATE -UNDEBUG)
        target_link_libraries(mono_upstream_test PRIVATE md_core)
        add_test(NAME mono_upstream COMMAND mono_upstream_test)
    endif()
endif()

if(BUILD_TESTING AND MD_VOICE_SET STREQUAL "MDKIT")
    add_executable(pattern_test tests/pattern_test.cpp)
    target_link_libraries(pattern_test PRIVATE md_core)
    target_compile_options(pattern_test PRIVATE -UNDEBUG)
    add_test(NAME pattern COMMAND pattern_test)
    add_executable(pattern_change_test tests/pattern_change_test.cpp)
    target_link_libraries(pattern_change_test PRIVATE md_core)
    target_compile_options(pattern_change_test PRIVATE -UNDEBUG)
    add_test(NAME pattern_change COMMAND pattern_change_test)
    add_executable(panel_beat_test tests/panel_beat_test.cpp tests/panel_beat_awake.cpp)
    target_link_libraries(panel_beat_test PRIVATE md_core)
    target_compile_options(panel_beat_test PRIVATE -UNDEBUG)
    add_test(NAME panel_beat COMMAND panel_beat_test)
    add_executable(voice_bench_test tests/voice_bench_test.cpp)
    target_include_directories(voice_bench_test PRIVATE src)
    target_link_libraries(voice_bench_test PRIVATE md_core)
    target_compile_options(voice_bench_test PRIVATE -UNDEBUG)
    add_test(NAME voice_bench COMMAND voice_bench_test)
    add_executable(project_store_test tests/project_store_test.cpp seed/instrument/store.cpp)
    target_include_directories(project_store_test PRIVATE src)
    target_link_libraries(project_store_test PRIVATE md_core)
    target_compile_options(project_store_test PRIVATE -UNDEBUG)
    add_test(NAME project_store COMMAND project_store_test)
    add_executable(instrument_panel_test tests/instrument_panel_test.cpp seed/instrument/session.cpp seed/instrument/store.cpp ../simulator/display/source.c)
    target_include_directories(instrument_panel_test PRIVATE src)
    target_link_libraries(instrument_panel_test PRIVATE md_core)
    target_compile_options(instrument_panel_test PRIVATE -UNDEBUG)
    add_test(NAME instrument_panel COMMAND instrument_panel_test)
    # Random buttons, with the audio callback interrupting anywhere. For memory errors build with -fsanitize=address,undefined (scripts/fuzz-panel.sh).
    add_executable(panel_fuzz_test tests/panel_fuzz_test.cpp seed/instrument/session.cpp seed/instrument/store.cpp ../simulator/display/source.c)
    target_include_directories(panel_fuzz_test PRIVATE src)
    target_link_libraries(panel_fuzz_test PRIVATE md_core)
    target_compile_options(panel_fuzz_test PRIVATE -UNDEBUG)
    add_test(NAME panel_fuzz COMMAND panel_fuzz_test 1 8 0)
    add_test(NAME panel_fuzz_interrupted COMMAND panel_fuzz_test 2 8 1)
endif()

if(BUILD_TESTING)
    add_executable(step_clock_test tests/step_clock_test.cpp)
    target_include_directories(step_clock_test PRIVATE src)
    target_compile_options(step_clock_test PRIVATE -UNDEBUG)
    add_test(NAME step_clock COMMAND step_clock_test)
    add_executable(oled_test tests/oled_test.c)
    target_compile_options(oled_test PRIVATE -UNDEBUG)
    add_test(NAME oled COMMAND oled_test)
    add_executable(mix_fx_test tests/mix_fx_test.cpp)
    target_link_libraries(mix_fx_test PRIVATE md_core)
    target_compile_options(mix_fx_test PRIVATE -UNDEBUG)
    add_test(NAME mix_fx COMMAND mix_fx_test)
    add_executable(amp_test tests/amp_test.cpp)
    target_link_libraries(amp_test PRIVATE md_core)
    target_compile_options(amp_test PRIVATE -UNDEBUG)
    add_test(NAME amp COMMAND amp_test)
    add_executable(track_fx_test tests/track_fx_test.cpp)
    target_link_libraries(track_fx_test PRIVATE md_core)
    target_compile_options(track_fx_test PRIVATE -UNDEBUG)
    add_test(NAME track_fx COMMAND track_fx_test)
    add_executable(fast_math_test tests/fast_math_test.cpp)
    target_include_directories(fast_math_test PRIVATE src)
    target_compile_options(fast_math_test PRIVATE -UNDEBUG)
    add_test(NAME fast_math COMMAND fast_math_test)
endif()
