# Control brick firmware (RP2350B, kicad/control rev 0.8), Raspberry Pi Pico SDK 2.1.1 or later.
#
#   build.ps1 in this folder builds it with the portable tools in .tools (Arm GNU 14.2, CMake, Ninja, the SDK,
#   pioasm built with zig) and writes control_brick.uf2.
#
# Update over USB-C: `picotool load -x control_brick.uf2 -f` (the running firmware restarts into BOOTSEL through
# the SDK's reset interface), or the console command `bootsel` / the BOOT button and copy the UF2 to the drive.
#
# Flash through J7 (SWD) with a Raspberry Pi Pico running debugprobe:
#   openocd -f interface/cmsis-dap.cfg -f target/rp2350.cfg -c "adapter speed 5000" \
#           -c "program control_brick.elf verify reset exit"

cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD fx_control_brick)
set(PICO_BOARD_HEADER_DIRS ${CMAKE_CURRENT_LIST_DIR}/boards)
set(PICO_PLATFORM rp2350-arm-s)
# picotool is only needed for the SDK's own UF2 output and signing; tools/elf2uf2.py of the benchmark writes it
set(PICO_NO_PICOTOOL 1)

include(${CMAKE_CURRENT_LIST_DIR}/../dsp-brick/pico_sdk_import.cmake)

project(control_brick C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

set(DSP_DIR ${CMAKE_CURRENT_LIST_DIR}/../dsp-brick/dsp)
set(DSP_SRC ${CMAKE_CURRENT_LIST_DIR}/../dsp-brick/src)

add_executable(control_brick
    src/main.c
    src/audio.c
    src/sampler.c
    src/bus.c
    src/master.c
    src/settings.c
    src/psram.c
    src/power.c
    src/usb.c
    src/display.c
    src/gfx.c
    src/fonts.c
    src/ui.c
    logic/bpm_detect.c
    logic/tempo.c
    logic/ladder.c
    logic/pt_servo.c
    logic/input.c
    logic/bypass.c
    fx/transport.c
    fx/bigmem.c
    fx/fx_filter.c
    fx/fx_repeat.c
    fx/master_table.c
    # the DSP brick's code, unchanged: engine, echo (delay), reverb, codec driver
    ${DSP_DIR}/dsp_core.c
    ${DSP_DIR}/fx_engine.c
    ${DSP_DIR}/fx_delay.c
    ${DSP_DIR}/fx_reverb.c
    ${DSP_DIR}/fx_common.c
    ${DSP_SRC}/es8388.c
)

pico_generate_pio_header(control_brick ${DSP_SRC}/i2s_duplex.pio)

# src first: es8388.c includes "board.h" and must get the control brick's
target_include_directories(control_brick PRIVATE src logic fx ${DSP_DIR} ${DSP_SRC})

# DSP_TARGET_RP2040 selects the chip build of dsp/ (RAM functions, SDK spinlock, dmb); the same SDK calls exist on
# the RP2350. fx_engine.c takes its lock with spin_try_lock_unsafe(), which works with the RP2350's default
# software spinlocks.
target_compile_definitions(control_brick PRIVATE
    DSP_TARGET_RP2040=1
    FW_VERSION_MAJOR=0
    FW_VERSION_MINOR=3
    # USB (src/usb.c): the board is powered from 12 V, not VBUS; console output never holds the main loop for
    # long when a terminal stops reading
    PICO_STDIO_USB_DEVICE_SELF_POWERED=1
    PICO_STDIO_USB_STDOUT_TIMEOUT_US=2000
    "USBD_MANUFACTURER=\"external-FX\""
    "USBD_PRODUCT=\"FX control brick\""
    # core 0 gets the whole 4 kB SCRATCH_Y bank (default 2 kB: menus and printf with floats need more);
    # core 1 only runs the audio interrupt on static buffers
    PICO_STACK_SIZE=0x1000
    PICO_CORE1_STACK_SIZE=0x800
)

# -fno-tree-loop-distribute-patterns: GCC must not turn copy / clear loops into memcpy / memset calls. Core 1 runs
# from RAM only (core 0 erases flash while it runs, src/settings.c); tools/check_ram.py verifies it on the ELF.
target_compile_options(control_brick PRIVATE -Wall -Wextra -O2 -fno-tree-loop-distribute-patterns)

target_link_libraries(control_brick
    pico_stdlib
    pico_multicore
    hardware_pio
    hardware_dma
    hardware_i2c
    hardware_spi
    hardware_pwm
    hardware_adc
    hardware_flash
    hardware_clocks
    hardware_sync
    hardware_watchdog
)

pico_enable_stdio_uart(control_brick 1)
pico_enable_stdio_usb(control_brick 1)
pico_add_extra_outputs(control_brick)
