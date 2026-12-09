# CastMeter 架构说明

本文档描述 CastMeter 的模块划分、线程模型与数据流。

## 总体设计

```
┌─────────────────────────── VST3 / Standalone ───────────────────────────┐
│                                                                          │
│  音频线程                      消息线程（Timer 30Hz）                      │
│  ┌──────────────────┐          ┌───────────────────────┐                 │
│  │ PluginProcessor  │          │ Processor Timer       │                 │
│  │  process()       │  100ms   │  排空 SpscRing        │                 │
│  │  LoudnessEngine  │──快照──▶ │  汇入 HistoryBuffer   │                 │
│  │  (libebur128)    │ SpscRing │                       │                 │
│  └──────────────────┘          └──────────┬────────────┘                 │
│        音频直通（不改声音）                 │ 读取                          │
│                               ┌──────────▼────────────┐                 │
│                               │ PluginEditor (30fps)  │                 │
│                               │  HistoryGraph / Meter │                 │
│                               │  Bar / ChannelMeter / │                 │
│                               │  NumericPanel         │                 │
│                               └───────────────────────┘                 │
└──────────────────────────────────────────────────────────────────────────┘
```

## 模块划分

```
src/
├── core/          纯 C++ 测量核心，禁止依赖 JUCE，全部可单元测试
│   ├── LoudnessEngine.{h,cpp}   libebur128 的 Pimpl 封装（M/S/I/LRA/TP/SP）
│   ├── MeterSnapshot.h          单次快照（M/S/I/LRA/PLR/PSR/Crest/TP/SP/时长）
│   ├── SpscRing.h               无锁单生产者单消费者环形队列（音频线程→消息线程）
│   ├── HistoryBuffer.h/.cpp     历史曲线环形缓冲（默认 6000 点/10min，最大 18000 点）
│   ├── Db.{h,cpp}               dB/线性换算工具
│   └── CoreInfo.h
├── plugin/
│   ├── PluginProcessor.{h,cpp}  音频处理 + 参数(APVTS) + 快照汇入 Timer
│   └── PluginEditor.{h,cpp}     编辑器布局、参数控件、窗口大小持久化
└── ui/
    ├── HistoryGraph.{h,cpp}     M/S 历史曲线（抽稀绘制、目标线±1 LU 带、悬停读数）
    ├── MeterBar.{h,cpp}         M/S 条形表（EBU 风格刻度、目标线、分带颜色）
    ├── ChannelMeter.{h,cpp}     L/R 竖向电平表（-1 dBTP 风险线、单声道显示 --）
    ├── NumericPanel.{h,cpp}     右侧七行数值面板（中/英文标签）
    ├── LoudnessBand.h           分带纯函数（达标/偏移/严重）
    ├── Theme.h                  深色/浅色 Palette
    ├── ControlsLookAndFeel.h    控件外观
    └── Strings.h                双语文案表（u8 字面量 + fromUTF8）
```

**依赖方向**：`ui → plugin → core`；`core` 不依赖 JUCE，可独立于 JUCE 单测。

## 关键机制

### 音频线程零分配

- LoudnessEngine 用双缓冲槽位实现重置：界面线程预先重建备用槽，
  音频线程在 process 开头原子切换指针，旧状态延迟到消息线程销毁
  （libebur128 无 reset API，这是由此衍生的替代方案）
- 直方图模式（0.1 dB 分箱）处理路径无分配，已核查 libebur128 源码
- 快照 → SpscRing `push`：满时丢弃最新并计数（不阻塞音频线程），
  丢弃数随快照传递，界面状态栏可见"队列满丢弃 N 点"

### 数据流节拍

- 音频线程每 100ms 产出一个 MeterSnapshot 压入 SpscRing
- 消息线程 Timer（30Hz，Processor 常驻，**编辑器关闭也运行**）排空队列
  汇入 HistoryBuffer → 窗口关闭不丢数据、重开曲线连续
- Max M/S 在 process 内每 100ms 主动读窗口并更新最大值
  （不依赖快照节奏，避免峰值丢失）

### 读数门控与显示

- M/I 需 400ms、S 需 3s 满窗口（libebur128 对不完整窗口返回部分读数）
- 低于 -99 LUFS/dBTP 或非有限值 → -INF，界面显示 `--`

### 参数与状态

- APVTS 持久化参数：targetLufs / historyMinutes / meterRange / theme /
  showPsr / showCrest / resetOnPlay / language
- state 属性额外保存：msView、displaySeconds、windowW/H（窗口大小，resized 时写入）
  —— 全部随 getStateInformation/setStateInformation 随宿主工程存取
- 重置按钮是命令而非可自动化参数

## 测试

Catch2 v3，`tests/` 下 29 用例 / 3521 断言：

| 文件 | 覆盖 |
| --- | --- |
| test_engine.cpp | EBU 3341 合成参考值（±0.1 LU / TP ±0.2 dB）、EBU 3342 LRA（±1 LU）、读数门控、任意块大小一致（1~65536）、采样率一致（44.1k~96k）、重置、NaN/Inf 输入 |
| test_history.cpp | HistoryBuffer 环形回绕、容量变更保留数据、SpscRing 20 万样本并发零丢失零乱序 |
| test_smoke.cpp | libebur128 集成冒烟、Db 工具 |
| Bs1770Reference.h | 3341 测试用的合成信号生成器 |

```sh
ctest --test-dir build -C Release --output-on-failure   # Windows
ctest --test-dir build --output-on-failure              # macOS/Linux
```

## 依赖

| 依赖 | 版本 | 角色 |
| --- | --- | --- |
| JUCE | 9.0.7 | 框架：音频/图形/插件封装（仅用 audio_utils / audio_processors / audio_devices / audio_basics / data_structures / gui_basics / graphics / events / core，不用 juce_dsp / juce_opengl / juce_gui_extra） |
| libebur128 | v1.2.6 | BS.1770 响度/真峰值测量（静态链接） |
| Catch2 | v3.16.1 | 单元测试（仅测试目标） |

版本号在根 `CMakeLists.txt` 以 FetchContent GIT_TAG 固定。
构建说明见 [BUILD.md](BUILD.md)。
