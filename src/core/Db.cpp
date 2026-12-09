#include "core/Db.h"

#include <cmath>
#include <limits>

namespace castmeter::core
{
double linearToDb (double levelLin)
{
    if (std::isnan (levelLin))
        return std::numeric_limits<double>::quiet_NaN();

    if (levelLin <= 0.0)
        return -std::numeric_limits<double>::infinity();

    return 20.0 * std::log10 (levelLin);
}

double dbToLinear (double gainDb)
{
    if (std::isnan (gainDb))
        return std::numeric_limits<double>::quiet_NaN();

    if (gainDb <= -std::numeric_limits<double>::infinity())
        return 0.0;

    return std::pow (10.0, gainDb / 20.0);
}
}
