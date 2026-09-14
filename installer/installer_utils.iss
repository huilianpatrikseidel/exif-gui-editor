// ==============================================================================
// EXIF GUI Editor - Win32 APIs, System Detection & Version Logic
// ==============================================================================

const
  FR_PRIVATE = $10;

function CreateRoundRectRgn(X1, Y1, X2, Y2, X3, Y3: Integer): LongWord;
  external 'CreateRoundRectRgn@gdi32.dll stdcall';

function SetWindowRgn(hWnd: HWND; hRgn: LongWord; bRedraw: Boolean): Integer;
  external 'SetWindowRgn@user32.dll stdcall';

function AddFontResourceEx(lpszFilename: String; fl: DWORD; pdv: LongInt): Integer;
  external 'AddFontResourceExW@gdi32.dll stdcall';

function RemoveFontResourceEx(lpszFilename: String; fl: DWORD; pdv: LongInt): BOOL;
  external 'RemoveFontResourceExW@gdi32.dll stdcall';

function DwmSetWindowAttribute(hwnd: HWND; dwAttribute: DWORD; var pvAttribute: Integer; cbAttribute: DWORD): Integer;
  external 'DwmSetWindowAttribute@dwmapi.dll stdcall delayload';

procedure LoadPrivateFonts();
var
  FontPath: String;
begin
  try
    ExtractTemporaryFile('NotoSans-Regular.ttf');
    FontPath := ExpandConstant('{tmp}\NotoSans-Regular.ttf');
    if FileExists(FontPath) then
      AddFontResourceEx(FontPath, FR_PRIVATE, 0);
  except
  end;

  try
    ExtractTemporaryFile('NotoSans-Bold.ttf');
    FontPath := ExpandConstant('{tmp}\NotoSans-Bold.ttf');
    if FileExists(FontPath) then
      AddFontResourceEx(FontPath, FR_PRIVATE, 0);
  except
  end;

  try
    ExtractTemporaryFile('NotoSans-SemiBold.ttf');
    FontPath := ExpandConstant('{tmp}\NotoSans-SemiBold.ttf');
    if FileExists(FontPath) then
      AddFontResourceEx(FontPath, FR_PRIVATE, 0);
  except
  end;
end;

procedure UnloadPrivateFonts();
var
  FontPath: String;
begin
  try
    FontPath := ExpandConstant('{tmp}\NotoSans-Regular.ttf');
    if FileExists(FontPath) then
      RemoveFontResourceEx(FontPath, FR_PRIVATE, 0);

    FontPath := ExpandConstant('{tmp}\NotoSans-Bold.ttf');
    if FileExists(FontPath) then
      RemoveFontResourceEx(FontPath, FR_PRIVATE, 0);

    FontPath := ExpandConstant('{tmp}\NotoSans-SemiBold.ttf');
    if FileExists(FontPath) then
      RemoveFontResourceEx(FontPath, FR_PRIVATE, 0);
  except
  end;
end;

function ReleaseCapture(): Boolean;
  external 'ReleaseCapture@user32.dll stdcall';

function SendMessage(hWnd: HWND; Msg: UINT; wParam: LongInt; lParam: LongInt): LongInt;
  external 'SendMessageW@user32.dll stdcall';

function FindWindow(lpClassName, lpWindowName: String): HWND;
  external 'FindWindowW@user32.dll stdcall';

function GetCursorPos(var lpPoint: TPoint): Boolean;
  external 'GetCursorPos@user32.dll stdcall';

function ScreenToClient(hWnd: HWND; var lpPoint: TPoint): Boolean;
  external 'ScreenToClient@user32.dll stdcall';

function SetTimer(hWnd: HWND; nIDEvent: UINT_PTR; uElapse: UINT; lpTimerFunc: NativeInt): UINT_PTR;
  external 'SetTimer@user32.dll stdcall';

function KillTimer(hWnd: HWND; nIDEvent: UINT_PTR): BOOL;
  external 'KillTimer@user32.dll stdcall';

function SetWindowTheme(hWnd: HWND; pszSubAppName, pszSubIdList: String): LongInt;
  external 'SetWindowTheme@uxtheme.dll stdcall delayload';

function ShellExecute(hwnd: HWND; lpOperation, lpFile, lpParameters, lpDirectory: String; nShowCmd: Integer): LongInt;
  external 'ShellExecuteW@shell32.dll stdcall';

function GetWindowLong(hWnd: HWND; nIndex: Integer): LongInt;
  external 'GetWindowLongW@user32.dll stdcall';

function SetWindowLong(hWnd: HWND; nIndex: Integer; dwNewLong: LongInt): LongInt;
  external 'SetWindowLongW@user32.dll stdcall';

function SetWindowPos(hWnd: HWND; hWndInsertAfter: HWND; X, Y, cx, cy: Integer; uFlags: UINT): BOOL;
  external 'SetWindowPos@user32.dll stdcall';

function GetUserDefaultUILanguage(): WORD;
  external 'GetUserDefaultUILanguage@kernel32.dll stdcall';

function IsSystemPortuguese(): Boolean;
begin
  Result := (ActiveLanguage = 'brazilianportuguese') or
            ((GetUserDefaultUILanguage() and $3FF) = $16);
end;

// --- Visual Helpers ---

procedure RemoveWindowBorder(AHandle: HWND);
var
  Style, ExStyle: LongInt;
begin
  Style := GetWindowLong(AHandle, -16);
  SetWindowLong(AHandle, -16, Style and not $00800000);
  ExStyle := GetWindowLong(AHandle, -20);
  SetWindowLong(AHandle, -20, ExStyle and not ($00000200 or $00020000));
  SetWindowPos(AHandle, 0, 0, 0, 0, 0, $0027);
end;

procedure ApplyControlRoundedCorners(AControl: TWinControl; Radius: Integer);
var
  Rgn: LongWord;
begin
  Rgn := CreateRoundRectRgn(0, 0, AControl.Width, AControl.Height, Radius, Radius);
  SetWindowRgn(AControl.Handle, Rgn, True);
end;

procedure ApplyWindowModernStyling(AForm: TForm; Width, Height, Radius: Integer);
var
  AttrVal: Integer;
  Rgn: LongWord;
  Ver: TWindowsVersion;
begin
  AForm.BorderStyle := bsNone;
  AForm.ClientWidth := Width;
  AForm.ClientHeight := Height;

  GetWindowsVersionEx(Ver);

  // Windows 10/11 DWM Immersive Dark Mode (attribute 20)
  AttrVal := 1;
  DwmSetWindowAttribute(AForm.Handle, DWMWA_USE_IMMERSIVE_DARK_MODE, AttrVal, 4);

  // If Windows 11 (Build >= 22000), use native hardware rounded corners
  if Ver.Build >= 22000 then
  begin
    AttrVal := DWMWCP_ROUND;
    DwmSetWindowAttribute(AForm.Handle, DWMWA_WINDOW_CORNER_PREFERENCE, AttrVal, 4);
  end
  else
  begin
    // Windows 10 Fallback: apply GDI rounded window region
    Rgn := CreateRoundRectRgn(0, 0, Width, Height, Radius, Radius);
    SetWindowRgn(AForm.Handle, Rgn, True);
  end;
end;

// --- Version Analysis & Quad Comparison ---

procedure ParseVersionParts(const Ver: String; var V1, V2, V3, V4: Integer);
var
  S, Part: String;
  P, Step: Integer;
  Val: Integer;
begin
  V1 := 0; V2 := 0; V3 := 0; V4 := 0;
  S := Trim(Ver);
  // Strip leading 'v' or 'V' if present
  if (Length(S) > 0) and ((S[1] = 'v') or (S[1] = 'V')) then
    Delete(S, 1, 1);

  Step := 1;
  while (Length(S) > 0) and (Step <= 4) do
  begin
    P := Pos('.', S);
    if P > 0 then
    begin
      Part := Copy(S, 1, P - 1);
      Delete(S, 1, P);
    end
    else
    begin
      Part := S;
      S := '';
    end;
    Val := StrToIntDef(Part, 0);
    case Step of
      1: V1 := Val;
      2: V2 := Val;
      3: V3 := Val;
      4: V4 := Val;
    end;
    Step := Step + 1;
  end;
end;

function CompareVersionsQuad(const Ver1, Ver2: String): Integer;
// Returns 1 if Ver1 > Ver2 (Ver1 is Newer)
// Returns 0 if Ver1 = Ver2 (Identical Version)
// Returns -1 if Ver1 < Ver2 (Ver1 is Older)
var
  A1, A2, A3, A4: Integer;
  B1, B2, B3, B4: Integer;
begin
  ParseVersionParts(Ver1, A1, A2, A3, A4);
  ParseVersionParts(Ver2, B1, B2, B3, B4);

  if A1 > B1 then Result := 1
  else if A1 < B1 then Result := -1
  else if A2 > B2 then Result := 1
  else if A2 < B2 then Result := -1
  else if A3 > B3 then Result := 1
  else if A3 < B3 then Result := -1
  else if A4 > B4 then Result := 1
  else if A4 < B4 then Result := -1
  else Result := 0;
end;

// --- System & Registry Detection ---

function DetectInstalledInstallation(var OutVersion, OutLocation: String): Boolean;
begin
  Result := False;
  OutVersion := '';
  OutLocation := '';

  // Check Current User Uninstall registry
  if RegQueryStringValue(HKCU, UNINSTALL_KEY_PATH, 'DisplayVersion', OutVersion) then
  begin
    if not RegQueryStringValue(HKCU, UNINSTALL_KEY_PATH, 'InstallLocation', OutLocation) or (OutLocation = '') then
      RegQueryStringValue(HKCU, UNINSTALL_KEY_PATH, 'Inno Setup: App Path', OutLocation);
    Result := True;
  end
  // Check Local Machine Uninstall registry fallback
  else if RegQueryStringValue(HKLM, UNINSTALL_KEY_PATH, 'DisplayVersion', OutVersion) then
  begin
    if not RegQueryStringValue(HKLM, UNINSTALL_KEY_PATH, 'InstallLocation', OutLocation) or (OutLocation = '') then
      RegQueryStringValue(HKLM, UNINSTALL_KEY_PATH, 'Inno Setup: App Path', OutLocation);
    Result := True;
  end;
end;

function GetPersistedLanguage(): String;
var
  S: String;
begin
  Result := '';
  // 1. Explicit app registry key under HKCU
  if RegQueryStringValue(HKCU, APP_REG_KEY_PATH, REG_VAL_LANGUAGE, S) and (Trim(S) <> '') then
  begin
    Result := Trim(S);
    Exit;
  end;
  // 2. Explicit app registry key under HKLM
  if RegQueryStringValue(HKLM, APP_REG_KEY_PATH, REG_VAL_LANGUAGE, S) and (Trim(S) <> '') then
  begin
    Result := Trim(S);
    Exit;
  end;
  // 3. Inno Setup Uninstall registry under HKLM
  if RegQueryStringValue(HKLM, UNINSTALL_KEY_PATH, 'Inno Setup: Language', S) and (Trim(S) <> '') then
  begin
    Result := Trim(S);
    Exit;
  end;
  // 4. Inno Setup Uninstall registry under HKCU
  if RegQueryStringValue(HKCU, UNINSTALL_KEY_PATH, 'Inno Setup: Language', S) and (Trim(S) <> '') then
  begin
    Result := Trim(S);
    Exit;
  end;
end;

procedure PersistLanguagePreference(const LangName: String);
begin
  if Trim(LangName) = '' then Exit;
  RegWriteStringValue(HKCU, APP_REG_KEY_PATH, REG_VAL_LANGUAGE, LangName);
  RegWriteStringValue(HKLM, APP_REG_KEY_PATH, REG_VAL_LANGUAGE, LangName);
  RegWriteStringValue(HKCU, UNINSTALL_KEY_PATH, REG_VAL_LANGUAGE, LangName);
  RegWriteStringValue(HKLM, UNINSTALL_KEY_PATH, REG_VAL_LANGUAGE, LangName);
end;

function GetPersistedShortcutPreference(var OutHasPref: Boolean): Boolean;
var
  Val: Cardinal;
  SelTasks, DeselTasks: String;
  DesktopLnk: String;
begin
  OutHasPref := False;
  Result := False;

  // 1. Check explicit app registry key under HKCU
  if RegQueryDWordValue(HKCU, APP_REG_KEY_PATH, REG_VAL_SHORTCUT, Val) then
  begin
    OutHasPref := True;
    Result := (Val <> 0);
    Exit;
  end;

  // 2. Check explicit app registry key under HKLM
  if RegQueryDWordValue(HKLM, APP_REG_KEY_PATH, REG_VAL_SHORTCUT, Val) then
  begin
    OutHasPref := True;
    Result := (Val <> 0);
    Exit;
  end;

  // 3. Check Inno Setup's standard Uninstall registry tasks under HKLM / HKCU
  if RegQueryStringValue(HKLM, UNINSTALL_KEY_PATH, 'Inno Setup: Selected Tasks', SelTasks) or
     RegQueryStringValue(HKCU, UNINSTALL_KEY_PATH, 'Inno Setup: Selected Tasks', SelTasks) then
  begin
    if Pos('desktopicon', SelTasks) > 0 then
    begin
      OutHasPref := True;
      Result := True;
      Exit;
    end;
  end;

  if RegQueryStringValue(HKLM, UNINSTALL_KEY_PATH, 'Inno Setup: Deselected Tasks', DeselTasks) or
     RegQueryStringValue(HKCU, UNINSTALL_KEY_PATH, 'Inno Setup: Deselected Tasks', DeselTasks) then
  begin
    if Pos('desktopicon', DeselTasks) > 0 then
    begin
      OutHasPref := True;
      Result := False;
      Exit;
    end;
  end;

  // 4. Physical existence check of the desktop shortcut file
  DesktopLnk := ExpandConstant('{autodesktop}\' + APP_NAME_STR + '.lnk');
  if FileExists(DesktopLnk) then
  begin
    OutHasPref := True;
    Result := True;
    Exit;
  end;
end;

procedure PersistShortcutPreference(ShortcutWanted: Boolean);
var
  Val: Cardinal;
begin
  if ShortcutWanted then Val := 1 else Val := 0;
  RegWriteDWordValue(HKCU, APP_REG_KEY_PATH, REG_VAL_SHORTCUT, Val);
  RegWriteDWordValue(HKLM, APP_REG_KEY_PATH, REG_VAL_SHORTCUT, Val);
  RegWriteDWordValue(HKCU, UNINSTALL_KEY_PATH, REG_VAL_SHORTCUT, Val);
  RegWriteDWordValue(HKLM, UNINSTALL_KEY_PATH, REG_VAL_SHORTCUT, Val);
end;

function GetInstalledUninstallExe(const FallbackLoc: String): String;
var
  S: String;
begin
  Result := '';
  if (FallbackLoc <> '') and FileExists(FallbackLoc + '\unins000.exe') then
  begin
    Result := FallbackLoc + '\unins000.exe';
    Exit;
  end;

  if RegQueryStringValue(HKLM, UNINSTALL_KEY_PATH, 'InstallLocation', S) or
     RegQueryStringValue(HKCU, UNINSTALL_KEY_PATH, 'InstallLocation', S) or
     RegQueryStringValue(HKLM, UNINSTALL_KEY_PATH, 'Inno Setup: App Path', S) or
     RegQueryStringValue(HKCU, UNINSTALL_KEY_PATH, 'Inno Setup: App Path', S) then
  begin
    if (S <> '') and FileExists(S + '\unins000.exe') then
    begin
      Result := S + '\unins000.exe';
      Exit;
    end;
  end;

  if RegQueryStringValue(HKLM, UNINSTALL_KEY_PATH, 'UninstallString', S) or
     RegQueryStringValue(HKCU, UNINSTALL_KEY_PATH, 'UninstallString', S) then
  begin
    if (Length(S) > 0) and (S[1] = '"') then
    begin
      Delete(S, 1, 1);
      if Pos('"', S) > 0 then
        S := Copy(S, 1, Pos('"', S) - 1);
    end;
    if (S <> '') and FileExists(S) then
    begin
      Result := S;
      Exit;
    end;
  end;
end;

function DetermineInstallMode(const NewVer, InstalledVer: String): Integer;
var
  Cmp: Integer;
begin
  if Trim(InstalledVer) = '' then
  begin
    Result := INSTALL_MODE_FRESH;
    Exit;
  end;

  Cmp := CompareVersionsQuad(NewVer, InstalledVer);
  if Cmp > 0 then
    Result := INSTALL_MODE_UPDATE
  else if Cmp = 0 then
    Result := INSTALL_MODE_REINSTALL
  else
    Result := INSTALL_MODE_DOWNGRADE;
end;

function IsExifGuiEditorRunning(): Boolean;
begin
  Result := (FindWindow('', 'EXIF GUI Editor') <> 0);
end;

procedure PurgeDirectoryTree(const DirPath: String);
begin
  if (DirPath <> '') and DirExists(DirPath) then
  begin
    DelTree(DirPath, True, True, True);
  end;
end;

procedure PurgeAppUserDataAndRegistry();
var
  LocalAppDir, UserAppDir, LegacyLocalDir, LegacyUserDir: String;
begin
  LocalAppDir := ExpandConstant('{localappdata}\HPS Softwares\EXIF GUI Editor');
  UserAppDir := ExpandConstant('{userappdata}\HPS Softwares\EXIF GUI Editor');
  LegacyLocalDir := ExpandConstant('{localappdata}\HuilianPatrik\ExifGuiEditor');
  LegacyUserDir := ExpandConstant('{userappdata}\HuilianPatrik\ExifGuiEditor');

  PurgeDirectoryTree(LocalAppDir);
  PurgeDirectoryTree(UserAppDir);
  PurgeDirectoryTree(LegacyLocalDir);
  PurgeDirectoryTree(LegacyUserDir);

  // If parent folder is now empty, remove it as well
  RemoveDir(ExpandConstant('{localappdata}\HPS Softwares'));
  RemoveDir(ExpandConstant('{userappdata}\HPS Softwares'));
  RemoveDir(ExpandConstant('{localappdata}\HuilianPatrik'));
  RemoveDir(ExpandConstant('{userappdata}\HuilianPatrik'));

  // Clean Registry Keys
  RegDeleteKeyIncludingSubkeys(HKCU, APP_REG_KEY_PATH);
  RegDeleteKeyIfEmpty(HKCU, 'Software\HPS Softwares');
  RegDeleteKeyIncludingSubkeys(HKLM, APP_REG_KEY_PATH);
  RegDeleteKeyIfEmpty(HKLM, 'Software\HPS Softwares');
  RegDeleteKeyIncludingSubkeys(HKCU, 'Software\Huilian Patrik\EXIF GUI Editor');
  RegDeleteKeyIfEmpty(HKCU, 'Software\Huilian Patrik');
  RegDeleteKeyIncludingSubkeys(HKCU, 'Software\HuilianPatrik\ExifGuiEditor');
  RegDeleteKeyIfEmpty(HKCU, 'Software\HuilianPatrik');
end;

function GetFluentIconFont(): String;
begin
  if FileExists(ExpandConstant('{win}\Fonts\SegoeIcons.ttf')) then
    Result := 'Segoe Fluent Icons'
  else
    Result := 'Segoe MDL2 Assets';
end;

