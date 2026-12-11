cmake_minimum_required(VERSION 3.24)

# Read persistent build number (auto-incremented per build via increment_build.cmake)
set(BUILD_NUMBER_FILE "${CMAKE_CURRENT_SOURCE_DIR}/build_number.txt")
if(EXISTS "${BUILD_NUMBER_FILE}")
    file(READ "${BUILD_NUMBER_FILE}" BUILD_NUMBER)
    string(STRIP "${BUILD_NUMBER}" BUILD_NUMBER)
else()
    set(BUILD_NUMBER "1")
    file(WRITE "${BUILD_NUMBER_FILE}" "1")
endif()

project(ExifGuiEditor VERSION 2.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(EGE_BUILD_SHARED "Build domain libraries and guik as shared libraries / DLLs" ON)
option(EGE_BUILD_TESTS "Build ExifGuiEditorTests (Catch2 v3 + ExifTool integration + UI offscreen)" ON)

# Configurable path to Gauderio UI Kit (defaults to sibling ../gauderio-ui-kit)
set(EGE_GUIK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../gauderio-ui-kit" CACHE PATH
    "Path to local gauderio-ui-kit repository")

if(NOT EXISTS "${EGE_GUIK_DIR}/CMakeLists.txt")
    message(FATAL_ERROR
        "Gauderio UI Kit not found at EGE_GUIK_DIR='${EGE_GUIK_DIR}'.\n"
        "Set -DEGE_GUIK_DIR=/path/to/gauderio-ui-kit when configuring CMake.")
endif()

# Place all EXEs and DLLs together in CMAKE_BINARY_DIR (zero PATH gymnastics!)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

if(EGE_BUILD_SHARED)
    set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)
    set(EGE_LIB_TYPE SHARED)
    if(WIN32)
        set(CMAKE_SHARED_LIBRARY_PREFIX "")
    endif()
else()
    set(EGE_LIB_TYPE STATIC)
endif()

# ---------------------------------------------------------------------------
# Gauderio UI Kit (Selective link: guik::widgets_std + guik::platform_extras ONLY)
# Zero music widgets, zero showcase, zero guik tests in ExifGuiEditor build!
# ---------------------------------------------------------------------------
set(GUIK_BUILD_SHARED ${EGE_BUILD_SHARED} CACHE BOOL "" FORCE)
set(GUIK_BUILD_MUSIC_WIDGETS OFF CACHE BOOL "" FORCE)
set(GUIK_BUILD_SHOWCASE OFF CACHE BOOL "" FORCE)
set(GUIK_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GUIK_BUILD_SPIKES OFF CACHE BOOL "" FORCE)
add_subdirectory("${EGE_GUIK_DIR}" "${CMAKE_BINARY_DIR}/_deps/guik" EXCLUDE_FROM_ALL)

# Helper for clean MinGW/MSVC DLL exports + dead-code stripping in Release
function(ege_configure_library target_name)
    if(EGE_BUILD_SHARED AND WIN32 AND MINGW)
        target_link_options(${target_name} PRIVATE
            -Wl,--export-all-symbols
            -Wl,--enable-auto-import
            $<$<CONFIG:Release>:-Wl,--gc-sections -s>
        )
    elseif(WIN32 AND MINGW)
        target_link_options(${target_name} PRIVATE $<$<CONFIG:Release>:-Wl,--gc-sections -s>)
    endif()
    if(MSVC)
        target_compile_options(${target_name} PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(${target_name} PRIVATE
            -Wall -Wextra -Wpedantic -Wno-unused-parameter
            $<$<CONFIG:Release>:-ffunction-sections -fdata-sections>
        )
    endif()
    if(NOT EGE_BUILD_SHARED)
        target_compile_definitions(${target_name} PUBLIC EGE_STATIC)
    endif()
endfunction()

# ---------------------------------------------------------------------------
# Embedded Locales (en-US.json + pt-BR.json -> compiled into egeCommon)
# ---------------------------------------------------------------------------
set(EGE_GENERATED_DIR "${CMAKE_BINARY_DIR}/generated")
set(EGE_EMBEDDED_LOC_HPP "${EGE_GENERATED_DIR}/ege_embedded_locales.hpp")
set(EGE_EMBEDDED_LOC_CPP "${EGE_GENERATED_DIR}/ege_embedded_locales.cpp")
add_custom_command(
    OUTPUT "${EGE_EMBEDDED_LOC_HPP}" "${EGE_EMBEDDED_LOC_CPP}"
    COMMAND "${CMAKE_COMMAND}"
        "-DLOCALES_DIR=${CMAKE_CURRENT_SOURCE_DIR}/assets/locales"
        "-DOUT_DIR=${EGE_GENERATED_DIR}"
        "-DOUT_HPP=${EGE_EMBEDDED_LOC_HPP}"
        "-DOUT_CPP=${EGE_EMBEDDED_LOC_CPP}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_assets.cmake"
    DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/locales/en-US.json"
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/locales/pt-BR.json"
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_assets.cmake"
    COMMENT "Embedding en-US and pt-BR locale JSONs into egeCommon"
    VERBATIM
)

# ---------------------------------------------------------------------------
# Layer 0: egeCommon (Static helper lib: UTF-8, DateTime, PlatformPaths, I18n)
# ---------------------------------------------------------------------------
add_library(egeCommon STATIC
    src/common/Utf8.h
    src/common/Utf8.cpp
    src/common/DateTime.h
    src/common/DateTime.cpp
    src/common/PlatformPaths.h
    src/common/PlatformPaths.cpp
    src/common/I18n.h
    src/common/I18n.cpp
    "${EGE_EMBEDDED_LOC_CPP}"
    "${EGE_EMBEDDED_LOC_HPP}"
)
target_include_directories(egeCommon PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${EGE_GENERATED_DIR}"
)
target_link_libraries(egeCommon PUBLIC nlohmann_json::nlohmann_json)
set_target_properties(egeCommon PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(WIN32)
    target_link_libraries(egeCommon PUBLIC shell32 ole32 advapi32)
endif()
if(NOT MSVC)
    target_compile_options(egeCommon PRIVATE -Wall -Wextra -Wpedantic -Wno-unused-parameter)
endif()

# ---------------------------------------------------------------------------
# Layer 1: ExifToolLib (Persistent -stay_open session, Subprocess + Job Object)
# ---------------------------------------------------------------------------
add_library(ExifToolLib ${EGE_LIB_TYPE}
    src/exiftool/ExifToolLibExport.h
    src/exiftool/Subprocess.h
    src/exiftool/Subprocess.cpp
    src/exiftool/ExifToolCommand.h
    src/exiftool/ExifToolCommand.cpp
    src/exiftool/ExifToolLocator.h
    src/exiftool/ExifToolLocator.cpp
    src/exiftool/ExifToolSession.h
    src/exiftool/ExifToolSession.cpp
)
target_compile_definitions(ExifToolLib PRIVATE EXIFTOOLLIB_BUILD)
target_link_libraries(ExifToolLib PUBLIC egeCommon)
ege_configure_library(ExifToolLib)

# ---------------------------------------------------------------------------
# Layer 2: GeoLib (Below CoreLib — GeoPoint, GeoPlace, TrackLog, GeoResolver, GeoTagRecipe)
# ---------------------------------------------------------------------------
add_library(GeoLib ${EGE_LIB_TYPE}
    src/geo/GeoLibExport.h
    src/geo/GeoPoint.h
    src/geo/GeoPoint.cpp
    src/geo/GeoPlace.h
    src/geo/GeoPlace.cpp
    src/geo/PlaceLookup.h
    src/geo/PlaceLookup.cpp
    src/geo/TrackLog.h
    src/geo/TrackLog.cpp
    src/geo/GeoResolver.h
    src/geo/GeoResolver.cpp
    src/geo/SyntheticGpxWriter.h
    src/geo/SyntheticGpxWriter.cpp
    src/geo/GeoTagRecipe.h
    src/geo/GeoTagRecipe.cpp
)
target_compile_definitions(GeoLib PRIVATE GEOLIB_BUILD)
target_link_libraries(GeoLib PUBLIC ExifToolLib egeCommon)
ege_configure_library(GeoLib)

# ---------------------------------------------------------------------------
# Layer 3: CoreLib (Domain model, planning, preflight, recipes, batch runner, settings)
# ---------------------------------------------------------------------------
add_library(CoreLib ${EGE_LIB_TYPE}
    src/core/CoreLibExport.h
    src/core/AppSettings.h
    src/core/AppSettings.cpp
    src/core/MediaFile.h
    src/core/MediaFile.cpp
    src/core/FileScanner.h
    src/core/FileScanner.cpp
    src/core/DateChange.h
    src/core/DateChange.cpp
    src/core/FilenameDateParser.h
    src/core/FilenameDateParser.cpp
    src/core/DatePlanner.h
    src/core/DatePlanner.cpp
    src/core/FileFilter.h
    src/core/FileFilter.cpp
    src/core/FileUtils.h
    src/core/FileUtils.cpp
    src/core/GeoChange.h
    src/core/MetadataChange.h
    src/core/PrivacyChange.h
    src/core/PreflightCheck.h
    src/core/PreflightCheck.cpp
    src/core/RenameMask.h
    src/core/RenameMask.cpp
    src/core/TagRecipe.h
    src/core/TagRecipe.cpp
    src/core/MetadataReader.h
    src/core/MetadataReader.cpp
    src/core/BatchRunner.h
    src/core/BatchRunner.cpp
)
target_compile_definitions(CoreLib PRIVATE CORELIB_BUILD)
target_link_libraries(CoreLib PUBLIC GeoLib ExifToolLib egeCommon)
ege_configure_library(CoreLib)

# ---------------------------------------------------------------------------
# Layer 4: ImagingLib (stb_image + EXIF orientation + WMF/Shell + FreeType/HarfBuzz Watermark)
# ---------------------------------------------------------------------------
add_library(ImagingLib ${EGE_LIB_TYPE}
    src/imaging/ImagingLibExport.h
    src/imaging/ExifOrientation.h
    src/imaging/ExifOrientation.cpp
    src/imaging/ImageBuffer.h
    src/imaging/ImageBuffer.cpp
    src/imaging/ThumbnailProvider.h
    src/imaging/ThumbnailProvider.cpp
    src/imaging/WatermarkRenderer.h
    src/imaging/WatermarkRenderer.cpp
)
target_compile_definitions(ImagingLib PRIVATE IMAGINGLIB_BUILD)
target_include_directories(ImagingLib PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/third_party/stb")
target_link_libraries(ImagingLib PUBLIC egeCommon guik::render_sdf)
if(WIN32)
    target_link_libraries(ImagingLib PRIVATE ole32 shell32 gdi32 user32 mfplat mfreadwrite mfuuid)
endif()
ege_configure_library(ImagingLib)

# ---------------------------------------------------------------------------
# Layer 5: AppLib (Controllers, GPU Thumbnail Cache, Native HTTP OSM Tile Provider, Views)
# ---------------------------------------------------------------------------
set(EGE_NET_SOURCES src/net/HttpClient.h)
if(WIN32)
    list(APPEND EGE_NET_SOURCES src/net/HttpClient_win.cpp)
elseif(APPLE)
    list(APPEND EGE_NET_SOURCES src/net/HttpClient_mac.mm)
else()
    list(APPEND EGE_NET_SOURCES src/net/HttpClient_linux.cpp)
endif()

add_library(AppLib ${EGE_LIB_TYPE}
    ${EGE_NET_SOURCES}
    src/ui/AppLibExport.h
    src/ui/UiDispatcher.h
    src/ui/ExportController.h
    src/ui/ExportController.cpp
    src/ui/FileGridModel.h
    src/ui/FileGridModel.cpp
    src/ui/AppController.h
    src/ui/AppController.cpp
    src/ui/AsyncThumbnailCache.h
    src/ui/AsyncThumbnailCache.cpp
    src/ui/OsmTileProvider.h
    src/ui/OsmTileProvider.cpp
    src/ui/views/EmptyDropView.h
    src/ui/views/EmptyDropView.cpp
    src/ui/views/FilterBarView.h
    src/ui/views/FilterBarView.cpp
    src/ui/views/FileGridView.h
    src/ui/views/FileGridView.cpp
    src/ui/views/OptionsColumnView.h
    src/ui/views/OptionsColumnView.cpp
    src/ui/views/MapWorkspaceView.h
    src/ui/views/MapWorkspaceView.cpp
    src/ui/views/WatermarkWorkspaceView.h
    src/ui/views/WatermarkWorkspaceView.cpp
    src/ui/views/ExportWorkspaceView.h
    src/ui/views/ExportWorkspaceView.cpp
    src/ui/views/DialogsView.h
    src/ui/views/DialogsView.cpp
    src/ui/views/MainWindow.h
    src/ui/views/MainWindow.cpp
)
target_compile_definitions(AppLib PRIVATE
    APPLIB_BUILD
    EGE_APP_VERSION="${PROJECT_VERSION}.${BUILD_NUMBER}"
)
target_link_libraries(AppLib PUBLIC
    CoreLib
    ImagingLib
    guik::widgets_std
    guik::platform_extras
)
if(WIN32)
    target_link_libraries(AppLib PRIVATE winhttp ole32 shell32)
elseif(APPLE)
    target_link_libraries(AppLib PRIVATE "-framework Foundation")
else()
    find_package(CURL QUIET)
    if(CURL_FOUND)
        target_compile_definitions(AppLib PRIVATE EGE_HAVE_CURL)
        target_link_libraries(AppLib PRIVATE CURL::libcurl)
    endif()
endif()
ege_configure_library(AppLib)

# ---------------------------------------------------------------------------
# Layer 6: ExifGuiEditor Executable (Thin GPU SDF Native Desktop App!)
# ---------------------------------------------------------------------------
set(EGE_EXE_SOURCES src/main.cpp)
if(WIN32 AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/app-icon.rc.in")
    set(APP_ICON_LINE "IDI_ICON1 ICON DISCARDABLE \"${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/app-icon.ico\"")
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/app-icon.rc.in"
        "${CMAKE_BINARY_DIR}/generated/app-icon.rc"
        @ONLY
    )
    list(APPEND EGE_EXE_SOURCES "${CMAKE_BINARY_DIR}/generated/app-icon.rc")
endif()

add_executable(ExifGuiEditor ${EGE_EXE_SOURCES})
target_link_libraries(ExifGuiEditor PRIVATE AppLib)
if(WIN32)
    target_link_libraries(ExifGuiEditor PRIVATE shell32)
    if(MSVC)
        target_link_options(ExifGuiEditor PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
    else()
        target_link_options(ExifGuiEditor PRIVATE -mwindows $<$<CONFIG:Release>:-Wl,--gc-sections -s>)
    endif()
endif()

# Stage vendored exiftool/ beside the built executable so both app & tests find it immediately
set(EGE_VENDORED_EXIFTOOL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/exiftool")
if(EXISTS "${EGE_VENDORED_EXIFTOOL_DIR}")
    add_custom_command(TARGET ExifGuiEditor POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_directory
            "${EGE_VENDORED_EXIFTOOL_DIR}"
            "${CMAKE_BINARY_DIR}/exiftool"
        COMMENT "Staging vendored ExifTool into build output"
    )
endif()

# ---------------------------------------------------------------------------
# Install / Release Bundle Staging (Deploy/) — 100% Qt-Free!
# ---------------------------------------------------------------------------
install(TARGETS ExifGuiEditor RUNTIME DESTINATION ".")
if(EGE_BUILD_SHARED)
    install(TARGETS ExifToolLib GeoLib CoreLib ImagingLib AppLib
        RUNTIME DESTINATION "."
        LIBRARY DESTINATION "."
    )
    install(TARGETS guik_core guik_render_sdf guik_platform_extras guik_widgets_std
        RUNTIME DESTINATION "."
        LIBRARY DESTINATION "."
    )
    if(TARGET guik_yoga)
        install(TARGETS guik_yoga RUNTIME DESTINATION "." LIBRARY DESTINATION ".")
    endif()
    if(TARGET SDL3-shared)
        install(TARGETS SDL3-shared RUNTIME DESTINATION "." LIBRARY DESTINATION ".")
    endif()
    if(TARGET freetype)
        install(TARGETS freetype RUNTIME DESTINATION "." LIBRARY DESTINATION ".")
    endif()
    if(TARGET harfbuzz)
        install(TARGETS harfbuzz RUNTIME DESTINATION "." LIBRARY DESTINATION ".")
    endif()
    if(WIN32 AND MINGW)
        get_filename_component(EGE_COMPILER_BIN_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
        foreach(rt_dll IN ITEMS libc++.dll libunwind.dll libwinpthread-1.dll)
            if(EXISTS "${EGE_COMPILER_BIN_DIR}/${rt_dll}")
                install(FILES "${EGE_COMPILER_BIN_DIR}/${rt_dll}" DESTINATION ".")
            endif()
        endforeach()
    endif()
endif()
if(EXISTS "${EGE_VENDORED_EXIFTOOL_DIR}")
    install(DIRECTORY "${EGE_VENDORED_EXIFTOOL_DIR}/" DESTINATION "exiftool")
endif()

# ---------------------------------------------------------------------------
# Tests (Catch2 v3 — Console executable in build root beside DLLs)
# ---------------------------------------------------------------------------
if(EGE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
