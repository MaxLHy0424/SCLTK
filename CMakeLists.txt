cmake_minimum_required(VERSION 3.25)

# Must be set before the first project()/enable_language() call to take effect.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

project(SCLTK LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

# The flag sets below are self-contained, so drop CMake's default per-configuration flags.
set(CMAKE_CXX_FLAGS_DEBUG "")
set(CMAKE_CXX_FLAGS_RELEASE "")

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type: Debug or Release" FORCE)
endif()

# The manifest is compiled as UTF-8 and stamped into the PE32+ resource section.
set(CMAKE_RC_FLAGS "${CMAKE_RC_FLAGS} -c 65001 -F pe-x86-64")

# src/meta/info.h embeds the version metadata and the current git state, so it is
# regenerated on every configure and the configure is re-run when those inputs change.
include("${CMAKE_CURRENT_LIST_DIR}/cmake/GenerateInfoHeader.cmake")

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/src/meta/info.json"
    "${CMAKE_CURRENT_LIST_DIR}/cmake/GenerateInfoHeader.cmake")
foreach(git_state IN ITEMS .git/HEAD .git/index .git/packed-refs)
    if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/${git_state}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
            "${CMAKE_CURRENT_LIST_DIR}/${git_state}")
    endif()
endforeach()

add_executable(SCLTK
    src/main.cpp
    src/clear_winhttp_proxy.cpp
    src/clear_wininet_proxy.cpp)
target_sources(SCLTK PRIVATE $<$<CONFIG:Release>:src/meta/manifest.rc>)

target_include_directories(SCLTK PRIVATE include)
target_compile_definitions(SCLTK PRIVATE CPP_UTILS_WINDOWS_IMPL_NT0600_FIX)
target_link_libraries(SCLTK PRIVATE
    setupapi
    cfgmgr32
    crypt32
    winhttp
    wininet
    version
    shlwapi)

set_target_properties(SCLTK PROPERTIES
    OUTPUT_NAME SCLTK
    OUTPUT_NAME_DEBUG __debug__)

set(SCLTK_COMMON_OPTIONS
    -pipe
    -finput-charset=utf-8
    -fexec-charset=gbk
    -Wall
    -Wextra
    -Weffc++
    -Wpedantic
    -Wcast-align
    -Wlogical-op
    -Wredundant-decls
    -Wshadow
    -Wstrict-null-sentinel)

set(SCLTK_DEBUG_OPTIONS
    -g3
    -DDEBUG
    -Og
    -fno-omit-frame-pointer
    -fstack-protector-all
    -fstack-clash-protection)

set(SCLTK_RELEASE_OPTIONS
    -Ofast
    -flto=auto
    -fno-use-linker-plugin
    -fwhole-program
    -s
    -fvisibility=hidden
    -fvisibility-inlines-hidden
    -fno-rtti
    -fno-exceptions
    -fno-unwind-tables
    -fno-asynchronous-unwind-tables
    -fno-common
    -fno-ident
    -ffunction-sections
    -fdata-sections
    -fno-stack-protector
    -fno-stack-clash-protection
    -fno-semantic-interposition
    -fdevirtualize-at-ltrans
    -fdevirtualize-speculatively
    -fipa-pta
    -fipa-ra
    -fipa-icf
    -fomit-frame-pointer
    -fno-plt
    -fstrict-aliasing
    -ffast-math
    -freciprocal-math
    -fvect-cost-model=dynamic
    -fipa-cp-clone
    -fipa-bit-cp
    -fisolate-erroneous-paths-attribute
    -fsched-pressure
    -frename-registers
    -fmerge-all-constants
    -fno-math-errno
    -fmodulo-sched
    -fmodulo-sched-allow-regmoves
    -fgraphite-identity
    -floop-nest-optimize
    -fno-shrink-wrap
    -D_FORTIFY_SOURCE=0
    -D_GLIBCXX_NO_ASSERTIONS
    -D_GLIBCXX_PARALLEL
    -DNDEBUG
    -march=x86-64
    -mtune=generic
    -msse3
    -mfpmath=sse)

foreach(option IN LISTS SCLTK_COMMON_OPTIONS)
    target_compile_options(SCLTK PRIVATE $<$<COMPILE_LANGUAGE:CXX>:$<$<CONFIG:Debug,Release>:${option}>>)
endforeach()
foreach(option IN LISTS SCLTK_DEBUG_OPTIONS)
    target_compile_options(SCLTK PRIVATE $<$<COMPILE_LANGUAGE:CXX>:$<$<CONFIG:Debug>:${option}>>)
endforeach()
foreach(option IN LISTS SCLTK_RELEASE_OPTIONS)
    target_compile_options(SCLTK PRIVATE $<$<COMPILE_LANGUAGE:CXX>:$<$<CONFIG:Release>:${option}>>)
endforeach()

target_link_options(SCLTK PRIVATE
    $<$<CONFIG:Debug>:-fuse-ld=lld>
    $<$<CONFIG:Release>:-fuse-ld=lld;-flto=auto;-fno-use-linker-plugin;-static>
    $<$<CONFIG:Release>:-Wl,-O3,--lto-O3,--lto-CGO3,--gc-sections,--strip-all,--as-needed>
    $<$<CONFIG:Release>:-Wl,--no-insert-timestamp,--no-seh,--disable-runtime-pseudo-reloc>
    $<$<CONFIG:Release>:-Wl,--disable-auto-import,--nxcompat,--high-entropy-va,--tsaware>
    $<$<CONFIG:Release>:-Wl,--icf=all,--build-id=none,--file-alignment=512>)

foreach(option IN LISTS SCLTK_RELEASE_OPTIONS)
    target_link_options(SCLTK PRIVATE $<$<CONFIG:Release>:${option}>)
endforeach()
foreach(option IN LISTS SCLTK_DEBUG_OPTIONS)
    target_link_options(SCLTK PRIVATE $<$<CONFIG:Debug>:${option}>)
endforeach()

option(SCLTK_ENABLE_UPX "Compress the Release executable with UPX" ON)

if(SCLTK_ENABLE_UPX AND CMAKE_CONFIGURATION_TYPES)
    message(STATUS "SCLTK_ENABLE_UPX is ignored for multi-configuration generators")
elseif(SCLTK_ENABLE_UPX AND CMAKE_BUILD_TYPE STREQUAL "Release")
    find_program(SCLTK_UPX_EXECUTABLE NAMES upx)
    if(NOT SCLTK_UPX_EXECUTABLE)
        message(FATAL_ERROR "upx was not found in PATH. Install mingw-w64-ucrt-x86_64-upx or configure with -DSCLTK_ENABLE_UPX=OFF.")
    endif()
    add_custom_command(TARGET SCLTK POST_BUILD
        COMMAND "${SCLTK_UPX_EXECUTABLE}" --lzma --best --8-bit --no-align --ultra-brute --all-filters -qqq
                "$<TARGET_FILE:SCLTK>"
        COMMENT "Compressing '$<TARGET_FILE_NAME:SCLTK>'..."
        VERBATIM)
endif()

add_custom_target(toolchain
    COMMAND "${CMAKE_COMMAND}" -P "${CMAKE_CURRENT_LIST_DIR}/cmake/InstallToolchain.cmake"
    COMMENT "Installing the MSYS2 toolchain"
    VERBATIM)

# clangd and clang-tidy only look for the compilation database next to the sources,
# so keep a copy of the active preset's database in the workspace root.
if(CMAKE_EXPORT_COMPILE_COMMANDS)
    set(SCLTK_COMPDB "${CMAKE_BINARY_DIR}/compile_commands.json")
    set(SCLTK_COMPDB_ROOT "${CMAKE_CURRENT_LIST_DIR}/compile_commands.json")

    add_custom_command(
        OUTPUT "${SCLTK_COMPDB_ROOT}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${SCLTK_COMPDB}" "${SCLTK_COMPDB_ROOT}"
        DEPENDS "${SCLTK_COMPDB}"
        COMMENT "Updating 'compile_commands.json' in the workspace root"
        VERBATIM)
    add_custom_target(compdb ALL DEPENDS "${SCLTK_COMPDB_ROOT}")
endif()
