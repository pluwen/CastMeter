# CastMeter 构建指南

本文档说明如何在 Windows / macOS 上从源码构建 CastMeter（VST3 插件 + Standalone 独立应用 + 单元测试）。

## 环境要求

| 依赖 | 最低版本 | 说明 |
| --- | --- | --- |
| CMake | 3.22 | 4.x 可用（根 CMakeLists.txt 已设 `CMAKE_POLICY_VERSION_MINIMUM 3.5` 兼容旧三方项目） |
| C++17 编译器 | — | Windows 用 MSVC v143；macOS 用 Apple Clang（Xcode 12+） |
| Git | 任意 | FetchContent 拉取依赖需要 |
| JUCE | 9.0.7 | 自动下载，无需手动安装 |
| libebur128 | v1.2.6 | 自动下载 |
| Catch2 | v3.16.1 | 自动下载（仅测试目标） |

所有三方依赖通过 CMake FetchContent 在首次配置时自动克隆（GIT_TAG 固定版本），
无需手动安装；首次配置需要联网，耗时约 2~5 分钟。

## 快速开始（CMake Presets，推荐）

仓库提供 `CMakePresets.json`，自动选择平台生成器与默认选项：

```sh
cmake --preset windows-release        # Windows（VS 2022 x64，COPY_PLUGIN=OFF）
cmake --preset macos-release          # macOS（Xcode，COPY_PLUGIN=ON）
cmake --build --preset windows-release
ctest  --preset windows-release
```

各平台手工步骤见下文。

## Windows 构建

### 1. 安装工具链

用 winget 一键安装（或从官网手动安装）：

```powershell
winget install -e --id Kitware.CMake
winget install -e --id Microsoft.VisualStudio.2022.BuildTools --override "--quiet --wait --norestart --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
```

`--includeRecommended` 会带上 MSVC 编译器、Windows SDK、以及 VS 自带的 CMake/Ninja。

安装后**新开一个终端**让 PATH 生效，验证：

```powershell
cmake --version
```

### 2. 配置与编译

```powershell
cd D:\dev\castmeter        # 路径必须是纯 ASCII（见下方已知问题）
cmake -S . -B build -DCASTMETER_COPY_PLUGIN=OFF
cmake --build build --config Release --parallel
```

> Visual Studio 生成器是多配置构建，`--config Release` 必须带；
> `-DCMAKE_BUILD_TYPE` 对 VS 生成器无效。

### 3. 运行测试

```powershell
.\build\Release\CastMeterTests.exe
```

或用 CTest：`ctest --test-dir build -C Release --output-on-failure`。

### 4. 运行 Standalone

```
build\CastMeter_artefacts\Release\Standalone\CastMeter.exe
```

### Windows 已知问题

1. **构建路径不能含中文/非 ASCII 字符**：JUCE 的辅助工具 `juceaide.exe` 在
   非 ASCII 路径下生成 `.rc` 资源文件时会直接崩溃（Unhandled exception）。
   请把项目放在纯 ASCII 路径（如 `D:\dev\castmeter`）。
   configure 阶段已内置检测：路径含非 ASCII 时会直接报错并给出指引，
   不再等到编译中途才失败。
2. **`CASTMETER_COPY_PLUGIN=ON`（默认）需要管理员权限**：构建后要把 VST3 复制到
   `C:\Program Files\Common Files\VST3\`。普通权限终端下构建会在复制一步报错。
   建议：日常开发用 `-DCASTMETER_COPY_PLUGIN=OFF`，需要安装插件时以管理员身份构建，
   或手动复制 `CastMeter.vst3` 目录到系统插件目录。
3. **MSVC 对编译期常量除零直接报错**（C2124）：代码中不要使用 `-1.0 / 0.0`
   这类写法表示无穷，请用 `std::numeric_limits<double>::infinity()`
   （历史问题已修复，新代码请遵守）。

## macOS 构建

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

- 发布通用二进制：加 `-DCASTMETER_OSX_UNIVERSAL=ON`（arm64;x86_64）
- 安装/更新 Standalone 到 /Applications：
  ```sh
  cmake --build build --target install_standalone
  ```
- 麦克风权限：构建流程自动向 Standalone 的 Info.plist 注入
  `NSMicrophoneUsageDescription`（见 `cmake/InjectMicUsagePlist.cmake`）

## 构建选项

| 选项 | 默认 | 说明 |
| --- | --- | --- |
| `CASTMETER_COPY_PLUGIN` | Windows `OFF` / 其余 `ON` | 构建后复制 VST3 到系统插件目录（便于 Reaper/OBS 实测）。Windows 下需要管理员权限，故 Windows 默认 OFF |
| `CASTMETER_OSX_UNIVERSAL` | `OFF` | macOS 构建 arm64;x86_64 通用二进制（发布用） |
| `CASTMETER_CODESIGN_IDENTITY` | `-`（ad-hoc） | macOS 签名身份；发布填 `Developer ID Application: ...`，VST3/.app 构建后自动 codesign |
| `CASTMETER_SIGN_PFX` | 空 | Windows 签名证书 PFX 路径；非空时 VST3/exe 构建后自动 signtool 签名 |
| `CASTMETER_SIGNTOOL_PATH` | 空 | signtool.exe 完整路径（随 `CASTMETER_SIGN_PFX` 一起用） |
| `CASTMETER_SIGN_PFX_PASSWORD` | 空 | PFX 密码 |
| `CASTMETER_SIGN_TIMESTAMP` | digicert | RFC3161 时间戳服务器 |

Release 配置默认启用体积优化（LTO、死代码剔除、符号隐藏）：
实测 VST3 6.9 MB、Standalone 9.0 MB（静态运行库）。

## 打包与发布

- **Windows 安装包**（Inno Setup 6）：先构建，再
  ```powershell
  & "C:\Program Files (x86)\Inno Setup 6\ISCC.exe" packaging\windows\castmeter.iss
  ```
  产物 `packaging\windows\Output\CastMeter-<版本>-windows-setup.exe`（装 Standalone + VST3，需管理员）
- **macOS dmg**：
  ```sh
  ./packaging/macos/make_dmg.sh 0.6.0
  ```
  产物 `dist/CastMeter-<版本>-macos.dmg`（含 .app + VST3，拖拽安装）。
  脚本对 dmg 做 ad-hoc codesign：macOS 12.3+ 对带 quarantine 的未签名 dmg
  会拒绝挂载（提示“不支持”），ad-hoc 签名可避免；对外正式分发仍需
  Developer ID 签名 + 公证
- **自动发布**：打 tag 触发（需与 project VERSION 一致，workflow 内校验）：
  ```sh
  git tag v0.6.1 && git push origin v0.6.1
  ```
  CI 双平台构建 + 测试 + pluginval 验证 + 打包 + 自动挂到 GitHub Release
  （与普通 push 同一条 workflow，发布步骤仅在 tag 时执行）。对外分发的签名/公证
  需先配好证书（见上方签名选项）
- **Release 正文**：发版前更新根目录 `RELEASE_NOTES.md`——结构固定为英文在前、
  中文在后；CI 挂产物时读取该文件作为 Release 正文，并在末尾追加自动生成的
  Full Changelog 链接。Windows 安装包版本号由 CI 从 CMakeLists 自动提取，
  iss 里的默认值仅手工打包兜底

## 产物路径

| 产物 | 路径 |
| --- | --- |
| VST3 插件 | `build/CastMeter_artefacts/Release/VST3/CastMeter.vst3` |
| Standalone（Windows） | `build/CastMeter_artefacts/Release/Standalone/CastMeter.exe` |
| Standalone（macOS） | `build/CastMeter_artefacts/Release/Standalone/CastMeter.app` |
| 单元测试 | `build/Release/CastMeterTests` |

系统 VST3 插件目录（`CASTMETER_COPY_PLUGIN=ON` 时构建后自动复制）：

- Windows：`C:\Program Files\Common Files\VST3\`
- macOS：`/Library/Audio/Plug-Ins/VST3/`
