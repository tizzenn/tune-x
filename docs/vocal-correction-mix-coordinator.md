# Vocal correction mix coordinator

`VocalCorrectionMixCoordinator` is the final control-aware mix stage for already latency-aligned dry and corrected audio. It queries `PitchRatioTimeline` at each source sample corresponding to the output sample. The optional `controlLatencySamples` offset accounts for the fact that dry and wet audio are delayed relative to the original analysis timeline. It builds a caller-owned per-sample wet envelope and passes that envelope to `CorrectionMixStage`.

- The global Mix knob multiplies the timeline's regionWet permission.
- Missing control coverage sets wet permission to zero for those samples and reports incomplete coverage.
- The mix stage retains its short per-sample smoothing to avoid clicks.
- Bypass forces dry regardless of timeline contents.
- No allocation occurs; the caller provides wet scratch sized for the largest block.

The caller must align dry and corrected audio before this stage. This class does not calculate renderer latency, read PSOLA output, or compensate delay itself.
