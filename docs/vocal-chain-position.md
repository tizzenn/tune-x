# Position in the vocal insert chain

TUNE-X is designed to be the **first insert effect** on the recorded vocal track. The intended order is:

1. Vocal input / recording source
2. **TUNE-X** — pitch detection and correction, with consonant/transient protection
3. Corrective and tonal processing (for example EQ and de-essing)
4. Dynamics and colour (for example compression and saturation)
5. Time-based effects (reverb and delay), preferably on sends/returns where the session routing calls for it

The exact downstream plugins and their order remain part of the separate vocal-chain setup; TUNE-X must not assume or embed those processors.

## Consequences for TUNE-X

- It must accept the raw vocal signal before EQ, compression, de-essing, saturation or reverb. Do not rely on downstream processing to make pitch detection work.
- It must not include an internal compressor, gate, EQ, de-esser, saturation or ambience stage. Its job is tuning only.
- The default output must be unity gain. `Output` is a level trim, not automatic loudness compensation; do not normalize the vocal or add makeup gain when correction is active.
- `Mix` is the overall corrected/dry blend. The per-region protection amount is multiplied by this global Mix value, so consonants and breaths can remain dry even when the main Mix knob is at 100%.
- The dry path must remain phase/time aligned with the corrected path before blending. Any algorithmic latency must be compensated internally; otherwise the first insert could cause comb filtering when Mix is below 100% or when protected regions blend dry and wet. `DryDelayLine` now provides a fixed, caller-buffered delay primitive; its delay is configured in samples outside the audio callback and must match the measured latency of the final wet processor. No production delay value is assumed yet.
- Bypass should return the unprocessed input without changing the level. It should transition without clicks, while preserving a genuinely transparent bypass state.
- For stereo tracks, pitch analysis and region decisions should be linked across channels, while the same correction trajectory is applied to both channels. This avoids left/right pitch wobble. Mono vocal input remains the primary use case.
- The output should leave sensible headroom for the later EQ, compressors and other inserts. TUNE-X should not clip or drive the next plugin by default.

## Current implementation boundary

`CorrectionFeatureExtractor`, `CorrectionRegionDetector`, `CorrectionMixStage` and `DryDelayLine` are independent DSP building blocks. The mix stage implements both a scalar-region and per-sample-region wet envelope, each with sample-smoothed blending and unity-gain default. The per-sample API allows consonant protection to change inside a host block instead of being reduced to one block-wide value. The delay line provides fixed dry-path alignment with caller-owned storage and no allocation in `process()`. None of these modules is yet wired into the MPC audio callback. The production pitch shifter, stereo linking and hardware CPU/latency measurements remain open work.
