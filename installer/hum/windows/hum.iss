; Instalador de Windows de HUM (Inno Setup 6). Lo arma el CI; a mano, desde la raíz del proyecto:
;   python installer\make_resources.py --product hum --juce build\_deps\juce-src --out build\installer-res-hum
;   iscc /DAppVersion=0.1.0 /DArtefacts=build\hum\Hum_artefacts\Release ^
;        /DResDir=build\installer-res-hum\win /DOutDir=dist installer\hum\windows\hum.iss
; Opcional: /DSignTool=... para firmar el instalador (ver la documentación de Inno Setup: SignTool).
; Es el mismo instalador que el de INHALE (installer\windows\inhale.iss) con los datos, textos e imágenes de HUM.

#ifndef AppName
  #define AppName "HUM"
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
  #define Artefacts "..\..\..\build\hum\Hum_artefacts\Release"
#endif
#ifndef ResDir
  #define ResDir "..\..\..\build\installer-res-hum\win"
#endif
#ifndef OutDir
  #define OutDir "..\..\..\dist"
#endif

[Setup]
; Identificador fijo de HUM: no cambiarlo nunca (así las versiones nuevas reemplazan a las viejas).
; Es distinto de los de INHALE y EXHALE para que los tres plugins se instalen y desinstalen por separado.
AppId={{A9AAE956-A569-4675-A490-B2EE90F0BB02}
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
SetupIconFile=hum.ico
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
es.CompApp=App independiente (para cantarle al micrófono sin abrir un DAW)
es.TaskDesktop=Crear un acceso directo de la app en el escritorio
en.TypeFull=Full installation
en.TypeCustom=Custom installation
en.CompVst3=VST3 plugin (Ableton Live, FL Studio, Cubase, Reaper, Studio One, Bitwig…)
en.CompApp=Standalone app (to sing into the microphone without opening a DAW)
en.TaskDesktop=Create a desktop shortcut for the app

[Messages]
es.WelcomeLabel2=Esto instalará [name/ver] en tu computadora.%n%n{#AppName} convierte lo que cantas o tarareas en acordes MIDI de 2 a 5 voces, con bajo y melodía, en el género que elijas entre 20: escoge entre 3 opciones por acorde, escúchalos con el sonido de prueba y arrastra el MIDI a FL Studio o a cualquier DAW.%n%nCierra tu DAW antes de continuar para que detecte el plugin al volver a abrirlo.
en.WelcomeLabel2=This will install [name/ver] on your computer.%n%n{#AppName} turns what you sing or hum into MIDI chords of 2 to 5 voices, with bass and melody, in the genre you pick out of 20: choose from 3 options per chord, hear them with the preview sound and drag the MIDI into FL Studio or any DAW.%n%nQuit your DAW before continuing so it picks up the plugin the next time it opens.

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
