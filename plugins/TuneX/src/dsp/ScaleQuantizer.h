#pragma once

namespace tunex
{

enum class ScaleType
{
    Chromatic = 0,
    Major,
    Minor,
    HarmonicMinor,
    MelodicMinor,
    Dorian,
    Phrygian,
    Lydian,
    Mixolydian,
    Locrian,
    Pentatonic,
    MajorTriad,
    MinorTriad,
    Root,
    Custom
};

class ScaleQuantizer
{
public:
    struct Result
    {
        float targetFrequencyHz = 0.0f;
        float centsToTarget = 0.0f;
        int targetSemitoneFromC0 = 0;
        bool valid = false;
    };

    // customMask uses bits 0..11 for C..B. An empty custom mask is invalid.
    Result quantize(float inputFrequencyHz,
                    int keyRoot,
                    ScaleType scale,
                    float referenceHz = 440.0f,
                    float fineTuneCents = 0.0f,
                    unsigned short customMask = 0x0FFF) const;

    static unsigned short maskFor(ScaleType scale);
};

} // namespace tunex
