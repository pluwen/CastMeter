#pragma once

// 项目级常量。纯 C++、无 JUCE 依赖，
// 供 core、插件界面、测试三方共用。

namespace castmeter::core
{
inline constexpr const char* projectName  = "CastMeter";
// 与根 CMakeLists.txt project(CastMeter VERSION ...) 保持一致
inline constexpr int         versionMajor = 0;
inline constexpr int         versionMinor = 5;
inline constexpr int         versionPatch = 0;
}
