# Latency-aligned vocal mix stage

`LatencyAlignedVocalMixStage` is the final insert-stage wrapper around `DryDelayLine` and `VocalCorrectionMixCoordinator`.

The caller supplies:
- raw input for the current host block;
- corrected audio already rendered on the same absolute output timeline;
- the measured wet-path latency in samples at configuration time;
- absolute output sample position and the pitch/region control timeline.

The stage delays raw dry audio by exactly the configured latency, queries per-sample region permission at `outputSample - latencySamples` (the corresponding source-time control), and applies the global Mix control. The leading latency-fill samples remain intentionally dry. If corrected audio is unavailable, it uses delayed dry as the corrected input too, guaranteeing a dry fallback. Missing timeline coverage also produces dry output for uncovered samples.

The wet renderer must already compensate its own analysis and synthesis latency so its output timeline corresponds to `firstOutputSample`. This stage does not infer that latency. Configuration and reset happen outside the audio callback; block processing performs no allocation.
