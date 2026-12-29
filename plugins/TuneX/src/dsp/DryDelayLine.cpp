#include "DryDelayLine.h"

namespace tunex
{

bool DryDelayLine::configure(float* storage, int storageCapacity, int delaySamples)
{
    if (delaySamples < 0 || storageCapacity < 0)
        return false;
    if (delaySamples > 0 && (storage == nullptr || storageCapacity < delaySamples))
        return false;

    storage_ = storage;
    delaySamples_ = delaySamples;
    writeIndex_ = 0;
    for (int i = 0; i < delaySamples_; ++i)
        storage_[i] = 0.0f;
    return true;
}

void DryDelayLine::reset()
{
    writeIndex_ = 0;
    for (int i = 0; i < delaySamples_; ++i)
        storage_[i] = 0.0f;
}

void DryDelayLine::process(const float* input, float* output, int sampleCount)
{
    if (input == nullptr || output == nullptr || sampleCount <= 0 || !isConfigured())
        return;

    if (delaySamples_ == 0)
    {
        if (input != output)
        {
            for (int i = 0; i < sampleCount; ++i)
                output[i] = input[i];
        }
        return;
    }

    for (int i = 0; i < sampleCount; ++i)
    {
        const float in = input[i];
        output[i] = storage_[writeIndex_];
        storage_[writeIndex_] = in;
        ++writeIndex_;
        if (writeIndex_ == delaySamples_)
            writeIndex_ = 0;
    }
}

} // namespace tunex
