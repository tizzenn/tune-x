#include "TdPsolaPrototype.h"

#include <cmath>

namespace tunex
{
namespace
{
constexpr float kPi = 3.14159265358979323846f;

void copyDry(const float* input, int frameCount, float* output)
{
    if (!input || !output || input == output || frameCount <= 0 ||
        frameCount > TdPsolaPrototype::MaxFrames)
        return;

    for (int i = 0; i < frameCount; ++i)
        output[i] = input[i];
}

float interpolate(const float* input, int frameCount, float position)
{
    if (position < 0.0f || position > static_cast<float>(frameCount - 1))
        return 0.0f;

    const int left = static_cast<int>(position);
    const int right = left + 1 < frameCount ? left + 1 : left;
    const float fraction = position - static_cast<float>(left);
    return input[left] + (input[right] - input[left]) * fraction;
}
} // namespace

TdPsolaPrototype::Result TdPsolaPrototype::render(const float* input,
                                                   int frameCount,
                                                   const int* sourceMarks,
                                                   int markCount,
                                                   float pitchRatio,
                                                   float* output)
{
    Result result;

    if (!input || !output || input == output || frameCount <= 0 ||
        frameCount > MaxFrames)
        return result;

    if (!sourceMarks || markCount < 3 || markCount > frameCount ||
        !std::isfinite(pitchRatio) || pitchRatio < 0.5f || pitchRatio > 2.0f)
    {
        copyDry(input, frameCount, output);
        return result;
    }

    for (int i = 0; i < markCount; ++i)
    {
        if (sourceMarks[i] < 0 || sourceMarks[i] >= frameCount ||
            (i > 0 && sourceMarks[i] <= sourceMarks[i - 1]))
        {
            copyDry(input, frameCount, output);
            return result;
        }
    }

    for (int i = 0; i < frameCount; ++i)
    {
        output[i] = 0.0f;
        normalization_[i] = 0.0f;
    }

    float synthesisPosition = static_cast<float>(sourceMarks[1]);

    for (int mark = 1; mark < markCount - 1; ++mark)
    {
        const int previousPeriod = sourceMarks[mark] - sourceMarks[mark - 1];
        const int nextPeriod = sourceMarks[mark + 1] - sourceMarks[mark];
        const float sourcePeriod = 0.5f *
            static_cast<float>(previousPeriod + nextPeriod);
        const float synthesisPeriod = sourcePeriod / pitchRatio;

        if (sourcePeriod < 4.0f || synthesisPeriod < 2.0f)
        {
            synthesisPosition += synthesisPeriod;
            continue;
        }

        const int halfWidth = static_cast<int>(std::ceil(synthesisPeriod));
        const int center = static_cast<int>(std::lround(synthesisPosition));

        for (int offset = -halfWidth; offset <= halfWidth; ++offset)
        {
            const int destination = center + offset;
            if (destination < 0 || destination >= frameCount)
                continue;

            const float normalizedOffset =
                static_cast<float>(offset) / synthesisPeriod;
            const float window = 0.5f *
                (1.0f + std::cos(kPi * normalizedOffset));
            if (window <= 0.0f)
                continue;

            const float sourcePosition =
                static_cast<float>(sourceMarks[mark]) +
                static_cast<float>(offset) * pitchRatio;
            const float sample = interpolate(input, frameCount, sourcePosition);

            output[destination] += sample * window;
            normalization_[destination] += window;
        }

        ++result.renderedGrains;
        synthesisPosition += synthesisPeriod;
    }

    for (int i = 0; i < frameCount; ++i)
    {
        if (normalization_[i] > 1.0e-5f)
            output[i] /= normalization_[i];
        else
            output[i] = input[i];
    }

    result.valid = result.renderedGrains > 0;
    if (!result.valid)
        copyDry(input, frameCount, output);
    return result;
}

} // namespace tunex
