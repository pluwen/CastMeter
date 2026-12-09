#pragma once

// 项目级常量。纯 C++、无 JUCE 依赖，
// 供 core、插件界面、测试三方共用。

namespace castmeter::core
{
inline constexpr const char* projectName  = "CastMeter";
// 与根 CMakeLists.txt project(CastMeter VERSION ...) 保持一致。
// 版本号规则：问题修复加末位（0.6.1），新功能加次位（0.7.0）
inline constexpr int         versionMajor = 0;
inline constexpr int         versionMinor = 6;
inline constexpr int         versionPatch = 1;

// 历史时长档位唯一权威表：historyMinutes 参数 0..3 ↔ 1/5/10/30 分钟。
// 处理器（窗口点数 = 分钟 × 600）与界面（显示秒数 = 分钟 × 60、下拉文案）共用。
inline constexpr int kHistoryMinutes[]  = { 1, 5, 10, 30 };
inline constexpr int kNumHistoryChoices = (int) (sizeof (kHistoryMinutes) / sizeof (kHistoryMinutes[0]));
}
