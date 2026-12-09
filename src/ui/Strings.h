#pragma once

// 界面文案表。
// 所有含非 ASCII 的字面量必须 u8 + fromUTF8（JUCE String(const char*) 按 ASCII 解释）。

namespace castmeter::ui
{
struct UiStrings
{
    const char* momentary;      // M
    const char* shortTerm;      // S
    const char* integrated;     // I
    const char* lra;
    const char* plr;
    const char* psr;
    const char* truePeak;
    const char* samplePeak;
    const char* crest;
    const char* duration;
    const char* target;
    const char* history;
    const char* waitingHost;
    const char* secondsSuffix;  // 悬停"…秒"
    const char* at;             // 悬停"此刻"
    const char* pointsSuffix;   // "…点"
    const char* droppedPrefix;  // "队列满丢弃"
    const char* headerSubtitle; // 标题副文案
    const char* muteOutput;     // 输出静音开关（Standalone）
    const char* alwaysOnTop;    // 窗口置顶开关（Standalone）
    const char* guideTitle;     // 引导页标题（Standalone）
    const char* guideLine1;     // 引导页：选择设备
    const char* guideLine2;     // 引导页：虚拟声卡
    const char* guideLine3;     // 引导页：输出静音说明
    const char* guideStart;     // 引导页：开始按钮
    // 底部控制条 + 设置弹窗
    const char* reset;          // 重置按钮
    const char* settings;       // 设置按钮
    const char* settingsTitle;  // 设置弹窗标题
    const char* done;           // 设置弹窗：完成按钮
    const char* language;       // 设置弹窗：界面语言
    const char* theme;          // 设置弹窗：主题
    const char* themeDark;      // 设置弹窗：主题-深色
    const char* themeLight;     // 设置弹窗：主题-浅色
    const char* meterFloor;     // 设置弹窗：电平表量程下限
    const char* showPsrRow;     // 设置弹窗：显示 PSR 行
    const char* showCrestRow;   // 设置弹窗：显示 Crest 行
    const char* resetOnPlay;    // 设置弹窗：宿主播放时自动重置
    const char* minuteShort;    // 历史时长单位："min" / "分钟"
    const char* audioDevices;   // 设置弹窗：音频/MIDI 设置入口（Standalone）
    const char* muteOutputTip;  // 输出静音悬停说明
    const char* onTopTip;       // 窗口置顶悬停说明
    const char* targetScene[6]; // 目标预设短文案（下拉框与菜单，选中 -16/-14/-20/-23/-24/自定义）
    const char* targetDesc[6];  // 目标预设完整说明（悬停提示）
    const char* peakHold;       // 设置弹窗：峰值保持
    const char* peakHoldChoice[5]; // 峰值保持档位：关闭/1/2/4 秒/常驻
};

inline UiStrings getStrings (bool english)
{
    if (english)
        return { "M Momentary", "S Short-term", "I Integrated",
                 "Loudness range", "PLR", "PSR",
                 "True peak", "Sample peak", "Crest",
                 "Duration", "Target", "History",
                 "Waiting for host (prepareToPlay)", "s ago", "Now", " pts", " dropped",
                 "Live loudness meter",
                 "Mute output", "On top",
                 "Welcome to CastMeter",
                 "1. Pick an input device: menu Options -> Audio/MIDI Settings; Input: microphone or virtual sound card",
                 "2. To meter system/live audio, use a virtual sound card (Windows: VB-CABLE, macOS: BlackHole); routing: docs/USAGE.md",
                 "3. \"Mute output\" is ON by default to prevent mic->speaker feedback; untick it only if you need monitoring",
                 "Get started",
                 "Reset", "Settings", "Settings", "Done",
                 "Language", "Theme", "Dark", "Light",
                 "Meter floor", "Show PSR row", "Show Crest row",
                 "Auto-reset on play", "min",
                 "Audio/MIDI settings…",
                 "Prevents mic->speaker feedback; metering is not affected",
                 "Keep the window above others, e.g. on top of OBS",
                 { "-16 Live/Podcast", "-14 YouTube", "-20 Twitch",
                   "-23 EBU R128", "-24 ATSC TV", "Custom" },
                 { "Live streaming / podcast (default)", "YouTube / Spotify", "Twitch / gaming",
                   "EBU R128 broadcast", "ATSC television", "Custom target" },
                 "Peak hold",
                 { "Off", "1 s", "2 s", "4 s", "Hold" } };

    return { u8"M 瞬时", u8"S 短期", u8"I 综合",
             u8"响度范围", u8"峰值响度比", u8"峰值短期比",
             u8"真峰值", u8"采样峰值", u8"波峰系数",
             u8"时长", u8"目标", u8"历史",
             u8"等待宿主初始化（prepareToPlay）", u8" 秒前", u8"此刻", u8" 点", u8" 队列满丢弃",
             u8"直播响度表",
             u8"输出静音", u8"置顶",
             u8"欢迎使用 CastMeter",
             u8"1. 选择输入设备：菜单 Options → Audio/MIDI Settings，Input 选麦克风或虚拟声卡",
             u8"2. 测量系统/直播声音推荐虚拟声卡（Windows: VB-CABLE，macOS: BlackHole），路由方法见 docs/USAGE.md",
             u8"3. 默认已开启「输出静音」防止麦克风→扬声器啸叫；需要监听请取消勾选",
             u8"开始使用",
             u8"重置", u8"设置", u8"设置", u8"完成",
             u8"界面语言", u8"主题", u8"深色", u8"浅色",
             u8"量程下限", u8"显示 PSR 行", u8"显示 Crest 行",
             u8"播放时自动重置", u8"分钟",
             u8"音频/MIDI 设置…",
             u8"防止麦克风→扬声器反馈啸叫；测量不受影响",
             u8"窗口置顶，直播时浮在 OBS 上方",
             { u8"-16 直播/播客", u8"-14 YouTube", u8"-20 Twitch/游戏",
               u8"-23 EBU 广播", u8"-24 ATSC 电视", u8"自定义" },
             { u8"直播/播客（默认）", u8"YouTube / Spotify", u8"Twitch / 游戏",
               u8"EBU R128 广播", u8"ATSC 电视", u8"自定义目标" },
             u8"峰值保持",
             { u8"关闭", u8"1 秒", u8"2 秒", u8"4 秒", u8"常驻" } };
}
}
