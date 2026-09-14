cmake_minimum_required(VERSION 3.20)
project(ExifGuiEditor VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC_COMPILER_PREDEFINES OFF)

# --- Sanitizers (opt-in, OFF by default) -------------------------------------
# Usage:  cmake -B build-asan -DENABLE_ASAN=ON [-DENABLE_UBSAN=ON]
# Toolchain note: MinGW GCC on Windows ships no libasan, so this is meant for
# MSVC/Clang on Windows or (most reliably) GCC/Clang on Linux. The check below
# fails fast with an actionable message if the toolchain cannot link it.
option(ENABLE_ASAN  "Build with AddressSanitizer"            OFF)
option(ENABLE_UBSAN "Build with UndefinedBehaviorSanitizer" OFF)

if(ENABLE_ASAN OR ENABLE_UBSAN)
    set(_san_compile "")
    set(_san_link "")
    if(MSVC)
        if(ENABLE_ASAN)
            list(APPEND _san_compile /fsanitize=address /Zi)
        endif()
        if(ENABLE_UBSAN)
            message(WARNING "UBSan is unavailable with MSVC; ignoring ENABLE_UBSAN.")
        endif()
    else()
        list(APPEND _san_compile -fno-omit-frame-pointer -g)
        if(ENABLE_ASAN)
            list(APPEND _san_compile -fsanitize=address)
            list(APPEND _san_link    -fsanitize=address)
        endif()
        if(ENABLE_UBSAN)
            list(APPEND _san_compile -fsanitize=undefined)
            list(APPEND _san_link    -fsanitize=undefined)
        endif()
    endif()

    include(CheckCXXSourceCompiles)
    string(REPLACE ";" " " CMAKE_REQUIRED_FLAGS "${_san_compile};${_san_link}")
    check_cxx_source_compiles("int main(){return 0;}" SANITIZER_TOOLCHAIN_OK)
    unset(CMAKE_REQUIRED_FLAGS)
    if(NOT SANITIZER_TOOLCHAIN_OK)
        message(FATAL_ERROR
            "Sanitizers requested but ${CMAKE_CXX_COMPILER_ID} cannot link them. "
            "On Windows, MinGW GCC ships no libasan - use MSVC or Clang, or run "
            "the sanitized build on Linux.")
    endif()

    add_compile_options(${_san_compile})
    add_link_options(${_san_link})
    message(STATUS "Sanitizers enabled (ASAN=${ENABLE_ASAN} UBSAN=${ENABLE_UBSAN})")
endif()
# -----------------------------------------------------------------------------

# Widgets is still required: CoreLib uses QImage/QPalette-free Gui types only,
# but Qt Quick Dialogs falls back to widget-based dialogs on some platforms.
find_package(Qt6 REQUIRED COMPONENTS
    Core Gui Network Concurrent Test
    Qml Quick QuickControls2 Widgets
)

# QWindowKit gives the window its Mica backdrop, which Qt cannot: Qt implements
# Quick translucency as a layered window, and DWM draws no system backdrop on
# one of those. Fetched by tools/fetch-qwindowkit.ps1 rather than committed, so
# a tree without it still has to build - the window is then an ordinary framed
# one, which is exactly what it was before.
set(EGE_QWINDOWKIT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/qwindowkit")
if(EXISTS "${EGE_QWINDOWKIT_DIR}/CMakeLists.txt")
    set(QWINDOWKIT_BUILD_STATIC ON CACHE BOOL "" FORCE)
    set(QWINDOWKIT_BUILD_WIDGETS OFF CACHE BOOL "" FORCE)
    set(QWINDOWKIT_BUILD_QUICK ON CACHE BOOL "" FORCE)
    set(QWINDOWKIT_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(QWINDOWKIT_INSTALL OFF CACHE BOOL "" FORCE)
    add_subdirectory("${EGE_QWINDOWKIT_DIR}" EXCLUDE_FROM_ALL)
    set(EGE_HAS_QWINDOWKIT TRUE)
    message(STATUS "QWindowKit found - the window will use the Mica backdrop")
else()
    set(EGE_HAS_QWINDOWKIT FALSE)
    message(STATUS "QWindowKit absent - run tools/fetch-qwindowkit.ps1 for the "
                   "Mica backdrop; the app builds and runs without it")
endif()

# The map panel adds Qt Location on top of the Qt Quick stack the UI already
# uses. Optional on purpose: MapPanel.qml is behind a Loader, so a build without
# the module still produces a working app that reports the map as unavailable
# rather than failing to start.
find_package(Qt6 QUIET COMPONENTS Positioning Location)
if(Qt6Location_FOUND)
    message(STATUS "Qt Location available - the map panel will be deployed")
else()
    message(WARNING "Qt Location NOT available - the app will build, but the map "
                    "panel will report itself unavailable at run time")
endif()

# --- Platform build bits -----------------------------------------------------
# Windows embeds version/icon metadata via generated .rc files and builds a
# GUI-subsystem binary. Elsewhere the RC variables expand to nothing, so the
# same target source lists compile unchanged.
set(INTERNAL_DLLS ExifToolLib CoreLib GeoLib ImagingLib AppLib)

if(WIN32)
    set(APP_GUI_TYPE WIN32)
    set(RC_APP_ICON ${CMAKE_CURRENT_BINARY_DIR}/app-icon.rc)
    foreach(_lib ${INTERNAL_DLLS})
        set(RC_${_lib} ${CMAKE_CURRENT_BINARY_DIR}/${_lib}.rc)
    endforeach()
elseif(APPLE)
    set(APP_GUI_TYPE MACOSX_BUNDLE)
else()
    set(APP_GUI_TYPE "")
endif()
# -----------------------------------------------------------------------------

enable_testing()

# --- Build number and generated .rc files ------------------------------------
set(_generated_rc "")
foreach(_lib ${INTERNAL_DLLS})
    list(APPEND _generated_rc ${CMAKE_CURRENT_BINARY_DIR}/${_lib}.rc)
endforeach()

add_custom_target(UpdateBuildNumber ALL
    COMMAND ${CMAKE_COMMAND}
    -DSRC_DIR=${CMAKE_CURRENT_SOURCE_DIR}
    -DBIN_DIR=${CMAKE_CURRENT_BINARY_DIR}
    -DPROJECT_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
    -DPROJECT_VERSION_MINOR=${PROJECT_VERSION_MINOR}
    -DPROJECT_VERSION_PATCH=${PROJECT_VERSION_PATCH}
    -P ${CMAKE_CURRENT_SOURCE_DIR}/increment_build.cmake
    BYPRODUCTS ${CMAKE_CURRENT_BINARY_DIR}/build_version.cpp
               ${CMAKE_CURRENT_BINARY_DIR}/app-icon.rc
               ${_generated_rc}
)

# Tell CMake these are generated so configure does not complain they are missing.
set_source_files_properties(
    ${CMAKE_CURRENT_BINARY_DIR}/build_version.cpp
    ${CMAKE_CURRENT_BINARY_DIR}/app-icon.rc
    ${_generated_rc}
    PROPERTIES GENERATED TRUE)
# -----------------------------------------------------------------------------

# --- Libraries ---------------------------------------------------------------
# Every shared library uses WINDOWS_EXPORT_ALL_SYMBOLS. See CLAUDE.md: on MinGW
# auto-export is all-or-nothing, so no class here may carry an explicit
# dllexport unless every public class in the same library gets one too.

add_library(ExifToolLib SHARED
    src/exiftool/ExifToolLocator.cpp
    src/exiftool/ExifToolCommand.cpp
    src/exiftool/ExifToolSession.cpp
    ${RC_ExifToolLib}
)
target_compile_definitions(ExifToolLib PRIVATE EXIFTOOLLIB_BUILD)
target_link_libraries(ExifToolLib PUBLIC Qt6::Core)

# GeoLib is below CoreLib, not above it. It holds geo values and algorithms
# that take plain coordinates, so MediaFile can carry a GeoPoint without the two
# libraries depending on each other. Recipes in phase 5 take values too, for the
# same reason.
add_library(GeoLib SHARED
    src/geo/GeoPoint.cpp
    src/geo/GeoPlace.cpp
    src/geo/PlaceLookup.cpp
    src/geo/TrackLog.cpp
    src/geo/GeoResolver.cpp
    src/geo/SyntheticGpxWriter.cpp
    src/geo/GeoTagRecipe.cpp
    ${RC_GeoLib}
)
target_compile_definitions(GeoLib PRIVATE GEOLIB_BUILD)
target_link_libraries(GeoLib PUBLIC Qt6::Core ExifToolLib)

add_library(CoreLib SHARED
    src/core/AppSettings.cpp
    src/core/MediaFile.cpp
    src/core/FileScanner.cpp
    src/core/MetadataReader.cpp
    src/core/DateChange.cpp
    src/core/FilenameDateParser.cpp
    src/core/DatePlanner.cpp
    src/core/PreflightCheck.cpp
    src/core/FileFilter.cpp
    src/core/RenameMask.cpp
    src/core/TagRecipe.cpp
    src/core/BatchRunner.cpp
    ${RC_CoreLib}
)
target_compile_definitions(CoreLib PRIVATE CORELIB_BUILD)
target_link_libraries(CoreLib PUBLIC Qt6::Core Qt6::Gui ExifToolLib GeoLib)

add_library(ImagingLib SHARED
    src/imaging/ThumbnailProvider.cpp
    src/imaging/WatermarkRenderer.cpp
    ${RC_ImagingLib}
)
target_compile_definitions(ImagingLib PRIVATE IMAGINGLIB_BUILD)
target_link_libraries(ImagingLib PUBLIC Qt6::Core Qt6::Gui)
if(WIN32)
    # IShellItemImageFactory and Windows Media Foundation frame extractor.
    target_link_libraries(ImagingLib PRIVATE shell32 ole32 mfplat mfreadwrite mfuuid)
endif()

# The controller layer, in a library rather than the executable so the test
# binary can link it. Everything above the four domain libraries and below the
# QML lives here; main.cpp is the only thing left in the executable.
add_library(AppLib SHARED
    src/ui/AppController.cpp
    src/ui/FileGridModel.cpp
    src/ui/FileFilterProxy.cpp
    src/ui/UiTheme.cpp
    src/ui/ExportController.cpp
    src/ui/ThumbnailImageProvider.cpp
    ${RC_AppLib}
)
target_compile_definitions(AppLib PRIVATE APPLIB_BUILD)
target_link_libraries(AppLib PUBLIC
    Qt6::Core Qt6::Gui Qt6::Quick Qt6::Concurrent
    ExifToolLib CoreLib GeoLib ImagingLib
)

foreach(_lib ${INTERNAL_DLLS})
    add_dependencies(${_lib} UpdateBuildNumber)
    set_target_properties(${_lib} PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
    target_include_directories(${_lib} PUBLIC src)
    string(REGEX REPLACE "Lib$" "" _component "${_lib}")
    set_target_properties(${_lib} PROPERTIES PREFIX "" OUTPUT_NAME "ege${_component}")
endforeach()
# -----------------------------------------------------------------------------

# --- Executable --------------------------------------------------------------
add_executable(ExifGuiEditor ${APP_GUI_TYPE}
    src/main.cpp
    src/resources.qrc
    ${CMAKE_CURRENT_BINARY_DIR}/build_version.cpp
    ${RC_APP_ICON}
)
add_dependencies(ExifGuiEditor UpdateBuildNumber)
if(EGE_HAS_QWINDOWKIT)
    target_link_libraries(ExifGuiEditor PRIVATE QWKQuick)
    target_compile_definitions(ExifGuiEditor PRIVATE EGE_HAS_QWINDOWKIT)
endif()
target_include_directories(ExifGuiEditor PRIVATE src)
target_link_libraries(ExifGuiEditor PRIVATE
    Qt6::Core Qt6::Gui Qt6::Network Qt6::Concurrent
    Qt6::Qml Qt6::Quick Qt6::QuickControls2
    AppLib ExifToolLib CoreLib GeoLib ImagingLib
)

# Copy the internal DLLs next to the executable so it runs straight from build/.
if(WIN32)
    foreach(_lib ${INTERNAL_DLLS})
        add_custom_command(TARGET ExifGuiEditor POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "$<TARGET_FILE:${_lib}>" "$<TARGET_FILE_DIR:ExifGuiEditor>"
            COMMENT "Copiando ${_lib} para a pasta de build..."
        )
    endforeach()
endif()

# Mirror the vendored ExifTool into the build tree so the app running from
# build/ finds its bundled copy exactly as the installed one does, instead of
# silently falling through to whatever is on PATH. copy_directory_if_different
# makes this close to free after the first build. Absent vendor/exiftool (a
# fresh clone, or CI) this is simply skipped - see tools/fetch-exiftool.ps1.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/vendor/exiftool/exiftool.exe")
    add_custom_command(TARGET ExifGuiEditor POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/vendor/exiftool"
            "$<TARGET_FILE_DIR:ExifGuiEditor>/exiftool"
        COMMENT "Espelhando o ExifTool vendorizado para a pasta de build..."
    )
endif()

get_target_property(_qt_bin_dir Qt6::Core LOCATION)
get_filename_component(_qt_bin_dir "${_qt_bin_dir}" DIRECTORY)
find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${_qt_bin_dir}")

if(WIN32 AND WINDEPLOYQT_EXECUTABLE)
    add_custom_command(TARGET ExifGuiEditor POST_BUILD
        COMMAND ${WINDEPLOYQT_EXECUTABLE} --no-translations --no-virtualkeyboard
                --qmldir "${CMAKE_CURRENT_SOURCE_DIR}/src/ui/qml"
                "$<TARGET_FILE:ExifGuiEditor>"
        COMMENT "Rodando windeployqt (incluindo o runtime QML)..."
    )
endif()
# -----------------------------------------------------------------------------

add_subdirectory(tests)

# --- Deploy (Install) --------------------------------------------------------
set(CMAKE_INSTALL_PREFIX "${CMAKE_CURRENT_SOURCE_DIR}/Deploy" CACHE PATH "Install prefix" FORCE)

install(TARGETS ExifGuiEditor ${INTERNAL_DLLS}
    RUNTIME DESTINATION "."
    BUNDLE  DESTINATION "."
)

# The bundled ExifTool is the whole point of the app; ship it beside the binary.
install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/vendor/exiftool/"
    DESTINATION "exiftool"
    USE_SOURCE_PERMISSIONS
)

# The POST_BUILD windeployqt populates build/, not Deploy/. Without this second
# run Deploy holds the executable and the four ege*.dll and nothing else, so it
# cannot start - and installer.iss packages exactly that directory.
if(WIN32 AND WINDEPLOYQT_EXECUTABLE)
    install(CODE "
        message(STATUS \"Rodando windeployqt sobre Deploy/...\")
        execute_process(
            COMMAND \"${WINDEPLOYQT_EXECUTABLE}\" --no-translations --no-virtualkeyboard
                    --qmldir \"${CMAKE_CURRENT_SOURCE_DIR}/src/ui/qml\"
                    \"\${CMAKE_INSTALL_PREFIX}/ExifGuiEditor.exe\"
            RESULT_VARIABLE _windeployqt_result
        )
        if(NOT _windeployqt_result EQUAL 0)
            message(FATAL_ERROR \"windeployqt failed on the installed binary\")
        endif()
    ")
endif()
# -----------------------------------------------------------------------------
