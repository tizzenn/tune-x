# Timed analysis controller

`TimedAnalysisController` is the analysis-side join between pitch detection and correction-region protection. For each completed YIN window it:

1. validates the pitch result and absolute `WindowTiming`;
2. aligns the surrounding non-overlapping feature hops to the YIN window center with `TimedFeatureAligner`;
3. passes voiced state, pitch confidence, upper-band ratio and transient strength to `CorrectionRegionDetector`;
4. returns a wet-region control tagged with the same center sample.

If timing metadata or either bracketing feature hop is missing, it clears the region detector and returns an invalid output with `regionWet = 0`. It never reuses the previous feature frame on a timing failure. This intentionally favors dry audio over applying correction to mismatched material.

The controller has fixed state, performs no allocation, and is not connected to the MPC audio callback. The analysis route is:

`raw input → AnalysisScheduler → YIN + feature hops → TimedFeatureAligner → TimedAnalysisController → CorrectionRegionDetector → regionWet`

The future audio route remains separate:

`raw input → pitch shifter (wet) + latency-matched DryDelayLine (dry) → CorrectionMixStage`

The analysis lookahead and pitch-shifter latency must both be included in the eventual end-to-end latency budget.
