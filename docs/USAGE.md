# CastMeter 使用说明

CastMeter 是**纯测量工具**：音频原样直通，不改声音。有两种形态：

- **VST3 插件**：挂在宿主（OBS / Reaper 等）里测量直播信号
- **Standalone 独立应用**：直接测量声卡/虚拟声卡信号

## 界面与指标

界面分三列（可中/英文切换，由 language 参数控制）：

| 指标 | 含义 | 说明 |
| --- | --- | --- |
| **M 瞬时** (Momentary) | 400ms 窗口响度 | 反应最快，跟随声音实时跳动 |
| **S 短期** (Short-term) | 3s 窗口响度 | 曲线图绘制的主线，和目标线对比看长期走势 |
| **I 综合** (Integrated) | 全局积分响度 | 从开始测量（或上次重置）累计的总体响度，即直播平台审核的目标值 |
| **响度范围** (LRA) | 响度动态范围 | EBU Tech 3342，10%~95% 百分位差，值越大起伏越大 |
| **PLR** | 峰值响度比 | TruePeak max − I，衡量"峰值超出响度"的程度 |
| **PSR** | 峰值短期比 | TruePeak max − Max S，可开关（showPsr） |
| **真峰值** (TruePeak) | 过采样真峰值 dBTP | 平台审核的关键指标，> -1 dBTP 有削波风险 |
| **采样峰值** (SamplePeak) | 原始采样峰值 dBFS | |
| **波峰系数** (Crest) | 窗口峰值 / 滑动 RMS | 可开关（showCrest） |
| **时长** | 累计积分时长 | 自上次重置起 |

### 视觉元素

- **目标线**：琥珀色虚线/色带（±1 LU），横贯条形表与曲线图，默认 -16 LUFS
- **条形分带颜色**：±1 LU 内达标（绿/正常带）、>+3 LU 严重超标（红带）
- **历史曲线**：M 细线（蓝）、S 粗线（白），右端为当前时刻，向左滚动；
  鼠标悬停显示该时刻的 L/R/M/S 数值与相对现在的秒数
- **数值面板**：右侧七行（LRA/PLR/PSR/TP/SP/Crest/时长），无效值显示 `--`
- **L/R 电平表**：左列竖向条形，带 -1 dBTP 风险线（红），单声道时 R 显示 `--`；
  另有峰值保持线（近期峰值横线标记，≥ -1 dBFS 变红），保持时长在设置弹窗调整
  （关闭 / 1 / 2 / 4 秒 / 常驻；期满后以 20 dB/s 下落）
- **M/S 视图开关**：左列在 L/R 电平表与 M/S 条形表之间切换
- **设置弹窗**（底部「设置」按钮）：低频设置集中于此，界面语言 / 主题（深色/浅色）/
  量程下限（-50/-60）/ PSR・Crest 行开关 / 播放自动重置；
  Standalone 额外有输出静音开关与音频设备设置入口；点击遮罩或「完成」关闭

### 读数门控

M/I 需 400ms、S 需 3s 的完整窗口才输出有效值；低于 -99 LUFS/dBTP 或
非有限值统一显示 `--`。刚开播数字短暂显示 `--` 属正常现象。

## 参数一览

| 参数 | 取值 | 默认 | 说明 |
| --- | --- | --- | --- |
| Target LUFS | -30 ~ -5（0.1 步进） | -16 | 目标响度；界面预设下拉 -14 / -16 / -23 / 自定义 |
| History minutes | 1 / 5 / 10 / 30 | 10 | 历史曲线时长（分钟），变更保留已有数据 |
| Meter range | -50 / -60 | -50 | 条形表量程下限 LUFS |
| Peak hold | Off / 1 s / 2 s / 4 s / Hold | 1 s | 左侧电平表峰值保持线的保持时长；常驻不自动下落 |
| Theme | 深色 / 浅色 | 深色 | 界面色板 |
| Show PSR | 开/关 | 开 | 数值面板是否显示 PSR 行 |
| Show Crest | 开/关 | 开 | 数值面板是否显示 Crest 行 |
| Reset on play | 开/关 | **关** | 播放开始时自动重置积分；OBS 场景保持关闭以免反复清零 |
| Language | 中文 / English | 中文 | 界面语言 |
| Mute output | 开/关 | 关（首启引导后自动开） | 仅 Standalone 生效：静音输出防反馈，测量照常；宿主内隐藏 |

**状态保存**：全部参数随宿主工程保存/恢复（getStateInformation），
另随工程保存的还有：M/S 视图开关、曲线显示范围、窗口大小。
**重置按钮**是命令而非可自动化参数，不随工程保存。

## VST3 插件使用

### 安装

构建时用默认 `CASTMETER_COPY_PLUGIN=ON` 会自动复制到系统插件目录；
或手动复制：

- Windows：把 `CastMeter.vst3` 整个文件夹放入 `C:\Program Files\Common Files\VST3\`
- macOS：放入 `/Library/Audio/Plug-Ins/VST3/`

### OBS Studio

1. 直播场景的音频源（麦克风/桌面声音）→ 右键「滤镜」
2. 添加「VST 2.x 插件」不需要；选 **「VST 3 插件」** 滤镜
3. 点击「打开插件界面」→ 选择 CastMeter

> OBS 一个滤镜实例只测一个音频源。要同时测麦克风和背景音乐，
> 可以给两个源各挂一个 CastMeter（界面分别显示各自的 I/S/M）。

### Reaper

菜单 Insert → Virtual Instrument on new track... 不适用于特效插件；
推荐：新建轨道 → FX → 输入 `CastMeter` → 加载。轨道设为监听输入即可测量。

## Standalone 独立应用

独立应用用于直接测量系统/声卡信号，配合虚拟声卡可抓取直播软件的音频。

### 音频输入：两种来源

1. **麦克风**：直接说话即可测试（系统会弹出麦克风权限弹窗，点「允许」）。
2. **虚拟声卡（推荐，抓直播/系统声音）**：
   - **Windows**：
     - [VB-CABLE](https://vb-audio.com/Cable/)（免费，装完出现 `CABLE Input/Output`）
     - 或 [VoiceMeeter](https://vb-audio.com/Voicemeeter/)（可同时听声+测声）
     - 路由方式：把要测量的程序（如 OBS / 播放器）的输出设备选成 `CABLE Input`，
       CastMeter 的输入设备选 `CABLE Output`
   - **macOS**：推荐 [BlackHole](https://existential.audio/)：
     ```sh
     brew install blackhole-2ch      # 2 声道版本即可
     ```
     路由方式：把要测量的程序的输出设备选成 `BlackHole 2ch`，
     或用「音频 MIDI 设置」创建多输出设备（扬声器 + BlackHole 同时出声）。

### Standalone 专属功能

- **输出静音开关**（设置弹窗）：默认开启，防麦克风→扬声器反馈啸叫；测量照常进行，
  只是不出声。需要监听时取消勾选（仅 Standalone 显示，插件宿主内无此开关）
- **音频设备入口**（设置弹窗）：直接打开音频/MIDI 设置对话框，与菜单栏 Options 等效
- **窗口置顶开关**：直播时让 CastMeter 浮在 OBS 上方；偏好记忆，重开恢复
- **首次启动引导页**：选择设备 → 虚拟声卡推荐 → 静音说明；「开始使用」后不再出现
- **设备记忆**：输入设备选择、窗口位置自动记忆（JUCE 内置），下次启动直接恢复

### 选择输入设备

菜单栏 `Options → Audio/MIDI Settings`：

- **Input**：选虚拟声卡（测系统声音）或麦克风（测说话）
- **Output**：随意；**注意反馈啸叫** —— 若输入是麦克风、输出是扬声器且开外放，
  请戴耳机（或开启输出静音开关）

### macOS 安装与首次打开（Gatekeeper）

- dmg 已做 ad-hoc 签名，可直接双击挂载；拖拽 CastMeter.app 到 Applications、
  VST3 拷到 `/Library/Audio/Plug-Ins/VST3/`（Finder 中拖拽时按提示输入管理员密码）
- **首次运行若提示"无法验证开发者"**：右键 CastMeter.app → 「打开」，
  或 `系统设置 → 隐私与安全性` 底部点「仍要打开」——本项目未经 Apple 公证
  （Developer ID 公证需付费开发者账号），这是所有未公证开源插件的通用限制
- 若 dmg 本身被拒（多见于第三方下载工具带隔离标记）：
  `xattr -d com.apple.quarantine ~/Downloads/CastMeter-*-macos.dmg` 后重试

### macOS 麦克风权限

- 首次打开音频输入时系统会弹权限窗，选「允许」
- 若错过弹窗或之前被静默拒绝：
  `系统设置 → 隐私与安全性 → 麦克风 → 勾选 CastMeter`，然后重启 CastMeter
- 权限依赖应用内 Info.plist 的 `NSMicrophoneUsageDescription`
  （构建流程已自动注入，见根 CMakeLists.txt）

### 信号确认

有信号时 M/S/I 数字跳动、历史曲线从右缘向左滚动；无声或被拒绝时显示 `--`。
若选了虚拟声卡但没有程序往里出声，读数自然是 `--`，先检查路由。

> 注意：若用强制方式杀进程（任务管理器/Stop-Process），未保存的状态（引导页标记、
> 参数变更）会丢失；正常点窗口 × 关闭则全部自动保存。

## 常见问题

**Q：数字一直显示 `--`？**
检查输入是否有信号：VST3 模式确认宿主把音频路由到了挂载轨道/滤镜；
Standalone 模式确认输入设备选择与系统路由。

**Q：I 值和 Youlean Loudness Meter 对不上？**
确认两边从同一时刻开始测量（或都执行了重置）；libebur128 直方图模式对短信号
有约 ±0.05 LU 的量化误差，属正常精度范围。

**Q：OBS 里重置后马上又清零？**
检查 `Reset on play` 参数是否误开（OBS 场景切换会触发宿主播放回调）。

**Q：窗口关了再开，曲线还在吗？**
在。Processor 常驻 30Hz Timer 持续累积历史，窗口关闭不丢数据，
重开曲线连续。
