# Bitfang 65 – Pico-Grundfirmware (RP2350B, WeAct Studio RP2350B Core)
#   cmake -B build -DPICO_SDK_PATH=… -DPICO_PIO_USB_PATH=… && cmake --build build
cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD weact_studio_rp2350b_core)
set(PICO_PLATFORM rp2350-arm-s)
include(pico_sdk_import.cmake)
project(bitfang65_fw C CXX ASM)
set(CMAKE_C_STANDARD 11)
pico_sdk_init()

if(NOT PICO_PIO_USB_PATH)
  message(FATAL_ERROR "PICO_PIO_USB_PATH auf github.com/sekigon-gonnoc/Pico-PIO-USB setzen")
endif()
add_subdirectory(${PICO_PIO_USB_PATH} pico_pio_usb)

set(EMU ${CMAKE_CURRENT_LIST_DIR}/../emu/chipset)

add_executable(bitfang65_fw
  src/main.c src/regs.c src/bus.c src/video.c src/keyboard.c src/sdcard.c src/files.c
  src/audio.c src/mcp.c src/menu.c
  ${EMU}/pico.c ${EMU}/font.c
  lib/fatfs/ff.c lib/fatfs/ffunicode.c
  ${PICO_TINYUSB_PATH}/src/portable/raspberrypi/pio_usb/hcd_pio_usb.c
)
pico_generate_pio_header(bitfang65_fw ${CMAKE_CURRENT_LIST_DIR}/src/bus.pio)
target_include_directories(bitfang65_fw PRIVATE src ${EMU} lib/fatfs)
target_compile_definitions(bitfang65_fw PRIVATE PICO_BUILD=1 PIO_USB_USE_TINYUSB
  PICO_STACK_SIZE=0x1000 PICO_CORE1_STACK_SIZE=0x800)
target_compile_options(bitfang65_fw PRIVATE -Wall -Wextra -Wno-unused-parameter)
# Kern 1 darf nie aus dem Flash lesen: keine stillen memcpy-Aufrufe aus Schleifen
set_source_files_properties(src/regs.c src/bus.c PROPERTIES COMPILE_OPTIONS "-fno-tree-loop-distribute-patterns")
target_link_libraries(bitfang65_fw PRIVATE
  pico_stdlib pico_multicore pico_rand pico_pio_usb tinyusb_host
  hardware_pio hardware_dma hardware_i2c hardware_spi hardware_pwm hardware_clocks)
target_link_options(bitfang65_fw PRIVATE -Xlinker --print-memory-usage)
pico_add_extra_outputs(bitfang65_fw)
