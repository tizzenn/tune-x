#include "TimedPitchMarkAnalyzer.h"

#include <limits>

namespace tunex
{

TimedPitchMarkAnalyzer::Result TimedPitchMarkAnalyzer::analyze(
    const float* input, int frameCount, float sampleRate,
    float expectedFrequencyHz, std::uint64_t windowStartSample,
    std::uint64_t* absoluteMarks, int markCapacity) const
{
    Result result;
    if (!input || !absoluteMarks || markCapacity < 3 ||
        markCapacity > PitchMarkGenerator::MaxMarks ||
        frameCount < 16 || frameCount > PitchMarkGenerator::MaxFrames)
        return result;

    const auto local = generator_.generate(
        input, frameCount, sampleRate, expectedFrequencyHz,
        localMarks_, markCapacity);
    if (!local.valid)
        return result;

    for (int i = 0; i < local.markCount; ++i)
    {
        const std::uint64_t offset =
            static_cast<std::uint64_t>(localMarks_[i]);
        if (windowStartSample >
            std::numeric_limits<std::uint64_t>::max() - offset)
            return Result{};
        absoluteMarks[i] = windowStartSample + offset;
    }

    result.valid = true;
    result.markCount = local.markCount;
    result.periodSamples = local.periodSamples;
    result.landmarkStrength = local.landmarkStrength;
    return result;
}

} // namespace tunex
