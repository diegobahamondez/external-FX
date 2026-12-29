# DSP brick firmware (RP2040 + ES8388), Raspberry Pi Pico SDK 2.x.
#
#   mkdir build && cd build
#   cmake .. -G Ninja          (PICO_SDK_PATH set, or -DPICO_SDK_FETCH_FROM_GIT=on)
#   ninja                      -> dsp_brick.elf / .uf2
#
# Flash through J3 (SWD) with a Raspberry Pi Pico running debugprobe:
#   openocd -f interface/cmsis-dap.cfg -f target/rp2040.cfg -c "adapter speed 5000" \
#           -c "program dsp_brick.elf verify reset exit"

cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD fx_dsp_brick)
set(PICO_BOARD_HEADER_DIRS ${CMAKE_CURRENT_LIST_DIR}/boards)

include(pico_sdk_import.cmake)

project(dsp_brick C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

add_executable(dsp_brick
    src/main.c
    src/audio_io.c
    src/es8388.c
    src/controls.c
    src/stack_i2c.c
    src/settings.c
    src/led.c
    dsp/dsp_core.c
    dsp/fx_engine.c
    dsp/fx_reverb.c
    dsp/fx_delay.c
    dsp/fx_table.c
    dsp/fx_common.c
)

pico_generate_pio_header(dsp_brick ${CMAKE_CURRENT_LIST_DIR}/src/i2s_duplex.pio)

target_include_directories(dsp_brick PRIVATE src dsp)

target_compile_definitions(dsp_brick PRIVATE
    DSP_TARGET_RP2040=1
    FW_VERSION_MAJOR=0
    FW_VERSION_MINOR=1
)

# -fno-tree-loop-distribute-patterns: GCC must not turn copy / clear loops into memcpy / memset calls. Core 1 runs
# from RAM only (core 0 erases flash while it runs, src/settings.c), and those library calls could be in flash.
target_compile_options(dsp_brick PRIVATE -Wall -Wextra -O2 -fno-tree-loop-distribute-patterns)

target_link_libraries(dsp_brick
    pico_stdlib
    pico_multicore
    pico_i2c_slave
    hardware_pio
    hardware_dma
    hardware_i2c
    hardware_adc
    hardware_flash
    hardware_clocks
    hardware_sync
)

pico_enable_stdio_uart(dsp_brick 1)
pico_enable_stdio_usb(dsp_brick 0)
pico_add_extra_outputs(dsp_brick)
