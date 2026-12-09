// 冒烟测试
//
// 1) libebur128 集成验证：用 ITU-R BS.1770-4 公式核对 1 kHz 正弦的响度。
//    公式（BS.1770-4）：L = -0.691 + 10·log10( Σ_i G_i · z_i )，
//    其中 z_i 是 **K 加权后**的均方值；幅值 A 的正弦均方值 z = A²/2；L/R 权重 G = 1.0（表 3）。
//    注意：K 加权在 1 kHz 处有约 +0.70 dB 增益，常数 -0.691 正是它的补偿项（Annex 2 原型），
//    因此 1 kHz 正弦的响度读数 ≈ 其 dBFS 电平。期望值由 tests/Bs1770Reference.h 解析求出，容差 0.1 LU。
//    libebur128 v2 API：响度函数返回状态码、数值经出参带回；释放用 ebur128_destroy。
// 2) core 的 dB 换算工具。

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <limits>
#include <string_view>
#include <vector>

#include <ebur128.h>

#include "core/CoreInfo.h"
#include "core/Db.h"
#include "Bs1770Reference.h"

using Catch::Approx;
using Catch::Matchers::WithinAbs;

namespace
{
constexpr double kSampleRate  = 48000.0;
constexpr double kToneHz      = 1000.0;
constexpr int    kSeconds     = 3;
constexpr size_t kFrames      = static_cast<size_t> (kSampleRate * (double) kSeconds);
constexpr size_t kChunkFrames = 480;      // OBS 典型块大小，顺带验证任意块大小
constexpr double kToneDbfs    = -20.0;    // 正弦峰值电平
constexpr double kPi          = 3.14159265358979323846;

// BS.1770-4 期望响度：见 tests/Bs1770Reference.h（声道权重和：立体声 2.0 / 单声道 1.0）
} // namespace

TEST_CASE ("libebur128 integration: 1 kHz sine reference loudness", "[core][smoke][ebur128]")
{
    const double amp = castmeter::core::dbToLinear (kToneDbfs); // 0.1

    // 立体声：L = R = 1 kHz 正弦，交错存储，按 480 帧分块喂入
    std::vector<double> interleaved (kFrames * 2);
    for (size_t frame = 0; frame < kFrames; ++frame)
    {
        const double sample = amp * std::sin (2.0 * kPi * kToneHz * (double) frame / kSampleRate);
        interleaved[2 * frame]     = sample;
        interleaved[2 * frame + 1] = sample;
    }

    ebur128_state* stereo = ebur128_init (2, (unsigned long) kSampleRate,
                                          EBUR128_MODE_M | EBUR128_MODE_S | EBUR128_MODE_I);
    REQUIRE (stereo != nullptr);

    for (size_t offset = 0; offset < kFrames; offset += kChunkFrames)
        REQUIRE (ebur128_add_frames_double (stereo, interleaved.data() + offset * 2, kChunkFrames)
                 == EBUR128_SUCCESS);

    double momentary  = 0.0;
    double shortTerm  = 0.0;
    double integrated = 0.0;
    REQUIRE (ebur128_loudness_momentary (stereo, &momentary) == EBUR128_SUCCESS);
    REQUIRE (ebur128_loudness_shortterm (stereo, &shortTerm) == EBUR128_SUCCESS);
    REQUIRE (ebur128_loudness_global (stereo, &integrated) == EBUR128_SUCCESS);
    ebur128_destroy (&stereo);

    // 稳态正弦下 M / S / I 应一致，且等于公式期望值 ≈ -19.99 LUFS（约即 -20 dBFS 电平）
    const double expected = castmeter::test::sineLoudnessAt1kHz (amp, 2.0, kSampleRate);
    CHECK_THAT (momentary,  WithinAbs (expected, 0.1));
    CHECK_THAT (shortTerm,  WithinAbs (expected, 0.1));
    CHECK_THAT (integrated, WithinAbs (expected, 0.1));
    CHECK (std::isfinite (momentary));
}

TEST_CASE ("libebur128 integration: mono vs stereo difference ~3.01 LU", "[core][smoke][ebur128]")
{
    // 立体声两声道相同时比单声道高约 3.01 LU
    const double amp = castmeter::core::dbToLinear (kToneDbfs);

    std::vector<double> mono (kFrames);
    std::vector<double> interleaved (kFrames * 2);
    for (size_t frame = 0; frame < kFrames; ++frame)
    {
        const double sample = amp * std::sin (2.0 * kPi * kToneHz * (double) frame / kSampleRate);
        mono[frame]                = sample;
        interleaved[2 * frame]     = sample;
        interleaved[2 * frame + 1] = sample;
    }

    ebur128_state* monoState = ebur128_init (1, (unsigned long) kSampleRate,
                                             EBUR128_MODE_M | EBUR128_MODE_I);
    ebur128_state* stereoState = ebur128_init (2, (unsigned long) kSampleRate,
                                               EBUR128_MODE_M | EBUR128_MODE_I);
    REQUIRE (monoState != nullptr);
    REQUIRE (stereoState != nullptr);

    for (size_t offset = 0; offset < kFrames; offset += kChunkFrames)
    {
        REQUIRE (ebur128_add_frames_double (monoState, mono.data() + offset, kChunkFrames)
                 == EBUR128_SUCCESS);
        REQUIRE (ebur128_add_frames_double (stereoState, interleaved.data() + offset * 2, kChunkFrames)
                 == EBUR128_SUCCESS);
    }

    double monoI   = 0.0;
    double stereoI = 0.0;
    REQUIRE (ebur128_loudness_global (monoState, &monoI) == EBUR128_SUCCESS);
    REQUIRE (ebur128_loudness_global (stereoState, &stereoI) == EBUR128_SUCCESS);
    ebur128_destroy (&monoState);
    ebur128_destroy (&stereoState);

    // 单声道按单个前置通道计（权重 1.0）→ ≈ -23.00 LUFS
    CHECK_THAT (monoI, WithinAbs (castmeter::test::sineLoudnessAt1kHz (amp, 1.0, kSampleRate), 0.1));
    // 立体声 − 单声道 ≈ 3.01 LU（10·log10(2)）
    CHECK_THAT (stereoI - monoI, WithinAbs (10.0 * std::log10 (2.0), 0.05));
}

TEST_CASE ("Db conversion utilities", "[core][db]")
{
    using namespace castmeter::core;
    const double inf = std::numeric_limits<double>::infinity();

    CHECK (linearToDb (1.0) == Approx (0.0));
    CHECK (linearToDb (0.1) == Approx (-20.0).epsilon (1e-12));
    CHECK (linearToDb (0.0) == -inf);
    CHECK (linearToDb (-0.5) == -inf);
    CHECK (std::isnan (linearToDb (std::numeric_limits<double>::quiet_NaN())));

    CHECK (dbToLinear (0.0) == Approx (1.0));
    CHECK (dbToLinear (-20.0) == Approx (0.1).epsilon (1e-12));
    CHECK (dbToLinear (-inf) == 0.0);
    CHECK (std::isnan (dbToLinear (std::numeric_limits<double>::quiet_NaN())));

    // 往返一致
    CHECK (dbToLinear (linearToDb (0.25)) == Approx (0.25).epsilon (1e-12));

    // 项目常量可用
    CHECK (std::string_view (castmeter::core::projectName) == "CastMeter");
}
