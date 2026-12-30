#include "ScaleQuantizer.h"

#include <cmath>

namespace tunex
{
namespace
{
constexpr double kSemitonesPerOctave = 12.0;
constexpr double kCentsPerOctave = 1200.0;
constexpr int kA4FromC0 = 57;

int positiveModulo12(int value)
{
    const int remainder = value % 12;
    return remainder < 0 ? remainder + 12 : remainder;
}
}

unsigned short ScaleQuantizer::maskFor(ScaleType scale)
{
    switch (scale)
    {
        case ScaleType::Chromatic:     return 0x0FFF;
        case ScaleType::Major:         return 0x0AB5; // C D E F G A B
        case ScaleType::Minor:         return 0x05AD; // C D Eb F G Ab Bb
        case ScaleType::HarmonicMinor: return 0x09AD; // C D Eb F G Ab B
        case ScaleType::MelodicMinor:  return 0x0AAD; // C D Eb F G A B
        case ScaleType::Dorian:        return 0x06AD; // C D Eb F G A Bb
        case ScaleType::Phrygian:      return 0x05AB; // C Db Eb F G Ab Bb
        case ScaleType::Lydian:        return 0x0AD5; // C D E F# G A B
        case ScaleType::Mixolydian:    return 0x06B5; // C D E F G A Bb
        case ScaleType::Locrian:       return 0x056B; // C Db Eb F Gb Ab Bb
        case ScaleType::Pentatonic:    return 0x0295; // C D E G A
        case ScaleType::MajorTriad:    return 0x0091; // C E G
        case ScaleType::MinorTriad:    return 0x0089; // C Eb G
        case ScaleType::Root:           return 0x0001; // C only
        case ScaleType::Custom:        return 0;
    }
    return 0;
}

ScaleQuantizer::Result ScaleQuantizer::quantize(float inputFrequencyHz,
                                                 int keyRoot,
                                                 ScaleType scale,
                                                 float referenceHz,
                                                 float fineTuneCents,
                                                 unsigned short customMask) const
{
    Result result;
    if (!std::isfinite(inputFrequencyHz) || !std::isfinite(referenceHz) ||
        !std::isfinite(fineTuneCents) || inputFrequencyHz <= 0.0f ||
        referenceHz < 300.0f || referenceHz > 500.0f ||
        keyRoot < 0 || keyRoot > 11)
        return result;

    const unsigned short scaleMask = scale == ScaleType::Custom
        ? static_cast<unsigned short>(customMask & 0x0FFF)
        : maskFor(scale);
    if (scaleMask == 0)
        return result;

    const double tunedReference = static_cast<double>(referenceHz) *
        std::pow(2.0, static_cast<double>(fineTuneCents) / kCentsPerOctave);
    const double pitch = kA4FromC0 + kSemitonesPerOctave *
        std::log2(static_cast<double>(inputFrequencyHz) / tunedReference);
    if (!std::isfinite(pitch) || pitch < -120.0 || pitch > 180.0)
        return result;

    const int nearest = static_cast<int>(std::floor(pitch + 0.5));
    int best = 0;
    double bestDistance = 1.0e9;
    for (int candidate = nearest - 12; candidate <= nearest + 12; ++candidate)
    {
        const int pitchClass = positiveModulo12(candidate);
        const int relativeClass = positiveModulo12(pitchClass - keyRoot);
        if ((scaleMask & (1u << relativeClass)) == 0)
            continue;

        const double distance = std::fabs(pitch - candidate);
        if (distance < bestDistance ||
            (std::fabs(distance - bestDistance) < 1.0e-5 && candidate > best))
        {
            bestDistance = distance;
            best = candidate;
        }
    }

    if (bestDistance > 12.0)
        return result;

    const double targetHz = tunedReference *
        std::pow(2.0, (static_cast<double>(best - kA4FromC0) /
                       kSemitonesPerOctave));
    if (!std::isfinite(targetHz) || targetHz <= 0.0)
        return result;

    result.targetFrequencyHz = static_cast<float>(targetHz);
    // Positive means the input must be raised; negative means it must be lowered.
    result.centsToTarget = static_cast<float>(
        kCentsPerOctave * std::log2(targetHz / static_cast<double>(inputFrequencyHz)));
    result.targetSemitoneFromC0 = best;
    result.valid = true;
    return result;
}

} // namespace tunex
