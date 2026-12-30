# Formant processing design

## Status
Design and validation plan only. No formant-preservation or formant-shift DSP is implemented by this document. The existing PSOLA grain generator retains source waveform shape rather than resampling each grain, which helps avoid classic pitch-shift/formant-shift coupling, but it is not a formant processor and does not guarantee invariant vocal resonances.

## Goals
- Keep vocal resonances stable while pitch correction moves F0, including large upward and downward corrections.
- Provide independent Formant preservation and Formant Shift controls.
- Preserve consonants, breaths, transients, stereo image, and the declared 2048-sample latency.
- Remain deterministic and bounded on MPC Live II ARM32.
- Allocate memory in prepare/configure; no locks, I/O, heap allocation, or unbounded loops in the audio callback.
- Fail safely to the unprocessed pitch-corrected signal if analysis is unreliable.

## Proposed signal flow
1. Tap the original linked-mono analysis signal before PSOLA and retain a short, sample-timestamped voiced frame.
2. Tap the pitch-corrected mono signal after PSOLA, before final dry/wet mix.
3. Estimate smooth spectral envelopes for both signals using a low-order LPC model (initial candidate: order 16 at 44.1/48 kHz, scaled conservatively for lower sample rates). Convert LPC coefficients to reflection coefficients and validate stability.
4. Warp the source envelope's resonance frequencies by the Formant Shift ratio while retaining bandwidth/Q as a first approximation. Zero shift means the original envelope.
5. Derive a bounded correction filter from corrected-output envelope to the desired source/shifted envelope. Keep the filter minimum-phase/stable; clamp per-band gain and total gain.
6. Smooth the filter trajectory in reflection-coefficient or another stability-preserving representation, then apply it to the wet PSOLA path only.
7. Blend the formant-corrected wet signal with the existing latency-aligned dry path. Consonant/transient protection remains authoritative.

The initial LPC design is a hypothesis to prototype, not a commitment. Compare it against a cepstral-envelope implementation if LPC produces unstable estimates on breathy, noisy, or polyphonic material.

## Timing and latency constraints
- Reuse the engine's existing 2048-sample latency budget; do not silently add another lookahead delay.
- Source and corrected analysis windows must refer to the same absolute source-time interval. Corrected samples are read at output time minus existing latency.
- Do not publish a new filter until both matching analysis frames are complete.
- Hold the last stable filter briefly through unvoiced gaps, then ramp correction toward neutral. Never extrapolate stale formant estimates indefinitely.
- Ensure analysis never reads a buffer after it has been overwritten by output.

## Stability and safety rules
- Reject non-finite samples, low-energy frames, unvoiced frames, and frames with insufficient prediction gain.
- Convert LPC to reflection coefficients and clamp each coefficient strictly inside the stable interval before reconstruction.
- Bound Formant Shift range and per-band correction; neutral shift must be unity when preservation is disabled.
- Limit filter coefficient changes per hop; interpolate only in a representation that cannot create unstable intermediate filters.
- On invalid estimates, use the last valid stable filter briefly, then neutral; never inject NaNs or discontinuities.
- Keep dry path bit-transparent apart from existing fixed latency and final mix/output gain.

## CPU and memory budget
- Fixed frame and hop sizes; no dynamic FFT plans or allocation in process().
- Initial prototype should use low LPC order and a small fixed number of frames per update.
- Benchmark native, ARM32, and ARM64. Desktop host-simulator CPU is diagnostic only, not evidence of MPC hardware headroom.
- Measure worst-case work with stereo, maximum supported block size, sustained low notes, rapid note changes, and maximum Formant Shift.
- If the prototype cannot meet MPC budget, reduce update rate/order or use a coarser envelope representation rather than weakening realtime safety.

## Required regression suite
1. Synthetic voiced source with known F0 and three known resonances: correction up and down must keep resonance peaks within a defined tolerance.
2. Neutral Formant Shift must match preservation mode; positive and negative shifts must move tracked resonances monotonically in the expected direction.
3. Verify F0 correction and formant shift are independent: changing Formant Shift must not alter measured F0.
4. Test low/high voice ranges, 60 Hz and 1.2 kHz limits, 8/44.1/48 kHz sample rates, and supported block sizes.
5. Reject silence, unvoiced noise, fricatives, transients, NaNs, infinities, and pathological LPC inputs without unstable output.
6. Check filter stability over parameter automation and note transitions; no clicks, runaway gain, NaNs, or clipping.
7. Check dry/wet alignment and exact 2048-sample latency after the new stage.
8. Compare real recorded vocals (sustained vowels, rap, breathy phrases, creaky voice, vibrato, consonant-heavy phrases) against AIR Vocal Tuner using level-matched blind listening.
9. Benchmark on actual MPC Live II hardware before claiming readiness.

## Release gate
CI, synthetic resonance tests, and host simulation are necessary but insufficient. Do not mark Formant or Formant Shift implemented, claim AIR parity, or publish a release until real vocal listening and MPC Live II performance tests pass.
