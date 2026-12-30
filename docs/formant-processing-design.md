# TUNE-X — Formant-processing design

**Status:** engineering specification; no formant processor is approved or implemented by this document.

## Goal

Keep vocal identity stable while the pitch shifter changes F0. Pitch correction and formant control are separate operations: changing synthesis-mark spacing must not be mistaken for formant preservation, and a neutral Formant setting must not introduce an audible spectral change.

The current TD-PSOLA renderer reuses source-rate waveform grains. This avoids the direct formant shift caused by simple resampling, but epoch selection, grain windows, overlap-add and changing periodicity can still alter the perceived spectral envelope. The existing synthetic harmonic-peak regression is only a coarse guard.

## Proposed signal path

```text
raw input
  ├─ F0 / voicing / transient analysis
  ├─ formant-envelope analysis (source-time, timestamped)
  └─ dry delay ──────────────────────────────────────┐
                                                     │
PSOLA pitch correction ── neutral-envelope path ─────┤
                                                     ├─ aligned mix → output
optional formant shift ──────────────────────────────┘
```

The envelope analyzer must observe the original input, not the pitch-shifted output. Its frame timestamps must be expressed in absolute input-sample time and aligned to the same source-time controls as the pitch ratio and wet-protection envelope.

## Envelope estimation candidate

Start with a fixed-order LPC spectral-envelope estimator, not a full formant shifter:

1. Accept a bounded, preallocated, mono voiced frame and its absolute center timestamp.
2. Reject invalid sample rates, non-finite samples, low-energy frames, and frames without sufficient periodic/voiced confidence.
3. Apply DC removal, a conservative pre-emphasis stage and a Hamming window. Keep all coefficients and work arrays fixed-size.
4. Compute autocorrelation and solve the LPC system with Levinson–Durbin recursion. Bound reflection coefficients and reject unstable or ill-conditioned solutions rather than emitting arbitrary peaks.
5. Evaluate the LPC spectral envelope on a fixed frequency grid. Detect broad resonances with bandwidth and frequency limits appropriate to vocal formants; do not label every harmonic peak as a formant.
6. Return confidence, timestamp, and a bounded set of resonance candidates. Smooth accepted estimates in source time; do not let unvoiced frames overwrite the last valid voiced estimate.
7. Reset or decay stale estimates across silence, unvoiced consonants and discontinuities.

LPC order, pre-emphasis, window length, frequency grid, bandwidth limits and confidence thresholds remain tunable engineering parameters. Initial values must be chosen by tests, not presented as universal vocal-analysis constants.

## Formant-shift stage (not yet authorized for production)

Only after the estimator is validated should a separate formant-warp stage be prototyped. Candidate design:

- Represent the envelope as a smooth log-magnitude curve, not a list of independent narrow peaks.
- Apply a bounded frequency-axis warp around a neutral center, with interpolation that preserves DC/Nyquist boundaries and avoids spectral holes.
- Keep excitation / pitch-period structure separate from the envelope where the chosen shifter permits it.
- Define neutral as an exact identity path; bypassing formant processing must not alter phase, level, latency or sample timing.
- Smooth parameter changes in the log-frequency domain and limit warp slope to prevent unstable peaks.
- Keep the stage after pitch generation only if measurements show that this is the correct place for the selected algorithm. A source-envelope estimate may need to be mapped from source time to synthesis time.
- Formant Shift and the main Formant amount must have documented, non-overlapping meanings. Do not silently reinterpret either control.

This design is deliberately algorithm-agnostic at the renderer boundary. LPC envelope estimation can be evaluated independently before deciding whether LPC synthesis, spectral-envelope warping, or another method is appropriate for the ARM32 budget.

## Real-time and MPC constraints

- No heap allocation, locks, logging, file I/O or unbounded searches in the audio callback.
- All frame, coefficient, spectrum and smoothing storage is fixed at prepare/configure time.
- Bound LPC order, spectral bins, resonance candidates and iterations.
- Invalid or low-confidence analysis must leave the existing pitch path safe and must not inject unstable coefficients.
- Preserve the existing fixed 2048-sample end-to-end alignment unless a measured algorithmic change is explicitly approved; any added lookahead must be accounted for in both dry and wet paths.
- Measure worst-case ARM32 CPU and memory. Desktop simulator timing is not a substitute.

## Validation gates

### Analyzer unit tests

- Synthetic AR resonators with known center frequencies and bandwidths.
- Multiple F0 values and harmonic phases so the estimator is not rewarded for fitting one harmonic grid.
- Noisy, breathy, low-energy and unvoiced frames.
- Two close resonances, broad resonances and missing/weak harmonics.
- Invalid values, silence, DC offset, clipping and discontinuous timestamps.
- Stability under small frame-to-frame changes and bounded release after voicing stops.

### End-to-end tests

- Pitch shifts up and down over sustained vowels while measuring envelope movement independently of F0.
- Fast note transitions, vibrato, glides, breaths, plosives and fricatives.
- Neutral formant setting compared sample-aligned against the unwarped pitch-shifter output.
- Non-neutral shift checked for monotonic, bounded movement without spectral holes, ringing or sudden jumps.
- Dry/wet level and latency remain unchanged when formant processing is neutral or bypassed.

### Listening and hardware gates

Use recorded, consented voices across registers, phonation types and syllable speeds. Blind, level-matched comparisons are mandatory. Synthetic AR tests only establish numerical behaviour; they do not prove that the result sounds natural or preserves a person's vocal identity.

No claim of professional formant preservation, AIR parity or MPC Live II readiness until recorded-vocal listening, ARM32 worst-case timing and actual MPC hardware tests pass.

## Initial analyzer prototype

A standalone fixed-memory LPC spectral-envelope analyzer has now been added at `plugins/TuneX/src/dsp/FormantEnvelopeAnalyzer.*`. It accepts a bounded frame and voiced-confidence value, applies pre-emphasis and a Hamming window, computes autocorrelation LPC coefficients with bounded Levinson–Durbin recursion, samples the inverse prediction-filter magnitude on a fixed frequency grid, and returns up to four broad resonance candidates with approximate -3 dB bandwidths. Results retain the supplied absolute center-sample timestamp.

The analyzer uses stack-fixed work arrays, performs no dynamic allocation, and is not connected to the plugin callback or user-facing Formant controls. The fixed-grid LPC envelope evaluation and Hamming window now use bounded trigonometric recurrences rather than evaluating sine/cosine for every coefficient/sample; this reduces transcendental-function work substantially, but does not establish a safe ARM32 callback budget. It remains an offline/diagnostic primitive until measured worst-case profiling on target hardware. Its production LPC order is selected from the analysis sample rate as ceil(16 × sampleRate / 16 kHz), clamped to the range 16–48; it does not currently adapt the order to frame duration. A bounded diagnostic-only order override (8–48) is available to the analyzer unit test so candidate orders can be compared on the same periodic inputs; the plugin never supplies this override, and the production default remains unchanged unless separate validation justifies a change. The pre-emphasis coefficient is adjusted to preserve its approximate physical corner frequency. The fixed input-frame ceiling is 4096 samples. The spectral grid is limited to the lower of Nyquist and 4.5 kHz so its frequency spacing remains broadly consistent across host sample rates; resonance prominence is measured against a frequency-scaled local neighborhood. The test suite exercises the synthetic resonator model at 8, 44.1 and 48 kHz, keeping its physical resonance bandwidth constant as sample rate changes, and verifies rejection just outside the supported 8–48 kHz range. The prototype explicitly rejects rates above 48 kHz until a higher-rate analysis path is independently validated. A diagnostic LPC-order sweep at 16 kHz compared orders 12, 16, 20, 24, 28, 32, 40 and 48 on periodic 220 Hz and 350 Hz synthetic vowels. Orders 12 and 20 exposed candidates near all three injected resonances, while the production default order 16 exposed only the first two in those frames. However, the higher-order sweep also demonstrated overfitting: order 24 emitted two candidates on low-pass colored noise, and orders 32–48 emitted four candidates on both white and colored noise. The order-12 and order-20 noise controls each remained at no more than one candidate. The order-20 three-resonance check also passed a deterministic harmonic-phase sweep (phase offsets 0.00, 0.17, 0.39 and 0.71) at both 220 Hz and 350 Hz F0. This reduces dependence on the single original phase seed, but remains a synthetic stationary-vowel test. Order 20 is therefore a promising diagnostic setting for this narrow synthetic case, not a validated production default. Its confidence values also expose a tracker limitation: in the current order-20 diagnostic, the 220 Hz F0 case yields three analyzer candidates but only one passes the tracker's provisional 0.10 admission threshold. At 350 Hz F0, the candidates have confidence approximately 0.48, 0.23 and 0.06, so two tracks are admitted and the upper candidate is rejected. These values are specific to the current synthetic excitation and are not calibrated probabilities. Thus analyzer peak recovery is not equivalent to reliable tracked formants. The order sweep must be repeated with real voiced/unvoiced speech, different F0s, sample rates, vowels, and noise conditions before changing production LPC order or tracker admission. The input mean is removed before pre-emphasis so a DC offset does not bias the LPC envelope; a dedicated offset-signal regression guards this behaviour. A deterministic gain-sweep regression also scales the same synthetic frame from 0.01× through 1e15× and requires stable candidate count, resonance frequency and confidence while all candidate metadata remains finite. This is a numerical stress check on synthetic input, not a substitute for clipping/headroom tests with real recordings. A periodic-excitation regression resolves three broad resonances at 100 Hz fundamental, but only the first two at 220 and 350 Hz; the upper resonance is not consistently resolved at those higher fundamentals. A frame-length sweep at 16 kHz (2,048, 3,072 and 4,096 samples) did not solve this: at 220 Hz, the F3-like candidate appeared in the 2,048-sample frame but not in the longer frames; at 350 Hz it was absent at all three lengths. Longer frames therefore cannot currently be treated as an F3-recovery strategy, and the isolated short-frame candidate is not evidence of robust F3 tracking. Some second-resonance confidence values fall between 0.10 and 0.18. The tracker admission threshold has been provisionally reduced to 0.10 so these periodic-vocal candidates can be followed. Deterministic white-noise and low-pass colored-noise negative controls now check that this lower threshold does not create multiple stable tracks at 8, 16 and 48 kHz. These are synthetic negative controls only; confidence calibration against real voiced and unvoiced recordings remains open. The threshold is provisional and must not be interpreted as a calibrated probability. Its resonance candidates are coarse spectral-envelope features, not validated anatomical formants; the current prominence and bandwidth heuristics need broader test coverage. The CI synthetic resonator test is an initial numerical check only.

## Current known status

- A synthetic harmonic-rich 210 Hz to 220 Hz regression estimates three broad spectral peaks. Its F2 estimate moves close to the current tolerance.
- That test samples harmonic amplitudes; it is not LPC and does not estimate a continuous spectral envelope.
- A standalone fixed-memory FormantTracker now follows up to four resonance candidates using source-sample timestamps, nearest-frequency association, bounded 35 ms smoothing and an 80 ms stale-release window. It tolerates short invalid/dropout frames without overwriting the last valid estimate. It is not connected to the production callback or Formant controls.
- This document defines the next measurable step; it does not claim that step is implemented.


## Temporal tracker prototype

`plugins/TuneX/src/dsp/FormantTracker.*` adds a fixed-capacity tracker after the LPC analyzer. It associates each active resonance with the nearest unused candidate inside a bounded frequency gate, smooths frequency, bandwidth and confidence using elapsed source-sample time, and retains missing tracks for at most 80 ms. Candidate confidence (currently a provisional 0.10 minimum) and finite-value checks prevent malformed estimates from entering the state. Periodic-excitation integration tests cover 100, 220 and 350 Hz fundamentals; a deterministic white-noise negative control guards the relaxed threshold. Neither test substitutes for recorded speech validation. Invalid frames age existing tracks but do not create or overwrite candidates. The tracker accepts only the analyzer's validated 8–48 kHz range.

This is a continuity heuristic, not phoneme-aware formant identity tracking. A large vowel transition can legitimately move or replace resonances; the current gate may release and reacquire a track rather than preserve a semantic F1/F2 identity. The unit test covers synthetic jitter, candidate-order changes, a vowel-like frequency transition, one-frame dropout, bounded stale release, backward timestamps, invalid candidates, and equivalent smoothing at 8 kHz and 48 kHz with 5 ms and 10 ms hops. These remain synthetic state-machine checks, not acoustic validation. It does not establish robustness on recorded speech.
