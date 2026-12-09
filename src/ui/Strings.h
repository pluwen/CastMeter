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
                 "Get started" };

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
             u8"开始使用" };
}
}
