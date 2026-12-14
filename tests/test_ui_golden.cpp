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
    mainWin.setActiveWorkspace("map");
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

    // Load files so all 4 workspaces become enabled, then switch across Gallery -> Map -> Watermark -> Export
    ege_test::TempDir mediaDir;
    const std::string p1 = mediaDir.filePath("DSC_0001_PortoAlegre.jpg");
    const std::string p2 = mediaDir.filePath("DSC_0002_SantaMaria.jpg");
    REQUIRE(ege_test::writeBlankJpeg(p1));
    REQUIRE(ege_test::writeBlankJpeg(p2));
    ctrl.openPaths({mediaDir.path});
    for (int i = 0; i < 400 && (!ctrl.hasFiles() || ctrl.loading()); ++i) {
        app.pumpOnce(16.0f);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    REQUIRE(ctrl.hasFiles());
    REQUIRE(ctrl.selectedFileCount() == 0);

    // Selecting 1 file scopes edits ONLY to that file (plannedChangeCount == 1 out of 2)
    const uint64_t f0 = ctrl.fileModel()->tileAtVisibleRow(0).id;
    const uint64_t f1 = ctrl.fileModel()->tileAtVisibleRow(1).id;
    ctrl.setSelectedFileId(f0);
    ctrl.setDateMode(DateChange::Mode::Absolute);
    ctrl.setDateAbsolute(ege::Date(2026, 12, 13), ege::Time(12, 0, 0), true, true);
    CHECK(ctrl.fileModel()->plannedChangeCount() == 1);
    CHECK(ctrl.fileModel()->tileAtVisibleRow(0).willChange);
    CHECK_FALSE(ctrl.fileModel()->tileAtVisibleRow(1).willChange);
    ctrl.setSelectedFileId(f1);
    CHECK(ctrl.dateChange().mode == DateChange::Mode::None);
    ctrl.resetAllEdits();
    ctrl.clearFileSelection();

    for (const char* wsId : {"gallery", "map", "watermark", "export"}) {
        mainWin.setActiveWorkspace(wsId);
        CHECK(mainWin.activeWorkspaceId() == wsId);
        const auto st = mainWin.window()->renderFrame(*offPtr, app.tokens());
        CHECK(st.glyph_quads > 10);
    }

    // Verify Primary+A works in Map workspace (Filmstrip ThumbnailGrid) and synchronizes across workspaces
    mainWin.setActiveWorkspace("map");
    mainWin.window()->renderFrame(*offPtr, app.tokens());
    CHECK(app.shortcuts().dispatch(SDL_SCANCODE_A, guik::KeyMod::Primary, false));
    CHECK(ctrl.selectedFileCount() == 2);
    mainWin.window()->renderFrame(*offPtr, app.tokens());
    ctrl.clearFileSelection();
    CHECK(ctrl.selectedFileCount() == 0);

    // Verify Edit menu Undo / Redo / Cascading History submenu & History batch jump + WorkflowPresetsDialog
    ctrl.setCopyright("© Menu Test");
    ctrl.setExifOrientation(6);
    mainWin.window()->titleBar()->onMenuClick.emit(1, "Edit");
    mainWin.window()->renderFrame(*offPtr, app.tokens());
    auto* editMenu = mainWin.shell()->topMenu();
    REQUIRE(editMenu != nullptr);
    REQUIRE(editMenu->isOpen());
    bool foundHistory = false;
    for (const auto& item : editMenu->items()) {
        if (item.id == "history") {
            foundHistory = true;
            REQUIRE(item.submenu.size() >= 3);
            // Click "Initial state" (index 0) inside submenu to undo everything in one step
            REQUIRE(item.submenu[0].action);
            item.submenu[0].action();
        }
    }
    CHECK(foundHistory);
    CHECK(ctrl.copyright().empty());
    CHECK(ctrl.exifOrientation() == 0);
    editMenu->close();
    for (int i = 0; i < 20; ++i) app.pumpOnce(16.0f);

    // Trigger WorkflowPresetsDialog via Edit menu item action and verify it opens & renders cleanly
    mainWin.window()->titleBar()->onMenuClick.emit(1, "Edit");
    mainWin.window()->renderFrame(*offPtr, app.tokens());
    auto* editMenu2 = mainWin.shell()->topMenu();
    REQUIRE(editMenu2 != nullptr);
    for (const auto& item : editMenu2->items()) {
        if (item.id == "wf_presets" && item.action) {
            item.action();
            break;
        }
    }
    editMenu2->close();
    const auto statsWf = mainWin.window()->renderFrame(*offPtr, app.tokens());
    CHECK(statsWf.glyph_quads > 10);
    {
        guik::KeyEvent esc{};
        esc.pressed = true;
        esc.scancode = SDL_SCANCODE_ESCAPE;
        mainWin.window()->eventRouter().dispatchKey(mainWin.window()->rootWidget(), esc);
    }
    for (int i = 0; i < 20; ++i) app.pumpOnce(16.0f);

    // [ID-23]: Chrome bar heights & action footer height stay invariant when right inspector expands to show scrollbar,
    // and Gallery "Review & Export ->" button height matches Export "Export" button height.
    mainWin.setActiveWorkspace("gallery");
    mainWin.window()->renderFrame(*offPtr, app.tokens());
    auto findFirstButtonWithLabel = [](auto& self, const guik::Widget* node, std::string_view prefix) -> guik::Button* {
        if (!node || !node->visible()) return nullptr;
        for (const auto& c : node->children()) {
            if (!c->visible()) continue;
            if (auto* b = dynamic_cast<guik::Button*>(c.get())) {
                if (b->label().rfind(prefix, 0) == 0) return b;
            }
            if (auto* found = self(self, c.get(), prefix)) return found;
        }
        return nullptr;
    };
    auto collectExpandables = [](auto& self, const guik::Widget* node, std::vector<guik::CollapsibleSection*>& out) -> void {
        if (!node) return;
        for (const auto& c : node->children()) {
            if (auto* cs = dynamic_cast<guik::CollapsibleSection*>(c.get())) out.push_back(cs);
            self(self, c.get(), out);
        }
    };
    auto findStatusBar = [](auto& self, const guik::Widget* node) -> guik::StatusBar* {
        if (!node) return nullptr;
        for (const auto& c : node->children()) {
            if (auto* sb = dynamic_cast<guik::StatusBar*>(c.get())) return sb;
            if (auto* found = self(self, c.get())) return found;
        }
        return nullptr;
    };

    auto* statusBar = findStatusBar(findStatusBar, mainWin.window()->rootWidget());
    auto* reviewBtn = findFirstButtonWithLabel(findFirstButtonWithLabel, mainWin.window()->rootWidget(), "Review & Export");
    REQUIRE(statusBar != nullptr);
    REQUIRE(reviewBtn != nullptr);
    const float baseTitleH = mainWin.window()->titleBar()->bounds().h;
    const float baseStatusH = statusBar->bounds().h;
    const float baseReviewH = reviewBtn->bounds().h;
    const float baseReviewFooterH = reviewBtn->parent()->bounds().h;

    std::vector<guik::CollapsibleSection*> sections;
    collectExpandables(collectExpandables, mainWin.window()->rootWidget(), sections);
    REQUIRE(sections.size() >= 4);
    for (auto* s : sections) s->setExpanded(true, false);
    mainWin.window()->renderFrame(*offPtr, app.tokens());
    CHECK(mainWin.window()->titleBar()->bounds().h == Catch::Approx(baseTitleH));
    CHECK(statusBar->bounds().h == Catch::Approx(baseStatusH));
    CHECK(reviewBtn->bounds().h == Catch::Approx(baseReviewH));
    CHECK(reviewBtn->parent()->bounds().h == Catch::Approx(baseReviewFooterH));

    mainWin.setActiveWorkspace("export");
    mainWin.window()->renderFrame(*offPtr, app.tokens());
    auto* exportBtn = findFirstButtonWithLabel(findFirstButtonWithLabel, mainWin.window()->rootWidget(), "Export");
    REQUIRE(exportBtn != nullptr);
    CHECK(exportBtn->bounds().h == Catch::Approx(baseReviewH));
    CHECK(exportBtn->parent()->bounds().h == Catch::Approx(baseReviewFooterH));

    // Verify tabbed AboutDialog opens & navigates across About / Third-Party / Licenses
    auto* about = mainWin.shell()->aboutDialog();
    REQUIRE(about != nullptr);
    CHECK(about->info().version_text.rfind("v1.0.0.", 0) == 0);
    CHECK(about->info().subtitle == "Batch photos and videos Exif editor");
    CHECK(about->info().engine_tag.empty());
    CHECK(about->info().app_summary.empty());
    CHECK(!about->info().extra_info_rows.empty());
    CHECK(about->info().copyright_text == "© 2026 Huilian Patrik Seidel");
    CHECK(about->info().license_text == "GNU LGPL v3");
    CHECK(about->info().app_license_body.find("Huilian Patrik Seidel") != std::string::npos);
    CHECK(about->info().third_party.size() >= 5);
    about->open();
    for (int i = 0; i < 15; ++i) app.pumpOnce(16.0f);
    mainWin.window()->renderFrame(*offPtr, app.tokens());
    CHECK(about->activeTab() == 0);
    guik::KeyEvent right1{};
    right1.pressed = true;
    right1.scancode = SDL_SCANCODE_RIGHT;
    mainWin.window()->eventRouter().dispatchKey(mainWin.window()->rootWidget(), right1);
    CHECK(about->activeTab() == 1);
    mainWin.window()->renderFrame(*offPtr, app.tokens());
    guik::KeyEvent right2{};
    right2.pressed = true;
    right2.scancode = SDL_SCANCODE_RIGHT;
    mainWin.window()->eventRouter().dispatchKey(mainWin.window()->rootWidget(), right2);
    CHECK(about->activeTab() == 2);
    mainWin.window()->renderFrame(*offPtr, app.tokens());
    about->close();

    ege::setAppLocalDataDirOverride({});
}
