# TUNE-X — Initial architecture

**Status:** design baseline; implementation details remain subject to measurement and listening tests.

## 1. Runtime architecture

Keep the DSP independent from the MPC SDK wrapper:

```text
MPC host / VST2 wrapper
        |
Parameter state + audio callback
        |
Input conditioning
        |
Pitch estimator ---- confidence / voiced state
        |
Note tracker ------ note transitions / octave checks
        |
Scale quantizer --- target note / correction in cents
        |
Correction smoother
        |
Pitch shifter ------ optional formant processing
        |
Dry/wet mix + output
```

The audio callback must remain real-time safe: no heap allocation, file access, blocking mutexes, logging, or unbounded loops. Parameter changes should be transferred to the DSP using lock-free or callback-safe state handling.

## 2. DSP modules

### Analysis scheduler

A fixed-size mono ring buffer now provides analysis windows without allocation:
- Default window: 2048 samples (about 46.4 ms at 44.1 kHz).
- Default hop: 512 samples (about 11.6 ms at 44.1 kHz).
- The first window is emitted only after the ring is full; later windows are emitted at each hop.
- Window copies are chronological, even across ring wrap.
- Each emitted window can report zero-based absolute start, center and end sample indices plus a monotonically increasing sequence number. The center timestamp is the temporal reference for the F0 estimate; the end timestamp identifies when the complete analysis window became available.

This is scheduling infrastructure only. It is not yet connected to the plugin callback or YIN. Do not treat the analysis completion time as the pitch timestamp: YIN estimates describe the full window and are timestamped at its center. At 2048 samples / 512 hop, each new result describes a window whose center advances by 512 samples while its right edge is 1536 samples ahead of the center. The 2048-sample window is a starting point for low vocal fundamentals, not a final latency decision. Detector cost and end-to-end latency must be measured on ARM32 before callback integration.


### Scale quantizer and correction smoothing

The first independent scale quantizer is implemented and unit-tested:
- Chromatic, major, natural minor, harmonic minor, melodic minor and custom 12-bit pitch-class masks.
- Key transposition, A4 reference tuning and global fine-tune offset.
- Returns the target frequency and correction distance in cents.
- Invalid frequencies, keys and empty custom scales are rejected.

A separate cents-domain one-pole smoother now controls how quickly the correction offset approaches its target. Its time constant is supplied in milliseconds, so the eventual Speed control can map to response time without coupling the quantizer to the pitch shifter.

Neither module is connected to the audio callback yet. Humanize, mode-specific timing curves and Strength mapping remain part of the correction-engine design; do not infer them from the current prototypes.

### Strength and Speed control stage

The first correction-control stage now combines the scale quantizer with the cents-domain smoother:
- Strength scales the requested correction from 0% (none) to 100% (full).
- Speed maps exponentially to a smoothing time constant.
- Musical, Melodic and Hard Tune have distinct provisional response ranges, with Hard Tune fastest.
- The output is a signed cents offset: positive raises pitch; negative lowers it.

The time ranges are engineering starting points, not final sound-design decisions. They require listening tests. Humanize is deliberately not folded into Strength; its role must be implemented separately so the two controls do not duplicate each other.

This stage still produces only a correction-control signal. It does not alter audio and is not connected to the plugin callback.

### Pitch estimator

Responsibilities:
- Estimate fundamental frequency (F0) from monophonic vocal input.
- Return a confidence measure and voiced/unvoiced state.
- Reject invalid estimates and avoid interpreting strong harmonics as the fundamental.
- Support the expected vocal range without assuming a single fixed register.

A standalone YIN detector is implemented and unit-tested on synthetic signals. It selects factor-4 or factor-2 boxcar low-pass decimation only when the effective analysis rate still provides at least eight samples per cycle at the requested maximum pitch; otherwise it stays at the original sample rate. The chosen decimation factor and analysis sample count are exposed for diagnostics. This reduces the difference-function workload substantially for common 44.1/48 kHz vocal ranges, but it is not integrated into the plugin callback; detector suitability is not final until octave errors, latency, and CPU have been measured on representative voice and ARM32 hardware.

### Note tracker

Responsibilities:
- Stabilize F0 estimates across analysis frames.
- Detect note attacks and transitions.
- Prevent rapid toggling between adjacent target notes.
- Detect likely octave mistakes using temporal and harmonic evidence.
- Release tracking cleanly during silence and unvoiced consonants.

The tracker must not hold an old target indefinitely when a genuine new note begins.

### Scale quantizer and correction engine

Convert the tracked F0 to cents relative to the nearest permitted scale note. Compute the correction target from Key and Scale.

Strength controls the amount of correction:
- 0%: no pitch correction.
- 100%: full correction to the selected target.
- Intermediate values: partial correction.

Speed controls the response time of the correction, independently from Strength:
- Lower values: slower movement toward the target.
- Higher values: faster movement.
- Hard Tune mode may enforce a very fast response, while still allowing the user to adjust it within safe bounds.

Humanize controls how much fast pitch movement around the stabilized F0 is retained. The separate Vibrato control uses a bounded periodicity detector on the residual pitch (currently targeting 3–9 Hz) and preserves the detected periodic component independently of Humanize. The detector is a provisional signal-processing heuristic, not phoneme or vibrato-intent recognition; its thresholds and musical feel require recorded-vocal validation. It clears its periodic history after 100 ms of sustained residual below 2.5 cents to avoid retaining a stopped vibrato for the full ring duration. Strength remains authoritative, so 0% Strength always produces unity pitch ratio.

### Pitch shifter

TD-PSOLA remains the first candidate, but it is not approved for production. The offline prototype is still experimental and has known 2x pitch-shift test failures. Streaming foundations have now been added independently:

- `TimedPitchMarkAnalyzer` converts F0-guided landmarks from overlapping analysis windows into absolute sample positions; `StreamingPsolaScheduler` converts them into a continuous synthesis timeline, preserving fractional phase across host blocks.
- `PsolaAudioHistory`: fixed caller-owned circular source buffer addressed by absolute sample index, with bounded linear interpolation and grain-window reads.
- `PsolaGrainGenerator`: extracts one cosine-windowed source grain at the requested pitch ratio, using an eight-tap windowed-sinc interpolator with a ratio-dependent anti-alias cutoff (and bounded cubic / linear edge fallbacks), and refuses to proceed until the complete source interval and right-hand lookahead are available.
- `PsolaOverlapAddBuffer`: accumulates weighted grains, normalizes overlapping windows, and enforces a sequential host-time output commitment boundary with dry fallback. `StreamingPsolaRenderer` starts that output timeline at the current host sample and offsets synthesis events by the configured wet latency, so its wet samples line up with the delayed dry path at the output callback time.
- `PsolaPendingGrainQueue` and `StreamingPsolaRenderer`: hold events until source lookahead is available, coordinate grain rendering and expose a conservative safe-output boundary.

The streaming block coordinator is now implemented and has a passing dedicated synthetic block-chain test for scheduling, right-hand lookahead, queued-grain draining, safe output commitment and a 2x cycle-rate sanity check. `PitchCorrectionController` now joins `NoteTracker`, scale quantization, Strength/Speed smoothing and cents-to-ratio conversion. It rejects isolated large pitch jumps, waits for repeated agreement on persistent transitions, and produces the ratio consumed by `StreamingPsolaScheduler`.

The analysis side now has `TimedAnalysisController`, which aligns hop features to the YIN window center and derives the consonant/transient protection amount. `TimedPitchMarkPipeline` joins timed YIN output to F0-guided local landmark generation and an absolute `PitchMarkStream`, removing duplicates from overlapping windows and flushing on weak/unvoiced analysis. `VocalCorrectionFrameController` joins the timed protection result and the quantized/smoothed pitch ratio into one control frame tagged with the same absolute sample center. The control route is therefore represented by these independent stages:

`YIN + absolute window timing → timed feature alignment → correction-region protection`

`YIN F0 → note/scale correction + Strength/Speed → cents-to-ratio → streaming PSOLA scheduler`\n\n`YIN + window samples + absolute timing → timed landmark analysis → overlap-deduplicated PitchMarkStream → PSOLA source marks`

`StreamingPsolaScheduler` now accepts per-source-mark pitch ratios and emits the ratio for every synthesis event; `StreamingPsolaRenderer` carries that value through its pending-grain queue into `PsolaGrainGenerator`. `PitchRatioTimeline` stores synchronized ratio/wet control frames and interpolates ratio in cents-equivalent log space without extrapolation. `PsolaControlCoordinator` batch-queries the timeline for each source mark and forwards the resulting per-event ratios to the renderer; missing history forces only the uncovered mark to unity ratio and zero wet permission, preserving valid neighboring controls. `CorrectionMixStage` also accepts a per-sample wet envelope, so consonant protection can change within a host block. `VocalCorrectionAnalysisDriver` now drives the analysis path directly from contiguous mono blocks: it schedules YIN windows, extracts timestamped feature hops, finds the feature pair bracketing each YIN center, and calls `VocalCorrectionAnalysisPipeline`. That pipeline joins the timed frame controller, landmark pipeline and `PitchRatioTimeline`, emitting absolute pitch marks and synchronized pitch-ratio / region-wet control. `VocalCorrectionBlockPipeline` is now the top-level mono block coordinator: it passes contiguous raw blocks and per-mark ratios to `StreamingPsolaRenderer`, waits for the safe output boundary, discards late ranges instead of shifting them, delays the dry path by the configured latency, and mixes the corrected block with the source-time wet envelope. `VocalCorrectionMixCoordinator` performs the per-sample timeline lookup; `LatencyAlignedVocalMixStage` remains the standalone final-mix wrapper when the wet renderer is managed elsewhere. The block pipeline has a synthetic two-block test for safe output, pending-grain draining, host-time continuity and renderer-only reset. This does not yet prove real-vocal pitch-mark quality, callback worst-case timing, or ARM32 suitability. None of these stages is connected to the MPC callback.

A separate `StreamingPitchShifter` dual-delay prototype now provides a simple streaming reference and unity-transparent baseline. It is not the preferred quality path: moving delay heads introduce modulation and transient smearing. TD-PSOLA remains the primary vocal candidate, subject to pitch-mark accuracy, aliasing, transient quality, listening tests and ARM32 measurements. A phase-vocoder approach remains a fallback if PSOLA cannot meet quality requirements.

Evaluate:
- Audible artifacts on sustained vowels.
- Transients and consonant handling.
- Large correction intervals.
- Vibrato behaviour.
- Latency and CPU on ARM32.

### Formant processing

The staged engineering specification is in [`docs/formant-processing-design.md`](formant-processing-design.md). A standalone fixed-memory LPC spectral-envelope analyzer now exists as an experimental analysis primitive: it estimates autocorrelation coefficients, evaluates a fixed spectral grid and returns coarse resonance candidates with source-time timestamps. Its current validated input ceiling is 48 kHz; higher rates are rejected rather than guessed. A standalone fixed-memory FormantTracker now associates candidates across source-time frames with bounded smoothing and stale release. Its provisional candidate-confidence floor is 0.10 (reduced from 0.18 after periodic-excitation tests showed weak but repeatable second resonances); a deterministic white-noise negative control guards against admitting multiple spurious tracks. Neither stage is connected to the callback or Formant controls, and their synthetic tests do not establish real-vocal formant preservation. A separate bounded envelope-warp prototype remains a later stage.

Pitch and formant control must be treated separately. The neutral setting should preserve the original vocal timbre. The reserved Formant and Formant Shift parameters are currently hidden from the custom UI and must remain inactive until a validated processor and control mapping exist.

## 3. Modes

Modes define processing behaviour, not just preset names.

### Musical
- Prioritize smooth note transitions.
- Retain more natural pitch movement.
- Avoid abrupt target changes unless the user chooses aggressive settings.

### Melodic
- More assertive pitch stabilization.
- More audible correction.
- Controlled transitions with a distinctly electronic result.

### Hard Tune
- Strong note quantization.
- Very fast correction response.
- Minimal pitch deviation around the target.

All modes must still support substantial correction. The modes should remain audibly distinct at comparable preset intensity.

## 4. Presets

Each mode contains the same five preset names:
- Natural
- Tight
- Strong
- Extreme
- Robot

A preset is a parameter snapshot within the currently selected mode. Loading a preset must not silently switch modes. Factory presets are read-only. User edits mark the current preset as modified; user-created presets are stored separately when supported by the host state model.

Preset values are provisional until listening tests are complete.

## 5. Main controls

| Parameter | Proposed range | Meaning |
|---|---:|---|
| Strength | 0–100% | Amount of pitch correction |
| Speed | 0–100% | Response speed |
| Humanize | 0–100% | Retention of natural pitch movement |
| Formant | 0–100% | Formant processing amount, with a defined neutral point |
| Mix | 0–100% | Dry/wet balance |
| Output | -24 to +12 dB | Output gain |

Key and Scale are selection parameters, not percentage knobs.

## 6. Advanced controls

- Transition: note-change behaviour and smoothing.
- Vibrato: amount of detected 3–9 Hz periodic pitch modulation retained; currently experimental and subject to recorded-vocal validation.
- Detection: detector sensitivity / confidence threshold.
- Tracking: temporal stability.
- Vocal Range: expected low/high F0 bounds.
- Reference: tuning reference in Hz (default candidate: 440 Hz).
- Fine Tune: global offset in cents.
- Formant Shift: reserved host parameter; hidden and inactive until a validated formant-warp stage exists.

Avoid exposing multiple controls that do the same thing. Advanced parameters should have documented interactions with the main controls.

## 7. Input and output

- Accept mono and stereo input.
- For stereo input, preserve stereo image while using a consistent pitch estimate where the channels represent the same vocal source.
- Avoid false pitch estimates during silence and unvoiced consonants.
- Do not add automatic input gain in the first version.
- Provide global bypass, input/output metering, detected note, target note, cents deviation, and detector confidence where the SDK UI permits.

## 8. Performance and validation

The MPC Live II is in the SDK's 32-bit ARM device group and sets the conservative performance target.

Measure:
- CPU load at the SDK's supported audio block sizes.
- End-to-end algorithmic latency.
- Memory use and callback worst-case time.
- Long-session stability.
- Audio quality over small and large correction intervals.

Native simulator tests are necessary but not sufficient. Final acceptance requires installation and testing on an actual MPC Live II.

## 9. Initial test matrix

1. In-tune sustained vowel: avoid unnecessary modulation.
2. Slightly flat and sharp notes: correct toward the selected scale.
3. Large pitch deviation: select the intended note without octave mistakes.
4. Glide between notes: detect the new note without sticking to the previous target.
5. Vibrato: avoid unstable target switching.
6. Unvoiced consonants and breaths: avoid false pitch output.
7. Silence and low-level input: avoid spurious notes.
8. Mono and stereo: preserve expected routing and image.
9. Bypass: compare against the unprocessed signal.
10. Extended playback: no dropouts, hangs, or memory growth.

## 10. Pitch-shifter evaluation

TD-PSOLA is the first algorithm selected for an isolated prototype, not a production decision. It is being evaluated for monophonic vocal correction because pitch-synchronous grains may retain the vocal spectral envelope while changing excitation-period spacing. Reliable epoch detection, unvoiced/transient handling, overlap-add normalization, fixed latency and ARM32 cost are the critical risks.

The prototype must remain separate from the MPC callback until it passes deterministic signal tests and vocal listening tests. See [pitch-shifter evaluation](pitch-shifter-evaluation.md) for the rationale, proposed pipeline, test matrix and hardware acceptance gates. A phase vocoder remains a fallback if PSOLA cannot meet quality requirements.

## 11. Open engineering decisions

- Final F0 detector and pitch-mark / epoch detector.
- Whether TD-PSOLA meets quality, latency and ARM32 CPU requirements.
- Formant-preservation implementation and control mapping.
- Numerical latency and CPU acceptance limits, to be set from measurements.
- Exact SDK parameter and state API mapping after the SDK scaffold is generated.


## Current implementation status (supersedes earlier baseline notes)

The earlier module-by-module status above records the design history and contains outdated statements about callback integration. The current code now connects analysis, pitch correction control, streaming PSOLA rendering and latency-aligned mixing through `RealtimeVocalCorrectionEngine`, called by the MPC plugin callback.

- The engine uses linked stereo analysis and independent L/R render paths, preallocated in `prepare()`. The linked mono analysis sample halves each sanitized channel before addition so two large finite same-polarity samples cannot overflow during averaging.
- Dry and corrected audio are aligned to a fixed 2048-sample latency. CI covers impulse timing, multiple block sizes/sample rates, mono routing, in-place buffers, analysis-failure recovery and stereo polarity inversion.
- The dry/wet mix uses a weighted sum rather than forming `corrected - dry` first. Regression tests cover opposite-sign extremes at 0%, 50% and 100% wet, plus same-sign positive and negative maximum finite samples at 50% wet. This prevents avoidable intermediate overflow; final output gain can still overflow and is contained by the engine-level finite-output guard.
- The engine also advances an independent preallocated 2048-sample dry safety line on every callback. If an internal analysis/renderer reset itself fails, the engine latches into a delayed-dry-only emergency mode rather than returning a host-level pass-through block that would drop the declared latency; a successful explicit engine reset clears this mode. If a channel pipeline rejects a block before updating its own delayed-dry scratch, the engine can emit current, correctly aligned dry audio instead of stale scratch data or an undelayed host fallback. This path is covered indirectly by latency/input-sanitization regression tests; deliberately fault-injecting an internal pipeline rejection remains a separate test opportunity.
- Before publishing a rendered block, the engine checks both output channels for finite samples, including the analysis-failure dry-retry branch. If either path produces NaN or infinity, it substitutes the independently advancing delayed-dry block and restarts renderer state at the next block boundary. This is a containment fallback, not a limiter: it preserves timing and prevents non-finite samples reaching the host. Regressions cover both normal rendering and invalid-analysis recovery with a large finite impulse and maximum output gain.
- The dry/wet interpolator uses a weighted sum rather than `dry + wet * (corrected - dry)`. This avoids an avoidable overflow in the difference term for opposite-sign extreme finite samples (including at 0% wet); regressions cover 0%, 50% and 100% wet, a 101-position block-level Mix sweep with opposite-sign extrema, same-sign positive/negative extrema, and both block-level and per-sample wet-envelope paths. Output gain can still legitimately exceed the finite float range for pathological inputs, which remains covered by the engine's delayed-dry containment.
- At ratios within 0.5 cents of unity, the wet contribution is suppressed to preserve already-correct audio exactly.
- PSOLA changes pitch through synthesis-mark spacing. Grains must retain the original source samples; time-scaling each grain would also shift the spectral envelope and formants. The current grain generator uses a cosine window over a bounded source region and overlap-add normalization.
- CI also checks synthetic note correction, vibrato stability, note glides and harmonic balance under active correction. These tests are objective engineering gates, not a substitute for recorded-vocal listening.
- A transport-reset regression queues an impulse, resets the engine before its delayed output can emerge, verifies the old audio is flushed and the absolute sample clock restarts at zero, then confirms a new impulse still emerges at exactly 2048 samples. This guards against stale pre-seek/pre-stop audio leaking into a restarted transport.
- A long-stream regression now processes 1,024 consecutive callbacks at 48 kHz while cycling 64/128/256/512-sample block sizes, moving through four pitch regions and inserting brief unvoiced gaps. It checks finite/bounded stereo output and exact absolute-sample accounting; it is a deterministic stress test, not a substitute for profiling on ARM32 hardware.
- A maximum-block regression also prepares the engine for an 8,192-sample callback at 48 kHz, processes a full block, checks finite stereo output and exact 2,048-sample impulse alignment, and rejects a requested 8,193-sample maximum. This validates the declared buffer boundary but does not measure worst-case callback time.

The current path remains experimental. Formant stability during correction, unvoiced/transient quality on real speech, octave-error recovery, worst-case ARM32 CPU use and actual MPC Live II operation remain release gates. A passing desktop or host-simulator build does not establish hardware readiness.
