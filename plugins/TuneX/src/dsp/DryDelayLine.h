#pragma once

namespace tunex
{

// Fixed, caller-owned delay line for dry/wet latency alignment.
// Configure outside the audio callback. process() performs no allocation.
class DryDelayLine
{
public:
    bool configure(float* storage, int storageCapacity, int delaySamples);
    void reset();
    void process(const float* input, float* output, int sampleCount);

    int delaySamples() const { return delaySamples_; }
    bool isConfigured() const { return delaySamples_ == 0 || storage_ != nullptr; }

private:
    float* storage_ = nullptr;
    int delaySamples_ = 0;
    int writeIndex_ = 0;
};

} // namespace tunex
