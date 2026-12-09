#pragma once

namespace castmeter::core
{
/** 线性幅值 → dB（幅值约定：20·log10，全项目的统一换算入口）。

    - levelLin <= 0.0 返回 -INFINITY。
    - NaN 输入原样返回 NaN，保持问题可见，不做静默吞掉。
*/
[[nodiscard]] double linearToDb (double levelLin);

/** dB → 线性幅值（20·log10 的逆运算）。gainDb = -INFINITY 返回 0.0。 */
[[nodiscard]] double dbToLinear (double gainDb);
}
