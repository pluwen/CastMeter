#pragma once

// 无锁 SPSC 环形队列。
// 单生产者 = 音频线程（push 快照），单消费者 = 消息线程（pop 全量排空）。
// 纯 C++ 头文件模板，无 JUCE 依赖。
//
// 满队列策略：push 丢弃"最新"样本并计数，绝不触碰消费游标（保持严格 SPSC）。
// 实际不会满：生产 10 样本/秒，消费 30 次/秒且每次全量排空；容量 1024 ≈ 102 秒
// 余量，消息线程短暂卡顿也不丢数据。

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace castmeter::core
{
template <typename T, std::size_t CapacityPow2>
class SpscRing
{
    static_assert ((CapacityPow2 & (CapacityPow2 - 1)) == 0, "CapacityPow2 must be a power of 2");
    static_assert (std::is_trivially_copyable_v<T>, "SpscRing requires a trivially copyable type");

public:
    /** 【生产者线程】入队；队列满则丢弃本样本并计数，返回 false。 */
    bool push (const T& value) noexcept
    {
        if (! tryPush (value))
        {
            dropped.fetch_add (1u, std::memory_order_relaxed);
            return false;
        }
        return true;
    }

    /** 【生产者线程】纯尝试入队（不计数）；队列满返回 false，调用方可重试。 */
    bool tryPush (const T& value) noexcept
    {
        const std::size_t write = writeIndex.load (std::memory_order_relaxed);
        const std::size_t read = readIndex.load (std::memory_order_acquire);
        if (write - read >= CapacityPow2)
            return false;
        slots[write & kMask] = value;
        writeIndex.store (write + 1u, std::memory_order_release);
        return true;
    }

    /** 【消费者线程】出队；空则返回 false。 */
    bool popFront (T& out) noexcept
    {
        const std::size_t read = readIndex.load (std::memory_order_relaxed);
        const std::size_t write = writeIndex.load (std::memory_order_acquire);
        if (read == write)
            return false;
        out = slots[read & kMask];
        readIndex.store (read + 1u, std::memory_order_release);
        return true;
    }

    /** 【消费者线程】当前可读样本数。 */
    std::size_t size() const noexcept
    {
        return writeIndex.load (std::memory_order_acquire)
             - readIndex.load (std::memory_order_relaxed);
    }

    std::uint64_t droppedCount() const noexcept { return dropped.load (std::memory_order_relaxed); }
    static constexpr std::size_t capacity() noexcept { return CapacityPow2; }

private:
    static constexpr std::size_t kMask = CapacityPow2 - 1u;

    std::array<T, CapacityPow2> slots {};
    alignas (64) std::atomic<std::size_t> writeIndex { 0u }; // 仅生产者写
    alignas (64) std::atomic<std::size_t> readIndex { 0u };  // 仅消费者写
    alignas (64) std::atomic<std::uint64_t> dropped { 0u };
};
}
