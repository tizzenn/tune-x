#include <algorithm>
#include "PitchMarkStream.h"

#include <algorithm>
#include <cmath>

namespace tunex
{

bool PitchMarkStream::configure(float minimumConfidence,
                                float minimumLandmarkStrength,
                                float maximumGapPeriods)
{
    if (!std::isfinite(minimumConfidence) ||
        !std::isfinite(minimumLandmarkStrength) ||
        !std::isfinite(maximumGapPeriods) ||
        minimumConfidence < 0.0f || minimumConfidence > 1.0f ||
        minimumLandmarkStrength < 0.0f || minimumLandmarkStrength > 1.0f ||
        maximumGapPeriods < 1.0f || maximumGapPeriods > 16.0f)
        return false;

    minimumConfidence_ = minimumConfidence;
    minimumLandmarkStrength_ = minimumLandmarkStrength;
    maximumGapPeriods_ = maximumGapPeriods;
    reset();
    return true;
}

PitchMarkStream::Result PitchMarkStream::append(
    const std::uint64_t* absoluteMarks,
    int markCount,
    float periodSamples,
    float pitchConfidence,
    float landmarkStrength,
    bool voiced,
    std::uint64_t* outputMarks,
    int outputCapacity)
{
    Result result;
    if (outputCapacity < 0 || !std::isfinite(pitchConfidence) ||
        !std::isfinite(landmarkStrength))
        return result;

    if (!voiced || pitchConfidence < minimumConfidence_ ||
        landmarkStrength < minimumLandmarkStrength_)
    {
        reset();
        result.valid = true;
        result.requiresReset = true;
        return result;
    }

    if (!absoluteMarks || !outputMarks || markCount < 1 || outputCapacity < 1 ||
        !std::isfinite(periodSamples) || periodSamples < 8.0f ||
        periodSamples > 4096.0f)
        return result;

    for (int i = 1; i < markCount; ++i)
        if (absoluteMarks[i] <= absoluteMarks[i - 1])
            return result;

    const double minimumGap = std::max(
        4.0, static_cast<double>(periodSamples) * 0.55);
    const double allowedGap = static_cast<double>(periodSamples) *
                              maximumGapPeriods_;

    int newCount = 0;
    std::uint64_t previous = lastMark_;
    bool hasPrevious = initialized_;
    for (int i = 0; i < markCount; ++i)
    {
        const std::uint64_t candidate = absoluteMarks[i];
        if (hasPrevious)
        {
            if (candidate <= previous)
                continue;

            const double gap = static_cast<double>(candidate - previous);
            if (gap > allowedGap)
            {
                reset();
                result.valid = true;
                result.requiresReset = true;
                return result;
            }

            // Overlapping windows can choose slightly different cycle
            // landmarks. Suppress near-duplicates and half-period flips
            // instead of passing an implausibly short source period to PSOLA.
            if (gap < minimumGap)
                continue;
        }

        if (newCount >= outputCapacity)
            return result;

        outputMarks[newCount++] = candidate;
        previous = candidate;
        hasPrevious = true;
    }

    if (newCount > 0)
    {
        lastMark_ = outputMarks[newCount - 1];
        initialized_ = true;
    }
    result.valid = true;
    result.markCount = newCount;
    result.lastMark = initialized_ ? lastMark_ : 0;
    return result;
}

void PitchMarkStream::reset()
{
    lastMark_ = 0;
    initialized_ = false;
}

} // namespace tunex
