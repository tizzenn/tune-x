# Pitch-shifter evaluation: TD-PSOLA candidate

**Status:** experimental streaming PSOLA path is connected to the plugin callback and is under deterministic testing. It is not production-approved; real-voice listening and MPC Live II hardware validation remain mandatory.

## Decision

Prototype time-domain pitch-synchronous overlap-add (TD-PSOLA) before attempting a phase vocoder or a dual-delay-line shifter.

The first target is a monophonic lead vocal. TD-PSOLA is a reasonable first candidate because it can change the spacing of vocal excitation periods while reusing short, pitch-synchronous waveform segments. The current grain generator copies source samples at their original sample rate; it changes pitch through synthesis-mark spacing rather than resampling each grain. This avoids the direct formant shift caused by ordinary resampling.

This is a testable engineering choice, not a claim that the current implementation preserves formants or sounds transparent. Repeated-grain selection, pitch-mark error, windowing and overlap-add can still alter the spectral envelope. Formant stability must be measured over actual pitch movement and then judged with recorded-vocal listening tests.

## Why not the other candidates first?

### Phase vocoder

A phase vocoder offers flexible pitch and time manipulation, but a useful implementation needs windowing, FFT/IFFT, phase propagation and transient management. Window sizes and overlap can introduce algorithmic latency, and phase smearing can damage consonants and vocal attacks. It remains a fallback if PSOLA cannot meet the quality requirements.

### Dual delay-line / modulated-delay shifter

This is comparatively inexpensive and can be useful for effects, but delay modulation and crossfades can create combing, transient smearing and audible modulation. It is not the preferred foundation for transparent, strong monophonic correction.

### Simple resampling

Changing playback rate changes pitch and duration together and shifts formants. It is not suitable as the main correction engine.

## Proposed prototype pipeline

Keep the prototype independent of the MPC SDK and audio callback until it passes deterministic tests.

1. **Input conditioning**
   - Read mono float samples.
   - Remove DC only if tests show it is beneficial.
   - Keep the original dry signal available for unvoiced regions and transients.

2. **Pitch-period / epoch analysis**
   - Use the existing F0 estimate as a period prior, not as the only source of pitch marks.
   - Derive candidate epochs from waveform periodicity and local excitation peaks.
   - Reject implausible marks and mark low-confidence regions as unvoiced.
   - Avoid assuming that a simple positive-going zero crossing is a reliable glottal epoch.

3. **Synchronous grain extraction**
   - Extract fixed-capacity, pitch-synchronous grains around accepted source epochs.
   - Use a smooth analysis window and preallocated storage.
   - Never allocate or resize memory in processing.

4. **Synthesis scheduling**
   - Generate synthesis epochs at the corrected target period.
   - Select source grains in temporal order, preserving the original vocal evolution.
   - Overlap-add with explicit window normalization to avoid level pumping.
   - Bound all searches and loops.

5. **Unvoiced / transient path**
   - Do not force periodic PSOLA onto breaths, fricatives and unvoiced consonants.
   - Blend or pass through the original signal when voicing confidence is insufficient.
   - Test plosives and consonant-to-vowel transitions separately.

6. **Output alignment**
   - Keep a fixed, documented latency.
   - Align dry and wet paths before Mix.
   - Make bypass behaviour deterministic and avoid a timing jump when bypass changes.

## Prototype constraints

- Fixed maximum buffer sizes and preallocated state.
- No heap allocation, file access, logging or blocking locks in the audio callback.
- No unbounded loops or data-dependent work without a strict upper bound.
- Handle invalid, missing and out-of-range pitch estimates safely.
- Do not silently clamp a bad pitch-mark sequence into audible output; fall back to dry audio.
- Keep pitch analysis/control, PSOLA rendering and latency-aligned mixing in separate bounded modules; the real-time engine coordinates them in the plugin callback.

## Test plan and acceptance gates

### Deterministic signal tests

1. Sine waves at 82.4, 110, 220, 440 and 880 Hz.
2. Harmonic-rich periodic signals with a weak or missing fundamental.
3. Slow and fast pitch glides.
4. Abrupt note changes and large correction intervals.
5. Vibrato with different rates and depths.
6. Silence, low-level noise and unvoiced noise bursts.
7. Impulse and short transient signals.
8. Alternating voiced and unvoiced segments.

Measure output F0, pitch error in cents, amplitude continuity, latency and CPU time. A sine-only pass is necessary but not sufficient.

### Vocal listening tests

Use dry, consented test recordings covering:
- sustained vowels;
- plosives and fricatives;
- breathy and creaky phonation;
- fast syllables;
- large upward and downward corrections;
- note transitions with vibrato.

Listen for buzz, clicks, phasiness, doubled pulses, consonant smearing, pumping and unstable formants.

### Hardware gate

Do not claim production readiness or verified MPC Live II compatibility until:
- native tests pass;
- ARM32 build and SDK validation pass;
- worst-case processing time is measured at supported block sizes;
- fixed latency is measured end-to-end;
- memory use remains bounded during long runs;
- the plugin is tested on an actual MPC Live II.

The ARM32 budget is the deciding constraint. Native desktop timing is not evidence of acceptable MPC performance.

## Open questions

- Best epoch detector for the expected vocal range.
- Whether epoch detection can be made robust enough without excessive lookahead.
- Grain length and window shape.
- Maximum supported correction interval before quality degrades.
- How to handle octave errors and rapid note transitions.
- Whether a hybrid PSOLA / dry-transient path is needed.
- Measured CPU and latency on the MPC Live II.

## Detection and tracking controls

The main-page Detection control now adjusts the YIN periodicity threshold and the minimum confidence required before opening the corrected region. Lower settings are more conservative; higher settings accept less strongly periodic frames, so the control must be tuned against breathy and noisy vocals.

The advanced Tracking control adjusts how quickly the note tracker follows pitch motion and how many agreeing analysis frames are required before accepting a large note jump. Lower settings respond faster; higher settings reject isolated octave errors more strongly but can delay genuine large note transitions. These controls affect analysis decisions only; they do not change the selected scale or target note.

Both controls are bounded to 0–100 and use fixed state. The settings are still provisional and require real-voice evaluation before release.

## Current implementation status

The following path is now connected to the plugin's real-time processing callback:

- Stereo-linked pitch and correction-region analysis; each output channel has its own PSOLA render history.
- Streaming pitch-mark scheduling selects the nearest source epoch for each synthesis epoch; fixed source history, non-resampled windowed grains, bounded pending-grain scheduling and normalized overlap-add.
- A fixed 2048-sample latency shared by dry and corrected paths. Tests cover impulse alignment at multiple block sizes and sample rates, plus mono and in-place buffer routing.
- Invalid analysis has a delayed-dry recovery path; unvoiced/low-confidence regions use the dry contribution rather than forcing PSOLA.
- At pitch ratios within 0.5 cents of unity, the wet contribution is suppressed so an already-in-tune waveform is not needlessly rewritten.

The CI suite currently exercises synthetic 210 Hz to 220 Hz correction, stereo-linked decisions, polarity-inverted stereo, vibrato stability, continuous note glides, latency alignment and unity-ratio transparency. These are deterministic engineering checks, not proof of natural-sounding vocal quality.

A new active-correction timbre check measures the second- and third-harmonic balance after shifting a harmonic-rich 210 Hz source toward 220 Hz. Its thresholds are intentionally broad enough to catch severe spectral-envelope damage without pretending to define subjective vocal quality. CI must establish whether the current renderer passes; do not weaken thresholds just to obtain a green build.

## Synthetic spectral-envelope regression result

The current deterministic regression uses a harmonic-rich 210 Hz voiced signal with three broad synthetic resonances, corrected toward A (220 Hz). The latest passing run measured F0 at 220.8 Hz and estimated source/output envelope peaks at F1 715.5/743.0 Hz, F2 1189.0/1103.8 Hz and F3 2599.8/2571.8 Hz. This catches gross envelope displacement, but the F2 estimate moves by about 85 Hz and is close to the current 90 Hz tolerance.

The estimator samples amplitudes at harmonics and interpolates the peak; it is not an LPC or continuous spectral-envelope estimator. These figures are therefore a narrow regression signal, not proof of formant preservation. A real-vocal corpus and a stronger envelope estimator are still required before selecting or claiming a formant-preservation algorithm.

## Known gaps and release gates

- Formant preservation under real pitch movement is not yet demonstrated. The current grain generator copies source-rate samples into pitch-synchronous windows and changes synthesis-mark spacing; it does not yet estimate, track or warp a vocal spectral envelope. Harmonic-balance checks on synthetic periodic signals are only an early regression guard, not a formant test.
- Real speech has not yet been validated. Consonants, breaths, plosives, creaky voice, octave errors, overlapping voices and rapid transitions still need recorded-vocal tests.
- The 0.5-cent unity bypass is a transparent-signal safeguard, not a substitute for a high-quality shifter.
- Worst-case CPU time, memory use over long sessions and ARM32 headroom still need measurement on representative hardware.
- The official MPC SDK build and host simulator are useful integration checks, but they do not replace testing on an actual MPC Live II.
- The plugin must not be described as production-ready until native DSP tests, SDK/ARM32 builds, host simulation, real-vocal listening and hardware validation all pass.
