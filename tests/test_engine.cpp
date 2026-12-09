// 单元测试：LoudnessEngine
//
// 参考值由 tests/Bs1770Reference.h 按 ITU-R BS.1770-4  公式 + Annex 2 原型
// 解析计算（与 libebur128 同一滤波器设计），容差按//   响度 ±0.1 LU；True Peak ±0.2 dB。
//
// 覆盖：立体声/单声道参考值、绝对门限门控、相对门限门控、任意块大小一致性、
// 采样率一致性（44.1k/48k/88.2k/96k）、True Peak 保持与 Sample Peak 窗口、
// 静音无效值、重置协议、NaN/+Inf 鲁棒性、API 误用与重建。

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <limits>
#include <vector>

#include "Bs1770Reference.h"
#include "core/LoudnessEngine.h"

using castmeter::core::LoudnessEngine;
using castmeter::test::sineLoudnessAt1kHz;

namespace
{
constexpr double kSr     = 48000.0;
constexpr double kToneHz = 1000.0;

// 测试信号：planar float 声道（JUCE buffer 同构）
struct TestSignal
{
    std::vector<std::vector<float>> channels;
    size_t numFrames = 0;
};

TestSignal makeSilence (int numChannels, double seconds, double sampleRateHz)
{
    TestSignal signal;
    signal.numFrames = (size_t) (seconds * sampleRateHz);
    signal.channels.assign ((size_t) numChannels,
                            std::vector<float> (signal.numFrames, 0.0f));
    return signal;
}

void appendSine (TestSignal& signal, double seconds, double ampLin,
                 double sampleRateHz, double toneHz = kToneHz)
{
    const size_t addFrames = (size_t) (seconds * sampleRateHz);
    const double step = 2.0 * castmeter::test::kPi * toneHz / sampleRateHz;

    if (signal.channels.empty())
        signal.channels.assign (2, std::vector<float> {});

    for (auto& channel : signal.channels)
        channel.reserve (channel.size() + addFrames);

    for (size_t frame = 0; frame < addFrames; ++frame)
    {
        const float sample = (float) (ampLin * std::sin (step * (double) frame));
        for (auto& channel : signal.channels)
            channel.push_back (sample); // 立体声两声道相同（测试信号惯例）
    }
    signal.numFrames += addFrames;
}

// 把信号按 chunkFrames 喂给引擎（模拟宿主任意块大小）
void runThrough (LoudnessEngine& engine, const TestSignal& signal, size_t chunkFrames)
{
    std::vector<const float*> pointers (signal.channels.size());
    for (size_t position = 0; position < signal.numFrames; position += chunkFrames)
    {
        const size_t frames = std::min (chunkFrames, signal.numFrames - position);
        for (size_t channel = 0; channel < signal.channels.size(); ++channel)
            pointers[channel] = signal.channels[channel].data() + position;
        engine.process (pointers.data(), frames);
    }
}

double dbfsToLin (double dbfs) { return std::pow (10.0, dbfs / 20.0); }

constexpr double negInf() { return -std::numeric_limits<double>::infinity(); }
} // namespace

TEST_CASE ("LoudnessEngine: EBU 3341 stereo sine reference", "[core][engine][3341]")
{
    // 结构仿 EBU seq-3341-1：20s 1kHz 正弦（-20 dBFS，立体声，无静音垫片——
    // 垫片过渡块会合法地把 I 拉低 ~0.2 LU，不属于被测特性）
    LoudnessEngine engine;
    REQUIRE (engine.prepare (kSr, 2, 480));

    TestSignal signal;
    appendSine (signal, 20.0, dbfsToLin (-20.0), kSr);

    runThrough (engine, signal, 480);

    const auto snapshot = engine.getSnapshot();
    const double expected = sineLoudnessAt1kHz (dbfsToLin (-20.0), 2.0, kSr); // ≈ -19.99

    CHECK_THAT (snapshot.momentaryLufs,   Catch::Matchers::WithinAbs (expected, 0.1));
    CHECK_THAT (snapshot.shortTermLufs,   Catch::Matchers::WithinAbs (expected, 0.1));
    CHECK_THAT (snapshot.integratedLufs,  Catch::Matchers::WithinAbs (expected, 0.1));

    // True Peak ≈ 信号峰值电平（-20 dBTP 附近，容差 ±0.2 dB）
    CHECK_THAT (snapshot.truePeakMaxDbtp, Catch::Matchers::WithinAbs (-20.0, 0.2));
    // Sample Peak 窗口值：48k 采样恰好命中峰值相位，≈ -20.0 dBFS
    CHECK_THAT (snapshot.samplePeakDbfs,  Catch::Matchers::WithinAbs (-20.0, 0.05));
}

TEST_CASE ("LoudnessEngine: mono level and 3.01 LU stereo delta", "[core][engine][3341]")
{
    //  验收：单声道参考值 + 立体声比单声道高约 3.01 LU
    LoudnessEngine mono, stereo;
    REQUIRE (mono.prepare (kSr, 1, 480));
    REQUIRE (stereo.prepare (kSr, 2, 480));

    auto buildMono = [&] (TestSignal& signal)
    {
        signal = makeSilence (1, 0.0, kSr);
        appendSine (signal, 3.0, dbfsToLin (-20.0), kSr);
        signal.channels.resize (1); // appendSine 默认两声道，单声道裁掉一路
    };
    auto buildStereo = [&] (TestSignal& signal)
    {
        signal = makeSilence (2, 0.0, kSr);
        appendSine (signal, 3.0, dbfsToLin (-20.0), kSr);
    };

    TestSignal monoSignal, stereoSignal;
    buildMono (monoSignal);
    buildStereo (stereoSignal);
    runThrough (mono, monoSignal, 480);
    runThrough (stereo, stereoSignal, 480);

    const double monoI = mono.getSnapshot().integratedLufs;
    const double stereoI = stereo.getSnapshot().integratedLufs;

    CHECK_THAT (monoI, Catch::Matchers::WithinAbs (sineLoudnessAt1kHz (dbfsToLin (-20.0), 1.0, kSr), 0.1));
    // 立体声 − 单声道 ≈ 3.01 LU（10·log10(2)）。容差放宽到 0.15：直方图模式对块能量
    // 按 0.1 dB 分箱，单/立体声两个独立量化序列的差值偏差可达同量级。
    CHECK_THAT (stereoI - monoI, Catch::Matchers::WithinAbs (10.0 * std::log10 (2.0), 0.15));
}

TEST_CASE ("LoudnessEngine: absolute gate excludes < -70 LUFS blocks", "[core][engine][3341]")
{
    // 5s 极安静（≈ -75 LUFS < -70 绝对门限）+ 5s 正常（≈ -20 LUFS）
    // I 应只统计后段 → ≈ -19.99（若无门控会偏向混合均值）
    LoudnessEngine engine;
    REQUIRE (engine.prepare (kSr, 2, 480));

    TestSignal signal;
    appendSine (signal, 5.0, dbfsToLin (-75.0), kSr);
    appendSine (signal, 5.0, dbfsToLin (-20.0), kSr);

    runThrough (engine, signal, 480);
    const auto snapshot = engine.getSnapshot();

    CHECK_THAT (snapshot.integratedLufs,
                Catch::Matchers::WithinAbs (sineLoudnessAt1kHz (dbfsToLin (-20.0), 2.0, kSr), 0.1));
}

TEST_CASE ("LoudnessEngine: relative gate (-10 LU) excludes quiet section", "[core][engine][3341]")
{
    // 5s @ -35 LUFS（高于绝对门限，但低于相对门限）+ 5s @ -20 LUFS
    // 第一遍门控均值 ≈ -22.87 → 相对门限 ≈ -32.87 → -35 段被剔除 → I ≈ -19.99
    LoudnessEngine engine;
    REQUIRE (engine.prepare (kSr, 2, 480));

    TestSignal signal;
    appendSine (signal, 5.0, dbfsToLin (-35.0), kSr);
    appendSine (signal, 5.0, dbfsToLin (-20.0), kSr);

    runThrough (engine, signal, 480);
    const auto snapshot = engine.getSnapshot();

    CHECK_THAT (snapshot.integratedLufs,
                Catch::Matchers::WithinAbs (sineLoudnessAt1kHz (dbfsToLin (-20.0), 2.0, kSr), 0.1));
}

TEST_CASE ("LoudnessEngine: chunk size invariance", "[core][engine][3341]")
{
    // 同一信号、任意块大小（含 1 与超大块 > maxBlockFrames）→ 结果一致。
    // 已用独立实验证明 libebur128 对任意 add_frames 调用边界结果完全一致（直方图模式）。
    TestSignal signal;
    appendSine (signal, 8.0, dbfsToLin (-20.0), kSr);

    const std::vector<size_t> chunkSizes { 1, 480, 1001, 4096, 65536 };
    std::vector<double> integratedValues;

    for (const size_t chunk : chunkSizes)
    {
        LoudnessEngine engine;
        REQUIRE (engine.prepare (kSr, 2, 480)); // 容量 480，超大块走内部分块
        runThrough (engine, signal, chunk);
        integratedValues.push_back (engine.getSnapshot().integratedLufs);
    }

    for (const double value : integratedValues)
    {
        CHECK_THAT (value, Catch::Matchers::WithinAbs (integratedValues.front(), 1e-9));
        CHECK_THAT (value, Catch::Matchers::WithinAbs (sineLoudnessAt1kHz (dbfsToLin (-20.0), 2.0, kSr), 0.1));
    }
}

TEST_CASE ("LoudnessEngine: sample rate invariance", "[core][engine][3341]")
{
    // 44.1k / 48k / 88.2k / 96k 下同一响度
    const std::vector<double> rates { 44100.0, 48000.0, 88200.0, 96000.0 };

    for (const double rate : rates)
    {
        LoudnessEngine engine;
        REQUIRE (engine.prepare (rate, 2, 480));

        TestSignal signal;
        appendSine (signal, 5.0, dbfsToLin (-20.0), rate);
        runThrough (engine, signal, 480);

        const auto snapshot = engine.getSnapshot();
        CAPTURE (rate, snapshot.integratedLufs);
        CHECK_THAT (snapshot.integratedLufs,
                    Catch::Matchers::WithinAbs (sineLoudnessAt1kHz (dbfsToLin (-20.0), 2.0, rate), 0.1));
    }
}

TEST_CASE ("LoudnessEngine: true peak holds max, sample peak is windowed", "[core][engine]")
{
    LoudnessEngine engine;
    REQUIRE (engine.prepare (kSr, 2, 480));

    TestSignal signal;
    appendSine (signal, 3.0, dbfsToLin (-6.0), kSr);
    runThrough (engine, signal, 480);

    auto snapshot = engine.getSnapshot();
    CHECK_THAT (snapshot.truePeakMaxDbtp, Catch::Matchers::WithinAbs (-6.0, 0.2)); // 容差 ±0.2 dB
    CHECK_THAT (snapshot.samplePeakDbfs,  Catch::Matchers::WithinAbs (-6.0, 0.05));
    CHECK (snapshot.truePeakMaxDbtp >= snapshot.samplePeakDbfs - 0.05);

    // 更响的段之后：TP 最大值保持 -3；SP 只反映最近窗口
    appendSine (signal, 2.0, dbfsToLin (-3.0), kSr);
    runThrough (engine, signal, 480);

    snapshot = engine.getSnapshot();
    CHECK_THAT (snapshot.truePeakMaxDbtp, Catch::Matchers::WithinAbs (-3.0, 0.2));
    CHECK_THAT (snapshot.samplePeakDbfs,  Catch::Matchers::WithinAbs (-3.0, 0.05));
}

TEST_CASE ("LoudnessEngine: per-channel peaks for stereo meter", "[core][engine]")
{
    // 立体声电平表数据：L=-20dBFS / R=-30dBFS → 每声道窗口峰值分别对应
    LoudnessEngine engine;
    REQUIRE (engine.prepare (kSr, 2, 480));

    const size_t frames = (size_t) (2.0 * kSr);
    const double ampL = dbfsToLin (-20.0);
    const double ampR = dbfsToLin (-30.0);
    TestSignal signal;
    signal.numFrames = frames;
    signal.channels.assign (2, std::vector<float> (frames, 0.0f));
    for (size_t i = 0; i < frames; ++i)
    {
        signal.channels[0][i] = (float) (ampL * std::sin (2.0 * castmeter::test::kPi * (double) i / 48.0));
        signal.channels[1][i] = (float) (ampR * std::sin (2.0 * castmeter::test::kPi * (double) i / 48.0));
    }
    runThrough (engine, signal, 480);

    const auto snapshot = engine.getSnapshot();
    CHECK_THAT (snapshot.channelPeakDbfs[0], Catch::Matchers::WithinAbs (-20.0, 0.05));
    CHECK_THAT (snapshot.channelPeakDbfs[1], Catch::Matchers::WithinAbs (-30.0, 0.05));
    CHECK_THAT (snapshot.samplePeakDbfs, Catch::Matchers::WithinAbs (-20.0, 0.05)); // 跨声道最大

    // 单声道：仅 [0] 有效，[1] 保持无效
    REQUIRE (engine.prepare (kSr, 1, 480));
    TestSignal monoSignal;
    appendSine (monoSignal, 2.0, dbfsToLin (-20.0), kSr);
    monoSignal.channels.resize (1);
    runThrough (engine, monoSignal, 480);

    const auto monoSnapshot = engine.getSnapshot();
    CHECK_THAT (monoSnapshot.channelPeakDbfs[0], Catch::Matchers::WithinAbs (-20.0, 0.05));
    CHECK (monoSnapshot.channelPeakDbfs[1] == negInf());
}

TEST_CASE ("LoudnessEngine: LRA per EBU Tech 3342", "[core][engine][3342]")
{
    // EBU Tech 3342：两段稳态响度（-20 与 -40 LUFS，各 15s）→
    // 短时块分布 10%~95% 百分位差 ≈ 20 LU。
    // 相对门限校验：门控均值 ≈ -23 LU → 阈值 -43 LU，-40 段高于阈值参与统计。
    LoudnessEngine engine;
    REQUIRE (engine.prepare (kSr, 2, 480));

    TestSignal signal;
    appendSine (signal, 15.0, dbfsToLin (-20.0), kSr);
    appendSine (signal, 15.0, dbfsToLin (-40.0), kSr);
    runThrough (engine, signal, 480);

    const auto snapshot = engine.getSnapshot();
    CAPTURE (snapshot.lraLufs);
    CHECK_THAT (snapshot.lraLufs, Catch::Matchers::WithinAbs (20.0, 1.0));
}

TEST_CASE ("LoudnessEngine: crest factor of a sine is ~3.01 dB", "[core][engine]")
{
    // Crest = 样本峰值 − RMS（3s 滑动 RMS）；正弦峰值/RMS = √2 → ≈ 3.01 dB
    LoudnessEngine engine;
    REQUIRE (engine.prepare (kSr, 2, 480));

    TestSignal signal;
    appendSine (signal, 5.0, dbfsToLin (-20.0), kSr);
    runThrough (engine, signal, 480);

    CHECK_THAT (engine.getSnapshot().crestDb,
                Catch::Matchers::WithinAbs (10.0 * std::log10 (2.0), 0.1));
}

TEST_CASE ("LoudnessEngine: max M/S and integrated duration", "[core][engine]")
{
    // Max M/S 自上次重置的最大值：响段后接安静段，最大值保持在响段
    LoudnessEngine engine;
    REQUIRE (engine.prepare (kSr, 2, 480));

    TestSignal signal;
    appendSine (signal, 5.0, dbfsToLin (-20.0), kSr);
    appendSine (signal, 5.0, dbfsToLin (-35.0), kSr);
    runThrough (engine, signal, 480);

    const auto snapshot = engine.getSnapshot();
    CHECK_THAT (snapshot.maxMomentaryLufs,
                Catch::Matchers::WithinAbs (sineLoudnessAt1kHz (dbfsToLin (-20.0), 2.0, kSr), 0.1));
    CHECK_THAT (snapshot.maxShortTermLufs,
                Catch::Matchers::WithinAbs (sineLoudnessAt1kHz (dbfsToLin (-20.0), 2.0, kSr), 0.1));
    CHECK_THAT (snapshot.integratedSeconds, Catch::Matchers::WithinAbs (10.0, 0.3));

    // PLR/PSR 的一致性：纯正弦的 TP ≈ 峰值电平 ≈ 响度 → PLR = TP − I ≈ 0
    CHECK (std::abs (snapshot.truePeakMaxDbtp - snapshot.integratedLufs) < 0.4);

    // 重置协议后归零/失效
    engine.resetRequest();
    engine.serviceStandby();
    static constexpr float silenceSample = 0.0f;
    const float* silencePointers[2] { &silenceSample, &silenceSample };
    engine.process (silencePointers, 1);

    const auto afterReset = engine.getSnapshot();
    CHECK (afterReset.maxMomentaryLufs == negInf());
    CHECK (afterReset.maxShortTermLufs == negInf());
    CHECK (afterReset.integratedSeconds < 0.1);
}

TEST_CASE ("LoudnessEngine: silence yields invalid snapshot", "[core][engine]")
{
    LoudnessEngine engine;
    REQUIRE (engine.prepare (kSr, 2, 480));

    TestSignal signal = makeSilence (2, 3.0, kSr);
    runThrough (engine, signal, 480);

    const auto snapshot = engine.getSnapshot();
    // 无有效数据统一 -INF，界面显示 "--"
    CHECK (snapshot.momentaryLufs   == negInf());
    CHECK (snapshot.shortTermLufs   == negInf());
    CHECK (snapshot.integratedLufs  == negInf());
    CHECK (snapshot.truePeakMaxDbtp == negInf());
    CHECK (snapshot.samplePeakDbfs  == negInf());
}

TEST_CASE ("LoudnessEngine: reset protocol returns to invalid then recovers", "[core][engine]")
{
    LoudnessEngine engine;
    REQUIRE (engine.prepare (kSr, 2, 480));

    TestSignal signal;
    appendSine (signal, 5.0, dbfsToLin (-20.0), kSr);
    runThrough (engine, signal, 480);
    REQUIRE_THAT (engine.getSnapshot().integratedLufs,
                  Catch::Matchers::WithinAbs (sineLoudnessAt1kHz (dbfsToLin (-20.0), 2.0, kSr), 0.1));

    // 重置协议：请求 → 界面线程重建备用槽 → 音频线程下一块开头切换。
    // 探针帧必须用静音：NaN/Inf 会污染新槽位的滤波器状态（属预期行为）。
    engine.resetRequest();
    engine.serviceStandby();
    static constexpr float silenceSample = 0.0f;
    const float* silencePointers[2] { &silenceSample, &silenceSample };
    engine.process (silencePointers, 1);

    const auto afterReset = engine.getSnapshot();
    CHECK (afterReset.integratedLufs  == negInf()); // 重置后 I 回到无效
    CHECK (afterReset.momentaryLufs   == negInf());
    CHECK (afterReset.truePeakMaxDbtp == negInf());
    CHECK (afterReset.samplePeakDbfs  == negInf());

    // 重置后可继续测量
    TestSignal again;
    appendSine (again, 5.0, dbfsToLin (-20.0), kSr);
    runThrough (engine, again, 480);
    CHECK_THAT (engine.getSnapshot().integratedLufs,
                Catch::Matchers::WithinAbs (sineLoudnessAt1kHz (dbfsToLin (-20.0), 2.0, kSr), 0.1));
}

TEST_CASE ("LoudnessEngine: NaN and +Inf input robustness", "[core][engine]")
{
    const std::vector<float> badValues { std::numeric_limits<float>::quiet_NaN(),
                                         std::numeric_limits<float>::infinity() };

    for (const float bad : badValues)
    {
        CAPTURE (bad);
        LoudnessEngine engine;
        REQUIRE (engine.prepare (kSr, 2, 480));

        std::vector<float> badChunk (16, bad);
        const float* pointers[2] { badChunk.data(), badChunk.data() };
        engine.process (pointers, 16);

        TestSignal signal;
        appendSine (signal, 3.0, dbfsToLin (-20.0), kSr);
        runThrough (engine, signal, 480);

        const auto snapshot = engine.getSnapshot();
        // 稳健性：不崩溃、不挂起；任何非有限读数归一为 -INF，
        // 快照中永远不出现 NaN（状态可能被污染为 -INF，重置后恢复）
        for (const double value : { snapshot.momentaryLufs, snapshot.shortTermLufs,
                                    snapshot.integratedLufs, snapshot.truePeakMaxDbtp,
                                    snapshot.samplePeakDbfs })
            CHECK ((std::isfinite (value) || value == negInf()));

        // 重置后恢复正常测量（探针用静音帧，避免污染新槽位）
        engine.resetRequest();
        engine.serviceStandby();
        static constexpr float probeSilence = 0.0f;
        const float* probePointers[2] { &probeSilence, &probeSilence };
        engine.process (probePointers, 1);
        TestSignal again;
        appendSine (again, 5.0, dbfsToLin (-20.0), kSr);
        runThrough (engine, again, 480);
        CHECK_THAT (engine.getSnapshot().integratedLufs,
                    Catch::Matchers::WithinAbs (sineLoudnessAt1kHz (dbfsToLin (-20.0), 2.0, kSr), 0.1));
    }
}

TEST_CASE ("LoudnessEngine: misuse safety and reconfigure", "[core][engine]")
{
    LoudnessEngine engine;

    // 未 prepare：安全
    TestSignal silence = makeSilence (2, 0.1, kSr);
    const float* pointers[2] { silence.channels[0].data(), silence.channels[1].data() };
    engine.process (pointers, silence.numFrames);
    CHECK (engine.getSnapshot().integratedLufs == negInf());
    CHECK_FALSE (engine.isPrepared());

    // 非法参数：prepare 失败且不破坏状态
    CHECK_FALSE (engine.prepare (0.0, 2, 480));
    CHECK_FALSE (engine.prepare (kSr, 0, 480));
    CHECK_FALSE (engine.prepare (kSr, 2, 0));

    // 重配置：48k 立体声 → 96k 单声道
    REQUIRE (engine.prepare (kSr, 2, 480));
    REQUIRE (engine.prepare (96000.0, 1, 480));
    CHECK (engine.getNumChannels() == 1);

    TestSignal monoSignal;
    appendSine (monoSignal, 3.0, dbfsToLin (-20.0), 96000.0);
    monoSignal.channels.resize (1);
    runThrough (engine, monoSignal, 480);
    CHECK_THAT (engine.getSnapshot().integratedLufs,
                Catch::Matchers::WithinAbs (sineLoudnessAt1kHz (dbfsToLin (-20.0), 1.0, 96000.0), 0.1));
}
