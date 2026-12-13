# =============================================================================
# 安装 / 更新 SCLTK 所需的 MSYS2 工具链。
#
# 两种调用方式：
#   cmake -P cmake/InstallToolchain.cmake           直接作为脚本运行
#   cmake --build <构建目录> --target toolchain     作为构建目标运行
#
# 脚本可以反复执行：pacman 使用 --needed，已安装且版本满足的软件包会被跳过。
# 软件包清单统一维护在 cmake/toolchain-packages.txt 中。
# =============================================================================

# `cmake -P` 运行时没有项目上下文，因此始终以本文件的上级目录作为仓库根目录。
get_filename_component(scltk_root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(scltk_package_list "${CMAKE_CURRENT_LIST_DIR}/toolchain-packages.txt")

if(NOT EXISTS "${scltk_package_list}")
    message(FATAL_ERROR "未找到软件包清单：${scltk_package_list}")
endif()

# 读取清单：忽略空行和以 # 开头的注释行。
file(READ "${scltk_package_list}" scltk_package_text)
string(REPLACE "\r\n" "\n" scltk_package_text "${scltk_package_text}")
string(REPLACE "\r" "\n" scltk_package_text "${scltk_package_text}")
string(REPLACE "\n" ";" scltk_package_lines "${scltk_package_text}")

set(scltk_packages "")
foreach(line IN LISTS scltk_package_lines)
    string(STRIP "${line}" line)
    if(line STREQUAL "" OR line MATCHES "^#")
        continue()
    endif()
    list(APPEND scltk_packages "${line}")
endforeach()

if(NOT scltk_packages)
    message(FATAL_ERROR "软件包清单为空：${scltk_package_list}")
endif()

find_program(scltk_pacman NAMES pacman)
if(NOT scltk_pacman)
    message(FATAL_ERROR
        "未在 PATH 中找到 pacman。请先安装 MSYS2 并把其中的 ucrt64/bin、usr/bin 加入 PATH，"
        "或直接运行 scripts/init-workspace.ps1 自动完成安装。")
endif()

# 由 pacman 的位置反推 MSYS2 根目录（<root>/usr/bin/pacman.exe），用于校验安装结果。
get_filename_component(scltk_pacman_dir "${scltk_pacman}" DIRECTORY)
get_filename_component(scltk_msys2_root "${scltk_pacman_dir}/../.." ABSOLUTE)
list(LENGTH scltk_packages scltk_package_count)

message(STATUS "MSYS2 根目录：${scltk_msys2_root}")
message(STATUS "准备安装 / 更新 ${scltk_package_count} 个软件包...")

# -Syyu       同步软件包数据库并完整升级已安装的软件包（MSYS2 官方推荐做法）
# --needed   已是最新版本的软件包不会重复安装，保证脚本可以反复执行
# --disable-download-timeout  避免网络较慢时下载被中断
set(scltk_pacman_arguments -Syyu --needed --noconfirm --disable-download-timeout ${scltk_packages})

execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env "MSYSTEM=UCRT64" "${scltk_pacman}" ${scltk_pacman_arguments}
    RESULT_VARIABLE scltk_pacman_result
    OUTPUT_VARIABLE scltk_pacman_stdout
    ERROR_VARIABLE scltk_pacman_stderr)

if(scltk_pacman_stdout)
    message(STATUS "${scltk_pacman_stdout}")
endif()
if(scltk_pacman_stderr)
    message(STATUS "${scltk_pacman_stderr}")
endif()

# 完整升级偶尔会因为 msys2-runtime 正被占用等原因失败，此时退化为
# “只刷新数据库并安装缺少的软件包”，保证首次安装和重复运行都能继续。
if(NOT scltk_pacman_result EQUAL 0)
    message(WARNING "pacman 完整升级失败（退出码 ${scltk_pacman_result}），尝试仅安装缺少的软件包...")
    set(scltk_pacman_arguments -Sy --needed --noconfirm --disable-download-timeout ${scltk_packages})
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E env "MSYSTEM=UCRT64" "${scltk_pacman}" ${scltk_pacman_arguments}
        RESULT_VARIABLE scltk_pacman_result
        OUTPUT_VARIABLE scltk_pacman_stdout
        ERROR_VARIABLE scltk_pacman_stderr)
    if(NOT scltk_pacman_result EQUAL 0)
        message(FATAL_ERROR
            "pacman 执行失败（退出码 ${scltk_pacman_result}）。\n${scltk_pacman_stdout}\n${scltk_pacman_stderr}\n"
            "如果提示数据库被锁定（db.lck），请先关闭其他 pacman 进程；"
            "如果提示权限不足，请以管理员身份重新运行。")
    endif()
endif()

# 安装完成后检查关键工具是否就绪，避免问题拖到构建阶段才暴露。
set(scltk_required_tools cmake ninja g++ windres)
set(scltk_optional_tools ccache upx)
set(scltk_missing_tools "")
set(scltk_missing_optional "")

foreach(tool IN LISTS scltk_required_tools)
    if(NOT EXISTS "${scltk_msys2_root}/ucrt64/bin/${tool}.exe")
        find_program(scltk_tool_path NAMES ${tool})
        if(NOT scltk_tool_path)
            list(APPEND scltk_missing_tools "${tool}")
        endif()
    endif()
endforeach()

foreach(tool IN LISTS scltk_optional_tools)
    if(NOT EXISTS "${scltk_msys2_root}/ucrt64/bin/${tool}.exe")
        find_program(scltk_tool_path NAMES ${tool})
        if(NOT scltk_tool_path)
            list(APPEND scltk_missing_optional "${tool}")
        endif()
    endif()
endforeach()

if(scltk_missing_tools)
    message(FATAL_ERROR "工具链安装后仍缺少以下必需程序：${scltk_missing_tools}")
endif()
if(scltk_missing_optional)
    message(WARNING "以下可选程序不可用：${scltk_missing_optional}")
endif()

message(STATUS "工具链已就绪：${scltk_msys2_root}")