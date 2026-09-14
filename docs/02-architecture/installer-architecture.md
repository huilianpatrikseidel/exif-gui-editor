# Installer Architecture and Reuse Guide (Inno Setup)

The **EXIF GUI Editor** installer was built on a high-level, decoupled modular architecture based on **Windows 11 Fluent Dark UI** visual standards and a professional dual-pane sidebar layout.

Comprehensive technical documentation, file breakdown, and step-by-step portability and reuse instructions for any other software project are centralized in:

👉 **[`installer/README.md`](../../installer/README.md)**

---

## Architectural Highlights

1. **Layer Separation**:
   - `installer_constants.iss`: Design tokens (BGR palette, metrics, and application name via `APP_NAME_STR`).
   - `installer_utils.iss`: Win32 interop (GDI, DWM dark mode, registry, process detection, and private Noto Sans fonts).
   - `installer_components.iss`: Reusable visual primitives (buttons with hover states, cards with selection borders, dark progress bar, modal base factories).
   - `installer_pages.iss`: Structure of each wizard page (traditional welcome, maintenance, options, installing, and completion).
   - `installer_dialogs.iss`: Dark modal dialogs (exit confirmation, running app warning, downgrade alert, uninstall confirmation).
   - `installer_language_dialog.iss`: Dedicated modal dialog for language selection and relaunching.
   - `installer_ui.iss`: Master UI orchestrator, navigation sidebar, dynamic headers, and installation progress timers.
   - `installer_uninstaller_ui.iss`: Integrated uninstaller UI and cleanup logic.

2. **Intelligent Update and Maintenance Flow**:
   - Automatic detection of existing installations via Windows Registry.
   - In **Update** (`INSTALL_MODE_UPDATE`) and **Maintenance/Repair** (`INSTALL_MODE_REINSTALL`) scenarios, the License step is automatically skipped (`ShouldSkipPage`), marking acceptance internally to eliminate user friction.
   - The stage sidebar dynamically adapts to 4 clean phases (*1. Update/Maintenance*, *2. Options*, *3. Installing*, *4. Complete*).

3. **High-Contrast Action Cards**:
   - Structure with accent blue selection border (`#0078D4`) and subtle tinted background.
   - Native high-fidelity Fluent UI vector icons (`Segoe Fluent Icons` / `Segoe MDL2 Assets`) with full native transparency (no black bitmap artifacts).
   - Precise vertical centering of title, subtitle, and icon blocks inside the card.
