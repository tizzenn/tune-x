#include "../src/dsp/TdPsolaPrototype.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
constexpr float kPi = 3.14159265358979323846f;
constexpr int kFrames = 4096;
constexpr float kSampleRate = 44100.0f;

std::vector<int> makeMarks(int frames, float frequency)
{
    std::vector<int> marks;
    const float period = kSampleRate / frequency;
    for (int position = static_cast<int>(period); position < frames - period;
         position += static_cast<int>(std::lround(period)))
        marks.push_back(position);
    return marks;
}

float estimateByPositiveCrossings(const std::vector<float>& signal)
{
    int crossings = 0;
    const int start = 700;
    const int end = static_cast<int>(signal.size()) - 700;
    for (int i = start + 1; i < end; ++i)
        if (signal[i - 1] <= 0.0f && signal[i] > 0.0f)
            ++crossings;
    return static_cast<float>(crossings) * kSampleRate /
           static_cast<float>(end - start);
}
} // namespace

int main()
{
    int failures = 0;
    auto check = [&failures](bool ok, const char* label)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", label);
        if (!ok) ++failures;
    };

    std::vector<float> input(kFrames);
    std::vector<float> output(kFrames);
    for (int i = 0; i < kFrames; ++i)
        input[i] = std::sin(2.0f * kPi * 220.0f *
                            static_cast<float>(i) / kSampleRate);

    const auto marks = makeMarks(kFrames, 220.0f);
    tunex::TdPsolaPrototype shifter;

    const auto up = shifter.render(input.data(), kFrames, marks.data(),
                                   static_cast<int>(marks.size()), 2.0f,
                                   output.data());
    const float upFrequency = estimateByPositiveCrossings(output);
    check(up.valid && up.renderedGrains > 0 &&
          std::fabs(upFrequency - 440.0f) < 12.0f,
          "2x pitch ratio raises a 220 Hz tone near 440 Hz");

    const auto down = shifter.render(input.data(), kFrames, marks.data(),
                                     static_cast<int>(marks.size()), 0.5f,
                                     output.data());
    const float downFrequency = estimateByPositiveCrossings(output);
    check(down.valid && std::fabs(downFrequency - 110.0f) < 8.0f,
          "0.5x pitch ratio lowers a 220 Hz tone near 110 Hz");

    const auto invalid = shifter.render(input.data(), kFrames, nullptr, 0,
                                        1.0f, output.data());
    bool dryCopy = true;
    for (int i = 0; i < kFrames; ++i)
        dryCopy = dryCopy && output[i] == input[i];
    check(!invalid.valid && dryCopy,
          "missing pitch marks safely fall back to dry input");

    const int badMarks[] = {200, 400, 390, 600};
    const auto invalidOrder = shifter.render(input.data(), kFrames, badMarks,
                                              4, 1.2f, output.data());
    dryCopy = true;
    for (int i = 0; i < kFrames; ++i)
        dryCopy = dryCopy && output[i] == input[i];
    check(!invalidOrder.valid && dryCopy,
          "non-monotonic pitch marks safely fall back to dry input");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
