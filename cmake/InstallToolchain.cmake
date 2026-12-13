# Installs the MSYS2 toolchain SCLTK is built with.
# Also exposed as the "toolchain" build target: cmake --build <dir> --target toolchain

find_program(scltk_pacman NAMES pacman)
if(NOT scltk_pacman)
    message(FATAL_ERROR "pacman was not found in PATH. Add the MSYS2 directories to PATH first.")
endif()

execute_process(
    COMMAND "${scltk_pacman}" -Sy --noconfirm --needed
            mingw-w64-ucrt-x86_64-toolchain
            mingw-w64-ucrt-x86_64-cmake
            mingw-w64-ucrt-x86_64-ninja
            mingw-w64-ucrt-x86_64-lld
            mingw-w64-ucrt-x86_64-upx
            base
            base-devel
            binutils
    RESULT_VARIABLE pacman_result)

if(NOT pacman_result EQUAL 0)
    message(FATAL_ERROR "pacman failed with exit code ${pacman_result}.")
endif()
