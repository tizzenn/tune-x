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
    Result result;
    if (!sourceMarks || !synthesisMarks || sourceMarkCount < 1 ||
        synthesisCapacity < 1 || ((sourceCenters == nullptr) != (sourcePeriods == nullptr)) ||
        !std::isfinite(pitchRatio) ||
        pitchRatio < MinPitchRatio || pitchRatio > MaxPitchRatio)
        return result;

    for (int i = 1; i < sourceMarkCount; ++i)
    {
        if (sourceMarks[i] <= sourceMarks[i - 1])
            return result;
    }

    int written = 0;
    int firstNewMark = 0;

    if (!initialized_)
    {
        synthesisMarks[written] = sourceMarks[0];
        if (sourceCenters)
        {
            sourceCenters[written] = sourceMarks[0];
            sourcePeriods[written] = 0.0f;
        }
        ++written;
        previousSourceMark_ = sourceMarks[0];
        currentPitchRatio_ = pitchRatio;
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

        const double interval = static_cast<double>(
            currentMark - previousSourceMark_);
        const double oldPhase = phase_;
        const double accumulated = oldPhase +
                                   static_cast<double>(pitchRatio);

        int crossings = static_cast<int>(std::floor(accumulated));
        if (crossings > synthesisCapacity - written)
        {
            reset();
            return Result{};
        }

        for (int crossing = 0; crossing < crossings; ++crossing)
        {
            const double threshold = static_cast<double>(crossing + 1);
            const double fraction = (threshold - oldPhase) /
                                    static_cast<double>(pitchRatio);
            const double boundedFraction = fraction < 0.0 ? 0.0 :
                (fraction > 1.0 ? 1.0 : fraction);
            const double position = static_cast<double>(previousSourceMark_) +
                                    interval * boundedFraction;
            synthesisMarks[written] = static_cast<std::uint64_t>(
                std::llround(position));
            if (sourceCenters)
            {
                sourceCenters[written] = currentMark;
                sourcePeriods[written] = static_cast<float>(interval);
            }
            ++written;
        }

        phase_ = accumulated - static_cast<double>(crossings);
        previousSourceMark_ = currentMark;
    }

    currentPitchRatio_ = pitchRatio;
    result.valid = true;
    result.markCount = written;
    result.phase = phase_;
    result.pitchRatio = pitchRatio;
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
