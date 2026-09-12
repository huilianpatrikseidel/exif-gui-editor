[Setup]
; App Information
AppId={{7C3E1F4A-2B58-4D0E-9A61-5E8C7B2D93F1}
AppName=EXIF GUI Editor
AppVersion=1.0.0
AppPublisher=Huilian Patrik

; Output Settings
DefaultDirName={autopf}\ExifGuiEditor
DefaultGroupName=EXIF GUI Editor
AllowNoIcons=yes
OutputDir=.\Installer
OutputBaseFilename=ExifGuiEditor_Setup
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern

; Advanced Settings
DisableWelcomePage=no

; Icon settings
UninstallDisplayIcon={app}\ExifGuiEditor.exe
SetupIconFile=app-icon.ico

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "brazilianportuguese"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
; Everything CMake put in Deploy: the executable, the ege*.dll set, the Qt
; runtime from windeployqt, and the vendored ExifTool under exiftool\.
Source: "Deploy\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\EXIF GUI Editor"; Filename: "{app}\ExifGuiEditor.exe"
Name: "{group}\{cm:UninstallProgram,EXIF GUI Editor}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\EXIF GUI Editor"; Filename: "{app}\ExifGuiEditor.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\ExifGuiEditor.exe"; Description: "{cm:LaunchProgram,EXIF GUI Editor}"; Flags: nowait postinstall skipifsilent
