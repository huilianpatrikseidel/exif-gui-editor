# Resolves the build number (4th component of the version) = number of commits on HEAD.
# Resolution order:
#   1. build_number.pin - CI-generated pin (git-ignored) for sandboxes without git history (Flatpak)
#   2. git rev-list --count HEAD (requires full, non-shallow history)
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

    find_package(Git QUIET)
    if(NOT GIT_FOUND OR NOT EXISTS "${SRC_DIR}/.git")
        message(FATAL_ERROR "Build number needs git history (or build_number.pin).")
    endif()
    execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse --is-shallow-repository
                    WORKING_DIRECTORY "${SRC_DIR}" OUTPUT_VARIABLE _shallow
                    OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if("${_shallow}" STREQUAL "true")
        message(FATAL_ERROR "Shallow git clone gives a wrong build number. Use fetch-depth: 0.")
    endif()
    execute_process(COMMAND "${GIT_EXECUTABLE}" rev-list --count HEAD
                    WORKING_DIRECTORY "${SRC_DIR}" OUTPUT_VARIABLE _count
                    OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE _rc)
    if(NOT _rc EQUAL 0 OR NOT _count MATCHES "^[0-9]+$")
        message(FATAL_ERROR "Could not read commit count from git.")
    endif()
    set(${OUT_VAR} "${_count}" PARENT_SCOPE)
endfunction()
