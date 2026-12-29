# Vocal correction block pipeline

`VocalCorrectionBlockPipeline` is the top-level mono audio-block coordinator. It owns no dynamic storage: configuration receives every history, overlap-add, queue, grain, control and scratch buffer from the caller.

For each contiguous host block it:

1. delays the raw input by the configured wet-path latency;
2. passes the raw block and absolute source landmarks through `PsolaControlCoordinator` and `StreamingPsolaRenderer`;
3. asks the renderer for its conservative safe-output boundary;
4. reads only the safe PSOLA output range into the corrected scratch, using delayed dry audio where no grain contributes;
5. discards late ranges that missed their host deadline rather than shifting them into a later block;
6. queries the control timeline at source time (`output sample - wet latency`) and performs the final per-sample dry/wet mix.

The caller must call `reset(firstInputSample)` before processing and keep block sample indices contiguous. On an unvoiced/weak-analysis event, call `resetPitchTracking()` to clear pitch-mark phase and stale pending grains while preserving source history, overlap-add output position and the dry delay line. Reserve `resetRendererAt(firstInputSample)` for a true input-timeline discontinuity or transport jump. The analysis pipeline and audio pipeline share the same absolute sample timeline; the caller owns coordination of their resets.

This is still a native DSP coordinator, not MPC callback integration. It requires end-to-end synthetic tests, realistic vocal listening, latency measurement and ARM32 profiling before it can be considered production-ready.
