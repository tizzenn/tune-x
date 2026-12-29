# Timed pitch-mark pipeline

`TimedPitchMarkPipeline` joins three existing stages at analysis-frame rate:

1. YIN supplies F0, confidence and voiced/unvoiced state.
2. `TimedPitchMarkAnalyzer` creates waveform-cycle landmarks and maps them from window-local to absolute sample positions.
3. `PitchMarkStream` removes duplicates from overlapping windows, gates weak/unvoiced frames and detects discontinuities.

The stream suppresses new landmarks closer than 55% of the expected period to the last accepted landmark. This guards against overlapping windows that select slightly different cycle peaks and would otherwise create an implausibly short PSOLA source period. The pipeline validates that the supplied `WindowTiming` describes exactly the provided audio window. Invalid timing is rejected and clears continuity state. Unvoiced or low-confidence input flushes the stream and sets `requiresRendererReset`; the caller must reset the streaming renderer rather than carry old pitch marks across the gap.

It owns only a fixed-size scratch array and does not allocate. It does not execute YIN, read the audio callback, or render PSOLA. Its output mark batch is intended to be passed to `StreamingPsolaRenderer::processInputBlock` alongside the corresponding contiguous input audio block. Because analysis windows overlap, the pipeline emits only marks newer than the previously accepted absolute landmark and no later than the current YIN window center. Marks to the right of that center are held for a later overlapping frame, when a future control point can bracket their timestamp. This prevents a renderer from receiving a pitch mark whose control timeline would require extrapolation.
