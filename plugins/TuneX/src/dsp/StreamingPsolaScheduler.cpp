#include "StreamingPsolaScheduler.h"

#include <cmath>

namespace tunex
{

StreamingPsolaScheduler::Result StreamingPsolaScheduler::process(
    const std::uint64_t* sourceMarks,
    int sourceMarkCount,
    float pitchRatio,
    std::uint64_t* synthesisMarks,
    int synthesisCapacity,
    std::uint64_t* sourceCenters,
    float* sourcePeriods)
{
    return processInternal(sourceMarks, nullptr, pitchRatio, sourceMarkCount,
                           synthesisMarks, synthesisCapacity,
                           sourceCenters, sourcePeriods, nullptr);
}

StreamingPsolaScheduler::Result StreamingPsolaScheduler::processWithRatios(
    const std::uint64_t* sourceMarks,
    const float* pitchRatios,
    int sourceMarkCount,
    std::uint64_t* synthesisMarks,
    int synthesisCapacity,
    std::uint64_t* sourceCenters,
    float* sourcePeriods,
    float* synthesisRatios)
{
    if (!pitchRatios)
        return Result{};
    return processInternal(sourceMarks, pitchRatios, 1.0f, sourceMarkCount,
                           synthesisMarks, synthesisCapacity,
                           sourceCenters, sourcePeriods, synthesisRatios);
}

StreamingPsolaScheduler::Result StreamingPsolaScheduler::processInternal(
    const std::uint64_t* sourceMarks,
    const float* pitchRatios,
    float constantPitchRatio,
    int sourceMarkCount,
    std::uint64_t* synthesisMarks,
    int synthesisCapacity,
    std::uint64_t* sourceCenters,
    float* sourcePeriods,
    float* synthesisRatios)
{
    Result result;
    if (!sourceMarks || !synthesisMarks || sourceMarkCount < 1 ||
        synthesisCapacity < 1 ||
        ((sourceCenters == nullptr) != (sourcePeriods == nullptr)))
        return result;

    if (!pitchRatios &&
        (!std::isfinite(constantPitchRatio) ||
         constantPitchRatio < MinPitchRatio ||
         constantPitchRatio > MaxPitchRatio))
        return result;

    for (int i = 0; i < sourceMarkCount; ++i)
    {
        if (i > 0 && sourceMarks[i] <= sourceMarks[i - 1])
            return result;
        if (pitchRatios &&
            (!std::isfinite(pitchRatios[i]) ||
             pitchRatios[i] < MinPitchRatio ||
             pitchRatios[i] > MaxPitchRatio))
            return result;
    }

    int written = 0;
    int firstNewMark = 0;

    if (!initialized_)
    {
        previousSourceMark_ = sourceMarks[0];
        currentPitchRatio_ = pitchRatios ? pitchRatios[0] : constantPitchRatio;
        phase_ = 0.0;
        initialized_ = true;
        firstNewMark = 1;
    }
    else
    {
        while (firstNewMark < sourceMarkCount &&
               sourceMarks[firstNewMark] <= previousSourceMark_)
            ++firstNewMark;
    }

    for (int i = firstNewMark; i < sourceMarkCount; ++i)
    {
        const std::uint64_t currentMark = sourceMarks[i];
        if (currentMark <= previousSourceMark_)
        {
            reset();
            return Result{};
        }

        const float intervalRatio = pitchRatios
            ? pitchRatios[i] : constantPitchRatio;
        const double interval = static_cast<double>(
            currentMark - previousSourceMark_);
        const double oldPhase = phase_;
        const double accumulated = oldPhase +
                                   static_cast<double>(intervalRatio);

        const int crossings = static_cast<int>(std::floor(accumulated));
        if (crossings > synthesisCapacity - written)
        {
            reset();
            return Result{};
        }

        for (int crossing = 0; crossing < crossings; ++crossing)
        {
            const double threshold = static_cast<double>(crossing + 1);
            const double fraction = (threshold - oldPhase) /
                                    static_cast<double>(intervalRatio);
            const double boundedFraction = fraction < 0.0 ? 0.0 :
                (fraction > 1.0 ? 1.0 : fraction);
            const double position = static_cast<double>(previousSourceMark_) +
                                    interval * boundedFraction;
            synthesisMarks[written] = static_cast<std::uint64_t>(
                std::llround(position));
            if (sourceCenters)
            {
                // Pick the nearest real source epoch for each synthesis
                // epoch. Reusing the interval's right-hand mark for every
                // crossing can duplicate grain phase and cancel upper
                // harmonics when adjacent grains overlap.
                sourceCenters[written] = boundedFraction <= 0.5
                    ? previousSourceMark_ : currentMark;
                sourcePeriods[written] = static_cast<float>(interval);
            }
            if (synthesisRatios)
                synthesisRatios[written] = intervalRatio;
            ++written;
        }

        phase_ = accumulated - static_cast<double>(crossings);
        previousSourceMark_ = currentMark;
        currentPitchRatio_ = intervalRatio;
    }

    result.valid = true;
    result.markCount = written;
    result.phase = phase_;
    result.pitchRatio = currentPitchRatio_;
    return result;
}

void StreamingPsolaScheduler::reset()
{
    previousSourceMark_ = 0;
    phase_ = 0.0;
    currentPitchRatio_ = 1.0f;
    initialized_ = false;
}

} // namespace tunex
