#include "PitchMarkGenerator.h"

#include <algorithm>
#include <cmath>

namespace tunex
{

PitchMarkGenerator::Result PitchMarkGenerator::generate(
    const float* input,
    int frameCount,
    float sampleRate,
    float expectedFrequencyHz,
    int* marks,
    int markCapacity) const
{
    Result result;
    if (!input || !marks || frameCount < 8 || frameCount > MaxFrames ||
        markCapacity < 3 || markCapacity > MaxMarks ||
        !std::isfinite(sampleRate) || !std::isfinite(expectedFrequencyHz) ||
        sampleRate < 8000.0f || sampleRate > 192000.0f ||
        expectedFrequencyHz < 60.0f || expectedFrequencyHz > 1200.0f)
        return result;

    const float period = sampleRate / expectedFrequencyHz;
    if (!std::isfinite(period) || period < 4.0f ||
        period > static_cast<float>(frameCount) / 2.0f)
        return result;

    const int roundedPeriod = static_cast<int>(std::lround(period));
    const int anchorSearchEnd = std::min(frameCount - 1, roundedPeriod);
    int anchor = -1;
    float peak = 0.0f;
    float absolutePeak = 0.0f;

    for (int i = 0; i <= anchorSearchEnd; ++i)
    {
        const float sample = input[i];
        if (!std::isfinite(sample))
            return result;
        absolutePeak = std::max(absolutePeak, std::fabs(sample));
        if (sample > peak)
        {
            peak = sample;
            anchor = i;
        }
    }

    if (anchor < 0 || peak <= 1.0e-6f || absolutePeak <= 1.0e-6f)
        return result;

    const int radius = std::max(1, static_cast<int>(std::floor(period * 0.18f)));
    float predicted = static_cast<float>(anchor);

    while (result.markCount < markCapacity)
    {
        const int center = static_cast<int>(std::lround(predicted));
        if (center >= frameCount)
            break;

        int best = center;
        float bestValue = -1.0e30f;
        const int first = std::max(0, center - radius);
        const int last = std::min(frameCount - 1, center + radius);

        for (int i = first; i <= last; ++i)
        {
            const float sample = input[i];
            if (!std::isfinite(sample))
                return Result{};
            if (sample > bestValue)
            {
                bestValue = sample;
                best = i;
            }
        }

        if (result.markCount == 0 || best > marks[result.markCount - 1])
        {
            marks[result.markCount++] = best;
            result.landmarkStrength += std::max(0.0f, bestValue);
        }

        predicted += period;
    }

    result.periodSamples = period;
    if (result.markCount < 3)
        return Result{};

    result.landmarkStrength /= static_cast<float>(result.markCount);
    result.valid = true;
    return result;
}

} // namespace tunex
