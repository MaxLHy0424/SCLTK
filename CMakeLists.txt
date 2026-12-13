# =============================================================================
# SCLTK（Student Computer Lab Toolkit）顶层构建脚本
#
# 工具链：MSYS2 UCRT64（g++ / windres / ninja / cmake / lld / upx）
# 首次配置前请先运行 scripts/init-workspace.ps1 完成工具链安装，
# 之后的常用流程：
#   cmake --preset debug    && cmake --build --preset debug
#   cmake --preset release  && cmake --build --preset release
# =============================================================================

cmake_minimum_required(VERSION 3.25)

# 必须在第一次 project()/enable_language() 之前设置才会生效。
# 导出编译数据库后，clangd、clice 等语言工具链才能正确解析源码。
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

project(SCLTK LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

# -----------------------------------------------------------------------------
# 编译缓存（可选）
#
# 开启后编译器会被 ccache 包裹，重复构建时直接复用上一次的目标文件。
# 默认关闭，原因有二：
#   1. 关闭时 compile_commands.json 中的命令与真实编译器一致，语言服务器解析最稳妥；
#   2. Release 开启了全程序 LTO，缓存命中率有限，收益主要集中在 Debug。
# 可通过 -DSCLTK_ENABLE_CCACHE=ON 或 debug-ccache / release-ccache 预设开启。
# -----------------------------------------------------------------------------
option(SCLTK_ENABLE_CCACHE "使用 ccache 缓存编译结果" OFF)

if(SCLTK_ENABLE_CCACHE)
    find_program(SCLTK_CCACHE_EXECUTABLE NAMES ccache)
    if(NOT SCLTK_CCACHE_EXECUTABLE)
        message(FATAL_ERROR
            "SCLTK_ENABLE_CCACHE 已开启，但 PATH 中找不到 ccache。"
            "请运行 scripts/init-workspace.ps1 安装工具链，或使用 -DSCLTK_ENABLE_CCACHE=OFF 关闭。")
    endif()
    message(STATUS "ccache: ${SCLTK_CCACHE_EXECUTABLE}")
    set(CMAKE_CXX_COMPILER_LAUNCHER "${SCLTK_CCACHE_EXECUTABLE}")
endif()

# 下面的编译选项集合是自包含的，因此清空 CMake 默认的按构建类型注入的选项，
# 避免与自定义选项重复或互相覆盖。
set(CMAKE_CXX_FLAGS_DEBUG "")
set(CMAKE_CXX_FLAGS_RELEASE "")

# 单配置生成器（Ninja）未指定构建类型时，默认使用 Debug。
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "构建类型：Debug 或 Release" FORCE)
endif()

# src/meta/manifest.xml 以 UTF-8 编译，并作为 PE32+ 资源段写入可执行文件。
set(CMAKE_RC_FLAGS "${CMAKE_RC_FLAGS} -c 65001 -F pe-x86-64")

# src/meta/info.h 内嵌了版本信息与当前 git 状态，因此在每次配置时重新生成，
# 并把它的输入文件登记为配置依赖：info.json 或 git 状态变化时会自动重新配置。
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

# -----------------------------------------------------------------------------
# 可执行文件
# -----------------------------------------------------------------------------
add_executable(SCLTK
    src/main.cpp
    src/clear_winhttp_proxy.cpp
    src/clear_wininet_proxy.cpp)
# 资源清单只在 Release 中打包，Debug 保留原始资源以便调试。
target_sources(SCLTK PRIVATE $<$<CONFIG:Release>:src/meta/manifest.rc>)

target_include_directories(SCLTK PRIVATE include)
# 让 cpp_utils 使用 NT 6.0 及以上的 Windows 实现分支。
target_compile_definitions(SCLTK PRIVATE CPP_UTILS_WINDOWS_IMPL_NT0600_FIX)
target_link_libraries(SCLTK PRIVATE
    setupapi
    cfgmgr32
    crypt32
    winhttp
    wininet
    version
    shlwapi)

# Debug 产物重命名为 __debug__.exe，避免与本机已安装的 SCLTK.exe 混淆。
set_target_properties(SCLTK PROPERTIES
    OUTPUT_NAME SCLTK
    OUTPUT_NAME_DEBUG __debug__)

# -----------------------------------------------------------------------------
# 编译选项
# -----------------------------------------------------------------------------
# 两种构建类型共用的选项。
set(SCLTK_COMMON_OPTIONS
    -pipe
    # 源码一律按 UTF-8 读取，可执行文件中的字面量使用 GBK，
    # 以便在简体中文 Windows 的控制台中正确显示。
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

# Debug：保留完整调试信息，并用栈保护选项辅助排查内存问题。
set(SCLTK_DEBUG_OPTIONS
    -g3
    -DDEBUG
    -Og
    -fno-omit-frame-pointer
    -fstack-protector-all
    -fstack-clash-protection)

# Release：极限优化 + 全程序 LTO + 去除一切可去除的元数据，追求最小体积。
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
    # 目标为通用的 x86-64，保证在低版本 Windows 上也能运行。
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

# -----------------------------------------------------------------------------
# 链接选项
# -----------------------------------------------------------------------------
target_link_options(SCLTK PRIVATE
    # Debug 使用 lld 以获得更快的链接速度。
    $<$<CONFIG:Debug>:-fuse-ld=lld>
    $<$<CONFIG:Release>:-fuse-ld=lld;-flto=auto;-fno-use-linker-plugin;-static>
    # 链接期优化与体积裁剪：gc-sections + ICF 去除重复代码。
    $<$<CONFIG:Release>:-Wl,-O3,--lto-O3,--lto-CGO3,--gc-sections,--strip-all,--as-needed>
    # 去除时间戳（保证可复现构建）、异常处理表与自动导入表。
    $<$<CONFIG:Release>:-Wl,--no-insert-timestamp,--no-seh,--disable-runtime-pseudo-reloc>
    $<$<CONFIG:Release>:-Wl,--disable-auto-import,--nxcompat,--high-entropy-va,--tsaware>
    $<$<CONFIG:Release>:-Wl,--icf=all,--build-id=none,--file-alignment=512>)

# LTO 需要编译期选项同时出现在链接命令行中，因此这里重复传入两套选项。
foreach(option IN LISTS SCLTK_RELEASE_OPTIONS)
    target_link_options(SCLTK PRIVATE $<$<CONFIG:Release>:${option}>)
endforeach()
foreach(option IN LISTS SCLTK_DEBUG_OPTIONS)
    target_link_options(SCLTK PRIVATE $<$<CONFIG:Debug>:${option}>)
endforeach()

# -----------------------------------------------------------------------------
# 可选的 UPX 压缩（仅 Release）
# -----------------------------------------------------------------------------
option(SCLTK_ENABLE_UPX "使用 UPX 压缩 Release 可执行文件" ON)

if(SCLTK_ENABLE_UPX AND CMAKE_CONFIGURATION_TYPES)
    message(STATUS "多配置生成器下忽略 SCLTK_ENABLE_UPX")
elseif(SCLTK_ENABLE_UPX AND CMAKE_BUILD_TYPE STREQUAL "Release")
    find_program(SCLTK_UPX_EXECUTABLE NAMES upx)
    if(NOT SCLTK_UPX_EXECUTABLE)
        message(FATAL_ERROR
            "PATH 中找不到 upx。请运行 scripts/init-workspace.ps1 安装工具链，"
            "或使用 -DSCLTK_ENABLE_UPX=OFF 关闭压缩。")
    endif()
    add_custom_command(TARGET SCLTK POST_BUILD
        COMMAND "${SCLTK_UPX_EXECUTABLE}" --lzma --best --8-bit --no-align --ultra-brute --all-filters -qqq
                "$<TARGET_FILE:SCLTK>"
        COMMENT "正在压缩 '$<TARGET_FILE_NAME:SCLTK>'..."
        VERBATIM)
endif()

# -----------------------------------------------------------------------------
# 工具链维护目标
#
# 等价于直接运行 cmake -P cmake/InstallToolchain.cmake，
# 方便在已有构建目录中用 cmake --build <dir> --target toolchain 更新工具链。
# -----------------------------------------------------------------------------
add_custom_target(toolchain
    COMMAND "${CMAKE_COMMAND}" -P "${CMAKE_CURRENT_LIST_DIR}/cmake/InstallToolchain.cmake"
    COMMENT "正在安装 / 更新 MSYS2 工具链"
    VERBATIM)

# -----------------------------------------------------------------------------
# 同步编译数据库到仓库根目录
#
# clangd 与 clice 只在源码旁（仓库根目录）查找 compile_commands.json，
# 因此在构建时把当前预设生成的数据库复制到根目录。
# 该目标属于 ALL，因此任何一次构建都会顺带刷新根目录的副本。
# -----------------------------------------------------------------------------
if(CMAKE_EXPORT_COMPILE_COMMANDS AND NOT CMAKE_BINARY_DIR STREQUAL CMAKE_SOURCE_DIR)
    set(SCLTK_COMPDB "${CMAKE_BINARY_DIR}/compile_commands.json")
    set(SCLTK_COMPDB_ROOT "${CMAKE_CURRENT_LIST_DIR}/compile_commands.json")

    add_custom_command(
        OUTPUT "${SCLTK_COMPDB_ROOT}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${SCLTK_COMPDB}" "${SCLTK_COMPDB_ROOT}"
        DEPENDS "${SCLTK_COMPDB}"
        COMMENT "更新仓库根目录的 'compile_commands.json'"
        VERBATIM)
    add_custom_target(compdb ALL DEPENDS "${SCLTK_COMPDB_ROOT}")
endif()