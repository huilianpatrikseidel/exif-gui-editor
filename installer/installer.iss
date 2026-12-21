#ifndef MyAppVersion
#define MyAppVersion GetVersionNumbersString("..\Deploy\ExifGuiEditor.exe")
#if MyAppVersion == ""
#define MyAppVersion "1.0.0"
#endif
#endif

[Setup]
; App Information
AppId={{7C3E1F4A-2B58-4D0E-9A61-5E8C7B2D93F1}
AppName=EXIF GUI Editor
AppVersion={#MyAppVersion}
AppPublisher=Huilian Patrik Seidel
VersionInfoVersion={#MyAppVersion}
VersionInfoCompany=Huilian Patrik Seidel
VersionInfoDescription=EXIF GUI Editor Setup
VersionInfoCopyright=Copyright (C) 2026 Huilian Patrik Seidel
VersionInfoProductName=EXIF GUI Editor
VersionInfoProductVersion={#MyAppVersion}
VersionInfoOriginalFileName=ExifGuiEditor_Setup.exe
#ifdef EnableSignTool
SignTool=guik
SignedUninstaller=yes
#endif

; Output Settings
DefaultDirName={commonpf}\EXIF GUI Editor
DefaultGroupName=EXIF GUI Editor
AllowNoIcons=yes
OutputDir=..\dist
OutputBaseFilename=ExifGuiEditor_Setup
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern

; License & Page Flow
LicenseFile=assets\LICENSE.rtf
DisableWelcomePage=no
DisableProgramGroupPage=yes
DisableReadyPage=yes
ShowLanguageDialog=no
DirExistsWarning=no
UsePreviousLanguage=yes
UsePreviousTasks=yes

; OS & Architecture Protection (Native x64 Inno Setup 7 Compiler/Setup)
SetupArchitecture=x64
MinVersion=10.0
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=commandline
CloseApplications=yes
RestartApplications=yes

; Icons
UninstallDisplayIcon={app}\ExifGuiEditor.exe
UninstallDisplayName=EXIF GUI Editor
SetupIconFile=..\assets\icons\app-icon.ico

[Languages]
Name: "brazilianportuguese"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Messages]
StatusExtractFiles=Instalando componentes do programa...
brazilianportuguese.StatusExtractFiles=Instalando componentes do programa...
english.StatusExtractFiles=Installing program components...

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "..\Deploy\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "assets\LICENSE.rtf"; DestDir: "{tmp}"; Flags: dontcopy
Source: "assets\guik_inno_splash.dll"; DestDir: "{tmp}"; Flags: dontcopy
Source: "assets\fonts\Jost-Regular.ttf"; DestDir: "{tmp}"; Flags: dontcopy
Source: "assets\fonts\Jost-Medium.ttf"; DestDir: "{tmp}"; Flags: dontcopy
Source: "assets\fonts\Jost-SemiBold.ttf"; DestDir: "{tmp}"; Flags: dontcopy
Source: "assets\fonts\Jost-Bold.ttf"; DestDir: "{tmp}"; Flags: dontcopy
Source: "assets\fonts\SpaceMono-Regular.ttf"; DestDir: "{tmp}"; Flags: dontcopy
Source: "assets\app_icon_modal_48.bmp"; DestDir: "{tmp}"; Flags: dontcopy

[Icons]
Name: "{group}\EXIF GUI Editor"; Filename: "{app}\ExifGuiEditor.exe"
Name: "{group}\{cm:UninstallProgram,EXIF GUI Editor}"; Filename: "{uninstallexe}"; Parameters: "/SILENT"
Name: "{autodesktop}\EXIF GUI Editor"; Filename: "{app}\ExifGuiEditor.exe"; Tasks: desktopicon

; Application execution on finish is handled deterministically via CustomLaunchCheck on FinishedPage
; [Run]
; Filename: "{app}\ExifGuiEditor.exe"; Description: "{cm:LaunchProgram,EXIF GUI Editor}"; Flags: nowait postinstall skipifsilent

[Code]
#include "installer_constants.iss"
#include "installer_utils.iss"
#include "installer_components.iss"
#include "installer_dialogs.iss"
#include "installer_language_dialog.iss"
#include "installer_uninstaller_ui.iss"
#include "installer_ui.iss"

function GetRelaunchParams(const ChosenLang: String): String;
var
  i: Integer;
  P: String;
begin
  Result := '/LANG=' + ChosenLang;
  for i := 1 to ParamCount do
  begin
    P := ParamStr(i);
    if (Uppercase(Copy(P, 1, 6)) <> '/LANG=') and (Uppercase(P) <> '/LANG') then
    begin
      if Pos(' ', P) > 0 then
        Result := Result + ' "' + P + '"'
      else
        Result := Result + ' ' + P;
    end;
  end;
end;

function InitializeSetup(): Boolean;
var
  AppStillOpen: Boolean;
  ChosenLang: String;
  SavedLang: String;
  Params: String;
  WaitStep: Integer;
begin
  Result := True;

  // Load private Jost & Space Mono fonts for setup process
  LoadPrivateFonts();

  // 1. Running Process Detection (graceful wait in /SILENT updater flow, modal prompt interactively)
  AppStillOpen := IsExifGuiEditorRunning();
  if AppStillOpen and WizardSilent then
  begin
    for WaitStep := 1 to 50 do
    begin
      Sleep(200);
      AppStillOpen := IsExifGuiEditorRunning();
      if not AppStillOpen then Break;
    end;
  end;
  while AppStillOpen do
  begin
    if WizardSilent or (not ShowAppRunningModal()) then
    begin
      Result := False;
      Exit;
    end;
    AppStillOpen := IsExifGuiEditorRunning();
  end;

  // 2. Query Windows Registry for Existing Installation & Version Comparison
  if DetectInstalledInstallation(InstalledVersionStr, InstalledLocationStr) then
    DetectedInstallMode := DetermineInstallMode('{#MyAppVersion}', InstalledVersionStr)
  else
    DetectedInstallMode := INSTALL_MODE_FRESH;

  // 3. Language Selection & Persistence
  // If an existing installation is detected, use the persisted language without prompting
  if DetectedInstallMode <> INSTALL_MODE_FRESH then
  begin
    SavedLang := GetPersistedLanguage();
    if (SavedLang <> '') and ((SavedLang = 'brazilianportuguese') or (SavedLang = 'english')) and (ExpandConstant('{param:LANG}') = '') and (not WizardSilent) then
    begin
      // If the currently active language differs from the saved one, relaunch cleanly in the saved language
      if SavedLang <> ActiveLanguage then
      begin
        Params := GetRelaunchParams(SavedLang);
        if ShellExecute(0, 'open', ExpandConstant('{srcexe}'), Params, '', SW_SHOW) > 32 then
        begin
          Result := False;
          Exit;
        end;
      end;
      // Do NOT prompt with language modal: proceed directly in the persisted language
    end;
  end
  else
  begin
    // Clean fresh install: prompt user with Language Selection Modal (unless /LANG argument is supplied)
    if (not WizardSilent) and (ExpandConstant('{param:LANG}') = '') then
    begin
      if not ShowLanguagePickerModal(ChosenLang) then
      begin
        Result := False;
        Exit;
      end;

      // If the chosen language is different from the currently active one, relaunch
      if ChosenLang <> ActiveLanguage then
      begin
        Params := GetRelaunchParams(ChosenLang);
        if ShellExecute(0, 'open', ExpandConstant('{srcexe}'), Params, '', SW_SHOW) > 32 then
        begin
          Result := False;
          Exit;
        end;
      end;
    end;
  end;

  // 4. In Downgrade scenario, ask for explicit user confirmation via Dark Modal
  if (not WizardSilent) and (DetectedInstallMode = INSTALL_MODE_DOWNGRADE) then
  begin
    if not ShowDowngradeConfirmModal(InstalledVersionStr, '{#MyAppVersion}') then
    begin
      Result := False;
      Exit;
    end;
  end;
end;

procedure InitializeWizard;
var
  HasPref, WantShortcut: Boolean;
begin
  BuildFluentUI();

  // Restore Desktop Shortcut preference if previously configured
  WantShortcut := GetPersistedShortcutPreference(HasPref);
  if HasPref then
  begin
    if WantShortcut then
      WizardSelectTasks('desktopicon')
    else
      WizardSelectTasks('!desktopicon');
  end;
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := False;
  // If updating, repairing, or downgrading, the license was already accepted on this machine
  if (PageID = wpLicense) and (DetectedInstallMode <> INSTALL_MODE_FRESH) then
  begin
    try
      WizardForm.LicenseAcceptedRadio.Checked := True;
    except
    end;
    Result := True;
  end;

  // If updating, repairing, or downgrading, desktop shortcut and settings were already chosen.
  // Bypass wpSelectTasks so user is not prompted again; the persisted choice is kept automatically.
  if (PageID = wpSelectTasks) and (DetectedInstallMode <> INSTALL_MODE_FRESH) then
  begin
    Result := True;
  end;
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  HandleCurPageChanged(CurPageID);
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  UninstCmd: String;
begin
  if CurStep = ssPostInstall then
  begin
    // 1. Register /SILENT in Windows Uninstall registry so Windows Settings / Control Panel launches the Fluent uninstaller
    UninstCmd := '"' + ExpandConstant('{uninstallexe}') + '" /SILENT';
    RegWriteStringValue(HKCU, UNINSTALL_KEY_PATH, 'UninstallString', UninstCmd);
    RegWriteStringValue(HKLM, UNINSTALL_KEY_PATH, 'UninstallString', UninstCmd);

    // 2. Persist chosen installation language
    PersistLanguagePreference(ActiveLanguage);

    // 3. Persist chosen desktop shortcut preference
    PersistShortcutPreference(WizardIsTaskSelected('desktopicon'));

    // 4. If the user opted NOT to have a desktop shortcut, ensure any leftover shortcut is removed
    if not WizardIsTaskSelected('desktopicon') then
    begin
      DeleteFile(ExpandConstant('{autodesktop}\' + APP_NAME_STR + '.lnk'));
      DeleteFile(ExpandConstant('{userdesktop}\' + APP_NAME_STR + '.lnk'));
      DeleteFile(ExpandConstant('{commondesktop}\' + APP_NAME_STR + '.lnk'));
    end;
  end;
end;

procedure CancelButtonClick(CurPageID: Integer; var Cancel, Confirm: Boolean);
begin
  if (CurPageID = wpFinished) or IsUninstallTriggered then
  begin
    Confirm := False;
    Cancel := True;
    Exit;
  end;
  // Suppress default Win32 white ExitSetupMsgBox dialog
  Confirm := False;
  // Display custom Fluent UI dark confirmation dialog
  Cancel := ShowExitConfirmModal();
end;

procedure DeinitializeSetup();
begin
  CleanUpFluentUI();
  UnloadPrivateFonts();
end;

// ==============================================================================
// Uninstaller Integration & Custom Fluent Callbacks
// ==============================================================================

function InitializeUninstall(): Boolean;
var
  Params: String;
  ResultCode: Integer;
begin
  Result := True;

  // If not running under /SILENT, relaunch with /SILENT to suppress Win32 white MessageBoxW
  if not UninstallSilent then
  begin
    Params := '/SILENT';
    Exec(ExpandConstant('{uninstallexe}'), Params, '', SW_SHOW, ewNoWait, ResultCode);
    Result := False;
    Exit;
  end;

  while IsExifGuiEditorRunning() do
  begin
    if not ShowAppRunningModal() then
    begin
      Result := False;
      Exit;
    end;
  end;

  if not ShowUninstallConfirmModal() then
  begin
    Result := False;
    Exit;
  end;
end;

procedure InitializeUninstallProgressForm();
begin
  BuildUninstallFluentUI();
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usUninstall then
  begin
    Sleep(800);
  end;
  if CurUninstallStep = usPostUninstall then
  begin
    if UninstallPurgeUserDataChoice then
      PurgeAppUserDataAndRegistry();
    CleanUpUninstallFluentUI();
    ShowUninstallSuccessModal();
  end;
end;

procedure DeinitializeUninstall();
begin
  CleanUpUninstallFluentUI();
end;
