#pragma once

#include <cstdint>

namespace tunex
{

// Caller-owned mono history for streaming PSOLA grains. Samples are addressed
// by absolute input sample index; storage is a fixed circular buffer.
class PsolaAudioHistory
{
public:
    bool configure(float* storage, int capacity);
    void reset();

    // Appends a contiguous block. A discontinuous sample index starts a new
    // history segment. If a block exceeds capacity, only its newest samples
    // remain available.
    bool write(const float* input, int sampleCount, std::uint64_t firstSample);

    bool sampleAt(std::uint64_t sample, float& value) const;
    bool sampleLinear(double samplePosition, float& value) const;
    // Four-point, bounded Catmull-Rom interpolation with linear edge fallback.
    bool sampleCubic(double samplePosition, float& value) const;
    // Eight-tap windowed-sinc interpolation; cutoff is relative to Nyquist.
    bool sampleBandlimited(double samplePosition, float cutoff,
                           float& value) const;

    // Copies [center-left, center+right] inclusive into caller storage.
    bool copyWindow(std::uint64_t center,
                    int leftSamples,
                    int rightSamples,
                    float* destination,
                    int destinationCapacity) const;

    bool isConfigured() const { return storage_ != nullptr && capacity_ > 0; }
    bool hasSamples() const { return hasSamples_; }
    int capacity() const { return capacity_; }
    std::uint64_t oldestSample() const { return oldestSample_; }
    std::uint64_t nextSample() const { return nextSample_; }

private:
    float* storage_ = nullptr;
    int capacity_ = 0;
    std::uint64_t oldestSample_ = 0;
    std::uint64_t nextSample_ = 0;
    bool hasSamples_ = false;
};

} // namespace tunex
