set(BUILD_NUMBER_FILE "${SRC_DIR}/build_number.txt")
if(EXISTS "${BUILD_NUMBER_FILE}")
    file(READ "${BUILD_NUMBER_FILE}" BUILD_NUMBER)
    string(STRIP "${BUILD_NUMBER}" BUILD_NUMBER)
else()
    set(BUILD_NUMBER 0)
endif()

math(EXPR BUILD_NUMBER "${BUILD_NUMBER} + 1")
file(WRITE "${BUILD_NUMBER_FILE}" "${BUILD_NUMBER}\n")

set(CPP_CONTENT "const char* APP_BUILD_NUMBER = \"${BUILD_NUMBER}\";\n")
set(CPP_FILE "${BIN_DIR}/build_version.cpp")

if(EXISTS "${CPP_FILE}")
    file(READ "${CPP_FILE}" OLD_CPP_CONTENT)
else()
    set(OLD_CPP_CONTENT "")
endif()

if(NOT "${CPP_CONTENT}" STREQUAL "${OLD_CPP_CONTENT}")
    file(WRITE "${CPP_FILE}" "${CPP_CONTENT}")
endif()

# The app icon is authored in phase 9. Until app-icon.ico exists, emit an .rc
# that still carries the version block but no ICON entry, so the resource
# compiler does not fail on a missing file.
if(EXISTS "${SRC_DIR}/assets/icons/app-icon.ico")
    set(APP_ICON_LINE "IDI_ICON1 ICON DISCARDABLE \"${SRC_DIR}/assets/icons/app-icon.ico\"")
else()
    set(APP_ICON_LINE "// no app-icon.ico yet - see docs/04-planning/backlog.md")
endif()

configure_file("${SRC_DIR}/assets/icons/app-icon.rc.in" "${BIN_DIR}/app-icon.rc" @ONLY)

# Generate per-DLL version resources.
set(DLL_TARGETS ExifToolLib CoreLib GeoLib ImagingLib AppLib)

foreach(TARGET_NAME IN LISTS DLL_TARGETS)
    set(DLL_PRODUCT_NAME "EXIF GUI Editor")
    set(DLL_COPYRIGHT "Copyright (C) 2026 Huilian Patrik Seidel")
    string(REGEX REPLACE "Lib$" "" COMPONENT_NAME "${TARGET_NAME}")
    set(DLL_BASENAME "ege${COMPONENT_NAME}")
    set(DLL_FILE_DESCRIPTION "EGE ${COMPONENT_NAME} Component")

    configure_file("${SRC_DIR}/src/dll-metadata.rc.in" "${BIN_DIR}/${TARGET_NAME}.rc" @ONLY)
endforeach()
