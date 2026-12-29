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
        maxFrequency <= minFrequency ||
        maxFrequency >= sampleRate * 0.5f)
        return result;

    // Keep at least eight analysis samples per cycle at the top of the
    // requested pitch range. More aggressive decimation makes YIN's
    // integer-lag search prone to octave/subharmonic errors on high notes.
    int decimation = 1;
    if (sampleCount >= 8 && sampleCount / 4 >= 32 &&
        sampleRate / 4.0f >= maxFrequency * 8.0f)
        decimation = 4;
    else if (sampleCount >= 4 && sampleCount / 2 >= 32 &&
             sampleRate / 2.0f >= maxFrequency * 8.0f)
        decimation = 2;

    const float analysisRate = sampleRate / static_cast<float>(decimation);
    int analysisCount = sampleCount;
    const float* analysisSamples = samples;

    if (decimation == 4)
    {
        analysisCount = (sampleCount - 8) / 4 + 1;
        for (int i = 0; i < analysisCount; ++i)
        {
            const int source = i * 4;
            double sum = 0.0;
            for (int tap = 0; tap < 8; ++tap)
                sum += samples[source + tap];
            decimated_[i] = static_cast<float>(sum / 8.0);
        }
        analysisSamples = decimated_;
    }
    else if (decimation == 2)
    {
        analysisCount = (sampleCount - 4) / 2 + 1;
        for (int i = 0; i < analysisCount; ++i)
        {
            const int source = i * 2;
            double sum = 0.0;
            for (int tap = 0; tap < 4; ++tap)
                sum += samples[source + tap];
            decimated_[i] = static_cast<float>(sum / 4.0);
        }
        analysisSamples = decimated_;
    }

    double energy = 0.0;
    for (int i = 0; i < analysisCount; ++i)
    {
        if (!std::isfinite(analysisSamples[i]))
            return result;
        energy += static_cast<double>(analysisSamples[i]) *
                  analysisSamples[i];
    }

    const float meanSquare = static_cast<float>(energy / analysisCount);
    if (!std::isfinite(meanSquare) || meanSquare < 1.0e-10f)
        return result;

    const int tauMin = std::max(
        2, static_cast<int>(analysisRate / maxFrequency));
    const int tauMax = std::min(
        analysisCount / 2,
        static_cast<int>(std::ceil(analysisRate / minFrequency)));
    if (tauMax <= tauMin || tauMax > kMaxWindowSize / 2)
        return result;

    result.decimationFactor = decimation;
    result.analysisSampleCount = analysisCount;

    difference_[0] = 0.0f;
    cumulativeMean_[0] = 1.0f;

    for (int tau = 1; tau <= tauMax; ++tau)
    {
        double sum = 0.0;
        const int limit = analysisCount - tau;
        for (int i = 0; i < limit; ++i)
        {
            const float delta = analysisSamples[i] - analysisSamples[i + tau];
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

    result.frequencyHz = analysisRate / betterTau;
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
