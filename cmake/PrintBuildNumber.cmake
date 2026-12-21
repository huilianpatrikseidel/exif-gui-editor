# Prints the resolved build number to stdout. Usage: cmake -P cmake/PrintBuildNumber.cmake
get_filename_component(_src "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
include("${CMAKE_CURRENT_LIST_DIR}/BuildNumber.cmake")
ege_resolve_build_number("${_src}" _bn)
execute_process(COMMAND "${CMAKE_COMMAND}" -E echo "${_bn}")
