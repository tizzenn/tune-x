# Absolute pitch-mark stream

`PitchMarkStream` is the continuity gate between window-local landmark analysis and the streaming PSOLA renderer. Each overlapping analysis window is converted to absolute sample positions by `TimedPitchMarkAnalyzer`; this stage then:

- requires voiced analysis, adequate YIN confidence and adequate landmark correlation;
- discards marks already emitted by earlier overlapping windows;
- preserves strictly increasing absolute positions;
- flushes its timeline on unvoiced/weak analysis or a gap larger than the configured number of periods;
- reports `requiresReset` so the caller can reset the renderer/scheduler rather than bridge unrelated voiced regions.

The stage uses fixed scalar state and caller-owned output storage. It does not infer pitch, generate landmarks or render audio. A valid batch can emit zero marks when the whole window overlaps previously consumed landmarks.

Recommended ordering:

`YIN + window timing → TimedPitchMarkAnalyzer → PitchMarkStream → StreamingPsolaRenderer`

The caller must treat `requiresReset` as a discontinuity: reset the renderer with the next absolute input sample and retain the established wet latency. Do not feed stale marks across silence or uncertain pitch.
