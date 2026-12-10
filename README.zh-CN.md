# CastMeter

[![CI](https://github.com/pluwen/castmeter/actions/workflows/ci.yml/badge.svg)](https://github.com/pluwen/castmeter/actions/workflows/ci.yml)

[English](README.md) | 简体中文

响度表插件（EBU R128 / LUFS）：纯测量工具，音频原样直通，不改声音。
目标宿主 OBS（VST3 滤镜），兼容 Reaper 等主流 DAW，另提供 Standalone 独立应用；
直播、播客、混音监看均可使用。

<p align="center">
  <img src="docs/images/screenshot-main.png" alt="CastMeter 主界面（Standalone，深色主题）" width="800">
</p>

## 功能特性

- **EBU R128 / ITU-R BS.1770 测量**：M（瞬时）/ S（短期）/ I（综合）响度，
  TruePeak / SamplePeak 真峰值与采样峰值
- **动态参数**：LRA（响度范围，EBU Tech 3342）、PLR、PSR、Crest、积分时长
- **可视化**：M/S 历史曲线（1~30 分钟，悬停读数）、M/S 与 L/R 条形表、
  目标线（±1 LU 琥珀色带）、分带颜色（超标告警）
- **直播友好**：目标预设（-14 / -16 / -23 LUFS）、量程切换（-50 / -60）、
  重置按钮（可设播放时自动重置，OBS 场景默认关）、窗口关闭不丢数据
- **界面**：深色/浅色主题、中文/English 切换、HiDPI、窗口大小随宿主工程保存
- **Standalone 专属**：输出静音（防反馈啸叫，设置弹窗内）、窗口置顶、首次启动引导页、设备/窗口记忆
- **设置弹窗**：语言/主题/量程/PSR・Crest 行/播放自动重置等低频设置集中在「设置」弹窗
- **形态**：VST3 插件 + Standalone 独立应用；Windows / macOS 双平台

## 平台状态

| 平台 | VST3 | Standalone | 测试 |
| --- | --- | --- | --- |
| Windows 10/11（MSVC v143） | ✅ | ✅ | ✅ 29 用例 / 3521 断言 |
| macOS 11+（Apple Clang） | ✅ | ✅ | ✅ |

## 快速开始

推荐用 CMake Presets（自动选择平台生成器与选项）：

```sh
cmake --preset windows-release       # 或 macos-release
cmake --build --preset windows-release
ctest --preset windows-release       # 29 用例 / 3521 断言
```

手动命令（与 CI 相同，两平台通用）：

```sh
cmake -S . -B build -DCASTMETER_COPY_PLUGIN=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

> Windows 注意：路径必须纯 ASCII（configure 阶段会自动检测并报错），
> 详见 [docs/BUILD.md](docs/BUILD.md)。

产物：

- VST3：`build/CastMeter_artefacts/Release/VST3/CastMeter.vst3`
- Standalone：`build/CastMeter_artefacts/Release/Standalone/`（macOS 为 `CastMeter.app`，Windows 为 `CastMeter.exe`）

依赖（FetchContent 自动下载，无需手动安装）：

| 依赖 | 版本 |
| --- | --- |
| JUCE | 9.0.7 |
| libebur128 | v1.2.6 |
| Catch2 | v3.16.1（仅测试） |

## 文档

| 文档 | 内容 |
| --- | --- |
| [docs/BUILD.md](docs/BUILD.md) | 构建指南：工具链安装、Windows/macOS 步骤、构建选项、已知问题 |
| [docs/USAGE.md](docs/USAGE.md) | 使用说明：指标含义、参数一览、OBS/Reaper 配置、虚拟声卡路由、常见问题 |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | 架构说明：模块划分、线程模型与数据流、关键机制、测试覆盖 |

## 设计目标

- 音频线程零分配零锁：测量核心重置采用双缓冲槽位交换，快照走无锁 SPSC 队列
- 运行库静态链接（Windows 免装 VC Redist；macOS 部署目标 11.0）
- UI CPU 占用 < 2% @30fps：曲线抽稀 + 预分配顶点数组，仅重绘自身

## 许可

- 本项目代码以 [MIT License](LICENSE) 发布，Copyright (c) 2026 pluwen (普鲁文)
- ⚠️ 注意：JUCE 框架为 **AGPLv3 / 商业双许可**，构建分发的插件随链接 JUCE 需遵守其条款
  （开源场景一般适用 AGPLv3；闭源/商用需购买 JUCE 商业许可，见 juce.com）
- libebur128（MIT）、Catch2（BSL-1.0）随源码分发时保留各自许可声明即可
