# Vocal correction analysis driver

`VocalCorrectionAnalysisDriver` closes the gap between the raw mono block stream and the analysis pipeline. It owns fixed-size YIN/window/feature state and drives, per input block:

- the 2048-sample / 512-hop `AnalysisScheduler`;
- 512-sample `CorrectionFeatureExtractor` hops with absolute timestamps;
- a short feature-history ring to bracket each YIN window center;
- YIN F0 estimation using the configured vocal-frequency bounds;
- `VocalCorrectionAnalysisPipeline` for synchronized pitch ratio, region permission and absolute pitch marks.

The caller supplies the control-timeline arrays and an output mark buffer. The driver requires contiguous absolute sample indices and a stable sample rate; after a discontinuity or sample-rate change, the caller must reset it with the next absolute input sample and reset the matching audio renderer. Window timestamps are offset from the scheduler’s local counter into that absolute stream origin. All processing state is fixed-size and block processing performs no heap allocation.

This driver is analysis-only. Its 2048/512 schedule and YIN CPU cost still need measurement on ARM32, and its F0-guided landmarks remain experimental. It is not yet called from the MPC plugin callback.
