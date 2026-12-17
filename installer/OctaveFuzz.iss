; Inno Setup script, built by the CI workflow (see .github/workflows/build.yml)
[Setup]
AppId={{3DEBC310-AEB4-4EE7-98A9-7920B539E698}
AppName=Octave Fuzz
AppVersion=0.1.0
AppPublisher=OctaveFuzz Audio
DefaultDirName={autopf}\Octave Fuzz
DisableProgramGroupPage=yes
SourceDir=..
OutputDir=installer\Output
OutputBaseFilename=OctaveFuzz-Setup
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
PrivilegesRequired=admin

[Types]
Name: "full"; Description: "Full installation"
Name: "custom"; Description: "Custom installation"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plugin"; Types: full custom; Flags: fixed
Name: "standalone"; Description: "Standalone application"; Types: full

[Files]
Source: "dist\VST3\Octave Fuzz.vst3\*"; DestDir: "{commoncf64}\VST3\Octave Fuzz.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion; Components: vst3
Source: "dist\Standalone\Octave Fuzz.exe"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist; Components: standalone

[Icons]
Name: "{autoprograms}\Octave Fuzz"; Filename: "{app}\Octave Fuzz.exe"; Components: standalone
