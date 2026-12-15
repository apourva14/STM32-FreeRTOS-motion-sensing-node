# CMakeLists.txt - Build the firmware.
#
#   cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/arm-gcc.cmake
#   cmake --build build
#
# Output: build/app.elf (for the debugger and Renode), build/app.bin (for
# st-flash), build/app.map (where everything ended up in memory).

cmake_minimum_required(VERSION 3.20)
project(motion_node C ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

# Cortex-M4 with single-precision FPU, Thumb instruction set, hardware
# floating-point calling convention.
set(CPU_FLAGS -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard)

add_executable(app
    firmware/startup/startup.c
    firmware/startup/syscalls.c
    firmware/drivers/clock.c
    firmware/drivers/gpio.c
    firmware/drivers/systick.c
    firmware/drivers/uart.c
    firmware/drivers/spi.c
    firmware/drivers/icm42688.c
    firmware/drivers/exti.c
    firmware/drivers/dma.c
    firmware/drivers/imu_stream.c
    firmware/lib/ringbuf.c
    firmware/app/main.c
)

target_include_directories(app PRIVATE
    firmware/cmsis
    firmware/drivers
    firmware/lib
    firmware/app
)

# Tells stm32f4xx.h which chip we have, so it includes stm32f446xx.h.
target_compile_definitions(app PRIVATE STM32F446xx)

target_compile_options(app PRIVATE
    ${CPU_FLAGS}
    -O2 -g3
    -ffunction-sections -fdata-sections   # one section per function: lets the linker drop unused code
    -Wall -Wextra
)

target_link_options(app PRIVATE
    ${CPU_FLAGS}
    -T${CMAKE_SOURCE_DIR}/firmware/startup/boot.ld
    -nostartfiles                         # we provide our own startup code
    --specs=nano.specs                    # newlib-nano: a smaller C library
    --specs=nosys.specs                   # empty stubs for OS calls we don't have (files, ...)
    -u _printf_float                      # let printf print floats (%f); nano leaves it out
    -Wl,--gc-sections                     # drop unused functions and data
    -Wl,-Map=${CMAKE_BINARY_DIR}/app.map
    -Wl,--print-memory-usage
)

set_target_properties(app PROPERTIES
    SUFFIX ".elf"                                                  # build/app.elf
    LINK_DEPENDS ${CMAKE_SOURCE_DIR}/firmware/startup/boot.ld      # re-link when it changes
)

# app.bin: the raw bytes to write into flash at 0x08000000.
add_custom_command(TARGET app POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:app> ${CMAKE_BINARY_DIR}/app.bin
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:app>
    COMMENT "Creating app.bin"
)
