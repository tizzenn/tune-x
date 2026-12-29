#pragma once

#include <cstdint>

namespace tunex
{

// Converts overlapping absolute pitch-mark batches into a strictly increasing
// stream suitable for StreamingPsolaRenderer. It rejects unvoiced/weak analysis,
// removes overlap duplicates, and breaks continuity after large mark gaps.
class PitchMarkStream
{
public:
    struct Result
    {
        bool valid = false;
        bool requiresReset = false;
        int markCount = 0;
        std::uint64_t lastMark = 0;
    };

    bool configure(float minimumConfidence = 0.62f,
                   float minimumLandmarkStrength = 0.20f,
                   float maximumGapPeriods = 2.5f);

    Result append(const std::uint64_t* absoluteMarks,
                  int markCount,
                  float periodSamples,
                  float pitchConfidence,
                  float landmarkStrength,
                  bool voiced,
                  std::uint64_t* outputMarks,
                  int outputCapacity);

    void reset();
    bool initialized() const { return initialized_; }
    std::uint64_t lastMark() const { return lastMark_; }

private:
    float minimumConfidence_ = 0.62f;
    float minimumLandmarkStrength_ = 0.20f;
    float maximumGapPeriods_ = 2.5f;
    std::uint64_t lastMark_ = 0;
    float lastPeriodSamples_ = 0.0f;
    bool initialized_ = false;
};

} // namespace tunex
