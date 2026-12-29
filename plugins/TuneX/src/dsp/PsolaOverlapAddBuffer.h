#pragma once

#include <cstdint>

namespace tunex
{

// Fixed-capacity overlap-add accumulator addressed by absolute output samples.
// The caller must only read samples after it knows no more grains can touch
// them (the renderer's grain lookahead determines that safe boundary).
class PsolaOverlapAddBuffer
{
public:
    bool configure(float* sampleSums,
                   float* weightSums,
                   std::uint64_t* sampleTags,
                   int capacity);
    void reset(std::uint64_t firstOutputSample);

    // Adds one odd-length grain centred at centerSample. Arrays contain
    // sample*window and window coefficients from PsolaGrainGenerator.
    bool addGrain(std::uint64_t centerSample,
                  const float* weightedSamples,
                  const float* windowWeights,
                  int sampleCount);

    // Reads and clears a sequential output block. Where no grain contributes,
    // the corresponding dryFallback sample is copied (or zero if null).
    bool readBlock(std::uint64_t firstSample,
                   int sampleCount,
                   const float* dryFallback,
                   float* output);

    std::uint64_t nextOutputSample() const { return nextOutputSample_; }
    int capacity() const { return capacity_; }

private:
    float* sampleSums_ = nullptr;
    float* weightSums_ = nullptr;
    std::uint64_t* sampleTags_ = nullptr;
    int capacity_ = 0;
    std::uint64_t nextOutputSample_ = 0;
    bool timelineReady_ = false;
};

} // namespace tunex
