#include "PitchMarkStream.h"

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
    if (!absoluteMarks || !outputMarks || markCount < 1 ||
        outputCapacity < 1 || !std::isfinite(periodSamples) ||
        !std::isfinite(pitchConfidence) || !std::isfinite(landmarkStrength) ||
        periodSamples < 8.0f || periodSamples > 4096.0f)
        return result;

    if (!voiced || pitchConfidence < minimumConfidence_ ||
        landmarkStrength < minimumLandmarkStrength_)
    {
        reset();
        result.valid = true;
        result.requiresReset = true;
        return result;
    }

    for (int i = 1; i < markCount; ++i)
        if (absoluteMarks[i] <= absoluteMarks[i - 1])
            return result;

    int firstNew = 0;
    if (initialized_)
    {
        while (firstNew < markCount &&
               absoluteMarks[firstNew] <= lastMark_)
            ++firstNew;

        if (firstNew < markCount)
        {
            const double gap = static_cast<double>(
                absoluteMarks[firstNew] - lastMark_);
            const double allowedGap = static_cast<double>(periodSamples) *
                                      maximumGapPeriods_;
            if (gap > allowedGap)
            {
                reset();
                result.valid = true;
                result.requiresReset = true;
                return result;
            }
        }
    }

    const int newCount = markCount - firstNew;
    if (newCount > outputCapacity)
        return result;

    for (int i = 0; i < newCount; ++i)
        outputMarks[i] = absoluteMarks[firstNew + i];

    if (newCount > 0)
    {
        lastMark_ = outputMarks[newCount - 1];
        initialized_ = true;
    }
    lastPeriodSamples_ = periodSamples;
    result.valid = true;
    result.markCount = newCount;
    result.lastMark = initialized_ ? lastMark_ : 0;
    return result;
}

void PitchMarkStream::reset()
{
    lastMark_ = 0;
    lastPeriodSamples_ = 0.0f;
    initialized_ = false;
}

} // namespace tunex
