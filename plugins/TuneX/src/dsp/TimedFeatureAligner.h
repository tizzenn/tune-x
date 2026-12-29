#pragma once

#include "CorrectionFeatureExtractor.h"

#include <cstdint>

namespace tunex
{

// Aligns non-overlapping hop features to the temporal center of an overlapping
// pitch-analysis window. Requires feature frames on both sides of the target;
// callers must provide the later frame, so this introduces up to one hop of
// analysis lookahead that belongs in the measured latency budget.
class TimedFeatureAligner
{
public:
    bool align(const CorrectionFeatureExtractor::Features& before,
               const CorrectionFeatureExtractor::Features& after,
               std::uint64_t targetSample,
               CorrectionFeatureExtractor::Features& output) const;
};

} // namespace tunex
