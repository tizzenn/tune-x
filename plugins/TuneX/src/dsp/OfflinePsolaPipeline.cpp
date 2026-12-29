#include "OfflinePsolaPipeline.h"

namespace tunex
{

OfflinePsolaPipeline::Result OfflinePsolaPipeline::process(
    const float* input,
    int frameCount,
    float sampleRate,
    float expectedFrequencyHz,
    float pitchRatio,
    float* output)
{
    Result result;
    if (!input || !output || input == output ||
        frameCount <= 0 || frameCount > TdPsolaPrototype::MaxFrames)
        return result;

    const auto marks = markGenerator_.generate(
        input, frameCount, sampleRate, expectedFrequencyHz,
        marks_, PitchMarkGenerator::MaxMarks);

    if (!marks.valid)
    {
        for (int i = 0; i < frameCount; ++i)
            output[i] = input[i];
        return result;
    }

    const auto rendered = renderer_.render(
        input, frameCount, marks_, marks.markCount, pitchRatio, output);

    result.valid = rendered.valid;
    result.markCount = marks.markCount;
    result.renderedGrains = rendered.renderedGrains;
    result.landmarkStrength = marks.landmarkStrength;
    return result;
}

} // namespace tunex
