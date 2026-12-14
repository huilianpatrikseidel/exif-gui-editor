#include <guik/guik.hpp>

#include "common/I18n.h"
#include "common/PlatformPaths.h"
#include "common/Utf8.h"
#include "core/AppSettings.h"
#include "ui/AppController.h"
#include "ui/UiDispatcher.h"
#include "ui/views/MainWindow.h"
#include "ui/views/UiConstants.h"

#include <string>
#include <vector>

#if defined(_WIN32)
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#  include <shellapi.h>
#endif

namespace {

std::vector<std::string> collectCliPaths(int argc, char** argv) {
    std::vector<std::string> paths;
#if defined(_WIN32)
    int wargc = 0;
    LPWSTR* wargv = CommandLineToArgvW(GetCommandLineW(), &wargc);
    if (wargv) {
        for (int i = 1; i < wargc; ++i) {
            const std::string arg = ege::fromWide(wargv[i]);
            if (!arg.empty() && arg[0] != '-') {
                paths.push_back(arg);
            }
        }
        LocalFree(wargv);
        return paths;
    }
#endif
    for (int i = 1; i < argc; ++i) {
        if (argv[i] && argv[i][0] != '\0' && argv[i][0] != '-') {
            paths.emplace_back(argv[i]);
        }
    }
    return paths;
}

}  // namespace

int main(int argc, char** argv) {
    // 1. Load saved user language into embedded i18n table (zero external files!)
    ege::I18n::instance().setLanguage(AppSettings::instance().language());

    // 2. Boot Gauderio UI Kit with GPU SDF Renderer (D3D11 on Windows)
    const std::string savedTheme = AppSettings::instance().theme();
    const bool startDark = (savedTheme == "dark") ||
                           (savedTheme == "system" && guik::Platform::systemPrefersDark());

    guik::ApplicationContext app({
        .initial_theme = startDark ? guik::ThemePreset::DarkStudio
                                   : guik::ThemePreset::LightDaylight,
        .headless = false,
    });
    app.theme().setAccentColor(guik::Color::fromHex(ege::ui::kBrandAccentHex));
    if (const std::string savedApp = AppSettings::instance().appearanceJson(); !savedApp.empty()) {
        app.theme().fromJson(savedApp);
        app.theme().setAccentColor(guik::Color::fromHex(ege::ui::kBrandAccentHex));
        app.theme().setPreset(
            startDark ? guik::ThemePreset::DarkStudio : guik::ThemePreset::LightDaylight, false);
    }
    app.setRenderer(guik::createDefaultRenderer(false));

    // 3. Wire C++20 AppController + MainWindow
    ege::GuikUiDispatcher dispatcher(app);
    AppController controller(&dispatcher);
    ege::MainWindow mainWindow(app, controller, false);

    // 4. Open any files/folders passed on the command line (e.g. "Open with...")
    const auto cliPaths = collectCliPaths(argc, argv);
    if (!cliPaths.empty()) {
        controller.openPaths(cliPaths);
    }

    return app.run();
}
