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

bool isFinite(const std::vector<float>& signal)
{
    for (float sample : signal)
        if (!std::isfinite(sample))
            return false;
    return true;
}

bool isDry(const std::vector<float>& input, const std::vector<float>& output)
{
    for (std::size_t i = 0; i < input.size(); ++i)
        if (input[i] != output[i])
            return false;
    return true;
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
    check(isFinite(output), "upward shift produces only finite samples");

    const auto down = shifter.render(input.data(), kFrames, marks.data(),
                                     static_cast<int>(marks.size()), 0.5f,
                                     output.data());
    const float downFrequency = estimateByPositiveCrossings(output);
    check(down.valid && std::fabs(downFrequency - 110.0f) < 8.0f,
          "0.5x pitch ratio lowers a 220 Hz tone near 110 Hz");
    check(isFinite(output), "downward shift produces only finite samples");

    const auto unity = shifter.render(input.data(), kFrames, marks.data(),
                                      static_cast<int>(marks.size()), 1.0f,
                                      output.data());
    check(unity.valid && unity.renderedGrains > 0 &&
          std::fabs(estimateByPositiveCrossings(output) - 220.0f) < 5.0f,
          "unity ratio preserves the source fundamental");

    const auto invalid = shifter.render(input.data(), kFrames, nullptr, 0,
                                        1.0f, output.data());
    check(!invalid.valid && isDry(input, output),
          "missing pitch marks safely fall back to dry input");

    const int badMarks[] = {200, 400, 390, 600};
    const auto invalidOrder = shifter.render(input.data(), kFrames, badMarks,
                                              4, 1.2f, output.data());
    check(!invalidOrder.valid && isDry(input, output),
          "non-monotonic pitch marks safely fall back to dry input");

    const int tooFewMarks[] = {200, 400};
    const auto tooFew = shifter.render(input.data(), kFrames, tooFewMarks,
                                       2, 1.2f, output.data());
    check(!tooFew.valid && isDry(input, output),
          "insufficient pitch marks safely fall back to dry input");

    const auto invalidRatio = shifter.render(input.data(), kFrames, marks.data(),
                                              static_cast<int>(marks.size()),
                                              3.0f, output.data());
    check(!invalidRatio.valid && isDry(input, output),
          "out-of-range pitch ratios safely fall back to dry input");

    const auto alias = shifter.render(input.data(), kFrames, marks.data(),
                                      static_cast<int>(marks.size()), 1.2f,
                                      input.data());
    check(!alias.valid, "aliased input and output are rejected");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
