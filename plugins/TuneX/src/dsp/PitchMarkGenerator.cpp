#include "PitchMarkGenerator.h"

#include <algorithm>
#include <cmath>

namespace tunex
{
namespace
{
float normalizedCorrelation(const float* input,
                            int frameCount,
                            int referenceCenter,
                            int candidateCenter,
                            int radius)
{
    float dot = 0.0f;
    float referenceEnergy = 0.0f;
    float candidateEnergy = 0.0f;

    for (int offset = -radius; offset <= radius; ++offset)
    {
        const int referenceIndex = referenceCenter + offset;
        const int candidateIndex = candidateCenter + offset;
        if (referenceIndex < 0 || referenceIndex >= frameCount ||
            candidateIndex < 0 || candidateIndex >= frameCount)
            return -1.0f;

        const float a = input[referenceIndex];
        const float b = input[candidateIndex];
        if (!std::isfinite(a) || !std::isfinite(b))
            return -1.0f;

        dot += a * b;
        referenceEnergy += a * a;
        candidateEnergy += b * b;
    }

    const float denominator = std::sqrt(referenceEnergy * candidateEnergy);
    if (denominator <= 1.0e-12f)
        return -1.0f;
    return dot / denominator;
}
} // namespace

PitchMarkGenerator::Result PitchMarkGenerator::generate(
    const float* input,
    int frameCount,
    float sampleRate,
    float expectedFrequencyHz,
    int* marks,
    int markCapacity) const
{
    Result result;
    if (!input || !marks || frameCount < 16 || frameCount > MaxFrames ||
        markCapacity < 3 || markCapacity > MaxMarks ||
        !std::isfinite(sampleRate) || !std::isfinite(expectedFrequencyHz) ||
        sampleRate < 8000.0f || sampleRate > 192000.0f ||
        expectedFrequencyHz < 60.0f || expectedFrequencyHz > 1200.0f)
        return result;

    const float period = sampleRate / expectedFrequencyHz;
    if (!std::isfinite(period) || period < 8.0f ||
        period > static_cast<float>(frameCount) / 2.0f)
        return result;

    const int roundedPeriod = static_cast<int>(std::lround(period));
    const int templateRadius = std::max(
        2, std::min(24, static_cast<int>(std::floor(period * 0.16f))));

    // Anchor on the positive crest only, so that overlapping windows keep the
    // same waveform phase. Search one full period that starts far enough from
    // the window edge for the correlation template to fit.
    const int anchorSearchEnd = std::min(frameCount - templateRadius - 1,
                                         templateRadius + roundedPeriod - 1);
    int anchor = -1;
    float peak = 0.0f;

    for (int i = 0; i <= anchorSearchEnd; ++i)
    {
        if (!std::isfinite(input[i]))
            return result;
        if (i >= templateRadius && input[i] > peak)
        {
            peak = input[i];
            anchor = i;
        }
    }

    if (anchor < 0 || peak <= 1.0e-6f)
        return result;

    const int searchRadius = std::max(
        1, static_cast<int>(std::floor(period * 0.20f)));

    marks[result.markCount++] = anchor;
    int previousMark = anchor;
    float predicted = static_cast<float>(anchor) + period;
    float correlationSum = 0.0f;
    int correlationCount = 0;

    while (result.markCount < markCapacity)
    {
        const int center = static_cast<int>(std::lround(predicted));
        if (center + searchRadius + templateRadius >= frameCount)
            break;

        int bestMark = -1;
        float bestCorrelation = -1.0f;
        const int first = std::max(templateRadius, center - searchRadius);
        const int last = std::min(frameCount - templateRadius - 1,
                                  center + searchRadius);

        for (int candidate = first; candidate <= last; ++candidate)
        {
            const float correlation = normalizedCorrelation(
                input, frameCount, previousMark, candidate, templateRadius);
            if (correlation > bestCorrelation)
            {
                bestCorrelation = correlation;
                bestMark = candidate;
            }
        }

        // A weak match means the supplied F0 prior no longer tracks this
        // waveform region reliably. Stop rather than inventing landmarks.
        if (bestMark <= previousMark || bestCorrelation < 0.20f)
            break;

        marks[result.markCount++] = bestMark;
        previousMark = bestMark;
        correlationSum += bestCorrelation;
        ++correlationCount;

        const int measuredPeriod = bestMark - marks[result.markCount - 2];
        predicted = static_cast<float>(bestMark) +
                    0.75f * period + 0.25f *
                    static_cast<float>(measuredPeriod);
    }

    result.periodSamples = period;
    result.landmarkStrength = correlationCount > 0
        ? correlationSum / static_cast<float>(correlationCount) : 0.0f;
    result.valid = result.markCount >= 3;
    return result;
}

} // namespace tunex
