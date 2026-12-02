; Instalador de Windows (Inno Setup 6). Lo arma el CI; a mano:
;   python installer\make_resources.py --juce build\_deps\juce-src --out build\installer-res
;   iscc /DAppVersion=0.1.0 /DArtefacts=build\Inhale_artefacts\Release /DResDir=build\installer-res\win ^
;        /DOutDir=dist installer\windows\inhale.iss
; Opcional: /DSignTool=... para firmar el instalador (ver la documentación de Inno Setup: SignTool).

#ifndef AppName
  #define AppName "INHALE"
#endif
#ifndef Company
  #define Company "ECO Audio"
#endif
#ifndef AppVersion
  #define AppVersion "0.1.0"
#endif
#ifndef Website
  #define Website ""
#endif
#ifndef Artefacts
  #define Artefacts "..\..\build\Inhale_artefacts\Release"
#endif
#ifndef ResDir
  #define ResDir "..\..\build\installer-res\win"
#endif
#ifndef OutDir
  #define OutDir "..\..\dist"
#endif

[Setup]
; Identificador fijo: no cambiarlo nunca (así las versiones nuevas reemplazan a las viejas)
AppId={{6F3B2A51-1C7E-4D8B-9A62-4E1D7C0B5A93}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#Company}
#if Website != ""
AppPublisherURL={#Website}
AppSupportURL={#Website}
#endif
VersionInfoVersion={#AppVersion}
VersionInfoCompany={#Company}
VersionInfoDescription={#AppName} Setup
VersionInfoProductName={#AppName}
DefaultDirName={autopf}\{#Company}\{#AppName}
DisableProgramGroupPage=yes
DisableDirPage=auto
UsePreviousAppDir=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputDir={#OutDir}
OutputBaseFilename={#AppName}-{#AppVersion}-Windows-Setup
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
DisableWelcomePage=no
WizardImageFile=wizard-100.bmp,wizard-150.bmp,wizard-200.bmp
WizardSmallImageFile=small-100.bmp,small-150.bmp,small-200.bmp
SetupIconFile=inhale.ico
UninstallDisplayIcon={uninstallexe}
UninstallDisplayName={#AppName}
ShowLanguageDialog=auto
LanguageDetectionMethod=uilanguage
CloseApplications=yes
RestartApplications=no
#ifdef SignTool
SignTool={#SignTool}
SignedUninstaller=yes
#endif

[Languages]
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"; LicenseFile: "{#ResDir}\license_es.txt"; InfoAfterFile: "{#ResDir}\after_es.txt"
Name: "en"; MessagesFile: "compiler:Default.isl"; LicenseFile: "{#ResDir}\license_en.txt"; InfoAfterFile: "{#ResDir}\after_en.txt"

[CustomMessages]
es.TypeFull=Instalación completa
es.TypeCustom=Instalación personalizada
es.CompVst3=Plugin VST3 (Ableton Live, FL Studio, Cubase, Reaper, Studio One, Bitwig…)
es.CompApp=App independiente (para probarlo sin abrir un DAW)
es.TaskDesktop=Crear un acceso directo de la app en el escritorio
en.TypeFull=Full installation
en.TypeCustom=Custom installation
en.CompVst3=VST3 plugin (Ableton Live, FL Studio, Cubase, Reaper, Studio One, Bitwig…)
en.CompApp=Standalone app (to try it without opening a DAW)
en.TaskDesktop=Create a desktop shortcut for the app

[Messages]
es.WelcomeLabel2=Esto instalará [name/ver] en tu computadora.%n%n{#AppName} crea el swell que entra antes de cada palabra: reverb en reversa, ecos que vuelan hacia atrás, ritmos como tresillo o dembow, ping-pong y stutter.%n%nCierra tu DAW antes de continuar para que detecte el plugin al volver a abrirlo.
en.WelcomeLabel2=This will install [name/ver] on your computer.%n%n{#AppName} builds the swell that leads into every word: reverse reverb, echoes flying backwards, rhythms such as tresillo or dembow, ping-pong and stutter.%n%nQuit your DAW before continuing so it picks up the plugin the next time it opens.

[Types]
Name: "full"; Description: "{cm:TypeFull}"
Name: "custom"; Description: "{cm:TypeCustom}"; Flags: iscustom

[Components]
Name: "vst3"; Description: "{cm:CompVst3}"; Types: full custom
Name: "app"; Description: "{cm:CompApp}"; Types: full

[Tasks]
Name: "desktopicon"; Description: "{cm:TaskDesktop}"; Components: app; Flags: unchecked

[Files]
; el plugin VST3 es una carpeta (bundle): se copia completa a la carpeta estándar de VST3
Source: "{#Artefacts}\VST3\{#AppName}.vst3\*"; DestDir: "{commoncf64}\VST3\{#AppName}.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Artefacts}\Standalone\{#AppName}.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "{#ResDir}\Licenses.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\{#AppName}.exe"; Components: app
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppName}.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppName}.exe"; Description: "{cm:LaunchProgram,{#AppName}}"; Components: app; Flags: nowait postinstall skipifsilent unchecked

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\{#AppName}.vst3"
