# arm-gcc.cmake - CMake toolchain file: build for the STM32 with arm-none-eabi-gcc.
#
# A "toolchain file" tells CMake that we are cross-compiling: the compiler
# runs on your Mac but produces code for a Cortex-M4. Pass it once, when the
# build folder is created:
#
#   cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/arm-gcc.cmake

set(CMAKE_SYSTEM_NAME      Generic)   # no operating system on the target
set(CMAKE_SYSTEM_PROCESSOR arm)

set(CMAKE_C_COMPILER   arm-none-eabi-gcc)
set(CMAKE_ASM_COMPILER arm-none-eabi-gcc)
set(CMAKE_OBJCOPY      arm-none-eabi-objcopy)
set(CMAKE_SIZE         arm-none-eabi-size)

# CMake normally test-links a tiny program to check the compiler works. A
# bare-metal program cannot link without our linker script, so only test
# compiling.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(CMAKE_EXECUTABLE_SUFFIX ".elf")

# Only look for libraries and headers in the cross-compiler's folders.
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
