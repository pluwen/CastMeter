// 单元测试：HistoryBuffer / SpscRing / LoudnessBand / MeterSnapshot
// 

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <numeric>
#include <thread>
#include <type_traits>
#include <vector>

#include "core/HistoryBuffer.h"
#include "core/MeterSnapshot.h"
#include "core/SpscRing.h"
#include "ui/LoudnessBand.h"

using namespace castmeter::core;
using castmeter::ui::classifyLoudness;
using castmeter::ui::classifyPeakLevel;
using castmeter::ui::LoudnessBand;

//==============================================================================
TEST_CASE ("HistoryBuffer: default-constructed buffer accepts appends", "[core][history][regression]")
{
    // 回归：曾因向量未在构造时分配，生产路径（不调 setWindowPoints）append 全部被丢弃
    HistoryBuffer buffer;
    CHECK (buffer.windowPoints() == HistoryBuffer::kDefaultPoints);
    for (int i = 0; i < 50; ++i)
        buffer.append ((float) i, (float) (i * 2), (float) i, (float) (i * 2));

    REQUIRE (buffer.size() == 50);
    CHECK (buffer.momentaryAt (0) == 0.0f);
    CHECK (buffer.channelPeakAt (49, 1) == 98.0f);
}

TEST_CASE ("HistoryBuffer: append order and size", "[core][history]")
{
    HistoryBuffer buffer;
    buffer.setWindowPoints (600);

    for (int i = 0; i < 600; ++i)
        buffer.append ((float) i, (float) (i * -1), (float) (i * 2), (float) (i * -2));

    REQUIRE (buffer.size() == 600);
    // index 0 = 最旧
    for (int i = 0; i < 600; ++i)
    {
        CAPTURE (i);
        CHECK (buffer.momentaryAt (i) == (float) i);
        CHECK (buffer.shortTermAt (i) == (float) (-i));
        CHECK (buffer.channelPeakAt (i, 0) == (float) (i * 2)); // L
        CHECK (buffer.channelPeakAt (i, 1) == (float) (-i * 2)); // R
    }
}

TEST_CASE ("HistoryBuffer: wrap-around keeps newest window", "[core][history]")
{
    // 写满回绕、读取顺序
    HistoryBuffer buffer;
    buffer.setWindowPoints (100);

    for (int i = 0; i < 150; ++i)
        buffer.append ((float) i, 0.0f, (float) i, 0.0f);

    REQUIRE (buffer.size() == 100);
    CHECK (buffer.momentaryAt (0) == 50.0f);  // 最旧 = 50
    CHECK (buffer.momentaryAt (99) == 149.0f); // 最新 = 149
    CHECK (buffer.momentaryAt (100) == HistoryBuffer::invalid()); // 越界
    CHECK (buffer.momentaryAt (-1) == HistoryBuffer::invalid());
}

TEST_CASE ("HistoryBuffer: capacity change keeps recent points", "[core][history]")
{
    HistoryBuffer buffer;
    buffer.setWindowPoints (100);
    for (int i = 0; i < 100; ++i)
        buffer.append ((float) i, (float) i, 0.0f, 0.0f);

    // 缩小到 50：保留最近 50 个（50..99）
    buffer.setWindowPoints (50);
    REQUIRE (buffer.size() == 50);
    CHECK (buffer.momentaryAt (0) == 50.0f);
    CHECK (buffer.momentaryAt (49) == 99.0f);

    // 继续追加，回绕按新窗口
    buffer.append (1000.0f, 1000.0f, 1000.0f, 1000.0f);
    REQUIRE (buffer.size() == 50);
    CHECK (buffer.momentaryAt (49) == 1000.0f);

    // 扩大窗口：保留现有数据
    buffer.setWindowPoints (200);
    REQUIRE (buffer.size() == 50);
    CHECK (buffer.momentaryAt (49) == 1000.0f);

    // 参数钳制
    buffer.setWindowPoints (0);
    CHECK (buffer.windowPoints() == 1);
    buffer.setWindowPoints (999999);
    CHECK (buffer.windowPoints() == HistoryBuffer::kMaxPoints);

    // clear
    buffer.clear();
    CHECK (buffer.size() == 0);
}

TEST_CASE ("HistoryBuffer: default window is 10 minutes", "[core][history]")
{
    HistoryBuffer buffer;
    CHECK (buffer.windowPoints() == HistoryBuffer::kDefaultPoints);
    CHECK (HistoryBuffer::kDefaultPoints == 6000); // 10min @ 100ms
    CHECK (HistoryBuffer::kMaxPoints == 18000);    // 30min
}

//==============================================================================
TEST_CASE ("SpscRing: FIFO order", "[core][history]")
{
    SpscRing<MeterSnapshot, 16> ring;
    MeterSnapshot snapshot;

    CHECK (ring.popFront (snapshot) == false); // 空

    for (int i = 0; i < 5; ++i)
    {
        snapshot.timestampMs = (std::uint32_t) i;
        snapshot.momentary = (float) i;
        REQUIRE (ring.push (snapshot));
    }
    CHECK (ring.size() == 5);

    for (int i = 0; i < 5; ++i)
    {
        REQUIRE (ring.popFront (snapshot));
        CHECK (snapshot.timestampMs == (std::uint32_t) i);
    }
    CHECK (ring.popFront (snapshot) == false);
}

TEST_CASE ("SpscRing: full drops newest and counts", "[core][history]")
{
    // 满队列策略：丢弃最新并计数，不破坏既有数据顺序（见 SpscRing.h 说明）
    SpscRing<MeterSnapshot, 8> ring;
    MeterSnapshot snapshot;

    for (int i = 0; i < 8; ++i)
    {
        snapshot.timestampMs = (std::uint32_t) i;
        REQUIRE (ring.push (snapshot));
    }
    REQUIRE (ring.push (snapshot) == false); // 满
    CHECK (ring.droppedCount() == 1);

    for (int i = 0; i < 8; ++i) // 原有数据完整且有序
    {
        REQUIRE (ring.popFront (snapshot));
        CHECK (snapshot.timestampMs == (std::uint32_t) i);
    }
    CHECK (ring.droppedCount() == 1);
}

TEST_CASE ("SpscRing: concurrent producer and consumer", "[core][history]")
{
    // 严格 SPSC 压力：单生产者/单消费者并发，验证零丢失、严格顺序
    constexpr std::uint64_t kCount = 200000;
    SpscRing<std::uint64_t, 1024> ring;
    std::atomic<std::uint64_t> received { 0 };
    std::atomic<bool> orderOk { true };

    std::thread consumer ([&]
    {
        std::uint64_t expected = 1;
        std::uint64_t value = 0;
        while (received.load (std::memory_order_relaxed) < kCount)
        {
            if (ring.popFront (value))
            {
                if (value != expected)
                    orderOk.store (false, std::memory_order_relaxed);
                ++expected;
                received.fetch_add (1u, std::memory_order_relaxed);
            }
            else
            {
                std::this_thread::yield();
            }
        }
    });

    std::thread producer ([&]
    {
        for (std::uint64_t i = 1; i <= kCount; ++i)
            while (! ring.tryPush (i)) // 重试不计入丢弃：数据零丢失
                std::this_thread::yield();
    });

    producer.join();
    consumer.join();

    CHECK (orderOk.load());
    CHECK (received.load() == kCount);
    CHECK (ring.droppedCount() == 0);
}

TEST_CASE ("LoudnessBand: classifyPeakLevel for channel meters", "[core][history]")
{
    // ≤ -12 偏安静（蓝）；-12~-6 正常（绿）；-6~-1 偏热（黄）；> -1 超风险线（红）
    CHECK (classifyPeakLevel (-20.0) == LoudnessBand::BelowTarget);
    CHECK (classifyPeakLevel (-12.0) == LoudnessBand::OnTarget);
    CHECK (classifyPeakLevel (-9.0)  == LoudnessBand::OnTarget);
    CHECK (classifyPeakLevel (-5.9)  == LoudnessBand::AboveTarget);
    CHECK (classifyPeakLevel (-1.0)  == LoudnessBand::AboveTarget);
    CHECK (classifyPeakLevel (-0.9)  == LoudnessBand::Severe);
    CHECK (classifyPeakLevel (0.0)   == LoudnessBand::Severe);
    CHECK (classifyPeakLevel (-std::numeric_limits<double>::infinity()) == LoudnessBand::Invalid);
    CHECK (classifyPeakLevel (std::numeric_limits<double>::quiet_NaN()) == LoudnessBand::Invalid);
    CHECK (classifyPeakLevel (-100.0) == LoudnessBand::Invalid);
}

//==============================================================================
TEST_CASE ("MeterSnapshot: trivially copyable and invalid sentinel", "[core][history]")
{
    STATIC_REQUIRE (std::is_trivially_copyable_v<MeterSnapshot>);
    CHECK (MeterSnapshot::invalidValue == -std::numeric_limits<float>::infinity());

    MeterSnapshot snapshot;
    CHECK (snapshot.momentary == -std::numeric_limits<float>::infinity());
    CHECK (snapshot.timestampMs == 0);
}

//==============================================================================
TEST_CASE ("LoudnessBand: classify by target deviation", "[core][history]")
{
    const double target = -16.0;

    CHECK (classifyLoudness (-20.0, target) == LoudnessBand::BelowTarget);  // 偏安静：蓝
    CHECK (classifyLoudness (-17.1, target) == LoudnessBand::BelowTarget);
    CHECK (classifyLoudness (-17.0, target) == LoudnessBand::OnTarget);     // ±1 LU 边界
    CHECK (classifyLoudness (-16.0, target) == LoudnessBand::OnTarget);
    CHECK (classifyLoudness (-15.0, target) == LoudnessBand::OnTarget);
    CHECK (classifyLoudness (-14.9, target) == LoudnessBand::AboveTarget);  // 偏高：黄
    CHECK (classifyLoudness (-13.0, target) == LoudnessBand::AboveTarget);  // +3 边界
    CHECK (classifyLoudness (-12.9, target) == LoudnessBand::Severe);       // 严重超标：红
    CHECK (classifyLoudness (-5.0, target) == LoudnessBand::Severe);

    // 无效值：-INF / NaN / 低于显示下限 → Invalid
    CHECK (classifyLoudness (-std::numeric_limits<double>::infinity(), target) == LoudnessBand::Invalid);
    CHECK (classifyLoudness (std::numeric_limits<double>::quiet_NaN(), target) == LoudnessBand::Invalid);
    CHECK (classifyLoudness (-100.0, target) == LoudnessBand::Invalid);
    CHECK (classifyLoudness (-98.0, target) == LoudnessBand::BelowTarget); // 下限之上照常分带
}
