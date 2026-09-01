# One test binary, one ctest entry.
#
# Deliberately NOT a WIN32 (GUI-subsystem) executable: that is what makes a
# failing case invisible in CI logs on the sibling SamplerEditor project. As a
# console binary, QtTest output survives.
add_executable(ExifGuiEditorTests main_test.cpp)

target_include_directories(ExifGuiEditorTests PRIVATE ../src)

# Point the session tests at the vendored binary rather than whatever PATH
# offers, so they exercise the copy that actually ships. When it is absent
# (fresh clone, CI) the tests fall back to ExifToolLocator and skip if that
# finds nothing usable either.
target_compile_definitions(ExifGuiEditorTests PRIVATE
    EGE_VENDORED_EXIFTOOL="${CMAKE_SOURCE_DIR}/vendor/exiftool/exiftool.exe"
)

target_link_libraries(ExifGuiEditorTests PRIVATE
    AppLib
    ExifToolLib
    CoreLib
    GeoLib
    ImagingLib
    Qt6::Gui
    Qt6::Quick
    Qt6::Test
)

# Build the test binary into the build root rather than build/tests.
#
# Windows resolves a DLL from the executable's own directory before it consults
# PATH, and every DLL this binary needs - the four ege*.dll plus the Qt set
# windeployqt drops beside the app - already lives there. Left in build/tests it
# dies during loader init with STATUS_DLL_INIT_FAILED (0xC0000142) before main()
# runs, which reads as a test failure but is not one. Putting it here means
# ctest works with no PATH set up at all.
set_target_properties(ExifGuiEditorTests PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
)

# windeployqt runs against the app, which does not link Qt Test - so Qt6Test.dll
# would be missing. Run it against the test binary too; it is idempotent.
if(WIN32 AND WINDEPLOYQT_EXECUTABLE)
    add_custom_command(TARGET ExifGuiEditorTests POST_BUILD
        COMMAND ${WINDEPLOYQT_EXECUTABLE} --no-translations "$<TARGET_FILE:ExifGuiEditorTests>"
        COMMENT "Rodando windeployqt para as DLLs de teste do Qt..."
    )
endif()

# windeployqt inspects the binary and concludes it needs the "windows" platform
# plugin, which is true for the app but not for a headless test run. Without
# qoffscreen.dll beside it, QT_QPA_PLATFORM=offscreen leaves QGuiApplication
# with no platform to load and the process dies during startup - no output, no
# usable diagnostic. Must come after the windeployqt command above, which is
# what creates the platforms/ directory.
if(TARGET Qt6::QOffscreenIntegrationPlugin)
    add_custom_command(TARGET ExifGuiEditorTests POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory
            "$<TARGET_FILE_DIR:ExifGuiEditorTests>/platforms"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE:Qt6::QOffscreenIntegrationPlugin>"
            "$<TARGET_FILE_DIR:ExifGuiEditorTests>/platforms"
        COMMENT "Copiando o plugin de plataforma offscreen para os testes..."
    )
endif()

add_test(NAME ExifGuiEditorTests COMMAND ExifGuiEditorTests)

# Headless by default; a developer can still override it on the command line.
set_tests_properties(ExifGuiEditorTests PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)
