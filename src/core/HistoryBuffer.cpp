#include "core/HistoryBuffer.h"

#include <algorithm>
#include <limits>

namespace castmeter::core
{
HistoryBuffer::HistoryBuffer()
{
    // 关键：构造即分配。此前生产路径从未调用 setWindowPoints，
    // 空向量让 append 全部被丢弃（历史恒 0 点、曲线恒空）。
    momentary.assign ((std::size_t) kDefaultPoints, invalid());
    shortTerm.assign ((std::size_t) kDefaultPoints, invalid());
    channelPeak[0].assign ((std::size_t) kDefaultPoints, invalid());
    channelPeak[1].assign ((std::size_t) kDefaultPoints, invalid());
}

void HistoryBuffer::setWindowPoints (int points)
{
    points = std::clamp (points, 1, kMaxPoints);
    if (points == window)
        return;

    // 保留最近 min(count, points) 个点，按时间顺序搬移
    const int keep = std::min (count, points);
    const auto makeNew = [points, keep, this] (const std::vector<float>& oldRing)
    {
        std::vector<float> fresh ((std::size_t) points, invalid());
        for (int i = 0; i < keep; ++i)
        {
            const int oldIndex = (head - count + (count - keep + i) + window) % window;
            fresh[(std::size_t) i] = oldRing[(std::size_t) oldIndex];
        }
        return fresh;
    };

    momentary  = makeNew (momentary);
    shortTerm  = makeNew (shortTerm);
    channelPeak[0] = makeNew (channelPeak[0]);
    channelPeak[1] = makeNew (channelPeak[1]);
    window = points;
    head = keep % window;
    count = keep;
    ++version;
}

void HistoryBuffer::append (float momentaryLufs, float shortTermLufs,
                            float channelPeakDbfsL, float channelPeakDbfsR) noexcept
{
    if (momentary.empty())
        return;

    momentary[(std::size_t) head] = momentaryLufs;
    shortTerm[(std::size_t) head] = shortTermLufs;
    channelPeak[0][(std::size_t) head] = channelPeakDbfsL;
    channelPeak[1][(std::size_t) head] = channelPeakDbfsR;
    head = (head + 1) % window;
    count = std::min (count + 1, window);
    ++version;
}

void HistoryBuffer::clear() noexcept
{
    head = 0;
    count = 0;
    ++version;
}

float HistoryBuffer::momentaryAt (int index) const noexcept
{
    if (index < 0 || index >= count || momentary.empty())
        return invalid();
    const int ringIndex = (head - count + index + window) % window;
    return momentary[(std::size_t) ringIndex];
}

float HistoryBuffer::shortTermAt (int index) const noexcept
{
    if (index < 0 || index >= count || shortTerm.empty())
        return invalid();
    const int ringIndex = (head - count + index + window) % window;
    return shortTerm[(std::size_t) ringIndex];
}

float HistoryBuffer::channelPeakAt (int index, int channel) const noexcept
{
    if (index < 0 || index >= count || channel < 0 || channel > 1
        || channelPeak[channel].empty())
        return invalid();
    const int ringIndex = (head - count + index + window) % window;
    return channelPeak[channel][(std::size_t) ringIndex];
}
}
