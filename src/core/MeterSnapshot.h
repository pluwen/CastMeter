#pragma once

// 测量快照：音频线程每 100ms 生成一个，经 SpscRing 交付界面线程。
// 纯 C++、平凡可拷贝（无锁队列要求）、无 JUCE 依赖。

#include <cstdint>
#include <limits>

namespace castmeter::core
{
struct MeterSnapshot
{
    static constexpr float invalidValue = -std::numeric_limits<float>::infinity();

    float momentary       = invalidValue;      // M，LUFS
    float shortTerm       = invalidValue;      // S，LUFS
    float integrated      = invalidValue;      // I，LUFS
    float lra             = invalidValue;      // LU，引擎填充
    float truePeakMaxDbtp = invalidValue;      // dBTP，自上次重置的最大值
    float samplePeakDbfs  = invalidValue;      // dBFS，当前窗口
    float crestDb         = invalidValue;      // dB，引擎填充
    float channelPeakDbfs[2] { invalidValue, invalidValue }; // L/R 声道窗口峰值
                                                             // （立体声曲线的 UI 扩展字段）
    std::uint32_t timestampMs = 0;             // 相对启动时间
};
}
