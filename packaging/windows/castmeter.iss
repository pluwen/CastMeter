; CastMeter Windows 安装包脚本（Inno Setup 6）
; 用法：ISCC packaging\windows\castmeter.iss
;       CI 会传 /DAppVersion=<版本>（从 CMakeLists 提取），避免与工程版本脱节
; 前置：先完成 Release 构建（build\CastMeter_artefacts\Release\ 下有产物）
; 产物：Output\CastMeter-<版本>-windows-setup.exe

#define AppName "CastMeter"
; 未外部传入时的兜底默认值；发布一律以 CI /D 传入为准
#ifndef AppVersion
#define AppVersion "0.6.2"
#endif
#define AppPublisher "pluwen"
#define BuildDir "..\..\build\CastMeter_artefacts\Release"

[Setup]
AppId={{7A6E5B2C-3F4D-4E8A-9B1C-D2F0A9C31E55}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher={#AppPublisher}
DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
; VST3 需写入 Common Files，需要管理员权限
PrivilegesRequired=admin
OutputDir=Output
OutputBaseFilename=CastMeter-{#AppVersion}-windows-setup
Compression=lzma2/max
SolidCompression=yes
ArchitecturesInstallIn64BitMode=x64compatible
WizardStyle=modern
UninstallDisplayIcon={app}\CastMeter.exe

[Languages]
; 官方仅内置英文；ChineseSimplified.isl 属非官方语言包，为保证 CI 可复现不外接下载。
; 安装器界面英文为一次性流程，应用本身仍是中文界面。

[Files]
; Standalone 应用
Source: "{#BuildDir}\Standalone\CastMeter.exe"; DestDir: "{app}"; Flags: ignoreversion
; VST3 插件（整目录：Contents\x86_64-win\CastMeter.vst3）
Source: "{#BuildDir}\VST3\CastMeter.vst3\*"; DestDir: "{commoncf64}\VST3\CastMeter.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\CastMeter.exe"

[Run]
Filename: "{app}\CastMeter.exe"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
; 卸载时清理 VST3 目录（recursesubdirs 安装的文件会被正常卸载，这里兜底空目录）
Type: dirifempty; Name: "{commoncf64}\VST3\CastMeter.vst3"
