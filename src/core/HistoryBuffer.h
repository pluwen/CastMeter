#pragma once

// 历史曲线环形缓冲：每 100ms 一点，存 4 个 float：
// M（momentary）、S（short-term），以及 L/R 声道窗口峰值（立体声曲线）。
// 默认窗口 10 分钟（6000 点），最大 30 分钟（18000 点，4×18000×4B ≈ 288KB，内存可忽略）。
// 仅消息线程访问（音频线程经 SpscRing 间接交付），无锁、非原子。
// 纯 C++，无 JUCE 依赖。

#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace castmeter::core
{
class HistoryBuffer
{
public:
    static constexpr int kMaxPoints = 18000; // 30 min @ 100ms
    static constexpr int kDefaultPoints = 6000; // 10 min

    /** 构造时即按默认窗口分配存储（曾因向量未分配导致 append 全部被丢弃，曲线恒空） */
    HistoryBuffer();

    /** 窗口容量变更：保留最近的样本。仅消息线程调用。 */
    void setWindowPoints (int points);

    int windowPoints() const noexcept { return window; }

    /** 追加一个采样点。 */
    void append (float momentaryLufs, float shortTermLufs,
                 float channelPeakDbfsL, float channelPeakDbfsR) noexcept;

    void clear() noexcept;

    /** 数据变更代号：append / clear / setWindowPoints 每次递增。
        绘制端据此判断"有无新数据"，跳过无谓的顶点重建（数据 10Hz、Timer 30Hz）。 */
    std::uint64_t dataVersion() const noexcept { return version; }

    /** 有效点数（<= windowPoints）。 */
    int size() const noexcept { return count; }

    /** 按时间顺序读取：index 0 = 最旧，size()-1 = 最新。越界返回 invalid。 */
    float momentaryAt (int index) const noexcept;
    float shortTermAt (int index) const noexcept;
    float channelPeakAt (int index, int channel) const noexcept; // channel: 0=L, 1=R

    static constexpr float invalid() noexcept { return -std::numeric_limits<float>::infinity(); }

private:
    std::vector<float> momentary;
    std::vector<float> shortTerm;
    std::vector<float> channelPeak[2]; // [0]=L, [1]=R
    int window = kDefaultPoints;
    int head = 0;   // 下一个写入位置
    int count = 0;  // 有效点数
    std::uint64_t version = 0; // 数据变更代号（见 dataVersion）
};
}
