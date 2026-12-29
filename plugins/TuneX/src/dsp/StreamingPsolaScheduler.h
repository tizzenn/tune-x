#pragma once

#include <cstdint>

namespace tunex
{

// Converts a continuous stream of source-cycle landmarks into synthesis
// landmarks at the requested pitch ratio. Positions are absolute sample
// indices, so state remains continuous across host audio blocks.
//
// This is scheduling only: it does not read or render audio grains.
class StreamingPsolaScheduler
{
public:
    static constexpr float MinPitchRatio = 0.25f;
    static constexpr float MaxPitchRatio = 4.0f;

    struct Result
    {
        bool valid = false;
        int markCount = 0;
        double phase = 0.0;
        float pitchRatio = 1.0f;
    };

    // Constant-ratio convenience API.
    Result process(const std::uint64_t* sourceMarks,
                   int sourceMarkCount,
                   float pitchRatio,
                   std::uint64_t* synthesisMarks,
                   int synthesisCapacity,
                   std::uint64_t* sourceCenters = nullptr,
                   float* sourcePeriods = nullptr);

    // Per-source-mark ratio API. ratios[i] controls the interval ending at
    // sourceMarks[i]; the first mark seeds the timeline when uninitialized.
    Result processWithRatios(const std::uint64_t* sourceMarks,
                             const float* pitchRatios,
                             int sourceMarkCount,
                             std::uint64_t* synthesisMarks,
                             int synthesisCapacity,
                             std::uint64_t* sourceCenters = nullptr,
                             float* sourcePeriods = nullptr);

    void reset();
    double phase() const { return phase_; }
    float currentPitchRatio() const { return currentPitchRatio_; }
    bool initialized() const { return initialized_; }

private:
    Result processInternal(const std::uint64_t* sourceMarks,
                           const float* pitchRatios,
                           float constantPitchRatio,
                           int sourceMarkCount,
                           std::uint64_t* synthesisMarks,
                           int synthesisCapacity,
                           std::uint64_t* sourceCenters,
                           float* sourcePeriods);

    std::uint64_t previousSourceMark_ = 0;
    double phase_ = 0.0;
    float currentPitchRatio_ = 1.0f;
    bool initialized_ = false;
};

} // namespace tunex
