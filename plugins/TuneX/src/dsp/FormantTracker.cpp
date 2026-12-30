#include "FormantTracker.h"
#include <algorithm>
#include <cmath>

namespace tunex
{
namespace
{
constexpr float kMinimumCandidateConfidence = 0.18f;
constexpr float kReleaseMs = 80.0f;
constexpr float kSmoothingMs = 35.0f;
constexpr float kMinimumMatchHz = 100.0f;
constexpr float kRelativeMatch = 0.22f;
}

bool FormantTracker::configure(float sampleRate) noexcept
{
    if (!std::isfinite(sampleRate) || sampleRate < 8000.0f ||
        sampleRate > 48000.0f)
    {
        configured_ = false;
        reset();
        return false;
    }
    sampleRate_ = sampleRate;
    configured_ = true;
    reset();
    return true;
}

void FormantTracker::reset() noexcept
{
    for (auto& track : tracks_)
        track = Track{};
    hasFrameTimestamp_ = false;
    lastFrameSample_ = 0;
}

FormantTracker::Result FormantTracker::process(
    const FormantEnvelopeAnalyzer::Result& frame) noexcept
{
    Result output;
    output.centerSample = frame.centerSample;
    if (!configured_ || frame.formantCount < 0 ||
        frame.formantCount > MaxFormants)
        return output;

    if (hasFrameTimestamp_ && frame.centerSample < lastFrameSample_)
    {
        // A backwards source timestamp indicates a stream discontinuity.
        reset();
    }

    bool used[MaxFormants]{};
    const bool hadFrameTimestamp = hasFrameTimestamp_;
    const std::uint64_t elapsedSamples = hadFrameTimestamp
        ? frame.centerSample - lastFrameSample_ : 0;
    const float dtMs = static_cast<float>(
        static_cast<double>(elapsedSamples) * 1000.0 / sampleRate_);
    const float alpha = dtMs > 0.0f
        ? 1.0f - std::exp(-dtMs / kSmoothingMs)
        : (hadFrameTimestamp ? 0.0f : 1.0f);
    lastFrameSample_ = frame.centerSample;
    hasFrameTimestamp_ = true;
    const bool hasCandidates = frame.valid && frame.formantCount > 0;

    // Match each existing track to its nearest unused candidate. A bounded
    // frequency gate prevents a vowel transition from dragging a track away.
    for (auto& track : tracks_)
    {
        if (!track.active)
            continue;
        const std::uint64_t trackAge = frame.centerSample >= track.lastSeenSample
            ? frame.centerSample - track.lastSeenSample : 0;
        if (static_cast<double>(trackAge) * 1000.0 / sampleRate_ > kReleaseMs)
        {
            track = Track{};
            continue;
        }
        int best = -1;
        float bestDistance = 1.0e9f;
        for (int candidate = 0; hasCandidates && candidate < frame.formantCount; ++candidate)
        {
            if (used[candidate])
                continue;
            const auto& value = frame.formants[candidate];
            if (!std::isfinite(value.frequencyHz) ||
                !std::isfinite(value.bandwidthHz) ||
                !std::isfinite(value.confidence) ||
                value.frequencyHz <= 0.0f ||
                value.frequencyHz > std::min(4500.0f, sampleRate_ * 0.5f) ||
                value.bandwidthHz < 40.0f || value.bandwidthHz > 1200.0f ||
                value.confidence < kMinimumCandidateConfidence ||
                value.confidence > 1.0f)
                continue;
            const float distance = std::fabs(value.frequencyHz - track.frequencyHz);
            const float gate = std::max(kMinimumMatchHz,
                                        track.frequencyHz * kRelativeMatch);
            if (distance <= gate && distance < bestDistance)
            {
                best = candidate;
                bestDistance = distance;
            }
        }

        if (best >= 0)
        {
            const auto& value = frame.formants[best];
            used[best] = true;
            const float trackElapsedMs = static_cast<float>(
                static_cast<double>(trackAge) * 1000.0 / sampleRate_);
            const float trackAlpha = trackElapsedMs > 0.0f
                ? 1.0f - std::exp(-trackElapsedMs / kSmoothingMs) : 0.0f;
            track.frequencyHz += trackAlpha * (value.frequencyHz - track.frequencyHz);
            track.bandwidthHz += trackAlpha * (value.bandwidthHz - track.bandwidthHz);
            track.confidence += trackAlpha * (value.confidence - track.confidence);
            track.lastSeenSample = frame.centerSample;
        }
        else
        {
            const std::uint64_t elapsed = frame.centerSample >= track.lastSeenSample
                ? frame.centerSample - track.lastSeenSample : 0;
            if (static_cast<double>(elapsed) * 1000.0 / sampleRate_ >
                kReleaseMs)
                track = Track{};
            else
                track.confidence *= std::exp(-dtMs / kSmoothingMs);
        }
    }

    // Fill empty slots with the strongest unmatched candidates.
    for (int slot = 0; hasCandidates && slot < MaxFormants; ++slot)
    {
        if (tracks_[slot].active)
            continue;
        int best = -1;
        float bestConfidence = kMinimumCandidateConfidence;
        for (int candidate = 0; candidate < frame.formantCount; ++candidate)
        {
            const auto& value = frame.formants[candidate];
            if (used[candidate] || !std::isfinite(value.frequencyHz) ||
                !std::isfinite(value.bandwidthHz) ||
                !std::isfinite(value.confidence) ||
                value.frequencyHz <= 0.0f ||
                value.frequencyHz > std::min(4500.0f, sampleRate_ * 0.5f) ||
                value.bandwidthHz < 40.0f || value.bandwidthHz > 1200.0f ||
                value.confidence < kMinimumCandidateConfidence ||
                value.confidence > 1.0f)
                continue;
            if (value.confidence > bestConfidence)
            {
                best = candidate;
                bestConfidence = value.confidence;
            }
        }
        if (best >= 0)
        {
            const auto& value = frame.formants[best];
            tracks_[slot] = Track{true, value.frequencyHz, value.bandwidthHz,
                                  value.confidence, frame.centerSample};
            used[best] = true;
        }
    }

    for (const auto& track : tracks_)
    {
        if (!track.active)
            continue;
        output.formants[output.formantCount++] = track;
    }
    for (int i = 1; i < output.formantCount; ++i)
    {
        const Track value = output.formants[i];
        int position = i;
        while (position > 0 &&
               output.formants[position - 1].frequencyHz > value.frequencyHz)
        {
            output.formants[position] = output.formants[position - 1];
            --position;
        }
        output.formants[position] = value;
    }
    return output;
}
}
