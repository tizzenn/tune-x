// Steady notes must stay corrected for the whole stream, not only at startup.
#include "../src/dsp/RealtimeVocalCorrectionEngine.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

int main()
{
    constexpr double pi = 3.14159265358979323846;
    constexpr float rate = 44100.0f;
    constexpr int block = 128;
    constexpr int total = 4 * 44100;
    constexpr int window = 8192;
    int failures = 0;

    for (const float hz : {210.0f, 214.0f, 218.0f, 222.0f, 226.0f, 230.0f})
    {
        tunex::RealtimeVocalCorrectionEngine engine;
        if (!engine.prepare(rate, block)) return 1;
        tunex::VocalCorrectionAnalysisDriver::Settings analysis;
        analysis.pitch.mode = tunex::CorrectionMode::HardTune;
        analysis.pitch.speedPercent = 100.0f;
        tunex::CorrectionMixStage::Settings mix;

        std::vector<float> in(total), left(total), right(total);
        for (int i = 0; i < total; ++i)
        {
            const double p = 2.0 * pi * hz * i / rate;
            in[i] = static_cast<float>(0.4 * std::sin(p) +
                0.12 * std::sin(2 * p) + 0.06 * std::sin(3 * p));
        }
        for (int i = 0; i < total; i += block)
        {
            const int n = std::min(block, total - i);
            if (!engine.process(&in[i], &in[i], n, analysis, mix,
                                &left[i], &right[i]))
                return 1;
        }

        double worst = 0.0;
        for (int start = 22050; start + window <= total; start += window)
        {
            double best = -1.0, bestHz = 0.0;
            for (double f = 195.0; f <= 245.0; f += 0.25)
            {
                double re = 0.0, im = 0.0;
                for (int i = 0; i < window; ++i)
                {
                    const double w = 0.5 - 0.5 * std::cos(2 * pi * i / (window - 1));
                    const double p = 2 * pi * f * i / rate;
                    re += left[start + i] * w * std::cos(p);
                    im += left[start + i] * w * std::sin(p);
                }
                if (re * re + im * im > best) { best = re * re + im * im; bestHz = f; }
            }
            const double cents = 1200.0 * std::log2(bestHz / 220.0);
            if (std::fabs(cents) > std::fabs(worst)) worst = cents;
        }
        const bool ok = std::fabs(worst) <= 10.0;
        std::printf("%s %.0f Hz -> 220 Hz, worst window %+.1f cents\n",
                    ok ? "PASS" : "FAIL", hz, worst);
        if (!ok) ++failures;
    }
    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
