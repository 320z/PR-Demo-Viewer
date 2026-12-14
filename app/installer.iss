; The installer of PR Demo Viewer: the same files as the zip, for this Windows user only, so that it
; asks for no administrator. build_app.py compiles it after filling "out\PR Demo Viewer".

[Setup]
AppId={{98095588-11A1-4595-8900-49B598ACF71B}
AppName=PR Demo Viewer
AppVersion={#Version}
AppVerName=PR Demo Viewer {#Version}
AppPublisher=samu
AppPublisherURL=https://github.com/samussd
AppMutex=PRDemoViewer
VersionInfoVersion={#Version}
PrivilegesRequired=lowest
DefaultDirName={autopf}\PR Demo Viewer
DisableProgramGroupPage=yes
MinVersion=10.0.17134
WizardStyle=modern
Compression=lzma2/max
SolidCompression=yes
UninstallDisplayIcon={app}\PRDemoViewer.exe
SourceDir=out\PR Demo Viewer
SetupIconFile=..\..\src\app.ico
OutputDir=..
OutputBaseFilename=PR-Demo-Viewer-Setup

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "pt"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "ru"; MessagesFile: "compiler:Languages\Russian.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked

[InstallDelete]
; An update leaves no file that only the previous version had. The engine folder is not emptied: the
; player's ReShade lives there. A file the engine stops shipping needs its own line here.
Type: filesandordirs; Name: "{app}\licences"

[Files]
; files.txt is the list the zip's own uninstaller goes by; here Windows' uninstaller does the work.
Source: "*"; DestDir: "{app}"; Excludes: "files.txt"; Flags: ignoreversion recursesubdirs

[Icons]
Name: "{autoprograms}\PR Demo Viewer"; Filename: "{app}\PRDemoViewer.exe"
Name: "{autodesktop}\PR Demo Viewer"; Filename: "{app}\PRDemoViewer.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\PRDemoViewer.exe"; Description: "{cm:LaunchProgram,PR Demo Viewer}"; Flags: nowait postinstall skipifsilent
; The program's own update runs this installer silently and expects to be opened again.
Filename: "{app}\PRDemoViewer.exe"; Flags: nowait skipifnotsilent

[UninstallDelete]
; What the program wrote: settings, logs, the game's cache. Demos and PR profiles live elsewhere.
Type: filesandordirs; Name: "{localappdata}\PRDemoViewer"
