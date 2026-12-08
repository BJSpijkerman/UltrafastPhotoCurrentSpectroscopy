set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR xtensa)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# Updated unified Espressif toolchain binary names
set(CMAKE_C_COMPILER   xtensa-esp-elf-gcc)
set(CMAKE_CXX_COMPILER xtensa-esp-elf-g++)
set(CMAKE_ASM_COMPILER xtensa-esp-elf-gcc)
set(CMAKE_OBJCOPY      xtensa-esp-elf-objcopy)
set(CMAKE_SIZE         xtensa-esp-elf-size)
