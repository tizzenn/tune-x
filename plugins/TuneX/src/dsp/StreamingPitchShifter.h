#pragma once

namespace tunex
{

// Fixed-memory, mono dual-delay pitch shifter prototype.
// Uses two crossfaded moving read heads. It is intended for streaming DSP
// experiments; it is not yet approved for the MPC callback or stereo use.
class StreamingPitchShifter
{
public:
    static constexpr int MaxDelaySamples = 32768;

    struct Settings
    {
        float minDelayMs = 12.0f;
        float maxDelayMs = 40.0f;
        float pitchRatio = 1.0f;
    };

    bool prepare(float sampleRate, float* callerBuffer, int bufferCapacity);
    bool setPitchRatio(float ratio);
    void reset();

    // Processes one mono block. Input/output may alias.
    // If unprepared or arguments are invalid, copies input to output when safe.
    bool process(const float* input, float* output, int frameCount);

    float getLatencySamples() const { return static_cast<float>(minimumDelaySamples_); }
    bool isPrepared() const { return prepared_; }

private:
    float readDelay(float delaySamples) const;
    float sampleAt(float absolutePosition) const;
    void writeSample(float sample);

    float* buffer_ = nullptr;
    int capacity_ = 0;
    int writeIndex_ = 0;
    int minimumDelaySamples_ = 0;
    int delaySpanSamples_ = 0;
    float sampleRate_ = 0.0f;
    float pitchRatio_ = 1.0f;
    float phase_ = 0.0f;
    bool prepared_ = false;
};

} // namespace tunex
