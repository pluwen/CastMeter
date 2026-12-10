<!--
Release notes 模板（CI 发布时读取，作为 GitHub Release 正文）。

用法：每次打 tag 发版【之前】更新本文件——
  1. 写入新版本的更新信息，结构固定：English 在前，简体中文在后；
  2. 提交并随 tag 一起 push，CI 会自动将本文件内容 + 自动生成的
     Full Changelog 链接挂到 Release；
  3. 各小节标题双语对照：Fixed/修复、Added/新增、Changed/变更、
     Notes/用户须知，按需取舍。
-->

## English

### Fixed

- **Build**: Bundles are now self-checked after packaging — the code signature and
  the macOS microphone usage description are verified at the end of the build.
  A partially-built bundle previously caused macOS to silently deny microphone
  access (no permission prompt, input stuck at zero); broken bundles now fail the
  build instead of being installed.
- **Release**: The Windows installer version is now extracted from `CMakeLists.txt`
  automatically (`ISCC /DAppVersion`), fixing artifacts mislabeled as 0.6.0 due to
  a hardcoded version in the Inno Setup script.

### Changed

- **Docs**: The README now defaults to English; the Chinese version moved to
  [README.zh-CN.md](README.zh-CN.md) with language switch links at the top.

### Notes for macOS users

If you rebuilt CastMeter locally and the microphone stopped working, this release
fixes the root cause. After installing, grant microphone access when prompted
(System Settings → Privacy & Security → Microphone → CastMeter) if needed.

## 简体中文

### 修复

- **构建**：打包后自检产物——校验代码签名与 macOS 麦克风权限声明
  （`NSMicrophoneUsageDescription`）是否在位。此前半截构建产物会让 macOS 静默
  拒绝麦克风（无权限弹窗、输入恒为零）；现在坏产物直接构建失败，不再流出
  可安装的坏包。
- **发布**：Windows 安装包版本号改为从 `CMakeLists.txt` 自动提取
  （`ISCC /DAppVersion`），修复 Inno Setup 脚本硬编码版本导致 v0.6.2 产物
  错标为 0.6.0 的问题。

### 变更

- **文档**：README 默认英文，中文版移至 [README.zh-CN.md](README.zh-CN.md)，
  顶部可切换语言。

### macOS 用户须知

如果你本地重新构建后麦克风收不到声音，本版本已修复根因。安装后如仍无输入，
请在「系统设置 → 隐私与安全性 → 麦克风」中勾选 CastMeter 并重启应用。
