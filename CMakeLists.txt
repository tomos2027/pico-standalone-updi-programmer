cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD pico CACHE STRING "Target board")
set(PICO_NO_PICOTOOL 1 CACHE BOOL "Build UF2 with the local Python converter")
set(PICO_SDK_PATH "${CMAKE_CURRENT_LIST_DIR}/../pico-standalone-swd-programmer/external/pico-sdk-2.3.1" CACHE PATH "Pico SDK path")
set(PICO_TINYUSB_PATH "${CMAKE_CURRENT_LIST_DIR}/external/tinyusb-0.18.0" CACHE PATH "TinyUSB path")
include("${PICO_SDK_PATH}/pico_sdk_init.cmake")

project(pico_standalone_updi_programmer C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE MinSizeRel)
endif()

pico_sdk_init()
add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../pico-standalone-swd-programmer/external/no-OS-FatFS-SD-SDIO-SPI-RPi-Pico-main/src" fatfs)

add_executable(pico_standalone_updi_programmer
    src/main.cpp
    src/ch340_host.cpp
    src/attiny1604_flasher.cpp
    src/intel_hex.cpp
    src/storage.cpp
    src/oled.cpp
    src/buttons.cpp
    src/hw_config.c
)

target_include_directories(pico_standalone_updi_programmer PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/include"
)
target_compile_options(pico_standalone_updi_programmer PRIVATE
    -Wall -Wextra -Werror
)
target_link_libraries(pico_standalone_updi_programmer PRIVATE
    pico_stdlib
    hardware_i2c
    tinyusb_host
    tinyusb_board
    no-OS-FatFS-SD-SDIO-SPI-RPi-Pico
)

pico_enable_stdio_usb(pico_standalone_updi_programmer 0)
pico_enable_stdio_uart(pico_standalone_updi_programmer 0)
pico_add_extra_outputs(pico_standalone_updi_programmer)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_custom_command(TARGET pico_standalone_updi_programmer POST_BUILD
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/tools/bin2uf2.py"
            "${CMAKE_CURRENT_BINARY_DIR}/pico_standalone_updi_programmer.bin"
            "${CMAKE_CURRENT_BINARY_DIR}/pico_standalone_updi_programmer.uf2"
    BYPRODUCTS "${CMAKE_CURRENT_BINARY_DIR}/pico_standalone_updi_programmer.uf2"
    COMMENT "Generating standalone UPDI programmer UF2"
)
