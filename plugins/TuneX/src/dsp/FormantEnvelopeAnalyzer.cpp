#include "FormantEnvelopeAnalyzer.h"

#include <algorithm>
#include <cmath>

namespace tunex
{
namespace
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kMinimumRms = 1.0e-4f;
constexpr float kMinimumFrequencyHz = 180.0f;
constexpr float kMaximumFormantHz = 4500.0f;
constexpr float kMinimumProminenceDb = 0.5f;
constexpr float kMinimumPredictionError = 1.0e-12f;
}

FormantEnvelopeAnalyzer::Result FormantEnvelopeAnalyzer::process(
    const float* samples, int sampleCount, float sampleRate,
    float voicedConfidence, std::uint64_t centerSample,
    int lpcOrderOverride) const noexcept
{
    Result result;
    result.centerSample = centerSample;

    if (samples == nullptr || sampleCount < 256 || sampleCount > MaxFrameSize ||
        !std::isfinite(sampleRate) || sampleRate < 8000.0f ||
        sampleRate > 48000.0f || !std::isfinite(voicedConfidence) ||
        voicedConfidence < 0.0f || voicedConfidence > 1.0f ||
        voicedConfidence < 0.35f ||
        (lpcOrderOverride != 0 &&
         (lpcOrderOverride < 8 || lpcOrderOverride > LpcOrder)))
        return result;

    double inputSum = 0.0;
    for (int i = 0; i < sampleCount; ++i)
    {
        if (!std::isfinite(samples[i]))
            return result;
        inputSum += samples[i];
    }
    const float dcOffset = static_cast<float>(
        inputSum / static_cast<double>(sampleCount));
    double centeredEnergy = 0.0;
    for (int i = 0; i < sampleCount; ++i)
    {
        const double centered = static_cast<double>(samples[i]) - dcOffset;
        centeredEnergy += centered * centered;
    }
    result.rms = static_cast<float>(
        std::sqrt(centeredEnergy / static_cast<double>(sampleCount)));
    if (!std::isfinite(result.rms) || result.rms < kMinimumRms)
        return result;

    const int requestedOrder = lpcOrderOverride > 0
        ? lpcOrderOverride
        : static_cast<int>(std::ceil(16.0f * sampleRate / 16000.0f));
    const int orderCount = lpcOrderOverride > 0
        ? lpcOrderOverride
        : std::max(16, std::min(LpcOrder, requestedOrder));
    const float preEmphasis = std::pow(0.97f, 16000.0f / sampleRate);

    float frame[MaxFrameSize]{};
    float autocorrelation[LpcOrder + 1]{};
    float coefficients[LpcOrder + 1]{};
    float previousCoefficients[LpcOrder + 1]{};

    constexpr double kPi64 = 3.14159265358979323846;
    const double windowStep = 2.0 * kPi64 /
                              static_cast<double>(sampleCount - 1);
    const double windowStepCos = std::cos(windowStep);
    const double windowStepSin = std::sin(windowStep);
    double windowCos = 1.0;
    double windowSin = 0.0;
    float previousInput = 0.0f;
    for (int i = 0; i < sampleCount; ++i)
    {
        const float input = samples[i] - dcOffset;
        const float emphasized = input - preEmphasis * previousInput;
        previousInput = input;
        const float window = static_cast<float>(0.54 - 0.46 * windowCos);
        frame[i] = emphasized * window;

        const double nextWindowCos =
            windowCos * windowStepCos - windowSin * windowStepSin;
        windowSin = windowSin * windowStepCos + windowCos * windowStepSin;
        windowCos = nextWindowCos;
    }

    for (int lag = 0; lag <= orderCount; ++lag)
    {
        double sum = 0.0;
        for (int i = lag; i < sampleCount; ++i)
            sum += static_cast<double>(frame[i]) * frame[i - lag];
        autocorrelation[lag] = static_cast<float>(sum);
    }

    if (!std::isfinite(autocorrelation[0]) ||
        autocorrelation[0] <= kMinimumPredictionError)
        return result;

    float predictionError = autocorrelation[0];
    for (int order = 1; order <= orderCount; ++order)
    {
        double residual = autocorrelation[order];
        for (int j = 1; j < order; ++j)
            residual += static_cast<double>(coefficients[j]) *
                        autocorrelation[order - j];

        const float reflection = static_cast<float>(-residual / predictionError);
        if (!std::isfinite(reflection) || std::fabs(reflection) >= 0.995f)
            return result;

        for (int j = 1; j < order; ++j)
            previousCoefficients[j] = coefficients[j];

        coefficients[order] = reflection;
        for (int j = 1; j < order; ++j)
            coefficients[j] = previousCoefficients[j] +
                              reflection * previousCoefficients[order - j];

        predictionError *= 1.0f - reflection * reflection;
        if (!std::isfinite(predictionError) ||
            predictionError <= kMinimumPredictionError)
            return result;
    }

    const float analysisMaximumHz = std::min(
        sampleRate * 0.5f, kMaximumFormantHz);
    const float binHz = analysisMaximumHz /
                        static_cast<float>(SpectrumBins - 1);

    for (int bin = 0; bin < SpectrumBins; ++bin)
    {
        const float frequency = binHz * static_cast<float>(bin);
        const float omega = 2.0f * kPi * frequency / sampleRate;
        const double stepCos = std::cos(omega);
        const double stepSin = std::sin(omega);
        double basisCos = stepCos;
        double basisSin = stepSin;
        double real = 1.0;
        double imaginary = 0.0;

        // Walk e^(-j*k*omega) by complex recurrence. This avoids evaluating
        // sin/cos once per LPC coefficient (roughly 48x fewer trig calls).
        for (int coefficient = 1; coefficient <= orderCount; ++coefficient)
        {
            real += static_cast<double>(coefficients[coefficient]) * basisCos;
            imaginary -= static_cast<double>(coefficients[coefficient]) * basisSin;
            const double nextCos = basisCos * stepCos - basisSin * stepSin;
            basisSin = basisSin * stepCos + basisCos * stepSin;
            basisCos = nextCos;
        }

        const double magnitudeSquared = real * real + imaginary * imaginary;
        result.envelopeDb[bin] = static_cast<float>(
            -10.0 * std::log10(std::max(magnitudeSquared, 1.0e-12)));
    }

    const int prominenceRadius = std::max(
        2, std::min(SpectrumBins / 8,
                    static_cast<int>(std::lround(120.0f / binHz))));

    for (int bin = prominenceRadius;
         bin < SpectrumBins - prominenceRadius; ++bin)
    {
        const float frequency = binHz * static_cast<float>(bin);
        if (frequency < kMinimumFrequencyHz ||
            frequency > analysisMaximumHz)
            continue;

        const float localBaseline = 0.5f *
            (result.envelopeDb[bin - prominenceRadius] +
             result.envelopeDb[bin + prominenceRadius]);
        const float prominence = result.envelopeDb[bin] - localBaseline;

        if (prominence < kMinimumProminenceDb ||
            result.envelopeDb[bin] < result.envelopeDb[bin - 1] ||
            result.envelopeDb[bin] <= result.envelopeDb[bin + 1])
            continue;

        const float curvature = result.envelopeDb[bin - 1] -
            2.0f * result.envelopeDb[bin] +
            result.envelopeDb[bin + 1];
        if (curvature >= -1.0e-5f)
            continue;

        const float halfWidthBins = std::sqrt(std::max(
            1.0f, prominence / std::max(1.0e-5f, -curvature)));
        const float bandwidth = 2.0f * halfWidthBins * binHz;
        if (bandwidth < 40.0f || bandwidth > 1200.0f)
            continue;

        float refinedBin = static_cast<float>(bin);
        const float left = result.envelopeDb[bin - 1];
        const float peak = result.envelopeDb[bin];
        const float right = result.envelopeDb[bin + 1];
        const float denominator = left - 2.0f * peak + right;
        if (std::fabs(denominator) > 1.0e-6f)
            refinedBin += 0.5f * (left - right) / denominator;

        const float confidence = std::max(
            0.0f, std::min(1.0f, (prominence - kMinimumProminenceDb) / 6.0f)) *
            voicedConfidence;

        const Formant candidate{
            refinedBin * binHz, bandwidth, prominence, confidence
        };

        if (result.formantCount < MaxFormants)
        {
            result.formants[result.formantCount++] = candidate;
        }
        else
        {
            int weakest = 0;
            for (int i = 1; i < MaxFormants; ++i)
            {
                if (result.formants[i].prominenceDb <
                    result.formants[weakest].prominenceDb)
                    weakest = i;
            }
            if (prominence > result.formants[weakest].prominenceDb)
                result.formants[weakest] = candidate;
        }
    }

    for (int i = 0; i < result.formantCount; ++i)
    {
        for (int j = i + 1; j < result.formantCount; ++j)
        {
            if (result.formants[j].frequencyHz <
                result.formants[i].frequencyHz)
                std::swap(result.formants[i], result.formants[j]);
        }
    }

    result.confidence = result.formantCount > 0
        ? std::min(1.0f, voicedConfidence *
                   static_cast<float>(result.formantCount) / 3.0f)
        : 0.0f;
    result.valid = result.formantCount > 0;
    return result;
}

} // namespace tunex
