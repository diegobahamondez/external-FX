# Pico 2 benchmark of the DSP brick's effects (open item 18 of docs/stack-interface.md).
#
#   build.ps1 in this folder builds it with the portable tools in .tools and writes bench_pico2.uf2.
#   By hand: cmake -B build -G Ninja && ninja -C build, then tools/elf2uf2.py build/bench_pico2.elf bench_pico2.uf2

cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD pico2)
set(PICO_PLATFORM rp2350-arm-s)
# picotool is only needed for the SDK's own UF2 output and signing; tools/elf2uf2.py writes the UF2 instead.
set(PICO_NO_PICOTOOL 1)

include(${CMAKE_CURRENT_LIST_DIR}/../dsp-brick/pico_sdk_import.cmake)

project(bench_pico2 C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

set(DSP_DIR ${CMAKE_CURRENT_LIST_DIR}/../dsp-brick/dsp)

add_executable(bench_pico2
    main.c
    ${DSP_DIR}/dsp_core.c
    ${DSP_DIR}/fx_engine.c
    ${DSP_DIR}/fx_reverb.c
    ${DSP_DIR}/fx_delay.c
    ${DSP_DIR}/fx_table.c
    ${DSP_DIR}/fx_common.c
)

target_include_directories(bench_pico2 PRIVATE ${DSP_DIR})

# DSP_TARGET_RP2040 selects the chip build of dsp/ (RAM functions, SDK spinlock, dmb); the same SDK calls exist on
# the RP2350, so the DSP brick's code is measured unchanged.
#
# PICO_USE_SW_SPIN_LOCKS=0: dsp/fx_engine.c takes its core lock by READING a hardware SIO spinlock register
# (non-zero = claimed). On the RP2350 the SDK defaults to software spinlocks (a RAM byte, because of an RP2350
# erratum), and then fx_engine_load() waits forever in engine_lock_blocking(): the benchmark would never print.
# Hardware spinlocks give the same lock path as on the RP2040 brick. Only core 0 runs the engine here, so the
# erratum does not matter for this measurement. The control brick's own firmware must instead port fx_engine's lock
# to spin_try_lock_unsafe() / spin_lock_unsafe_blocking() / spin_unlock_unsafe(), which work with both.
target_compile_definitions(bench_pico2 PRIVATE DSP_TARGET_RP2040=1 PICO_USE_SW_SPIN_LOCKS=0)
target_compile_options(bench_pico2 PRIVATE -Wall -Wextra -O2 -fno-tree-loop-distribute-patterns)

target_link_libraries(bench_pico2
    pico_stdlib
    pico_multicore
    hardware_sync
    hardware_clocks
)

pico_enable_stdio_usb(bench_pico2 1)
pico_enable_stdio_uart(bench_pico2 0)

# Emulator build (tools/emulate.py, build dir build-emu): the RP2350 does double maths on its DCP coprocessor,
# which instruction emulators do not model. Only set-up code (tables, knob maths) uses doubles; the audio path is
# fixed point and compiles the same. Never flash this variant: use the normal build's bench_pico2.uf2.
option(BENCH_EMU "Build for the instruction emulator (no DCP double maths)" OFF)
if(BENCH_EMU)
    pico_set_double_implementation(bench_pico2 compiler)
    pico_set_float_implementation(bench_pico2 compiler)
endif()
