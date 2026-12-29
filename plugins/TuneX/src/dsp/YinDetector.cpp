#include "YinDetector.h"

#include <algorithm>
#include <cmath>

namespace tunex
{

YinDetector::Result YinDetector::estimate(const float* samples,
                                           int sampleCount,
                                           float sampleRate,
                                           float minFrequency,
                                           float maxFrequency,
                                           float threshold) const
{
    Result result;

    if (samples == nullptr ||
        sampleCount < 32 ||
        sampleCount > kMaxWindowSize ||
        !std::isfinite(sampleRate) ||
        !std::isfinite(minFrequency) ||
        !std::isfinite(maxFrequency) ||
        sampleRate <= 0.0f ||
        minFrequency <= 0.0f ||
        maxFrequency <= minFrequency)
        return result;

    double energy = 0.0;
    for (int i = 0; i < sampleCount; ++i)
        energy += static_cast<double>(samples[i]) * samples[i];

    const float meanSquare = static_cast<float>(energy / sampleCount);
    if (!std::isfinite(meanSquare) || meanSquare < 1.0e-10f)
        return result;

    const int tauMin = std::max(2, static_cast<int>(sampleRate / maxFrequency));
    const int tauMax = std::min(sampleCount / 2,
                                static_cast<int>(std::ceil(sampleRate / minFrequency)));
    if (tauMax <= tauMin || tauMax > kMaxWindowSize / 2)
        return result;

    difference_[0] = 0.0f;
    cumulativeMean_[0] = 1.0f;

    for (int tau = 1; tau <= tauMax; ++tau)
    {
        double sum = 0.0;
        const int limit = sampleCount - tau;
        for (int i = 0; i < limit; ++i)
        {
            const float delta = samples[i] - samples[i + tau];
            sum += static_cast<double>(delta) * delta;
        }
        difference_[tau] = static_cast<float>(sum);
    }

    double runningSum = 0.0;
    for (int tau = 1; tau <= tauMax; ++tau)
    {
        runningSum += difference_[tau];
        cumulativeMean_[tau] = runningSum > 0.0
            ? difference_[tau] * tau / static_cast<float>(runningSum)
            : 1.0f;
    }

    threshold = std::max(0.01f, std::min(0.5f, threshold));

    int candidate = -1;
    for (int tau = tauMin; tau <= tauMax; ++tau)
    {
        if (cumulativeMean_[tau] < threshold)
        {
            while (tau + 1 <= tauMax &&
                   cumulativeMean_[tau + 1] < cumulativeMean_[tau])
                ++tau;
            candidate = tau;
            break;
        }
    }

    if (candidate < 0)
    {
        int bestTau = tauMin;
        for (int tau = tauMin + 1; tau <= tauMax; ++tau)
            if (cumulativeMean_[tau] < cumulativeMean_[bestTau])
                bestTau = tau;

        result.periodicity = cumulativeMean_[bestTau];
        result.confidence = std::max(0.0f, 1.0f - result.periodicity);
        return result;
    }

    float betterTau = static_cast<float>(candidate);
    if (candidate > tauMin && candidate < tauMax)
    {
        const float left = cumulativeMean_[candidate - 1];
        const float centre = cumulativeMean_[candidate];
        const float right = cumulativeMean_[candidate + 1];
        const float denominator = 2.0f * (2.0f * centre - right - left);

        if (std::fabs(denominator) > 1.0e-12f)
            betterTau += (right - left) / denominator;
    }

    if (!std::isfinite(betterTau) || betterTau <= 0.0f)
        return result;

    result.frequencyHz = sampleRate / betterTau;
    result.periodicity = cumulativeMean_[candidate];
    result.confidence = std::max(0.0f, std::min(1.0f, 1.0f - result.periodicity));
    result.voiced = std::isfinite(result.frequencyHz) &&
                    result.frequencyHz >= minFrequency &&
                    result.frequencyHz <= maxFrequency;

    if (!result.voiced)
        result.frequencyHz = 0.0f;

    return result;
}

} // namespace tunex
