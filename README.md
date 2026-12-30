# TUNE-X

Real-time vocal pitch-correction effect for standalone Akai MPC hardware, starting with the MPC Live II.

> **Project status:** the stereo-linked analysis and streaming-PSOLA engine is connected to the MPC audio callback. The synthetic DSP suite, native/ARM32/ARM64 SDK builds and desktop MPC Host Simulator pass in CI. Pitch shifting remains experimental: the desktop simulator is not an ARM32 performance test, and no real-vocal or MPC Live II listening validation has been completed.

## Goals

- Real-time monophonic vocal pitch correction.
- Strong correction that remains reliable with substantially out-of-tune input.
- Three distinct correction behaviours: **Musical**, **Melodic**, and **Hard Tune**.
- Five starting-point presets within each mode: **Natural**, **Tight**, **Strong**, **Extreme**, and **Robot**.
- Touchscreen controls using rotary knobs, with Q-Link assignments.
- Adjustable key and scale, dry/wet mix, and output level; formant processing is not implemented; reserved Formant and Formant Shift parameters are hidden from the custom UI until the DSP is ready.
- Low latency, predictable CPU use, and stable operation on MPC Live II.

## Target platform

The first hardware target is the **Akai MPC Live II**, a 32-bit ARM device. The official [MPC Plugin Builder SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk) builds the native host-simulator target and ARM32/ARM64 plugin binaries from one C++ codebase.

The SDK requires MPC OS 3.10.1 or later with External Plugin Support enabled.

## User interface principles

- Main page: Mode, Preset, Strength, Speed, Humanize, Mix, Output, Key, Scale, and Bypass.
- Percentage-based parameters use rotary knobs rather than slider bars.
- Advanced page: Detection Profile and Detection fine adjustment, tracking, transition, vibrato, vocal range, reference tuning and fine tuning. Formant controls remain hidden until validated DSP is available.
- The Mode and Preset selectors are implemented independently; selecting a preset applies its starting values without changing Mode.
- The 15 factory combinations update Strength, Speed and Humanize. User preset editing, modified-state tracking and persistent user preset storage are not implemented yet.


### First-insert vocal-chain role

TUNE-X is designed to be the first insert on the vocal track, before EQ, de-essing, compression, saturation, reverb or delay. It performs pitch correction only: unity output by default, no internal dynamics or tonal processing, a phase/time-aligned dry path, and linked stereo analysis when used on a stereo track. Its output must preserve headroom for the downstream chain. See [docs/vocal-chain-position.md](docs/vocal-chain-position.md).

## DSP status

The following modules form the current real-time analysis and correction path. They are connected to the MPC callback, but remain experimental and require ARM32 profiling and real-vocal listening tests.

### Analysis scheduler
- Fixed-size mono ring buffer; no heap allocation.
- Default analysis window: 2048 samples (about 46.4 ms at 44.1 kHz).
- Default hop: 512 samples (about 11.6 ms).
- Emits the first complete window, then one window per hop.
- Copies samples in chronological order across ring wrap.

### YIN detector
- Fixed-capacity scratch arrays; no heap allocation in the estimator.
- Configurable minimum/maximum frequency and threshold.
- Frequency estimate, periodicity, confidence, and voiced/unvoiced result.
- Detection profiles set TUNE-X starting points for the YIN periodicity threshold and the minimum confidence for opening correction; the continuous Detection knob fine-tunes both. Synthetic noisy-voice coverage checks a conservative and permissive profile on a difficult periodic signal.
- Parabolic interpolation around the selected period.
- Range-aware factor-4/factor-2 low-pass decimation when the requested maximum pitch retains at least eight samples per cycle; otherwise full-rate analysis is used.

### Note tracker
- Smooths small pitch movements in log-frequency space; the Tracking control adjusts the response time.
- Tracking adjusts pitch smoothing and large-note transition confirmation (at least two agreeing frames plus 10–30 ms elapsed time), keeping response substantially consistent across host frame sizes.
- Rejects isolated octave jumps and bridges short unvoiced gaps.
- Releases stale pitch state after a bounded unvoiced interval.

### Scale quantizer
- Supports chromatic, major, natural minor, harmonic minor, melodic minor, Dorian, Phrygian, Lydian, Mixolydian, Locrian, major pentatonic, major/minor triads, root-only and custom 12-note masks.
- Applies Key, reference tuning and Fine Tune.
- Returns target frequency and a signed correction offset in cents.

### Correction control
- Cents-domain one-pole smoother.
- Strength scales correction from 0% (none) to 100% (full).
- Speed maps exponentially to response time.
- Musical, Melodic and Hard Tune have distinct provisional response curves; Hard Tune is fastest.
- Humanize independently preserves fast residual pitch movement around the stabilized note; 0% removes it and 100% retains it.
- Vibrato analyses the residual pitch with a fixed-memory autocorrelation detector targeting 3–9 Hz. Its control preserves only the detected periodic component, independently of Humanize; the detector remains provisional and needs recorded-vocal validation. A sustained residual below 2.5 cents for 100 ms expires the history so stopped vibrato is not held for the full analysis ring.
- Positive correction raises pitch; negative correction lowers it.

The correction time ranges and Humanize response are starting points and still need listening tests on real vocal material.

## Tests and CI

Synthetic tests cover:
- YIN estimates at 82.41, 110, 220, 440 and 880 Hz, a missing-fundamental harmonic signal, silence and invalid frame sizes.
- Note tracking through isolated octave glitches, persistent octave transitions and silence.
- Scheduler fill, hop timing, chronological wrap and reset.
- Scale selection, key transposition, custom scales, reference tuning and correction direction.
- Correction smoothing, elapsed-time response across different block durations, Strength, Speed and mode response ordering.
- Timed absolute pitch-mark analysis plus streaming PSOLA scheduling, source history, grain extraction/lookahead, pending-event queue, overlap-add normalization and a block-level renderer coordinator.
- Vibrato detection at multiple analysis frame durations, with rejection of subharmonic aliases, out-of-band modulation, glides and aperiodic noise; controller-level preservation is checked independently of Humanize.
- Experimental formant-envelope analysis/tracking on synthetic resonances, DC-offset and gain-invariance checks, harmonic-phase sweeps and white/colored-noise negative controls; these do not replace recorded-speech validation.
- Delayed-dry/bypass transitions, including a monotonic wet-to-dry bypass fade with the same per-sample envelope path used by the real-time mix stage.

The gating workflow runs the DSP unit tests, the synthetic analysis-to-audio correction test, the stereo-linked real-time engine test, the official SDK native/ARM32/ARM64 builds and the desktop MPC host-simulator check. The host simulator verifies plugin loading, processing, state, parameter changes, in-place operation, silence handling and desktop callback timing; its CPU measurement is not representative of the MPC Live II. The older offline PSOLA prototype tests remain in the repository but are excluded from gating CI because they still have known pitch-accuracy failures. The new real-time wrapper shares pitch/region analysis across stereo channels, renders each channel independently, and declares 2048 samples of latency. Synthetic tests are not real-vocal or hardware validation.

## Development principles

- Audio processing must not allocate memory, perform file I/O, or take blocking locks in the real-time callback.
- Test DSP modules with deterministic synthetic signals before hardware testing.
- Build and validate the native target before installing on hardware.
- Treat the MPC Live II CPU budget as the constraint for all DSP decisions.
- Never claim hardware compatibility until the plugin has been installed and tested on the actual device.

## Requirements

- Linux, macOS, or Windows development host.
- Python 3.9 or newer.
- MPC Plugin Builder SDK.
- MPC Live II running MPC OS 3.10.1 or newer, with Enable Enhancements and External Plugin Support enabled.

See [docs/architecture.md](docs/architecture.md), [docs/pitch-shifter-evaluation.md](docs/pitch-shifter-evaluation.md), [docs/air-vocal-tuner-comparison.md](docs/air-vocal-tuner-comparison.md), [docs/real-vocal-validation-protocol.md](docs/real-vocal-validation-protocol.md) and [docs/build-and-test.md](docs/build-and-test.md).

## Current status

Committed:
- Initial project and DSP architecture documentation.
- MPC VST2 effect manifest and initial UI.
- C++ effect entry point and parameter definitions.
- Stereo-linked real-time vocal correction engine connected to the MPC callback, with separate L/R PSOLA rendering and a 2048-sample declared latency.
- Independent YIN detector with range-aware decimation, note tracker, sample-driven analysis driver, timed feature alignment, correction-region protection, scale quantizer, correction smoother, Detection profiles with a continuous fine-adjustment control, Tracking, and Strength/Speed/Humanize correction-control stage.
- Experimental streaming PSOLA scheduler, history, grain generator, pending queue, overlap-add buffer, latency-aligned block pipeline and synthetic end-to-end analysis-to-audio path.
- Independent Mode/Preset selectors and 15 factory preset combinations.
- Synthetic unit tests and GitHub Actions for DSP tests, real-time wrapper, native/ARM builds and MPC Host Simulator.

Not yet done:
- Production-quality pitch shifting and formant processing; streaming PSOLA is now connected but remains experimental. Its grain generator retains source-rate samples and changes synthesis-mark spacing, but there is no production-integrated spectral-envelope analysis or formant-shift stage. An experimental LPC analyzer and source-time tracker exist as standalone primitives; their provisional 0.10 candidate-confidence floor is covered by periodic-vocal synthetic tests and a white-noise negative control, but not yet by recorded speech.
- Full audible differentiation of modes, formant preservation/shift, and mapping of the remaining Advanced controls (Transition is connected to wet-envelope smoothing; Detection, Tracking, and periodic Vibrato preservation are now connected; Vibrato uses a conservative 3–9 Hz periodicity detector and still needs real-vocal validation).
- Preset editing and persistent user preset storage.
- ARM32 runtime profiling, worst-case callback timing, measured end-to-end latency and real-vocal listening tests.
- Installation and testing on an actual MPC Live II.

The current integration is a development build, not yet a validated or usable production vocal tuner.
