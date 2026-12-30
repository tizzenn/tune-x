#pragma once
#include "FormantEnvelopeAnalyzer.h"
#include <cstdint>

namespace tunex
{
class FormantTracker
{
public:
    static constexpr int MaxFormants = FormantEnvelopeAnalyzer::MaxFormants;
    struct Track
    {
        bool active = false;
        float frequencyHz = 0.0f;
        float bandwidthHz = 0.0f;
        float confidence = 0.0f;
        std::uint64_t lastSeenSample = 0;
    };
    struct Result
    {
        std::uint64_t centerSample = 0;
        int formantCount = 0;
        Track formants[MaxFormants]{};
    };

    bool configure(float sampleRate) noexcept;
    void reset() noexcept;
    Result process(const FormantEnvelopeAnalyzer::Result& frame) noexcept;

private:
    float sampleRate_ = 0.0f;
    bool configured_ = false;
    bool hasFrameTimestamp_ = false;
    std::uint64_t lastFrameSample_ = 0;
    Track tracks_[MaxFormants]{};
};
}
