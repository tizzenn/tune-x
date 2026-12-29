#include "PsolaAudioHistory.h"

#include <algorithm>
#include <limits>
#include <cmath>

namespace tunex
{

bool PsolaAudioHistory::configure(float* storage, int capacity)
{
    if (!storage || capacity < 2)
        return false;
    storage_ = storage;
    capacity_ = capacity;
    reset();
    return true;
}

void PsolaAudioHistory::reset()
{
    oldestSample_ = 0;
    nextSample_ = 0;
    hasSamples_ = false;
}

bool PsolaAudioHistory::write(const float* input,
                              int sampleCount,
                              std::uint64_t firstSample)
{
    if (!isConfigured() || !input || sampleCount < 1 ||
        firstSample > std::numeric_limits<std::uint64_t>::max() -
                          static_cast<std::uint64_t>(sampleCount))
        return false;

    if (!hasSamples_ || firstSample != nextSample_)
    {
        oldestSample_ = firstSample;
        nextSample_ = firstSample;
        hasSamples_ = true;
    }

    const std::uint64_t endSample = firstSample +
                                    static_cast<std::uint64_t>(sampleCount);
    for (int i = 0; i < sampleCount; ++i)
    {
        const std::uint64_t absolute = firstSample +
                                       static_cast<std::uint64_t>(i);
        storage_[static_cast<int>(absolute %
                                  static_cast<std::uint64_t>(capacity_))] =
            input[i];
    }

    nextSample_ = endSample;
    const std::uint64_t retainedStart =
        nextSample_ > static_cast<std::uint64_t>(capacity_)
            ? nextSample_ - static_cast<std::uint64_t>(capacity_) : 0;
    oldestSample_ = std::max(oldestSample_, retainedStart);
    return true;
}

bool PsolaAudioHistory::sampleAt(std::uint64_t sample, float& value) const
{
    if (!hasSamples_ || sample < oldestSample_ || sample >= nextSample_)
        return false;
    value = storage_[static_cast<int>(sample %
                                      static_cast<std::uint64_t>(capacity_))];
    return true;
}

bool PsolaAudioHistory::sampleLinear(double samplePosition, float& value) const
{
    if (!hasSamples_ || !std::isfinite(samplePosition) ||
        samplePosition < static_cast<double>(oldestSample_) ||
        samplePosition > static_cast<double>(nextSample_ - 1))
        return false;

    const double floored = std::floor(samplePosition);
    const std::uint64_t left = static_cast<std::uint64_t>(floored);
    float leftValue = 0.0f;
    if (!sampleAt(left, leftValue))
        return false;

    const double fraction = samplePosition - floored;
    if (fraction <= 0.0)
    {
        value = leftValue;
        return true;
    }

    if (left == std::numeric_limits<std::uint64_t>::max())
        return false;
    float rightValue = 0.0f;
    if (!sampleAt(left + 1, rightValue))
        return false;

    value = leftValue + (rightValue - leftValue) *
            static_cast<float>(fraction);
    return true;
}

bool PsolaAudioHistory::sampleCubic(double samplePosition,
                                            float& value) const
{
    if (!hasSamples_ || !std::isfinite(samplePosition) ||
        samplePosition < static_cast<double>(oldestSample_) ||
        samplePosition > static_cast<double>(nextSample_ - 1))
        return false;

    const double floored = std::floor(samplePosition);
    const std::uint64_t left = static_cast<std::uint64_t>(floored);
    const double fraction = samplePosition - floored;

    float p1 = 0.0f;
    if (!sampleAt(left, p1) || !std::isfinite(p1))
        return false;
    if (fraction <= 0.0)
    {
        value = p1;
        return true;
    }

    if (left > std::numeric_limits<std::uint64_t>::max() - 2 ||
        left == 0)
        return sampleLinear(samplePosition, value);

    float p0 = 0.0f;
    float p2 = 0.0f;
    float p3 = 0.0f;
    if (!sampleAt(left - 1, p0) ||
        !sampleAt(left + 1, p2) ||
        !sampleAt(left + 2, p3) ||
        !std::isfinite(p0) || !std::isfinite(p2) || !std::isfinite(p3))
        return sampleLinear(samplePosition, value);

    const double t = fraction;
    const double t2 = t * t;
    const double t3 = t2 * t;
    const double interpolated = 0.5 *
        (2.0 * static_cast<double>(p1) +
         (-static_cast<double>(p0) + static_cast<double>(p2)) * t +
         (2.0 * static_cast<double>(p0) - 5.0 * static_cast<double>(p1) +
          4.0 * static_cast<double>(p2) - static_cast<double>(p3)) * t2 +
         (-static_cast<double>(p0) + 3.0 * static_cast<double>(p1) -
          3.0 * static_cast<double>(p2) + static_cast<double>(p3)) * t3);

    const float lower = std::min(p1, p2);
    const float upper = std::max(p1, p2);
    value = static_cast<float>(std::max(
        static_cast<double>(lower),
        std::min(static_cast<double>(upper), interpolated)));
    return std::isfinite(value);
}

bool PsolaAudioHistory::sampleBandlimited(double samplePosition,
                                                   float cutoff,
                                                   float& value) const
{
    if (!hasSamples_ || !std::isfinite(samplePosition) ||
        !std::isfinite(cutoff) || cutoff <= 0.0f || cutoff > 1.0f ||
        samplePosition < static_cast<double>(oldestSample_) ||
        samplePosition > static_cast<double>(nextSample_ - 1))
        return false;

    const double floored = std::floor(samplePosition);
    const std::uint64_t center = static_cast<std::uint64_t>(floored);
    if (center < 3 ||
        center > std::numeric_limits<std::uint64_t>::max() - 4)
        return sampleCubic(samplePosition, value);

    double weightedSum = 0.0;
    double weightSum = 0.0;
    for (int tap = -3; tap <= 4; ++tap)
    {
        const std::uint64_t absolute = tap < 0
            ? center - static_cast<std::uint64_t>(-tap)
            : center + static_cast<std::uint64_t>(tap);
        float sample = 0.0f;
        if (!sampleAt(absolute, sample) || !std::isfinite(sample))
            return sampleCubic(samplePosition, value);

        const double distance = samplePosition -
                               static_cast<double>(absolute);
        const double scaled = static_cast<double>(cutoff) * distance;
        const double sinc = std::fabs(scaled) < 1.0e-12
            ? 1.0 : std::sin(3.14159265358979323846 * scaled) /
                         (3.14159265358979323846 * scaled);
        const double window = std::fabs(distance) >= 4.0
            ? 0.0
            : 0.42 + 0.5 * std::cos(3.14159265358979323846 *
                                   distance / 4.0) +
              0.08 * std::cos(2.0 * 3.14159265358979323846 *
                              distance / 4.0);
        const double weight = static_cast<double>(cutoff) * sinc * window;
        weightedSum += static_cast<double>(sample) * weight;
        weightSum += weight;
    }

    if (std::fabs(weightSum) < 1.0e-9)
        return sampleCubic(samplePosition, value);

    value = static_cast<float>(weightedSum / weightSum);
    return std::isfinite(value);
}

bool PsolaAudioHistory::copyWindow(std::uint64_t center,
                                   int leftSamples,
                                   int rightSamples,
                                   float* destination,
                                   int destinationCapacity) const
{
    if (!hasSamples_ || !destination || leftSamples < 0 ||
        rightSamples < 0 || center < static_cast<std::uint64_t>(leftSamples))
        return false;

    const std::uint64_t first = center -
                                static_cast<std::uint64_t>(leftSamples);
    const std::uint64_t right = static_cast<std::uint64_t>(rightSamples);
    if (center > std::numeric_limits<std::uint64_t>::max() - right - 1)
        return false;
    const std::uint64_t end = center + right + 1;
    const std::uint64_t count = end - first;

    if (count > static_cast<std::uint64_t>(destinationCapacity) ||
        first < oldestSample_ || end > nextSample_)
        return false;

    for (std::uint64_t i = 0; i < count; ++i)
    {
        destination[static_cast<int>(i)] =
            storage_[static_cast<int>((first + i) %
                                      static_cast<std::uint64_t>(capacity_))];
    }
    return true;
}

} // namespace tunex
