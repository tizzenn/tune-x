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
    float voicedConfidence, std::uint64_t centerSample) const noexcept
{
    Result result;
    result.centerSample = centerSample;

    if (samples == nullptr || sampleCount < 256 || sampleCount > MaxFrameSize ||
        !std::isfinite(sampleRate) || sampleRate < 8000.0f ||
        sampleRate > 96000.0f || !std::isfinite(voicedConfidence) ||
        voicedConfidence < 0.0f || voicedConfidence > 1.0f ||
        voicedConfidence < 0.35f)
        return result;

    double inputEnergy = 0.0;
    for (int i = 0; i < sampleCount; ++i)
    {
        if (!std::isfinite(samples[i]))
            return result;
        inputEnergy += static_cast<double>(samples[i]) * samples[i];
    }
    result.rms = static_cast<float>(
        std::sqrt(inputEnergy / static_cast<double>(sampleCount)));
    if (!std::isfinite(result.rms) || result.rms < kMinimumRms)
        return result;

    float analysisInput[MaxFrameSize]{};
    int analysisSampleCount = sampleCount;
    float analysisRate = sampleRate;

    if (sampleRate > 64000.0f)
    {
        // Symmetric 15-tap half-band low-pass before fixed-factor decimation.
        constexpr float taps[15] = {
            -0.003651454f, 0.0f, 0.016179253f, 0.0f,
            -0.068411777f, 0.0f, 0.304947517f, 0.501872920f,
             0.304947517f, 0.0f, -0.068411777f, 0.0f,
             0.016179253f, 0.0f, -0.003651454f
        };
        analysisSampleCount = (sampleCount + 1) / 2;
        analysisRate = sampleRate * 0.5f;

        for (int i = 0; i < analysisSampleCount; ++i)
        {
            const int center = i * 2;
            double filtered = 0.0;
            for (int tap = 0; tap < 15; ++tap)
            {
                const int sourceIndex = std::max(
                    0, std::min(sampleCount - 1, center + tap - 7));
                filtered += static_cast<double>(taps[tap]) * samples[sourceIndex];
            }
            analysisInput[i] = static_cast<float>(filtered);
        }
    }
    else
    {
        for (int i = 0; i < sampleCount; ++i)
            analysisInput[i] = samples[i];
    }

    if (analysisSampleCount < 256)
        return result;

    const float frameDurationScale =
        static_cast<float>(analysisSampleCount) / 2048.0f;
    const int requestedOrder = static_cast<int>(std::ceil(
        16.0f * analysisRate / 16000.0f * frameDurationScale));
    const int orderCount = sampleRate > 64000.0f
        ? 16
        : std::max(16, std::min(LpcOrder, ((requestedOrder + 7) / 8) * 8));
    const float preEmphasis = std::pow(0.97f, 16000.0f / analysisRate);

    float frame[MaxFrameSize]{};
    float autocorrelation[LpcOrder + 1]{};
    float coefficients[LpcOrder + 1]{};
    float previousCoefficients[LpcOrder + 1]{};

    float previousInput = 0.0f;
    for (int i = 0; i < analysisSampleCount; ++i)
    {
        const float input = analysisInput[i];
        const float emphasized = input - preEmphasis * previousInput;
        previousInput = input;
        const float window = 0.54f - 0.46f *
            std::cos(2.0f * kPi * static_cast<float>(i) /
                     static_cast<float>(analysisSampleCount - 1));
        frame[i] = emphasized * window;
    }

    for (int lag = 0; lag <= orderCount; ++lag)
    {
        double sum = 0.0;
        for (int i = lag; i < analysisSampleCount; ++i)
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
        analysisRate * 0.5f, kMaximumFormantHz);
    const float binHz = analysisMaximumHz /
                        static_cast<float>(SpectrumBins - 1);

    for (int bin = 0; bin < SpectrumBins; ++bin)
    {
        const float frequency = binHz * static_cast<float>(bin);
        const float omega = 2.0f * kPi * frequency / analysisRate;
        double real = 1.0;
        double imaginary = 0.0;

        for (int coefficient = 1; coefficient <= orderCount; ++coefficient)
        {
            real += static_cast<double>(coefficients[coefficient]) *
                    std::cos(omega * coefficient);
            imaginary -= static_cast<double>(coefficients[coefficient]) *
                         std::sin(omega * coefficient);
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
