#include "StreamingPitchShifter.h"

#include <algorithm>
#include <cmath>

namespace tunex
{
namespace
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kMinRatio = 0.5f;
constexpr float kMaxRatio = 2.0f;
}

bool StreamingPitchShifter::prepare(float sampleRate,
                                    float* callerBuffer,
                                    int bufferCapacity)
{
    prepared_ = false;
    if (!callerBuffer || bufferCapacity < 64 ||
        bufferCapacity > MaxDelaySamples ||
        !std::isfinite(sampleRate) || sampleRate < 8000.0f ||
        sampleRate > 192000.0f)
        return false;

    const int minDelay = static_cast<int>(std::lround(sampleRate * 0.012f));
    const int maxDelay = static_cast<int>(std::lround(sampleRate * 0.040f));
    if (maxDelay + 4 >= bufferCapacity || maxDelay <= minDelay)
        return false;

    buffer_ = callerBuffer;
    capacity_ = bufferCapacity;
    sampleRate_ = sampleRate;
    minimumDelaySamples_ = minDelay;
    delaySpanSamples_ = maxDelay - minDelay;
    pitchRatio_ = 1.0f;
    phase_ = 0.0f;
    writeIndex_ = 0;
    for (int i = 0; i < capacity_; ++i)
        buffer_[i] = 0.0f;
    prepared_ = true;
    return true;
}

bool StreamingPitchShifter::setPitchRatio(float ratio)
{
    if (!std::isfinite(ratio) || ratio < kMinRatio || ratio > kMaxRatio)
        return false;
    pitchRatio_ = ratio;
    return true;
}

void StreamingPitchShifter::reset()
{
    if (!prepared_)
        return;
    for (int i = 0; i < capacity_; ++i)
        buffer_[i] = 0.0f;
    writeIndex_ = 0;
    phase_ = 0.0f;
}

float StreamingPitchShifter::sampleAt(float absolutePosition) const
{
    while (absolutePosition < 0.0f)
        absolutePosition += static_cast<float>(capacity_);
    while (absolutePosition >= static_cast<float>(capacity_))
        absolutePosition -= static_cast<float>(capacity_);

    const int left = static_cast<int>(absolutePosition);
    const int right = (left + 1) % capacity_;
    const float fraction = absolutePosition - static_cast<float>(left);
    return buffer_[left] + (buffer_[right] - buffer_[left]) * fraction;
}

float StreamingPitchShifter::readDelay(float delaySamples) const
{
    float position = static_cast<float>(writeIndex_) - delaySamples;
    if (position < 0.0f)
        position += static_cast<float>(capacity_);
    return sampleAt(position);
}

void StreamingPitchShifter::writeSample(float sample)
{
    buffer_[writeIndex_] = sample;
    if (++writeIndex_ >= capacity_)
        writeIndex_ = 0;
}

bool StreamingPitchShifter::process(const float* input,
                                    float* output,
                                    int frameCount)
{
    if (!input || !output || frameCount < 0)
        return false;
    if (!prepared_)
    {
        if (input != output)
            for (int i = 0; i < frameCount; ++i) output[i] = input[i];
        return false;
    }

    if (pitchRatio_ == 1.0f)
    {
        if (input != output)
            for (int i = 0; i < frameCount; ++i) output[i] = input[i];
        for (int i = 0; i < frameCount; ++i) writeSample(input[i]);
        return true;
    }

    const float increment = std::fabs(1.0f - pitchRatio_) /
                            static_cast<float>(delaySpanSamples_);

    for (int i = 0; i < frameCount; ++i)
    {
        writeSample(input[i]);

        float phaseA = phase_;
        float phaseB = phase_ + 0.5f;
        if (phaseB >= 1.0f)
            phaseB -= 1.0f;

        const float delayA = pitchRatio_ > 1.0f
            ? static_cast<float>(minimumDelaySamples_) +
              (1.0f - phaseA) * static_cast<float>(delaySpanSamples_)
            : static_cast<float>(minimumDelaySamples_) +
              phaseA * static_cast<float>(delaySpanSamples_);
        const float delayB = pitchRatio_ > 1.0f
            ? static_cast<float>(minimumDelaySamples_) +
              (1.0f - phaseB) * static_cast<float>(delaySpanSamples_)
            : static_cast<float>(minimumDelaySamples_) +
              phaseB * static_cast<float>(delaySpanSamples_);

        const float weightA = 0.5f - 0.5f * std::cos(2.0f * kPi * phaseA);
        const float weightB = 0.5f - 0.5f * std::cos(2.0f * kPi * phaseB);
        const float sum = weightA + weightB;
        const float a = readDelay(delayA);
        const float b = readDelay(delayB);
        output[i] = sum > 1.0e-6f
            ? (a * weightA + b * weightB) / sum
            : 0.5f * (a + b);

        phase_ += increment;
        if (phase_ >= 1.0f)
            phase_ -= std::floor(phase_);
    }
    return true;
}

} // namespace tunex
