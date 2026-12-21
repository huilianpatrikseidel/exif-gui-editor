cmake_minimum_required(VERSION 3.24)

# Build number = base + commits since anchor (see cmake/BuildNumber.cmake)
include("${CMAKE_CURRENT_LIST_DIR}/cmake/BuildNumber.cmake")
ege_resolve_build_number("${CMAKE_CURRENT_SOURCE_DIR}" BUILD_NUMBER)
# Re-run configure when HEAD moves so every commit yields a new build number.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.git/HEAD")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/.git/HEAD" "${CMAKE_CURRENT_SOURCE_DIR}/.git/logs/HEAD")
endif()

project(ExifGuiEditor VERSION 1.0.0 LANGUAGES C CXX)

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
# Layer 0: egeCommon (Shared platform, UTF-8, DateTime, Subprocess & I18n runtime)
# ---------------------------------------------------------------------------
add_library(egeCommon ${EGE_LIB_TYPE}
    src/common/CommonExport.h
    src/common/Utf8.h
    src/common/Utf8.cpp
    src/common/DateTime.h
    src/common/DateTime.cpp
    src/common/PlatformPaths.h
    src/common/PlatformPaths.cpp
    src/common/Subprocess.h
    src/common/Subprocess.cpp
    src/common/I18n.h
    src/common/I18n.cpp
    "${EGE_EMBEDDED_LOC_CPP}"
    "${EGE_EMBEDDED_LOC_HPP}"
)
target_compile_definitions(egeCommon PRIVATE EGECOMMON_BUILD)
target_include_directories(egeCommon PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${EGE_GENERATED_DIR}"
)
target_link_libraries(egeCommon PUBLIC nlohmann_json::nlohmann_json)
set_target_properties(egeCommon PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(WIN32)
    target_link_libraries(egeCommon PRIVATE shell32 ole32 advapi32)
endif()
ege_configure_library(egeCommon)
guik_add_win32_version_resource(egeCommon
    PRODUCT_NAME "EXIF GUI Editor"
    DESCRIPTION "Common Platform, UTF-8 & Localization Runtime"
    VERSION_BUILD "${BUILD_NUMBER}"
)

# ---------------------------------------------------------------------------
# Layer 1: ExifToolLib (Persistent -stay_open session, ExifToolCommand, ExifToolLocator)
# ---------------------------------------------------------------------------
add_library(ExifToolLib ${EGE_LIB_TYPE}
    src/exiftool/ExifToolLibExport.h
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
guik_add_win32_version_resource(ExifToolLib
    PRODUCT_NAME "EXIF GUI Editor"
    DESCRIPTION "ExifTool Subprocess Engine"
    VERSION_BUILD "${BUILD_NUMBER}"
)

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
guik_add_win32_version_resource(GeoLib
    PRODUCT_NAME "EXIF GUI Editor"
    DESCRIPTION "Offline Geocoding & GPX Engine"
    VERSION_BUILD "${BUILD_NUMBER}"
)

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
guik_add_win32_version_resource(CoreLib
    PRODUCT_NAME "EXIF GUI Editor"
    DESCRIPTION "Core Metadata & Batch Engine"
    VERSION_BUILD "${BUILD_NUMBER}"
)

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
guik_add_win32_version_resource(ImagingLib
    PRODUCT_NAME "EXIF GUI Editor"
    DESCRIPTION "Image & Video Decoding Engine"
    VERSION_BUILD "${BUILD_NUMBER}"
)

set(EGE_GITHUB_OWNER "huilianpatrikseidel" CACHE STRING "GitHub owner or organization for update manifest and App ID")
set(EGE_GITHUB_REPO "exif-gui-editor" CACHE STRING "GitHub repository name for update manifest")
set(EGE_APP_ID "io.github.${EGE_GITHUB_OWNER}.ExifGuiEditor" CACHE STRING "Reverse-DNS App ID")
set(EGE_UPDATE_MANIFEST_URL
    "https://github.com/${EGE_GITHUB_OWNER}/${EGE_GITHUB_REPO}/releases/latest/download/latest.json"
    CACHE STRING "GitHub Releases latest.json URL")

# ---------------------------------------------------------------------------
# Layer 5: AppLib (Controllers, GPU Thumbnail Cache, OSM Tile Provider, Views)
# ---------------------------------------------------------------------------
add_library(AppLib ${EGE_LIB_TYPE}
    src/ui/AppLibExport.h
    src/ui/FileEditState.h
    src/ui/UiDispatcher.h
    src/ui/MetadataBatchLoader.h
    src/ui/MetadataBatchLoader.cpp
    src/ui/BatchPlanBuilder.h
    src/ui/BatchPlanBuilder.cpp
    src/ui/GeoController.h
    src/ui/GeoController.cpp
    src/ui/ExportController.h
    src/ui/ExportController.cpp
    src/ui/ExportCoordinator.h
    src/ui/ExportCoordinator.cpp
    src/ui/FileEditStore.h
    src/ui/FileEditStore.cpp
    src/ui/FileViewFilterSort.h
    src/ui/FileViewFilterSort.cpp
    src/ui/FileTileProjector.h
    src/ui/FileTileProjector.cpp
    src/ui/FileGridModel.h
    src/ui/FileGridModel.cpp
    src/ui/EditHistoryController.h
    src/ui/EditHistoryController.cpp
    src/ui/DateEditController.h
    src/ui/DateEditController.cpp
    src/ui/MetadataPrivacyController.h
    src/ui/MetadataPrivacyController.cpp
    src/ui/PresetController.h
    src/ui/PresetController.cpp
    src/ui/SessionController.h
    src/ui/SessionController.cpp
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
    src/ui/views/options/FileInspectorSection.h
    src/ui/views/options/FileInspectorSection.cpp
    src/ui/views/options/DateOptionsSection.h
    src/ui/views/options/DateOptionsSection.cpp
    src/ui/views/options/RenameOptionsSection.h
    src/ui/views/options/RenameOptionsSection.cpp
    src/ui/views/options/MetadataOptionsSection.h
    src/ui/views/options/MetadataOptionsSection.cpp
    src/ui/views/options/PrivacyOptionsSection.h
    src/ui/views/options/PrivacyOptionsSection.cpp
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
    EGE_APP_ID="${EGE_APP_ID}"
    EGE_UPDATE_MANIFEST_URL="${EGE_UPDATE_MANIFEST_URL}"
)
target_link_libraries(AppLib PUBLIC
    CoreLib
    ImagingLib
    guik::widgets_std
    guik::platform_extras
)
if(WIN32)
    target_link_libraries(AppLib PRIVATE ole32 shell32)
endif()
ege_configure_library(AppLib)
guik_add_win32_version_resource(AppLib
    PRODUCT_NAME "EXIF GUI Editor"
    DESCRIPTION "Application Controllers & Views"
    VERSION_BUILD "${BUILD_NUMBER}"
)

# ---------------------------------------------------------------------------
# Layer 6: ExifGuiEditor Executable (Thin GPU SDF Native Desktop App!)
# ---------------------------------------------------------------------------
set(EGE_EXE_SOURCES src/main.cpp)
add_executable(ExifGuiEditor ${EGE_EXE_SOURCES})
guik_add_win32_version_resource(ExifGuiEditor
    PRODUCT_NAME "EXIF GUI Editor"
    DESCRIPTION "EXIF GUI Editor"
    ICON_PATH "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/app-icon.ico"
    VERSION_BUILD "${BUILD_NUMBER}"
)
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
# Install / Release Bundle Staging (Windows Deploy/ + Linux FHS/Flatpak + macOS)
# ---------------------------------------------------------------------------
if(UNIX AND NOT APPLE)
    include(GNUInstallDirs)
    set(EGE_INSTALL_BIN_DIR "${CMAKE_INSTALL_BINDIR}")
    set(EGE_INSTALL_LIB_DIR "${CMAKE_INSTALL_LIBDIR}")
    set(EGE_INSTALL_EXIFTOOL_DIR "${CMAKE_INSTALL_DATAROOTDIR}/exif-gui-editor/exiftool")
    set_target_properties(ExifGuiEditor PROPERTIES
        INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}"
    )
else()
    set(EGE_INSTALL_BIN_DIR ".")
    set(EGE_INSTALL_LIB_DIR ".")
    set(EGE_INSTALL_EXIFTOOL_DIR "exiftool")
endif()

install(TARGETS ExifGuiEditor RUNTIME DESTINATION "${EGE_INSTALL_BIN_DIR}")
if(EGE_BUILD_SHARED)
    foreach(_ege_lib IN ITEMS egeCommon ExifToolLib GeoLib CoreLib ImagingLib AppLib)
        if(UNIX AND NOT APPLE)
            set_target_properties(${_ege_lib} PROPERTIES INSTALL_RPATH "$ORIGIN")
        endif()
    endforeach()
    install(TARGETS egeCommon ExifToolLib GeoLib CoreLib ImagingLib AppLib
        RUNTIME DESTINATION "${EGE_INSTALL_BIN_DIR}"
        LIBRARY DESTINATION "${EGE_INSTALL_LIB_DIR}"
    )
    install(TARGETS guik_core guik_render_sdf guik_platform_extras guik_widgets_std
        RUNTIME DESTINATION "${EGE_INSTALL_BIN_DIR}"
        LIBRARY DESTINATION "${EGE_INSTALL_LIB_DIR}"
    )
    if(TARGET guik_yoga)
        install(TARGETS guik_yoga
            RUNTIME DESTINATION "${EGE_INSTALL_BIN_DIR}"
            LIBRARY DESTINATION "${EGE_INSTALL_LIB_DIR}"
        )
    endif()
    if(TARGET SDL3-shared)
        install(TARGETS SDL3-shared
            RUNTIME DESTINATION "${EGE_INSTALL_BIN_DIR}"
            LIBRARY DESTINATION "${EGE_INSTALL_LIB_DIR}"
        )
    endif()
    if(TARGET freetype)
        install(TARGETS freetype
            RUNTIME DESTINATION "${EGE_INSTALL_BIN_DIR}"
            LIBRARY DESTINATION "${EGE_INSTALL_LIB_DIR}"
        )
    endif()
    if(TARGET harfbuzz)
        install(TARGETS harfbuzz
            RUNTIME DESTINATION "${EGE_INSTALL_BIN_DIR}"
            LIBRARY DESTINATION "${EGE_INSTALL_LIB_DIR}"
        )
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
    install(DIRECTORY "${EGE_VENDORED_EXIFTOOL_DIR}/" DESTINATION "${EGE_INSTALL_EXIFTOOL_DIR}")
endif()
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE.txt")
    if(UNIX AND NOT APPLE)
        install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE.txt" DESTINATION "${CMAKE_INSTALL_DOCDIR}")
    else()
        install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE.txt" DESTINATION ".")
    endif()
endif()
if(UNIX AND NOT APPLE)
    install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/packaging/flatpak/io.github.huilianpatrikseidel.ExifGuiEditor.desktop"
        DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/applications")
    install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/packaging/flatpak/io.github.huilianpatrikseidel.ExifGuiEditor.metainfo.xml"
        DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/metainfo")
    foreach(_sz IN ITEMS 48 64 128 256)
        if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/installer/assets/app_icon_${_sz}.png")
            install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/installer/assets/app_icon_${_sz}.png"
                DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/${_sz}x${_sz}/apps"
                RENAME "${EGE_APP_ID}.png")
        endif()
    endforeach()
endif()

# ---------------------------------------------------------------------------
# Tests (Catch2 v3 — Console executable in build root beside DLLs)
# ---------------------------------------------------------------------------
if(EGE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
