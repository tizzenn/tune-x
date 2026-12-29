#include "../src/dsp/PsolaAudioHistory.h"

#include <cstdio>
#include <cmath>

int main()
{
    int failures = 0;
    const auto check = [&failures](bool ok, const char* label)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", label);
        if (!ok) ++failures;
    };

    float storage[8]{};
    tunex::PsolaAudioHistory history;
    check(history.configure(storage, 8), "configures caller-owned history");

    const float first[] = {0, 1, 2, 3, 4};
    check(history.write(first, 5, 100), "writes first absolute sample block");
    float value = -1.0f;
    check(history.sampleAt(102, value) && value == 2.0f,
          "reads samples by absolute sample index");

    const float second[] = {5, 6, 7, 8, 9};
    check(history.write(second, 5, 105), "appends a contiguous block");
    check(history.oldestSample() == 102 && history.nextSample() == 110,
          "retains only the newest samples after circular wrap");

    float window[5]{};
    check(history.copyWindow(106, 2, 2, window, 5) &&
          window[0] == 4.0f && window[1] == 5.0f &&
          window[2] == 6.0f && window[3] == 7.0f &&
          window[4] == 8.0f,
          "copies a grain window across the circular-buffer boundary");

    float curveStorage[16]{};
    tunex::PsolaAudioHistory curveHistory;
    check(curveHistory.configure(curveStorage, 16),
          "configures interpolation test history");
    float quadratic[16]{};
    for (int i = 0; i < 16; ++i)
        quadratic[i] = static_cast<float>(i * i);
    check(curveHistory.write(quadratic, 16, 0),
          "writes a smooth quadratic sample curve");
    float cubicValue = 0.0f;
    check(curveHistory.sampleCubic(7.5, cubicValue) &&
              std::fabs(cubicValue - 56.25f) < 1.0e-4f,
          "cubic interpolation reconstructs a smooth fractional sample");
    check(curveHistory.sampleCubic(0.5, cubicValue) &&
              std::isfinite(cubicValue),
          "linear fallback handles interpolation at the history edge");

    float highFrequencyStorage[512]{};
    tunex::PsolaAudioHistory highFrequencyHistory;
    highFrequencyHistory.configure(highFrequencyStorage, 512);
    float highFrequency[512]{};
    for (int i = 0; i < 512; ++i)
        highFrequency[i] = std::sin(2.0f * 3.14159265358979323846f *
                                    18000.0f * static_cast<float>(i) / 48000.0f);
    highFrequencyHistory.write(highFrequency, 512, 0);
    double unfilteredEnergy = 0.0;
    double filteredEnergy = 0.0;
    bool filterValid = true;
    for (int i = 0; i < 100; ++i)
    {
        float unfiltered = 0.0f;
        float filtered = 0.0f;
        const double position = 100.25 + static_cast<double>(i);
        filterValid = filterValid &&
            highFrequencyHistory.sampleCubic(position, unfiltered) &&
            highFrequencyHistory.sampleBandlimited(position, 0.5f, filtered);
        unfilteredEnergy += static_cast<double>(unfiltered) * unfiltered;
        filteredEnergy += static_cast<double>(filtered) * filtered;
    }
    check(filterValid && filteredEnergy < unfilteredEnergy * 0.08,
          "band-limited interpolation attenuates content above the shifted Nyquist");

    check(!history.sampleAt(101, value),
          "rejects samples that have been overwritten");
    check(!history.copyWindow(109, 1, 1, window, 5),
          "rejects a grain that requires samples not received yet");
    check(!history.copyWindow(104, 3, 2, window, 5),
          "rejects a grain whose left edge is no longer retained");
    check(!history.copyWindow(106, 2, 2, window, 4),
          "rejects an undersized destination buffer");

    const float discontinuity[] = {20, 21, 22};
    check(history.write(discontinuity, 3, 500),
          "accepts a new absolute timeline after a discontinuity");
    check(history.oldestSample() == 500 && history.nextSample() == 503 &&
          !history.sampleAt(109, value),
          "discontinuity invalidates stale history");

    history.reset();
    check(!history.hasSamples() && history.nextSample() == 0,
          "reset clears the active history timeline");

    check(!history.configure(nullptr, 8),
          "rejects missing caller storage");
    check(!history.configure(storage, 1),
          "rejects unusably small history storage");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
