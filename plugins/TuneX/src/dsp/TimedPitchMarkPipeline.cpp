#include "TimedPitchMarkPipeline.h"

#include <cmath>

namespace tunex
{

bool TimedPitchMarkPipeline::configure(float minimumConfidence,
                                       float minimumLandmarkStrength,
                                       float maximumGapPeriods)
{
    reset();
    if (!stream_.configure(minimumConfidence, minimumLandmarkStrength,
                           maximumGapPeriods))
        return false;
    minimumConfidence_ = minimumConfidence;
    return true;
}

TimedPitchMarkPipeline::Output TimedPitchMarkPipeline::process(
    const float* window,
    int windowSize,
    float sampleRate,
    const YinDetector::Result& pitch,
    const AnalysisScheduler::WindowTiming& timing,
    std::uint64_t* outputMarks,
    int outputCapacity)
{
    Output output;
    if (!timing.valid || timing.endSample < timing.startSample ||
        timing.centerSample < timing.startSample ||
        timing.centerSample > timing.endSample ||
        timing.endSample - timing.startSample + 1 !=
            static_cast<std::uint64_t>(windowSize) ||
        windowSize < 16 || windowSize > PitchMarkGenerator::MaxFrames ||
        !std::isfinite(sampleRate) || sampleRate < 8000.0f ||
        sampleRate > 192000.0f)
    {
        reset();
        return output;
    }

    if (!pitch.voiced || !std::isfinite(pitch.frequencyHz) ||
        !std::isfinite(pitch.confidence) ||
        pitch.frequencyHz <= 0.0f ||
        pitch.confidence < 0.0f || pitch.confidence > 1.0f ||
        pitch.confidence < minimumConfidence_)
    {
        const auto flushed = stream_.append(
            nullptr, 0, 0.0f, 0.0f, 0.0f, false, nullptr, 0);
        output.valid = flushed.valid;
        output.requiresRendererReset = flushed.requiresReset;
        return output;
    }

    const auto marks = analyzer_.analyze(
        window, windowSize, sampleRate, pitch.frequencyHz,
        timing.startSample, absoluteScratch_,
        PitchMarkGenerator::MaxMarks);
    if (!marks.valid)
    {
        reset();
        output.valid = true;
        output.requiresRendererReset = true;
        return output;
    }

    // Only publish landmarks at or before the control frame's center.
    // Later landmarks belong to future control frames and will be regenerated
    // from the next overlapping window once a bracketing control point exists.
    int eligibleCount = 0;
    while (eligibleCount < marks.markCount &&
           absoluteScratch_[eligibleCount] <= timing.centerSample)
        ++eligibleCount;

    output.periodSamples = marks.periodSamples;
    output.landmarkStrength = marks.landmarkStrength;
    if (eligibleCount == 0)
    {
        output.valid = true;
        output.lastMark = stream_.lastMark();
        return output;
    }

    const auto streamed = stream_.append(
        absoluteScratch_, eligibleCount, marks.periodSamples,
        pitch.confidence, marks.landmarkStrength, pitch.voiced,
        outputMarks, outputCapacity);

    output.valid = streamed.valid;
    output.requiresRendererReset = streamed.requiresReset;
    output.markCount = streamed.markCount;
    output.lastMark = streamed.lastMark;
    return output;
}

void TimedPitchMarkPipeline::reset()
{
    stream_.reset();
}

} // namespace tunex
