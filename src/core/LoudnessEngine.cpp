#include "core/LoudnessEngine.h"

#include <ebur128.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

#include "core/Db.h"

// ==============================================================================
// libebur128 v1.2.6 实时安全性核查：
//
// 1) 处理路径无分配：采用 EBUR128_MODE_HISTOGRAM 后，每 100ms 门控块只做
//    block_energy_histogram 计数递增（ebur128.c: ebur128_calc_gating_block，
//    use_histogram 分支）；非直方图模式才会每块 malloc/free（禁用原因）。
// 2) True Peak 的 4x 重采样缓冲在 ebur128_init_resampler（init 时）一次性
//    预分配，ebur128_check_true_peak 仅写预分配缓冲，无 realloc。
// 3) ebur128_add_frames_* / loudness_* / true_peak 全为纯计算，无锁、无 IO。
// 4) ebur128_change_parameters 会 free/malloc 内部缓冲 —— 禁止调用；
//    采样率/声道变化一律走 prepare() 整体重建（在 prepareToPlay 中）。
// 5) 库没有 reset API —— 重置用双缓冲交换实现（见头文件说明）。
// ==============================================================================

namespace castmeter::core
{
namespace
{
// 初始化模式。含 LRA 直方图（直接读取，无需重初始化）。
// 直方图内存固定，适合数小时直播不增长。
constexpr int kEbur128Mode = EBUR128_MODE_M | EBUR128_MODE_S | EBUR128_MODE_I
                           | EBUR128_MODE_LRA | EBUR128_MODE_SAMPLE_PEAK
                           | EBUR128_MODE_TRUE_PEAK | EBUR128_MODE_HISTOGRAM;

// libebur128 ebur128_init 的参数上限（ebur128.c: VALIDATE_CHANNELS_AND_SAMPLERATE）
constexpr unsigned int kMaxChannels = 64;
constexpr unsigned long kMinSampleRate = 16;
constexpr unsigned long kMaxSampleRate = 2822400;

// 显示下限：K 加权 IIR 在信号消失后有衰减尾，可产生 -1000 量级的"读数"；
// 低于 -99 LUFS 一律视为无效（界面显示 "--"）。
constexpr double kDisplayFloorLufs = -99.0;
} // namespace

struct LoudnessEngine::Impl
{
    // 双缓冲槽位：activeSlot 仅音频线程写；slotGen 仅界面线程写。
    ebur128_state* states[2] = { nullptr, nullptr };
    std::atomic<uint64_t> slotGen[2] = { { 0u }, { 0u } };
    std::atomic<uint64_t> resetGeneration { 0u };
    std::atomic<int> activeSlot { 0 };

    // 仅音频线程读写（process 累积 / getSnapshot 归零），非原子
    double windowSamplePeak = 0.0;         // 自上次 getSnapshot 的最大采样绝对值（跨声道）
    std::vector<double> channelWindowPeak; // 每声道窗口峰值（界面立体声电平表）
    std::int64_t framesSinceReset = 0;     // 自上次重置/槽位切换已处理的帧数（用于窗口有效性门控）
    std::int64_t samplesPer100ms = 4800;   // prepare 时按采样率计算
    std::int64_t framesToNextMaxRead = 0;  // 每 100ms 读一次 M/S 更新最大值（不依赖 getSnapshot 节奏）

    // Max M / Max S
    double maxMomentaryLufs = Snapshot::invalidDb;
    double maxShortTermLufs = Snapshot::invalidDb;

    // 3s 滑动 RMS：30 个 100ms 块的能量环 + 当前块累加器
    double rmsBlockSumSq[kRmsBlocks] = {};
    std::int64_t rmsBlockCount[kRmsBlocks] = {};
    int rmsHead = 0;
    double rmsCurrentBlockSumSq = 0.0;
    std::int64_t rmsCurrentBlockCount = 0;

    double sampleRateHz = 0.0;
    int numChannels = 0;
    size_t maxBlockFrames = 0;
    std::vector<double> scratchInterleaved; // prepare 时按 maxBlockFrames×声道数 分配
};

//==============================================================================
LoudnessEngine::LoudnessEngine()
    : impl (new Impl())
{
}

LoudnessEngine::~LoudnessEngine()
{
    destroySlots();
    delete impl;
}

void LoudnessEngine::destroySlots() noexcept
{
    for (int slot = 0; slot < 2; ++slot)
        if (impl->states[slot] != nullptr)
            ebur128_destroy (&impl->states[slot]);
}

void LoudnessEngine::warmupSlot (int slotIndex) noexcept
{
    // 处理路径已核查无分配（见文件头），预热目的是消除首次调用时
    // 的内存页缺失与分支预测抖动 —— 在初始化线程跑一小段静音即可。
    if (impl->states[slotIndex] == nullptr || impl->scratchInterleaved.empty())
        return;

    const auto warmFrames = std::min<size_t> (64, impl->maxBlockFrames);
    if (warmFrames == 0)
        return;

    // 注意：scratch 可能残留上一次实测数据（重置重建槽位时），必须先清零 ——
    // 否则静音预热会把旧信号帧喂进新状态，污染 M/TP 的初始读数。
    const auto warmSamples = warmFrames * (size_t) impl->numChannels;
    std::fill (impl->scratchInterleaved.begin(),
               impl->scratchInterleaved.begin() + (std::ptrdiff_t) warmSamples, 0.0);

    (void) ebur128_add_frames_double (impl->states[slotIndex], impl->scratchInterleaved.data(), warmFrames);
}

bool LoudnessEngine::prepare (double sampleRateHz, int numChannels, size_t maxBlockFrames)
{
    // 仅初始化线程调用（prepareToPlay）
    if (sampleRateHz < (double) kMinSampleRate || sampleRateHz > (double) kMaxSampleRate)
        return false;
    if (numChannels < 1 || numChannels > (int) kMaxChannels)
        return false;
    if (maxBlockFrames == 0)
        return false;

    destroySlots();

    impl->sampleRateHz = sampleRateHz;
    impl->numChannels = numChannels;
    impl->maxBlockFrames = maxBlockFrames;
    impl->samplesPer100ms = (std::int64_t) (sampleRateHz + 5.0) / 10; // 与 libebur128 同式
    impl->framesToNextMaxRead = impl->samplesPer100ms;
    impl->scratchInterleaved.assign (maxBlockFrames * (size_t) numChannels, 0.0);
    impl->windowSamplePeak = 0.0;
    impl->channelWindowPeak.assign ((std::size_t) numChannels, 0.0);
    impl->maxMomentaryLufs = Snapshot::invalidDb;
    impl->maxShortTermLufs = Snapshot::invalidDb;
    impl->rmsHead = 0;
    impl->rmsCurrentBlockSumSq = 0.0;
    impl->rmsCurrentBlockCount = 0;
    for (int i = 0; i < kRmsBlocks; ++i)
    {
        impl->rmsBlockSumSq[i] = 0.0;
        impl->rmsBlockCount[i] = 0;
    }

    // 重置代号归零：两个槽位都是全新状态（即使此前有未完成的重置请求）
    impl->resetGeneration.store (0u, std::memory_order_relaxed);
    impl->activeSlot.store (0, std::memory_order_relaxed);
    impl->framesSinceReset = 0;
    impl->windowSamplePeak = 0.0;

    for (int slot = 0; slot < 2; ++slot)
    {
        impl->states[slot] = ebur128_init ((unsigned int) numChannels,
                                           (unsigned long) sampleRateHz,
                                           kEbur128Mode);
        if (impl->states[slot] == nullptr)
        {
            destroySlots();
            impl->sampleRateHz = 0.0;
            impl->numChannels = 0;
            return false;
        }
        impl->slotGen[slot].store (0u, std::memory_order_relaxed);
        warmupSlot (slot);
    }
    return true;
}

void LoudnessEngine::resetRequest() noexcept
{
    // 界面线程：递增代号即可；重建在 serviceStandby()，切换在音频线程
    impl->resetGeneration.fetch_add (1u, std::memory_order_acq_rel);
}

void LoudnessEngine::serviceStandby() noexcept
{
    // 界面线程：把非活动槽位重建到最新重置代号。
    // 并发安全：音频线程只会切换到"代号已最新"的槽位，而正在重建的槽位代号
    // 是旧值，因此音频线程绝不会切进正在重建的槽位（见头文件说明）。
    const auto generation = impl->resetGeneration.load (std::memory_order_acquire);
    const int active = impl->activeSlot.load (std::memory_order_acquire);
    const int standby = 1 - active;

    if (impl->slotGen[standby].load (std::memory_order_acquire) >= generation)
        return; // 已是最新

    if (impl->states[standby] != nullptr)
        ebur128_destroy (&impl->states[standby]);

    impl->states[standby] = ebur128_init ((unsigned int) impl->numChannels,
                                          (unsigned long) impl->sampleRateHz,
                                          kEbur128Mode);
    if (impl->states[standby] == nullptr)
        return; // 失败：保留旧代号，下次 serviceStandby 重试

    warmupSlot (standby);
    impl->slotGen[standby].store (generation, std::memory_order_release);
}

inline void LoudnessEngine::ensureActiveSlot() noexcept
{
    // 音频线程专用：备用槽位代号已最新时原子切换（音频线程是 activeSlot 唯一写者）
    const auto generation = impl->resetGeneration.load (std::memory_order_acquire);
    const int current = impl->activeSlot.load (std::memory_order_relaxed);

    if (impl->slotGen[current].load (std::memory_order_acquire) >= generation)
        return; // 活动槽位已最新

    const int other = 1 - current;
    if (impl->slotGen[other].load (std::memory_order_acquire) >= generation)
    {
        impl->activeSlot.store (other, std::memory_order_release);
        // 新槽位从零开始：窗口统计与帧计数一并复位
        impl->framesSinceReset = 0;
        impl->windowSamplePeak = 0.0;
        impl->framesToNextMaxRead = impl->samplesPer100ms;
        std::fill (impl->channelWindowPeak.begin(), impl->channelWindowPeak.end(), 0.0);
        impl->maxMomentaryLufs = Snapshot::invalidDb;
        impl->maxShortTermLufs = Snapshot::invalidDb;
        impl->rmsHead = 0;
        impl->rmsCurrentBlockSumSq = 0.0;
        impl->rmsCurrentBlockCount = 0;
        for (int i = 0; i < kRmsBlocks; ++i)
        {
            impl->rmsBlockSumSq[i] = 0.0;
            impl->rmsBlockCount[i] = 0;
        }
    }
}

void LoudnessEngine::process (const float* const* channelPointers, size_t numFrames) noexcept
{
    // 【音频线程】自检：无分配、无锁、无 IO、不抛异常。
    // 仅写 prepare 时预分配的 scratch 与 libebur128 直方图模式内部缓冲。
    if (channelPointers == nullptr || numFrames == 0 || impl->numChannels < 1)
        return;

    ensureActiveSlot();
    ebur128_state* state = impl->states[impl->activeSlot.load (std::memory_order_relaxed)];
    if (state == nullptr)
        return;

    const int channels = impl->numChannels;
    double windowPeak = impl->windowSamplePeak;
    size_t framesDone = 0;

    while (framesDone < numFrames)
    {
        const size_t chunkFrames = std::min (numFrames - framesDone, impl->maxBlockFrames);

        // planar float → 交织 double，顺带统计窗口峰值（含每声道）与 RMS。
        // 注意读指针要按 framesDone 推进，否则内部分块会重复喂同一段数据！
        for (size_t frame = 0; frame < chunkFrames; ++frame)
        {
            for (int channel = 0; channel < channels; ++channel)
            {
                const double sample = (double) channelPointers[channel][framesDone + frame];
                const double magnitude = sample < 0.0 ? -sample : sample;
                if (magnitude > windowPeak)
                    windowPeak = magnitude;
                if (magnitude > impl->channelWindowPeak[(std::size_t) channel])
                    impl->channelWindowPeak[(std::size_t) channel] = magnitude;
                // 3s 滑动 RMS 累加（跨声道合成的均方能量， Crest）
                impl->rmsCurrentBlockSumSq += sample * sample;
                impl->rmsCurrentBlockCount += 1;
                impl->scratchInterleaved[frame * (size_t) channels + (size_t) channel] = sample;
            }
        }

        if (ebur128_add_frames_double (state, impl->scratchInterleaved.data(), chunkFrames) != EBUR128_SUCCESS)
            return; // 直方图模式下不会发生；防御性返回，不抛异常

        framesDone += chunkFrames;
    }

    impl->windowSamplePeak = windowPeak;
    impl->framesSinceReset += (std::int64_t) numFrames;

    // Max M / Max S：每 100ms 主动读一次窗口最大值，
    // 不依赖 getSnapshot 的调用节奏（否则两次读取之间的峰值会丢失）
    impl->framesToNextMaxRead -= (std::int64_t) numFrames;
    if (impl->framesToNextMaxRead <= 0)
    {
        impl->framesToNextMaxRead += impl->samplesPer100ms;

        if (impl->framesSinceReset >= (std::int64_t) (0.4 * impl->sampleRateHz))
        {
            double value = 0.0;
            if (ebur128_loudness_momentary (state, &value) == EBUR128_SUCCESS
                && std::isfinite (value) && value >= kDisplayFloorLufs
                && value > impl->maxMomentaryLufs)
                impl->maxMomentaryLufs = value;
        }
        if (impl->framesSinceReset >= (std::int64_t) (3.0 * impl->sampleRateHz))
        {
            double value = 0.0;
            if (ebur128_loudness_shortterm (state, &value) == EBUR128_SUCCESS
                && std::isfinite (value) && value >= kDisplayFloorLufs
                && value > impl->maxShortTermLufs)
                impl->maxShortTermLufs = value;
        }
    }
}

LoudnessEngine::Snapshot LoudnessEngine::getSnapshot() noexcept
{
    // 【音频线程】纯计算；非有限读数统一归一为 -INF
    ensureActiveSlot();
    ebur128_state* state = impl->states[impl->activeSlot.load (std::memory_order_relaxed)];

    Snapshot snapshot;
    const double windowPeak = impl->windowSamplePeak; // 先取值再清零
    impl->windowSamplePeak = 0.0;
    if (state == nullptr)
        return snapshot;

    // 窗口有效性门控：M/I 需要满 400ms、S 需要满 3s。
    // libebur128 的 loudness_window 对不完整窗口也会返回"部分数据"读数，
    // 直接读会在重置/启动初期产生接近静音的错误数值（实测 -44 LUFS 假读数）。
    const std::int64_t needMomentaryFrames = (std::int64_t) (0.4 * impl->sampleRateHz);
    const std::int64_t needShortTermFrames = (std::int64_t) (3.0 * impl->sampleRateHz);

    auto readLoudness = [state] (int (*function) (ebur128_state*, double*), double& into)
    {
        double value = 0.0;
        if (function (state, &value) == EBUR128_SUCCESS && std::isfinite (value))
            into = value;
    };

    if (impl->framesSinceReset >= needMomentaryFrames)
    {
        readLoudness (ebur128_loudness_momentary, snapshot.momentaryLufs);
        readLoudness (ebur128_loudness_global, snapshot.integratedLufs);
    }
    if (impl->framesSinceReset >= needShortTermFrames)
    {
        readLoudness (ebur128_loudness_shortterm, snapshot.shortTermLufs);
        // LRA
        readLoudness (ebur128_loudness_range, snapshot.lraLufs);
    }

    // 3s 滑动 RMS：当前 100ms 块入环后统计全环
    impl->rmsBlockSumSq[impl->rmsHead] = impl->rmsCurrentBlockSumSq;
    impl->rmsBlockCount[impl->rmsHead] = impl->rmsCurrentBlockCount;
    impl->rmsHead = (impl->rmsHead + 1) % kRmsBlocks;
    impl->rmsCurrentBlockSumSq = 0.0;
    impl->rmsCurrentBlockCount = 0;

    double rmsSumSq = 0.0;
    std::int64_t rmsCount = 0;
    for (int i = 0; i < kRmsBlocks; ++i)
    {
        rmsSumSq += impl->rmsBlockSumSq[i];
        rmsCount += impl->rmsBlockCount[i];
    }
    if (windowPeak > 0.0 && rmsCount > 0 && rmsSumSq > 0.0)
    {
        const double rmsLin = std::sqrt (rmsSumSq / (double) rmsCount);
        snapshot.crestDb = linearToDb (windowPeak) - linearToDb (rmsLin); // 峰值/RMS，dB
    }

    // True Peak：libebur128 维护自 init/重置的持续最大值，取各声道最大
    double truePeakLinear = 0.0;
    for (int channel = 0; channel < impl->numChannels; ++channel)
    {
        double value = 0.0;
        if (ebur128_true_peak (state, (unsigned int) channel, &value) == EBUR128_SUCCESS
            && std::isfinite (value))
            truePeakLinear = std::max (truePeakLinear, value);
    }
    snapshot.truePeakMaxDbtp = linearToDb (truePeakLinear); // 0.0 → -INF（静音即无效）

    // Sample Peak：本次快照窗口（自上次 getSnapshot）的最大采样绝对值
    snapshot.samplePeakDbfs = linearToDb (windowPeak);

    // 每声道窗口峰值（界面立体声电平表），随后清零重新累积
    for (int channel = 0; channel < impl->numChannels && channel < 2; ++channel)
        snapshot.channelPeakDbfs[channel] = linearToDb (impl->channelWindowPeak[(std::size_t) channel]);
    std::fill (impl->channelWindowPeak.begin(), impl->channelWindowPeak.end(), 0.0);

    // 显示下限归一：非有限值或低于 -99 LUFS / dBTP 一律无效（滤波器衰减尾、Inf 输入等）
    for (double* field : { &snapshot.momentaryLufs, &snapshot.shortTermLufs,
                           &snapshot.integratedLufs, &snapshot.lraLufs,
                           &snapshot.truePeakMaxDbtp, &snapshot.samplePeakDbfs,
                           &snapshot.channelPeakDbfs[0], &snapshot.channelPeakDbfs[1],
                           &snapshot.crestDb })
        if (! std::isfinite (*field) || *field < kDisplayFloorLufs)
            *field = Snapshot::invalidDb;

    // Max M / Max S：用归一后的有效读数更新（垃圾值不参与）
    if (snapshot.momentaryLufs != Snapshot::invalidDb
        && snapshot.momentaryLufs > impl->maxMomentaryLufs)
        impl->maxMomentaryLufs = snapshot.momentaryLufs;
    if (snapshot.shortTermLufs != Snapshot::invalidDb
        && snapshot.shortTermLufs > impl->maxShortTermLufs)
        impl->maxShortTermLufs = snapshot.shortTermLufs;
    snapshot.maxMomentaryLufs = impl->maxMomentaryLufs;
    snapshot.maxShortTermLufs = impl->maxShortTermLufs;

    // 积分计时：自上次重置的累计时长
    if (impl->sampleRateHz > 0.0)
        snapshot.integratedSeconds = (double) impl->framesSinceReset / impl->sampleRateHz;

    return snapshot;
}

double LoudnessEngine::getSampleRateHz() const noexcept { return impl->sampleRateHz; }
int LoudnessEngine::getNumChannels() const noexcept { return impl->numChannels; }

bool LoudnessEngine::isPrepared() const noexcept
{
    return impl->numChannels > 0 && impl->states[impl->activeSlot.load (std::memory_order_relaxed)] != nullptr;
}
}
