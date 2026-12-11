#include <catch2/catch_all.hpp>

#include <SDL3/SDL_scancode.h>
#include <guik/guik.hpp>
#include <thread>

#include "common/I18n.h"
#include "common/PlatformPaths.h"
#include "core/AppSettings.h"
#include "ui/AppController.h"
#include "ui/UiDispatcher.h"
#include "ui/views/MainWindow.h"
#include "test_helpers.h"

TEST_CASE("MainWindow renders cleanly offscreen in Dark & Light themes and meets WCAG AA+ contrast", "[ui][wcag]") {
    ege_test::TempDir cfgDir;
    ege::setAppLocalDataDirOverride(cfgDir.path);
    AppSettings::instance().reload();
    AppSettings::instance().setLanguage("pt_BR");
    ege::I18n::instance().setLanguage("pt_BR");

    guik::ApplicationContext app({
        .initial_theme = guik::ThemePreset::DarkStudio,
        .headless = true,
    });
    auto offscreen = std::make_unique<guik::OffscreenSdfRenderer>();
    auto* offPtr = offscreen.get();
    app.setRenderer(std::move(offscreen));

    ege::GuikUiDispatcher dispatcher(app);
    AppController ctrl(&dispatcher);
    ege::MainWindow mainWin(app, ctrl, /*headlessOffscreen=*/true);

    // 1. Verify WCAG 2.1 AA+ contrast ratios on active theme tokens
    const auto checkWcag = [](const guik::ThemeTokens& t) {
        CHECK(guik::Color::contrastRatio(t.color.text.primary, t.color.bg.canvas) >= 4.5f);
        CHECK(guik::Color::contrastRatio(t.color.text.primary, t.color.bg.surface) >= 4.5f);
        CHECK(guik::Color::contrastRatio(t.color.accent.on_primary, t.color.accent.primary) >= 4.5f);
        CHECK(guik::Color::contrastRatio(t.color.status.on_danger, t.color.status.danger) >= 4.5f);
    };

    // Dark Studio EmptyDropView frame
    checkWcag(app.tokens());
    const auto statsDark = mainWin.window()->renderFrame(*offPtr, app.tokens());
    CHECK(statsDark.glyph_quads > 20);
    CHECK(statsDark.sdf_primitives > 5);

    // [ID-02]: Verify FontManager shapes and rasterizes arrow/symbol glyphs (→, ↑, ↓, ★) in UiSans
    {
        guik::FontManager fm;
        REQUIRE(fm.initialize());
        const auto run = fm.shapeText("Before → After ↑ ↓ ★", guik::FontFamilyKind::UiSans, 14.0f, 500);
        REQUIRE(run.glyphs.size() >= 18);
        int nonZeroBitmaps = 0;
        for (const auto& sg : run.glyphs) {
            CHECK(sg.glyph_id != 0);
            if (const auto* ag = fm.getOrRasterizeGlyphByFace(sg.face_idx, 14, sg.glyph_id)) {
                if (ag->width > 0 && ag->height > 0) ++nonZeroBitmaps;
            }
        }
        CHECK(nonZeroBitmaps == 15); // All 15 non-space characters including →, ↑, ↓, ★ rasterized!
    }

    // [ID-12]: Verify WorkspaceSwitcher is always visible even in empty state
    {
        auto* sw = mainWin.window()->titleBar()->workspaceSwitcher();
        REQUIRE(sw != nullptr);
        CHECK(sw->visible());
        REQUIRE(sw->workspaces().size() == 4);
        CHECK(sw->workspaces()[0].enabled);
        CHECK_FALSE(sw->workspaces()[1].enabled);
    }

    // [ID-17]: Verify pt-BR translations and plural agreement
    CHECK(ege::tr("OptionsColumn", "File details") == "Detalhes do arquivo");
    CHECK(ege::tr("OptionsColumn", "Date & time") == "Data e hora");
    CHECK(ege::tr("SettingsDialog", "System") == "Sistema");
    CHECK(ege::trn("ExportWorkspace", "%n will write", 1) == "1 será gravado");
    CHECK(ege::trn("ExportWorkspace", "%n will write", 4) == "4 serão gravados");

    // [ID-19]: Verify InputStepper with min=1, step=5 snaps 30 to 30 (never 31)
    {
        guik::InputStepper stepper(&app);
        stepper.setRange(1.0, 1440.0, 5.0);
        stepper.setValue(30.0, false);
        CHECK(stepper.value() == Catch::Approx(30.0));
    }

    // Switch to Light Daylight live with animated OKLab theme fade + toggle MapView
    ctrl.setTheme("light");
    CHECK(app.theme().isMorphing());
    for (int i = 0; i < 20; ++i) app.pumpOnce(16.0f);
    CHECK_FALSE(app.theme().isMorphing());
    CHECK_FALSE(app.tokens().is_dark);
    CHECK(app.tokens().color.accent.primary.b > 0.80f); // Brand cobalt preserved across theme fade!
    ctrl.setMapVisible(true);
    checkWcag(app.tokens());
    const auto statsLight = mainWin.window()->renderFrame(*offPtr, app.tokens());
    CHECK(statsLight.glyph_quads > 20);

    // Switch language live to English
    ctrl.setLanguage("en");
    CHECK(ege::I18n::instance().activeLanguage() == "en-US");
    const auto statsEn = mainWin.window()->renderFrame(*offPtr, app.tokens());
    CHECK(statsEn.glyph_quads > 20);

    // Clicking TitleBar brand title opens built-in Splash-aesthetic AboutDialog!
    const auto brandRect = mainWin.window()->titleBar()->brandRect();
    CHECK_FALSE(mainWin.window()->titleBar()->isPointInDragRegion(brandRect.center()));
    {
        guik::PointerEvent dn{};
        dn.kind = guik::PointerEventKind::Down;
        dn.button = guik::PointerButton::Left;
        dn.pos = brandRect.center();
        mainWin.window()->eventRouter().dispatchPointer(mainWin.window()->rootWidget(), dn);
        guik::PointerEvent up{};
        up.kind = guik::PointerEventKind::Up;
        up.button = guik::PointerButton::Left;
        up.pos = brandRect.center();
        mainWin.window()->eventRouter().dispatchPointer(mainWin.window()->rootWidget(), up);
    }
    REQUIRE(mainWin.shell() != nullptr);
    REQUIRE(mainWin.shell()->aboutDialog()->isOpen());
    const auto statsAbout = mainWin.window()->renderFrame(*offPtr, app.tokens());
    CHECK(statsAbout.glyph_quads > statsEn.glyph_quads);
    // [ID-16]: Verify Escape key closes AboutDialog via EventRouter::dispatchKey
    {
        guik::KeyEvent esc{};
        esc.pressed = true;
        esc.scancode = SDL_SCANCODE_ESCAPE;
        CHECK(mainWin.window()->eventRouter().dispatchKey(mainWin.window()->rootWidget(), esc));
    }
    CHECK_FALSE(mainWin.shell()->aboutDialog()->isOpen());
    for (int i = 0; i < 20; ++i) app.pumpOnce(16.0f);
    CHECK_FALSE(mainWin.shell()->aboutDialog()->visible());

    // Open Settings modal via TitleBar gear action and verify centered full-window overlay layout + Language DropdownList
    mainWin.window()->titleBar()->onActionClick.emit("settings");
    const auto statsDlg = mainWin.window()->renderFrame(*offPtr, app.tokens());
    CHECK(statsDlg.glyph_quads > statsEn.glyph_quads);
    guik::Dialog* openDlg = nullptr;
    for (const auto& c : mainWin.window()->rootWidget()->children()) {
        if (auto* d = dynamic_cast<guik::Dialog*>(c.get()); d && d->isOpen()) {
            openDlg = d;
            break;
        }
    }
    REQUIRE(openDlg != nullptr);
    CHECK(openDlg->bounds().w == Catch::Approx(1280.0f));
    CHECK(openDlg->bounds().h == Catch::Approx(800.0f));
    CHECK(openDlg->bodyHost()->bounds().x > 300.0f);
    CHECK(openDlg->bodyHost()->bounds().y > 150.0f);
    REQUIRE(openDlg->bodyHost()->children().size() >= 6);
    guik::DropdownList* langDrop = nullptr;
    float prevBottom = 0.0f;
    for (const auto& child : openDlg->bodyHost()->children()) {
        if (!child->visible()) continue;
        if (auto* dd = dynamic_cast<guik::DropdownList*>(child.get())) langDrop = dd;
        CHECK(child->bounds().y >= prevBottom - 0.5f);
        prevBottom = child->bounds().bottom();
    }
    REQUIRE(langDrop != nullptr);
    CHECK(langDrop->selectedText() == "English");
    // [ID-16]: Verify Escape key closes Settings Dialog via EventRouter::dispatchKey
    {
        guik::KeyEvent esc{};
        esc.pressed = true;
        esc.scancode = SDL_SCANCODE_ESCAPE;
        CHECK(mainWin.window()->eventRouter().dispatchKey(mainWin.window()->rootWidget(), esc));
    }
    CHECK_FALSE(openDlg->isOpen());
    for (int i = 0; i < 20; ++i) app.pumpOnce(16.0f);

    // Open TitleBar "File" DropdownMenu and verify hover-switching to "Edit"
    mainWin.window()->titleBar()->onMenuClick.emit(0, "File");
    mainWin.window()->renderFrame(*offPtr, app.tokens());
    auto* openMenu = mainWin.shell()->topMenu();
    REQUIRE(openMenu != nullptr);
    REQUIRE(openMenu->isOpen());
    CHECK(openMenu->items().size() >= 8);
    CHECK(openMenu->menuRect().y >= 36.0f);

    guik::PointerEvent hoverEdit{};
    hoverEdit.kind = guik::PointerEventKind::Move;
    hoverEdit.pos = mainWin.window()->titleBar()->menuItemRect(1).center();
    mainWin.window()->eventRouter().dispatchPointer(mainWin.window()->rootWidget(), hoverEdit);
    CHECK(mainWin.shell()->activeMenuIndex() == 1);
    openMenu->close();
    for (int i = 0; i < 20; ++i) app.pumpOnce(16.0f);
    CHECK(app.computePowerState() == guik::LoopPowerState::Sleeping);

    // Load a file so all 4 workspaces become enabled, then switch across Gallery -> Map -> Watermark -> Export
    ege_test::TempDir mediaDir;
    const std::string p1 = mediaDir.filePath("DSC_0001_PortoAlegre.jpg");
    REQUIRE(ege_test::writeBlankJpeg(p1));
    ctrl.openPaths({mediaDir.path});
    for (int i = 0; i < 400 && (!ctrl.hasFiles() || ctrl.loading()); ++i) {
        app.pumpOnce(16.0f);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    REQUIRE(ctrl.hasFiles());
    for (const char* wsId : {"gallery", "map", "watermark", "export"}) {
        mainWin.setActiveWorkspace(wsId);
        CHECK(mainWin.activeWorkspaceId() == wsId);
        const auto st = mainWin.window()->renderFrame(*offPtr, app.tokens());
        CHECK(st.glyph_quads > 10);
    }

    ege::setAppLocalDataDirOverride({});
}
