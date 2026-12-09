cmake_minimum_required(VERSION 3.16)

# Must be set before project()
set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/esp32-toolchain.cmake")

project(esp32_baremetal CXX ASM)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Configurable serial port and target chip (ESP32-DevKitC uses classic esp32)
set(ESP_PORT "/dev/ttyUSB0" CACHE STRING "Serial port for flashing")
set(ESP_CHIP "esp32" CACHE STRING "Target ESP32 chip")

# Locate esptool and the Xtensa ESP32 dynamic configuration library
find_program(ESPTOOL_EXECUTABLE NAMES esptool esptool.py REQUIRED)
file(GLOB_RECURSE XTENSA_DYNCONFIG "$ENV{HOME}/.espressif/xtensa-esp-elf/**/xtensa_esp32.so")
list(GET XTENSA_DYNCONFIG 0 XTENSA_DYNCONFIG_PATH)

if(NOT XTENSA_DYNCONFIG_PATH)
    message(FATAL_ERROR "Could not find xtensa_esp32.so inside $ENV{HOME}/.espressif/xtensa-esp-elf")
endif()

# Define the firmware executable (.elf)
add_executable(${PROJECT_NAME}.elf
    src/main.cpp
)

# Driver header directory (mmio.hpp, gpio.hpp, uart.hpp, interrupts.hpp)
target_include_directories(${PROJECT_NAME}.elf PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Bare-metal compiler flags for classic ESP32 (Xtensa LX6, call0 ABI)
target_compile_options(${PROJECT_NAME}.elf PRIVATE
    -mdynconfig=${XTENSA_DYNCONFIG_PATH}
    -mabi=call0
    -mlongcalls
    -O2
    -Wall
    -Wextra
    -ffreestanding
    -fno-exceptions
    -fno-rtti
    -fno-threadsafe-statics
)

# Linker flags pointing to your custom linker script
target_link_options(${PROJECT_NAME}.elf PRIVATE
    -mdynconfig=${XTENSA_DYNCONFIG_PATH}
    -mabi=call0
    -nostdlib
    -T${CMAKE_CURRENT_SOURCE_DIR}/linker.ld
    -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.map
)

# Automatically generate bootable DIO image after building firmware.elf
add_custom_command(TARGET ${PROJECT_NAME}.elf POST_BUILD
    COMMAND ${ESPTOOL_EXECUTABLE} --chip ${ESP_CHIP} elf2image
            --flash-mode dio
            --flash-freq 40m
            $<TARGET_FILE:${PROJECT_NAME}.elf>
            -o ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.bin
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${PROJECT_NAME}.elf>
    COMMENT "Generating bootable ESP32 binary image (DIO)..."
)

# Add a 'flash' target (run with: cmake --build build --target flash)
add_custom_target(flash
    COMMAND ${ESPTOOL_EXECUTABLE} --chip ${ESP_CHIP} --port ${ESP_PORT}
            write-flash 0x1000 ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.bin
    DEPENDS ${PROJECT_NAME}.elf
    COMMENT "Flashing ${PROJECT_NAME}.bin to ${ESP_PORT}..."
)
