# Generates src/meta/info.h from src/meta/info.json and the current git state.
# This file is included by CMakeLists.txt, so it runs on every CMake configure.

set(scltk_root "${CMAKE_CURRENT_SOURCE_DIR}")
set(info_json "${scltk_root}/src/meta/info.json")
file(READ "${info_json}" info_json_content)

string(JSON info_full_name GET "${info_json_content}" full_name)
string(JSON info_short_name GET "${info_json_content}" short_name)
string(JSON info_repo_url GET "${info_json_content}" repo_url)
string(JSON info_version GET "${info_json_content}" version)

set(git_branch "(Unknown Branch)")
set(git_commit "(Work In Progress)")

execute_process(
    COMMAND git rev-parse --is-inside-work-tree
    WORKING_DIRECTORY "${scltk_root}"
    OUTPUT_VARIABLE git_in_work_tree
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
    RESULT_VARIABLE git_result)

if(git_result EQUAL 0 AND git_in_work_tree STREQUAL "true")
    execute_process(
        COMMAND git branch --show-current
        WORKING_DIRECTORY "${scltk_root}"
        OUTPUT_VARIABLE git_branch
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
        RESULT_VARIABLE git_result)
    if(NOT git_result EQUAL 0 OR git_branch STREQUAL "")
        set(git_branch "<Unknown Branch>")
    endif()

    execute_process(
        COMMAND git status --porcelain
        WORKING_DIRECTORY "${scltk_root}"
        OUTPUT_VARIABLE git_status
        ERROR_QUIET
        RESULT_VARIABLE git_result)
    if(NOT git_result EQUAL 0)
        set(git_commit "(Unknown Hash)")
    elseif(git_status STREQUAL "")
        execute_process(
            COMMAND git rev-parse HEAD
            WORKING_DIRECTORY "${scltk_root}"
            OUTPUT_VARIABLE git_commit
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET
            RESULT_VARIABLE git_result)
        if(NOT git_result EQUAL 0 OR git_commit STREQUAL "")
            set(git_commit "(Unknown Hash)")
        endif()
    endif()
endif()

set(info_content "#pragma once
#define INFO_FULL_NAME  \"${info_full_name}\"
#define INFO_SHORT_NAME \"${info_short_name}\"
#define INFO_REPO_URL   \"${info_repo_url}\"
#define INFO_VERSION    \"${info_version}\"
#define INFO_GIT_BRANCH \"${git_branch}\"
#define INFO_GIT_COMMIT \"${git_commit}\"
")

set(info_header "${scltk_root}/src/meta/info.h")
set(info_header_temp "${CMAKE_CURRENT_BINARY_DIR}/info.h.tmp")
file(WRITE "${info_header_temp}" "${info_content}")
execute_process(COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${info_header_temp}" "${info_header}")
file(REMOVE "${info_header_temp}")

message(STATUS "Info header: ${git_branch} @ ${git_commit}")
