# Resolves the monotonic build number (4th component of the version).
#
# Rule: build number = BASE + (commits on HEAD - ANCHOR), so every commit raises it by one.
# BASE and ANCHOR live in build_number.txt (line 1 = base number, line 2 = commit count at which
# the base was reached). Resolution order:
#   1. build_number.pin   - CI-generated pin (git-ignored) for sandboxes without git history (Flatpak)
#   2. git                - BASE + (rev-list --count HEAD - ANCHOR), requires full (non-shallow) history
#   3. build_number.txt   - BASE as-is when git history is unavailable
#
# Usage: include(BuildNumber.cmake); ege_resolve_build_number(<source_dir> <out_var>)
function(ege_resolve_build_number SRC_DIR OUT_VAR)
    set(_pin "${SRC_DIR}/build_number.pin")
    if(EXISTS "${_pin}")
        file(READ "${_pin}" _n)
        string(STRIP "${_n}" _n)
        set(${OUT_VAR} "${_n}" PARENT_SCOPE)
        return()
    endif()

    set(_base 0)
    set(_anchor 0)
    if(EXISTS "${SRC_DIR}/build_number.txt")
        file(STRINGS "${SRC_DIR}/build_number.txt" _lines)
        list(LENGTH _lines _len)
        if(_len GREATER 0)
            list(GET _lines 0 _base)
            string(STRIP "${_base}" _base)
        endif()
        if(_len GREATER 1)
            list(GET _lines 1 _anchor)
            string(STRIP "${_anchor}" _anchor)
        endif()
    endif()

    set(_result "${_base}")
    find_package(Git QUIET)
    if(GIT_FOUND AND EXISTS "${SRC_DIR}/.git")
        execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse --is-shallow-repository
                        WORKING_DIRECTORY "${SRC_DIR}" OUTPUT_VARIABLE _shallow
                        OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
        execute_process(COMMAND "${GIT_EXECUTABLE}" rev-list --count HEAD
                        WORKING_DIRECTORY "${SRC_DIR}" OUTPUT_VARIABLE _count
                        OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE _rc)
        if(_rc EQUAL 0 AND NOT "${_shallow}" STREQUAL "true" AND _count MATCHES "^[0-9]+$"
           AND NOT _count LESS _anchor)
            math(EXPR _result "${_base} + ${_count} - ${_anchor}")
        elseif("${_shallow}" STREQUAL "true")
            message(WARNING "Shallow git clone: build number falls back to ${_base}. Use fetch-depth: 0.")
        endif()
    endif()
    set(${OUT_VAR} "${_result}" PARENT_SCOPE)
endfunction()
