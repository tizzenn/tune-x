#include "../src/dsp/FormantTracker.h"
#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
tunex::FormantEnvelopeAnalyzer::Result frame(
    std::uint64_t sample, float f1, float f2, float f3, float confidence = 0.9f)
{
    tunex::FormantEnvelopeAnalyzer::Result result;
    result.valid = true;
    result.centerSample = sample;
    result.formantCount = 3;
    const float frequencies[3] = {f1, f2, f3};
    for (int i = 0; i < 3; ++i)
        result.formants[i] = {frequencies[i], 120.0f, 8.0f, confidence};
    return result;
}
}

std::vector<float> makeChangingVowelStream(int sampleCount, int transitionSample)
{
    constexpr float sampleRate = 16000.0f;
    constexpr float pi = 3.14159265358979323846f;
    const float firstFrequencies[3] = {700.0f, 1300.0f, 2700.0f};
    const float secondFrequencies[3] = {500.0f, 1700.0f, 3200.0f};
    const float radii[3] = {0.94f, 0.94f, 0.92f};
    float y1[3]{};
    float y2[3]{};
    std::uint32_t random = 0x13579BDFu;
    std::vector<float> output(static_cast<std::size_t>(sampleCount));
    for (int i = 0; i < sampleCount; ++i)
    {
        random = random * 1664525u + 1013904223u;
        float value = static_cast<float>((random >> 8) & 0x00FFFFFFu) /
                      8388607.5f - 1.0f;
        value *= 0.12f;
        const float* frequencies = i < transitionSample
            ? firstFrequencies : secondFrequencies;
        for (int formant = 0; formant < 3; ++formant)
        {
            const float angle = 2.0f * pi * frequencies[formant] / sampleRate;
            const float a1 = 2.0f * radii[formant] * std::cos(angle);
            const float a2 = -radii[formant] * radii[formant];
            const float filtered = value + a1 * y1[formant] + a2 * y2[formant];
            y2[formant] = y1[formant];
            y1[formant] = filtered;
            value = filtered;
        }
        output[static_cast<std::size_t>(i)] = value;
    }
    return output;
}

std::vector<float> makePeriodicVowel(float sampleRate, float fundamentalHz,
                                     int sampleCount)
{
    constexpr float pi = 3.14159265358979323846f;
    const float frequencies[3] = {700.0f, 1300.0f, 2700.0f};
    const float radii[3] = {0.94f, 0.94f, 0.92f};
    float y1[3]{};
    float y2[3]{};
    std::vector<float> output(static_cast<std::size_t>(sampleCount));
    const int harmonicCount = static_cast<int>(sampleRate * 0.5f / fundamentalHz);
    for (int i = 0; i < sampleCount; ++i)
    {
        float value = 0.0f;
        for (int harmonic = 1; harmonic <= harmonicCount; ++harmonic)
        {
            const float phase = 2.0f * pi * fundamentalHz *
                static_cast<float>(harmonic * i) / sampleRate;
            value += 0.01f * std::sin(phase + 0.17f * harmonic) /
                     static_cast<float>(harmonic);
        }
        for (int formant = 0; formant < 3; ++formant)
        {
            const float angle = 2.0f * pi * frequencies[formant] / sampleRate;
            const float a1 = 2.0f * radii[formant] * std::cos(angle);
            const float a2 = -radii[formant] * radii[formant];
            const float filtered = value + a1 * y1[formant] + a2 * y2[formant];
            y2[formant] = y1[formant];
            y1[formant] = filtered;
            value = filtered;
        }
        output[static_cast<std::size_t>(i)] = value;
    }
    return output;
}

std::vector<float> makeWhiteNoise(int sampleCount)
{
    std::uint32_t state = 0xA5A5F00Du;
    std::vector<float> output(static_cast<std::size_t>(sampleCount));
    for (int i = 0; i < sampleCount; ++i)
    {
        state = state * 1664525u + 1013904223u;
        output[static_cast<std::size_t>(i)] =
            static_cast<float>((state >> 8) & 0x00FFFFFFu) /
            8388607.5f - 1.0f;
    }
    return output;
}

std::vector<float> makeColoredNoise(int sampleCount)
{
    std::uint32_t state = 0xC001D00Du;
    float lowpass = 0.0f;
    std::vector<float> output(static_cast<std::size_t>(sampleCount));
    for (int i = 0; i < sampleCount; ++i)
    {
        state = state * 1664525u + 1013904223u;
        const float white = static_cast<float>((state >> 8) & 0x00FFFFFFu) /
                            8388607.5f - 1.0f;
        lowpass += 0.12f * (white - lowpass);
        output[static_cast<std::size_t>(i)] = lowpass;
    }
    return output;
}

int main()
{
    int failures = 0;
    const auto check = [&failures](bool ok, const char* label)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", label);
        if (!ok) ++failures;
    };

    const auto transitionResponse = [](float sampleRate, int hopSamples)
    {
        tunex::FormantTracker local;
        if (!local.configure(sampleRate))
            return -1.0f;
        auto state = local.process(frame(0, 700.0f, 1300.0f, 2700.0f));
        const int totalSamples = static_cast<int>(sampleRate * 0.040f);
        for (int position = hopSamples; position <= totalSamples;
             position += hopSamples)
            state = local.process(frame(static_cast<std::uint64_t>(position),
                                         820.0f, 1550.0f, 3100.0f));
        return state.formantCount > 0 ? state.formants[0].frequencyHz : -1.0f;
    };

    const float response5ms = transitionResponse(48000.0f, 240);
    const float response10ms = transitionResponse(48000.0f, 480);
    const float response8k = transitionResponse(8000.0f, 40);
    check(response5ms > 775.0f && response5ms < 790.0f &&
          std::fabs(response5ms - response10ms) < 0.1f &&
          std::fabs(response5ms - response8k) < 0.1f,
          "uses elapsed source time so smoothing is stable across hop sizes and sample rates");

    const auto dropoutConfidence = [](float sampleRate, int hopSamples)
    {
        tunex::FormantTracker local;
        if (!local.configure(sampleRate))
            return -1.0f;
        auto state = local.process(frame(0, 700.0f, 1300.0f, 2700.0f));
        tunex::FormantEnvelopeAnalyzer::Result missing;
        for (int position = hopSamples;
             position <= static_cast<int>(sampleRate * 0.040f);
             position += hopSamples)
        {
            missing.centerSample = static_cast<std::uint64_t>(position);
            state = local.process(missing);
        }
        return state.formantCount > 0 ? state.formants[0].confidence : -1.0f;
    };
    const float dropout5ms = dropoutConfidence(48000.0f, 240);
    const float dropout10ms = dropoutConfidence(48000.0f, 480);
    const float dropout8k = dropoutConfidence(8000.0f, 40);
    check(dropout5ms > 0.0f &&
          std::fabs(dropout5ms - dropout10ms) < 0.002f &&
          std::fabs(dropout5ms - dropout8k) < 0.002f,
          "decays confidence by elapsed time rather than frame count");

    // Exercise the real LPC analyzer and tracker together on overlapping
    // windows from a continuous synthetic vowel-to-vowel signal.
    tunex::FormantEnvelopeAnalyzer analyzer;
    tunex::FormantTracker integratedTracker;
    integratedTracker.configure(16000.0f);
    const auto changingSignal = makeChangingVowelStream(16384, 8192);
    constexpr int analysisFrameSize = 2048;
    constexpr int analysisHop = 320;
    int firstIntegratedCount = 0;
    int lastIntegratedCount = 0;
    float firstIntegratedF1 = 0.0f;
    float lastIntegratedF1 = 0.0f;
    tunex::FormantTracker::Result integratedResult;
    for (int start = 0; start + analysisFrameSize <=
                        static_cast<int>(changingSignal.size());
         start += analysisHop)
    {
        const auto analysis = analyzer.process(
            changingSignal.data() + start, analysisFrameSize, 16000.0f,
            0.95f, static_cast<std::uint64_t>(start + analysisFrameSize / 2));
        integratedResult = integratedTracker.process(analysis);
        if (start == 0)
        {
            firstIntegratedCount = integratedResult.formantCount;
            if (firstIntegratedCount > 0)
                firstIntegratedF1 = integratedResult.formants[0].frequencyHz;
        }
        if (start >= 12000)
        {
            lastIntegratedCount = integratedResult.formantCount;
            if (lastIntegratedCount > 0)
                lastIntegratedF1 = integratedResult.formants[0].frequencyHz;
        }
    }
    check(firstIntegratedCount >= 2 && lastIntegratedCount >= 2 &&
          lastIntegratedF1 < firstIntegratedF1 - 50.0f,
          "tracks the lower first resonance through overlapping windows and a vowel transition");


    // Exercise analyzer-to-tracker admission with periodic, harmonic-rich
    // excitation. Record weak higher-resonance confidence rather than
    // loosening the tracker gate without evidence.
    const float periodicFundamentals[3] = {100.0f, 220.0f, 350.0f};
    for (const float fundamental : periodicFundamentals)
    {
        tunex::FormantEnvelopeAnalyzer periodicAnalyzer;
        tunex::FormantTracker periodicTracker;
        periodicTracker.configure(16000.0f);
        const auto signal = makePeriodicVowel(16000.0f, fundamental, 4096);
        const auto analyzed = periodicAnalyzer.process(
            signal.data(), static_cast<int>(signal.size()), 16000.0f,
            0.95f, 50000u + static_cast<std::uint64_t>(fundamental));
        const auto tracked = periodicTracker.process(analyzed);
        bool trackedF1 = false;
        bool trackedF2 = false;
        for (int i = 0; i < tracked.formantCount; ++i)
        {
            trackedF1 = trackedF1 ||
                std::fabs(tracked.formants[i].frequencyHz - 700.0f) < 260.0f;
            trackedF2 = trackedF2 ||
                std::fabs(tracked.formants[i].frequencyHz - 1300.0f) < 360.0f;
        }
        std::printf("FORMANT_TRACK_DIAGNOSTIC f0=%.0f analyzer=%d tracker=%d candidates:",
                    fundamental, analyzed.formantCount, tracked.formantCount);
        for (int i = 0; i < analyzed.formantCount; ++i)
            std::printf(" %.1fHz/%.3f", analyzed.formants[i].frequencyHz,
                        analyzed.formants[i].confidence);
        std::printf("\n");
        check(trackedF1 && trackedF2,
              "tracker retains first two periodic-vocal resonances");
    }


    const float noiseSampleRates[3] = {8000.0f, 16000.0f, 48000.0f};
    for (const float noiseRate : noiseSampleRates)
    {
        tunex::FormantEnvelopeAnalyzer noiseAnalyzer;
        tunex::FormantTracker noiseTracker;
        noiseTracker.configure(noiseRate);
        const auto noise = makeWhiteNoise(4096);
        const auto noiseAnalysis = noiseAnalyzer.process(
            noise.data(), static_cast<int>(noise.size()), noiseRate,
            0.95f, 60000);
        const auto noiseTracks = noiseTracker.process(noiseAnalysis);
        std::printf("FORMANT_NOISE_DIAGNOSTIC rate=%.0f analyzer=%d tracker=%d candidates:",
                    noiseRate, noiseAnalysis.formantCount, noiseTracks.formantCount);
        for (int i = 0; i < noiseAnalysis.formantCount; ++i)
            std::printf(" %.1fHz/%.3f", noiseAnalysis.formants[i].frequencyHz,
                        noiseAnalysis.formants[i].confidence);
        std::printf("\n");
        check(noiseTracks.formantCount <= 1,
              "does not turn broadband noise into multiple tracks across sample rates");
    }

    // A colored, low-pass noise bed is a harder negative control than white
    // noise because its broad spectral tilt can create LPC envelope curvature.
    for (const float noiseRate : noiseSampleRates)
    {
        tunex::FormantEnvelopeAnalyzer coloredAnalyzer;
        tunex::FormantTracker coloredTracker;
        coloredTracker.configure(noiseRate);
        const auto coloredNoise = makeColoredNoise(4096);
        const auto coloredAnalysis = coloredAnalyzer.process(
            coloredNoise.data(), static_cast<int>(coloredNoise.size()), noiseRate,
            0.95f, 70000);
        const auto coloredTracks = coloredTracker.process(coloredAnalysis);
        std::printf("FORMANT_COLORED_NOISE_DIAGNOSTIC rate=%.0f analyzer=%d tracker=%d\n",
                    noiseRate, coloredAnalysis.formantCount, coloredTracks.formantCount);
        check(coloredTracks.formantCount <= 1,
              "does not turn low-pass colored noise into multiple formant tracks");
    }

    tunex::FormantTracker duplicateTimestampTracker;
    duplicateTimestampTracker.configure(48000.0f);
    auto duplicateState = duplicateTimestampTracker.process(
        frame(1000, 700.0f, 1300.0f, 2700.0f));
    duplicateState = duplicateTimestampTracker.process(
        frame(1000, 820.0f, 1550.0f, 3100.0f));
    check(duplicateState.formantCount == 3 &&
          std::fabs(duplicateState.formants[0].frequencyHz - 700.0f) < 0.01f,
          "does not treat duplicate source timestamps as elapsed smoothing time");
    duplicateState = duplicateTimestampTracker.process(
        frame(1480, 820.0f, 1550.0f, 3100.0f));
    check(duplicateState.formantCount == 3 &&
          duplicateState.formants[0].frequencyHz > 700.0f,
          "resumes timestamp-based smoothing on the next distinct frame");

    tunex::FormantTracker returningTrack;
    returningTrack.configure(48000.0f);
    auto returningState = returningTrack.process(
        frame(0, 700.0f, 1300.0f, 2700.0f));
    tunex::FormantEnvelopeAnalyzer::Result missingFrame;
    missingFrame.centerSample = 480;
    returningState = returningTrack.process(missingFrame);
    missingFrame.centerSample = 960;
    returningState = returningTrack.process(missingFrame);
    returningState = returningTrack.process(
        frame(1440, 820.0f, 1550.0f, 3100.0f));
    check(returningState.formantCount == 3 &&
          returningState.formants[0].frequencyHz > 760.0f,
          "uses time since each track's last observation after a dropout");

    tunex::FormantTracker tracker;
    check(tracker.configure(48000.0f), "accepts the analyzer's validated sample-rate ceiling");
    auto current = tracker.process(frame(0, 700.0f, 1300.0f, 2700.0f));
    check(current.formantCount == 3, "initializes three independent resonance tracks");

    for (int i = 1; i <= 20; ++i)
    {
        const float jitter = (i % 2 == 0) ? 18.0f : -18.0f;
        current = tracker.process(frame(static_cast<std::uint64_t>(i) * 480,
                                        700.0f + jitter, 1300.0f - jitter,
                                        2700.0f + jitter));
    }
    check(current.formantCount == 3 &&
          std::fabs(current.formants[0].frequencyHz - 700.0f) < 35.0f &&
          std::fabs(current.formants[1].frequencyHz - 1300.0f) < 35.0f,
          "smooths frame-to-frame resonance jitter without losing tracks");

    auto reordered = frame(21u * 480u, 2700.0f, 750.0f, 1400.0f);
    current = tracker.process(reordered);
    check(current.formantCount == 3 &&
          current.formants[0].frequencyHz < current.formants[1].frequencyHz &&
          current.formants[1].frequencyHz < current.formants[2].frequencyHz,
          "associates candidates independently of input ordering and returns sorted tracks");

    current = tracker.process(frame(22u * 480u, 820.0f, 1550.0f, 3100.0f));
    check(current.formantCount == 3 &&
          current.formants[0].frequencyHz > 700.0f &&
          current.formants[1].frequencyHz > 1300.0f,
          "follows a distinct vowel transition without abrupt track reassignment");

    tunex::FormantEnvelopeAnalyzer::Result dropout;
    dropout.centerSample = 23u * 480u;
    current = tracker.process(dropout);
    check(current.formantCount == 3,
          "holds tracks briefly through a single analysis dropout");
    dropout.centerSample = 31u * 480u;
    current = tracker.process(dropout);
    check(current.formantCount == 0,
          "releases stale tracks after the bounded 80 ms gap");

    current = tracker.process(frame(32u * 480u, 820.0f, 1550.0f, 3100.0f));
    check(current.formantCount == 3,
          "reacquires resonance tracks after a long source-time discontinuity");
    current = tracker.process(frame(100u, 820.0f, 1550.0f, 3100.0f));
    check(current.formantCount == 3 &&
          std::fabs(current.formants[0].frequencyHz - 820.0f) < 1.0f,
          "resets temporal state when source timestamps move backwards");

    auto malformed = frame(33u * 480u, 700.0f, 1300.0f, 2700.0f);
    malformed.formants[0].frequencyHz = 7000.0f;
    malformed.formants[1].confidence = 1.5f;
    malformed.formants[2].bandwidthHz = -10.0f;
    current = tracker.process(malformed);
    check(current.formantCount == 0,
          "rejects out-of-band and malformed resonance candidates");

    tunex::FormantTracker invalidFrameTracker;
    invalidFrameTracker.configure(48000.0f);
    auto invalidFrame = frame(0, 700.0f, 1300.0f, 2700.0f);
    invalidFrame.valid = false;
    check(invalidFrameTracker.process(invalidFrame).formantCount == 0,
          "does not initialize tracks from candidates marked invalid");

    check(!tracker.configure(96000.0f),
          "rejects rates outside the currently validated analyzer range");
    check(tracker.process(frame(30000, 700.0f, 1300.0f, 2700.0f)).formantCount == 0,
          "does not emit tracks while unconfigured");
    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
