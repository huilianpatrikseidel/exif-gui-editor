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

  // Standard Button Metrics (Windows 11 Fluent Spec: 36px height)
  UI_BTN_WIDTH           = 125;
  UI_BTN_HEIGHT          = 36;
  UI_BTN_RADIUS          = 6;

  // Color Palette (Delphi BGR Hex: $BBGGRR)
  // Backgrounds
  COLOR_CANVAS_BG        = $1E1E1E; // #1E1E1E - Fluent Canvas Dark
  COLOR_SIDEBAR_BG       = $121212; // #121212 - Deep Dark Sidebar
  COLOR_STAGE_ACTIVE_BG  = $2D2D2D; // #2D2D2D - Refined Fluent Item Selection Surface
  COLOR_STAGE_PILL_BG    = $493516; // #163549 - Refined oceanic dark teal pill surface
  COLOR_STAGE_INACTIVE_TXT  = $B8A488; // #88A4B8 - Soft luminous frosted slate-cyan for inactive steps
  COLOR_STAGE_COMPLETED_TXT = $E8D0B0; // #B0D0E8 - Luminous light frosted cyan for completed steps
  COLOR_TITLEBAR_BG      = $121212; // #121212 - Seamless Titlebar
  COLOR_CARD_SURFACE     = $282828; // #282828 - Fluent Card Surface
  COLOR_CARD_BORDER      = $383838; // #383838 - Fluent Subtle Border
  COLOR_WINDOW_BORDER    = $2D2D2D; // #2D2D2D - 1px Window Perimeter Stroke
  COLOR_DIVIDER          = $282828; // #282828 - Subtle Separator Line
  COLOR_INPUT_BG         = $2B2B2B; // #2B2B2B - High-Contrast Input Field Background
  COLOR_INPUT_BORDER     = $444444; // #444444 - Fluent Input Field Perimeter Border
  COLOR_BTN_DISABLED     = $282828; // #282828 - Disabled Button Background
  COLOR_TEXT_DISABLED    = $585858; // #585858 - Disabled Text Color

  // Windows Desktop Window Manager (DWM) Modern Framing Tokens
  DWMWA_USE_IMMERSIVE_DARK_MODE   = 20;
  DWMWA_WINDOW_CORNER_PREFERENCE  = 33;
  DWMWCP_ROUND                    = 2; // Windows 11 Rounded Corners


  // Interactive Accent Colors
  COLOR_PRIMARY_BLUE     = $D47800; // #0078D4 - Windows 11 Fluent Blue
  COLOR_PRIMARY_HOVER    = $E88A1E; // #1E8AE8 - Fluent Blue Hover State
  COLOR_SEC_BTN          = $2D2D2D; // #2D2D2D - Secondary Button Surface
  COLOR_SEC_HOVER        = $3D3D3D; // #3D3D3D - Secondary Button Hover State
  COLOR_CLOSE_HOVER      = $2323C4; // #C42323 - Red Fluent Close Button Hover
  COLOR_MIN_HOVER        = $2D2D2D; // #2D2D2D - Titlebar Minimize Hover

  // Semantic Notification Badges
  COLOR_BADGE_UPDATE_BG  = $3A2510; // Dark Blue/Teal banner tint
  COLOR_BADGE_UPDATE_TXT = $FFB347; // Fluent Cyan/Light Blue text
  COLOR_BADGE_WARN_BG    = $14283D; // Dark Orange/Amber banner tint
  COLOR_BADGE_WARN_TXT   = $3694FF; // Fluent Amber/Orange warning text

  // Typography Palette
  COLOR_TEXT_PRIMARY     = $FFFFFF; // Pure White (Titles, active controls)
  COLOR_TEXT_SECONDARY   = $B8B8B8; // Fluent Subtitle / Descriptive text
  COLOR_TEXT_MUTED       = $686868; // Inactive / Disabled text
  COLOR_BRAND_SUBTITLE   = $EBD2A0; // #A0D2EB - Luminous frosted cyan/sky blue for brand subtitle
  COLOR_CARD_ACTIVE_BG   = $2D2822; // #22282D - Refined active card background tint
  COLOR_GLYPH_ACTIVE     = $FFCD60; // #60CDFF - Windows 11 Fluent Light Accent
  GLYPH_REPAIR           = $E90F;   // Segoe Fluent Icons / Segoe MDL2 Assets Wrench
  GLYPH_UNINSTALL        = $E74D;   // Segoe Fluent Icons / Segoe MDL2 Assets Trash Can
  FONT_FAMILY            = 'Noto Sans';

  // Application Identity & Registry Keys
  APP_NAME_STR           = 'EXIF GUI Editor';
  APP_ID_STR             = '{7C3E1F4A-2B58-4D0E-9A61-5E8C7B2D93F1}';
  UNINSTALL_KEY_PATH     = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{7C3E1F4A-2B58-4D0E-9A61-5E8C7B2D93F1}_is1';
  APP_REG_KEY_PATH       = 'Software\HPS Softwares\EXIF GUI Editor';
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
