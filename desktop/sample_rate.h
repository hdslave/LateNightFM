#pragma once

namespace latenight
{
constexpr bool supportsSampleRate(double rate)
{
    return rate >= 8000.0 && rate <= 384000.0;
}
}
