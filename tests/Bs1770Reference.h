#pragma once

// 测试辅助：按 ITU-R BS.1770-4  公式与 Annex 2 滤波器原型，
// 解析计算 1 kHz 正弦的期望响度。仅测试目标使用，不进插件。
//
// 公式：L = -0.691 + 10·log10( Σ_i G_i · z_i · |H(1kHz)|² )
// 其中 z_i 为声道均方值（幅值 A 的正弦 z = A²/2），|H(1kHz)|² 为 K 加权
// 在 1 kHz 处的功率增益（≈ 1.1745，即 +0.70 dB；常数 -0.691 正是其补偿项）。
// 滤波器原型常数与 libebur128 ebur128_init_filter 相同
// （ITU 高频架式 f0=1681.97 Hz / G≈4 dB，RLB 高通 f0=38.14 Hz）。

#include <cmath>
#include <complex>

namespace castmeter::test
{
inline constexpr double kPi = 3.14159265358979323846;

/** K 加权滤波器在 1 kHz 处的功率增益 |H|²（按采样率做双线性变换设计）。 */
inline double kWeightingGain2At1kHz (double sampleRateHz)
{
    const double omega = 2.0 * kPi * 1000.0 / sampleRateHz;
    const std::complex<double> z = std::polar (1.0, omega); // z = e^{jw}
    const std::complex<double> z1 = 1.0 / z;
    const std::complex<double> z2 = 1.0 / (z * z);
    auto gain2 = [&z1, &z2] (double b0, double b1, double b2, double a0, double a1, double a2)
    {
        const std::complex<double> num = b0 + b1 * z1 + b2 * z2;
        const std::complex<double> den = a0 + a1 * z1 + a2 * z2;
        return std::norm (num / den);
    };

    // 第一级：高频架式（high-shelf）
    const double f0Shelf = 1681.974450955533;
    const double shelfGainDb = 3.999843853973347;
    const double shelfQ = 0.7071752369554196;
    double K = std::tan (kPi * f0Shelf / sampleRateHz);
    const double Vh = std::pow (10.0, shelfGainDb / 20.0);
    const double Vb = std::pow (Vh, 0.4996667741545416);
    const double shelfA0 = 1.0 + K / shelfQ + K * K;
    const double shelfGain2 = gain2 (
        (Vh + Vb * K / shelfQ + K * K) / shelfA0, 2.0 * (K * K - Vh) / shelfA0, (Vh - Vb * K / shelfQ + K * K) / shelfA0,
        1.0, 2.0 * (K * K - 1.0) / shelfA0, (1.0 - K / shelfQ + K * K) / shelfA0);

    // 第二级：高通（RLB）
    const double f0Hp = 38.13547087602444;
    const double hpQ = 0.5003270373238773;
    K = std::tan (kPi * f0Hp / sampleRateHz);
    const double hpA0 = 1.0 + K / hpQ + K * K;
    const double hpGain2 = gain2 (
        1.0, -2.0, 1.0,
        1.0, 2.0 * (K * K - 1.0) / hpA0, (1.0 - K / hpQ + K * K) / hpA0);

    return shelfGain2 * hpGain2;
}

/** 幅值 ampLin 的 1 kHz 正弦、声道权重和 weightSum（立体声相同内容 = 2.0，
    单声道 = 1.0）在给定采样率下的 BS.1770-4 期望响度（LUFS）。 */
inline double sineLoudnessAt1kHz (double ampLin, double weightSum, double sampleRateHz)
{
    const double meanSquare = ampLin * ampLin / 2.0; // 正弦均方值
    const double energy = weightSum * meanSquare * kWeightingGain2At1kHz (sampleRateHz);
    return -0.691 + 10.0 * std::log10 (energy);
}
}
