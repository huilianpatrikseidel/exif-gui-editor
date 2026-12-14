// ==============================================================================
// EXIF GUI Editor - Design Tokens & Centralized Constants
// ==============================================================================

const
  // Window Dimensions (Fluent Wide 860x540)
  UI_WINDOW_WIDTH        = 860;
  UI_WINDOW_HEIGHT       = 540;
  UI_SIDEBAR_WIDTH       = 224;
  UI_TITLEBAR_HEIGHT     = 38;
  UI_BORDER_STROKE_WIDTH = 1;

  // Standard Button Metrics (36px height)
  UI_BTN_WIDTH           = 125;
  UI_BTN_HEIGHT          = 36;
  UI_BTN_RADIUS          = 6;

  // Gauderio UI Kit DarkStudio Tokens + App Accent (#2B64EB), Typography & Live Shader RGBs
#include "installer_guik_tokens.iss"

  // Windows Desktop Window Manager (DWM) Modern Framing Tokens
  DWMWA_USE_IMMERSIVE_DARK_MODE   = 20;
  DWMWA_WINDOW_CORNER_PREFERENCE  = 33;
  DWMWCP_ROUND                    = 2; // Windows 11 Rounded Corners

  // Fluent Icon Glyphs
  GLYPH_REPAIR           = $E90F;   // Segoe Fluent Icons / Segoe MDL2 Assets Wrench
  GLYPH_UNINSTALL        = $E74D;   // Segoe Fluent Icons / Segoe MDL2 Assets Trash Can

  // Application Identity & Registry Keys
  APP_NAME_STR           = 'EXIF GUI Editor';
  APP_ID_STR             = '{7C3E1F4A-2B58-4D0E-9A61-5E8C7B2D93F1}';
  UNINSTALL_KEY_PATH     = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{7C3E1F4A-2B58-4D0E-9A61-5E8C7B2D93F1}_is1';
  APP_REG_KEY_PATH       = 'Software\EXIF GUI Editor';
  REG_VAL_LANGUAGE       = 'InstallerLanguage';
  REG_VAL_SHORTCUT       = 'CreateDesktopShortcut';

  // Installation Flow Classification
  INSTALL_MODE_FRESH     = 0; // Fresh clean install
  INSTALL_MODE_UPDATE    = 1; // Existing version is older: Upgrade
  INSTALL_MODE_REINSTALL = 2; // Same version already present: Reinstall/Repair
  INSTALL_MODE_DOWNGRADE = 3; // Existing version is newer: Downgrade Warning

  // Maintenance Sub-Action (for Same Version Reinstall/Repair)
  MAINTENANCE_ACTION_REPAIR    = 0;
  MAINTENANCE_ACTION_UNINSTALL = 1;

  // Win32 Message Constants
  WM_NCHITTEST           = 132;   // $0084
  WM_SYSCOMMAND          = 274;   // $0112
  SC_MINIMIZE            = 61472; // $F020
  BM_CLICK               = 245;   // $00F5
  HTCAPTION              = 2;
  HTCLIENT               = 1;
  GWL_WNDPROC            = -4;
