include(FetchContent)

# Catch2 is test-only: always build statically so no test DLL ships in Deploy/
set(_saved_shared ${BUILD_SHARED_LIBS})
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    Catch2
    URL https://github.com/catchorg/Catch2/archive/refs/tags/v3.16.1.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(Catch2)
set(BUILD_SHARED_LIBS ${_saved_shared} CACHE BOOL "" FORCE)

add_executable(ExifGuiEditorTests
    test_helpers.h
    test_exiftool.cpp
    test_geo.cpp
    test_core.cpp
    test_imaging.cpp
    test_controller.cpp
    test_ui_golden.cpp
)

set_target_properties(ExifGuiEditorTests PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
)

target_link_libraries(ExifGuiEditorTests PRIVATE
    AppLib
    CoreLib
    ImagingLib
    GeoLib
    ExifToolLib
    egeCommon
    Catch2::Catch2WithMain
)

if(WIN32)
    set(EGE_VENDORED_EXE "${CMAKE_SOURCE_DIR}/vendor/exiftool/exiftool.exe")
else()
    set(EGE_VENDORED_EXE "${CMAKE_SOURCE_DIR}/vendor/exiftool/exiftool")
endif()

target_compile_definitions(ExifGuiEditorTests PRIVATE
    EGE_VENDORED_EXIFTOOL="${EGE_VENDORED_EXE}"
)

if(NOT MSVC)
    target_compile_options(ExifGuiEditorTests PRIVATE -Wall -Wextra -Wpedantic -Wno-unused-parameter)
endif()

add_test(NAME ExifGuiEditorTests COMMAND ExifGuiEditorTests)
add_test(NAME ExifGuiEditorTests_UI_WCAG COMMAND ExifGuiEditorTests "[ui]")
