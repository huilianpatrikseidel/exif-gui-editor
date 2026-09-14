# Technical Guide and Architecture of the Modern Installer (Inno Setup)

This directory contains a complete, modular, and decoupled Windows installer and uninstaller solution built upon **Inno Setup 7 (Modern Wizard)**. It features a visual design inspired by **Windows 11 Fluent Dark UI** with a dark dual-pane layout, dynamic runtime font loading, automatic operating system language detection, and intelligent lifecycle management (clean install, update, maintenance/repair, downgrade, and uninstallation).

The project was intentionally designed in a modular manner to allow **direct and immediate reuse across any other software project**.

---

## 1. Architecture Overview and File Structure

The installer is divided into 9 Pascal Script modules (`.iss`) and a visual assets directory (`assets/`), separating business logic, visual interface, design tokens, and native Win32 calls with strong decoupling:

```
installer/
├── README.md                      <- This technical architecture and reuse guide
├── installer.iss                  <- Main entry point: [Setup], [Files], [Languages], master flow
├── installer_constants.iss        <- Design tokens (BGR hex colors, dimensions, metrics, and APP_NAME_STR)
├── installer_utils.iss            <- Win32 calls (GDI, DWM, Registry, process detection, and private fonts)
├── installer_components.iss       <- Visual components (Fluent buttons, bordered cards, modal base factories)
├── installer_dialogs.iss          <- Dark modal dialogs (exit, app running, downgrade, uninstall)
├── installer_language_dialog.iss  <- Dedicated modal dialog for language selection and relaunch
├── installer_pages.iss            <- Individual and modular construction of each wizard page
├── installer_ui.iss               <- UI orchestrator, dynamic headers, navigation sidebar, and timers
├── installer_uninstaller_ui.iss   <- Integrated uninstaller interface and cleanup logic
└── assets/
    ├── LICENSE.rtf                <- Software license agreement terms
    ├── installer_banner.bmp       <- Vertical atmospheric banner for sidebar (224x540)
    ├── app_icon_sidebar_64.bmp    <- Application logo icon for sidebar
    ├── app_icon_modal_48.bmp      <- Application logo icon for modals
    └── fonts/
        ├── NotoSans-Regular.ttf   <- Dynamically loaded Noto Sans font
        ├── NotoSans-Bold.ttf
        └── NotoSans-SemiBold.ttf
```

---

## 2. Module Responsibilities

### 1. `installer.iss` (Main Entry Point)
- Defines Inno Setup compiler directives (`AppName`, `AppVersion`, `AppPublisher`, `DefaultDirName`, `Compression=lzma2/ultra64`, etc.).
- Manages file packaging (`[Files]`), including the deploy directory and assets with the `dontcopy` flag.
- Declares supported languages (`brazilianportuguese` and `english`) and overrides the `[Messages]` table to eliminate legacy strings (e.g., `StatusExtractFiles`).
- Implements `InitializeSetup`, `InitializeWizard`, `ShouldSkipPage`, `CurPageChanged`, `CurStepChanged`, and `CancelButtonClick`.

### 2. `installer_constants.iss` (Design Tokens and Central Parameterization)
- **`APP_NAME_STR`**: Constant containing the commercial name of the application, used across all screens, dialogs, shortcuts, and logs.
- **Dimensions**: Window width (860px), height (540px), sidebar width (224px).
- **Colors (Delphi BGR Hex format `$BBGGRR`)**:
  - `COLOR_CANVAS_BG`: `#1E1E1E` (main dark background).
  - `COLOR_SIDEBAR_BG`: `#121212` (deep dark sidebar).
  - `COLOR_PRIMARY_BLUE`: `#0078D4` (Fluent blue accent for primary buttons and active selections).
  - `COLOR_CARD_SURFACE` and `COLOR_CARD_BORDER`: subtle card surfaces and contrasting borders.
- **Typography**: `FONT_FAMILY = 'Noto Sans'`.

### 3. `installer_utils.iss` (Win32 API Integration and Operating System Services)
- **GDI and DWM**: Native rounded corners via `CreateRoundRectRgn` / `SetWindowRgn` and Windows 11 immersive dark mode activation (`DwmSetWindowAttribute`).
- **Private Fonts**: `LoadPrivateFonts` and `UnloadPrivateFonts` invoke `AddFontResourceExW` with `FR_PRIVATE` to load `Noto Sans` fonts at runtime without installing them onto the user's operating system.
- **Running Process Detection**: Locates running executables via `CreateToolhelp32Snapshot` to prevent overwriting locked files.
- **Windows Registry**: Locates existing installations, reads installed version numbers, and determines the installation mode:
  - `INSTALL_MODE_FRESH`: First-time clean installation.
  - `INSTALL_MODE_UPDATE`: Newer version detected.
  - `INSTALL_MODE_REINSTALL`: Identical version detected (Maintenance Mode).
  - `INSTALL_MODE_DOWNGRADE`: Installer version is older than the installed version.

### 4. `installer_components.iss` (Fluent Visual Component Library)
- `CreateFluentButton`: Modern button with rounded corners, hover states, and styled text.
- `CreateFluentCard`: Card panel with outer stroke border and inner surface with configurable corner radii.
- `CreateFluentActionCard`: Interactive action card for the Maintenance page with native high-fidelity Fluent UI vector icons (`Segoe Fluent Icons` / `Segoe MDL2 Assets`), 100% transparent (no black bitmap borders), vertically centered title and subtitle, active selection border (`#0078D4`), and subtle tinted background.
- `CreateFluentProgressBar`: Modern progress bar (dark track + blue accent fill) replacing the classic green Windows progress bar.
- `CreateFluentCaptionButtons`: Styled minimize and close buttons in the top window titlebar.
- `CreateFluentModalBase`: Standardized factory creating Fluent Dark modal windows with 1px border and rounded corners.
- `AttachModalKeyHandlers`: Injects native keyboard shortcuts (`Enter` for Default/Confirm and `Esc` for Cancel/Close) into modal forms.

### 5. `installer_pages.iss` (Wizard Page Construction)
- **Page 1 (Welcome / Maintenance / Update)**:
  - Decomposed into single-responsibility sub-procedures:
    - `BuildFreshWelcomeView`: Clean traditional layout with recommendation and navigation guidance.
    - `BuildMaintenanceView`: Interactive cards for **Repair Installation** and **Uninstall Application**.
    - `BuildUpdateView`: Version comparison summary between installed version and new installer version.
- **Page 2 (Software License)**: RTF agreement presentation with custom radio buttons.
- **Page 3 (Options / Directory / Tasks)**: Destination directory selection and Desktop shortcuts.
- **Page 4 (Installing)**: Custom labels with contextual installation stages and dark progress bar.
- **Page 5 (Finished)**: Dedicated high-contrast pure white checkbox to launch the application upon clicking Finish.

### 6. `installer_dialogs.iss` (Dark Modal Dialogs)
- **Application Running Warning (`ShowAppRunningModal`)**: Dark modal dialog prompting the user to close the app, with retry or cancel options.
- **Downgrade Warning (`ShowDowngradeConfirmModal`)**: Explicit alert with proceed or abort options.
- **Exit Confirmation (`ShowExitConfirmModal`)**: Dark modal replacing default Windows white message boxes.
- **Uninstall Confirmation (`ShowUninstallConfirmModal`)**: Modal dialog with option to purge leftover user configurations.
- All modals reuse `CreateFluentModalBase` and `AttachModalKeyHandlers`, ensuring visual consistency and clean code.

### 7. `installer_language_dialog.iss` (Dedicated Language Module)
- **Language Selection (`ShowLanguagePickerModal`)**:
  - Detects native Windows UI language via `GetUserDefaultUILanguage`.
  - Displays clean cards without bilingual slash labels (*Português* and *English*).
  - If the user selects a language different from the active one, transparently relaunches the installer passing `/LANG=...`.

### 8. `installer_ui.iss` (Master UI Orchestrator)
- Constructs the borderless window and mounts the continuous 224x540 navigation sidebar banner.
- `SetPageHeader`: Dynamically updates page titles and subtitles based on the active language and installation mode.
- `GetActiveStageIndex`: Centrally maps active stage numbers according to total stage count (4 or 5).
- `UpdateSidebarStages`: Positions the **Active Stage Pill** (`ActiveStepPanel`) over the current step.
- **Elimination of "Extracting files..."**: Hides legacy `StatusLabel` and `FileNameLabel` controls and runs a 40ms timer calculating percentage (`(Position * 100) / Max`) across 4 contextual phases:
  - 0% - 30%: System runtime and dependencies.
  - 30% - 65%: Core engines and libraries.
  - 65% - 85%: Application binaries.
  - 85% - 100%: Shortcuts and registry finalization.

### 9. `installer_uninstaller_ui.iss` (Integrated Uninstaller)
- Dark modal with checkbox asking if the user wants to remove user configurations and history cache.
- Silent execution without legacy white Windows dialogs.

---

## 3. Step-by-Step Guide for Reusing in Another Project

To adapt this installer for any other application, follow this checklist:

### Step 1: Update the Software Name
Open [`installer_constants.iss`](file:///d:/Development/projects/ExifGuiEditor/installer/installer_constants.iss) and change:
```pascal
const
  APP_NAME_STR = 'Your Software Name';
```

### Step 2: Update Identifiers and Directories in `installer.iss`
Open [`installer.iss`](file:///d:/Development/projects/ExifGuiEditor/installer/installer.iss) and configure:
1. **AppId**: Generate a new unique GUID (press `Ctrl+Shift+G` in Inno Setup IDE):
   ```inno
   AppId={{YOUR-NEW-GUID-HERE}}
   ```
2. **AppPublisher and Directories**:
   ```inno
   AppName=Your Software Name
   AppPublisher=Your Company / Your Name
   DefaultDirName={commonpf}\Your Company\Your Software Name
   OutputBaseFilename=YourSoftware_Setup
   ```
3. **File Source (`[Files]`)**:
   Point to your build output directory (e.g., `..\bin\Release\*` or `..\Deploy\*`):
   ```inno
   Source: "..\Path\To\Deploy\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
   ```
4. **Icons and Shortcuts**:
   Replace the main `.ico` icon and reference your application executable in `[Icons]`.

### Step 3: Replace or Adjust Visual Assets (`installer/assets/`)
1. **`installer_banner.bmp`**: Vertical sidebar banner. Ideal dimensions: **224 x 540 pixels** (BMP format, or 24-bit PNG converted to BMP).
2. **`app_icon_sidebar_64.bmp`** and **`app_icon_modal_48.bmp`**: Application logo icons.
3. **`LICENSE.rtf`**: License agreement text for your application.
4. **Native Vector Iconography**: The maintenance screen icons utilize native high-fidelity Windows vector glyphs (`Segoe Fluent Icons` with fallback to `Segoe MDL2 Assets`), guaranteeing perfect transparency without external bitmaps.

### Step 4: Adjust Progress Bar Stage Descriptions
In [`installer_ui.iss`](file:///d:/Development/projects/ExifGuiEditor/installer/installer_ui.iss), inside the `OnHoverTimerTick` routine, customize the 0% to 100% stage descriptions according to your application's architecture (e.g., customize the labels to match your application components and runtime dependencies).

---

## 4. Intelligent Update and License Rules

- **Clean Installation**: Presents all 5 complete steps (*1. Welcome*, *2. License*, *3. Options*, *4. Installing*, *5. Finished*).
- **Update (`INSTALL_MODE_UPDATE`) or Maintenance (`INSTALL_MODE_REINSTALL`)**:
  - The `ShouldSkipPage(wpLicense)` function automatically detects that the license was previously accepted on the system.
  - The `wpLicense` page is **transparently skipped**, marking acceptance internally.
  - The stage sidebar dynamically adapts to **4 clean stages**:
    - **1. Update** (or **1. Maintenance**)
    - **2. Options**
    - **3. Installing**
    - **4. Finished**
  - The active visual pill indicator synchronizes seamlessly from stages 1 through 4.

---

## 5. How to Compile the Installer

To compile via PowerShell:
```powershell
& "C:\Program Files\Inno Setup 7\ISCC.exe" "installer\installer.iss"
```

The resulting executable with ultra-solid LZMA2 compression will be generated in `dist/`.
