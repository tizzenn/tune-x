#include "TimedFeatureAligner.h"

#include <algorithm>
#include <cmath>

namespace tunex
{

bool TimedFeatureAligner::align(
    const CorrectionFeatureExtractor::Features& before,
    const CorrectionFeatureExtractor::Features& after,
    std::uint64_t targetSample,
    CorrectionFeatureExtractor::Features& output) const
{
    output = CorrectionFeatureExtractor::Features{};
    if (!before.timingValid || !after.timingValid ||
        before.centerSample > targetSample || after.centerSample < targetSample ||
        before.centerSample >= after.centerSample)
        return false;

    const double span = static_cast<double>(after.centerSample - before.centerSample);
    const double position = static_cast<double>(targetSample - before.centerSample) / span;
    const float t = static_cast<float>(std::max(0.0, std::min(1.0, position)));

    output.rms = before.rms + (after.rms - before.rms) * t;
    output.highFrequencyRatio = before.highFrequencyRatio +
        (after.highFrequencyRatio - before.highFrequencyRatio) * t;
    // Transient protection is intentionally conservative: do not attenuate a
    // detected attack merely because the target falls between two hop centers.
    output.transientStrength = std::max(before.transientStrength, after.transientStrength);
    output.startSample = targetSample;
    output.centerSample = targetSample;
    output.endSample = targetSample;
    output.timingValid = true;
    return std::isfinite(output.rms) &&
           std::isfinite(output.highFrequencyRatio) &&
           std::isfinite(output.transientStrength);
}

} // namespace tunex
