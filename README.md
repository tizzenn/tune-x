# TUNE-X

Real-time vocal pitch-correction effect for standalone Akai MPC hardware, starting with the MPC Live II.

> **Project status:** MPC effect scaffold plus independent pitch-analysis, correction-control and experimental streaming PSOLA DSP. The plugin itself remains a transparent pass-through; none of the new pitch-shifting path is connected to the MPC audio callback.

## Goals

- Real-time monophonic vocal pitch correction.
- Strong correction that remains reliable with substantially out-of-tune input.
- Three distinct correction behaviours: **Musical**, **Melodic**, and **Hard Tune**.
- Five starting-point presets within each mode: **Natural**, **Tight**, **Strong**, **Extreme**, and **Robot**.
- Touchscreen controls using rotary knobs, with Q-Link assignments.
- Adjustable key and scale, formant handling, dry/wet mix, and output level.
- Low latency, predictable CPU use, and stable operation on MPC Live II.

## Target platform

The first hardware target is the **Akai MPC Live II**, a 32-bit ARM device. The official [MPC Plugin Builder SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk) builds the native host-simulator target and ARM32/ARM64 plugin binaries from one C++ codebase.

The SDK requires MPC OS 3.10.1 or later with External Plugin Support enabled.

## User interface principles

- Main page: Mode, Strength, Speed, Humanize, Formant, Mix, Output, Key, Scale, and Bypass.
- Percentage-based parameters use rotary knobs rather than slider bars.
- Advanced page: detection, tracking, transition, vibrato, vocal range, reference tuning, fine tuning, and detailed formant controls.
- Presets will load parameter values without changing the selected Mode.
- Editing a preset will mark it as modified; factory presets will never be overwritten by user presets.

The preset selector and preset storage are planned but not implemented yet.


### First-insert vocal-chain role

TUNE-X is designed to be the first insert on the vocal track, before EQ, de-essing, compression, saturation, reverb or delay. It performs pitch correction only: unity output by default, no internal dynamics or tonal processing, a phase/time-aligned dry path, and linked stereo analysis when used on a stereo track. Its output must preserve headroom for the downstream chain. See [docs/vocal-chain-position.md](docs/vocal-chain-position.md).

## DSP status

The following modules are implemented independently of the MPC audio callback. They are building blocks, not yet a working vocal tuner.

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
- Parabolic interpolation around the selected period.

### Note tracker
- Smooths small pitch movements in log-frequency space.
- Requires three agreeing frames before accepting a large pitch jump.
- Rejects isolated octave jumps and bridges short unvoiced gaps.
- Releases stale pitch state after a bounded unvoiced interval.

### Scale quantizer
- Supports chromatic, major, natural minor, harmonic minor, melodic minor and custom 12-note masks.
- Applies Key, reference tuning and Fine Tune.
- Returns target frequency and a signed correction offset in cents.

### Correction control
- Cents-domain one-pole smoother.
- Strength scales correction from 0% (none) to 100% (full).
- Speed maps exponentially to response time.
- Musical, Melodic and Hard Tune have distinct provisional response curves; Hard Tune is fastest.
- Positive correction raises pitch; negative correction lowers it.

The correction time ranges are starting points and still need listening tests. Humanize has deliberately not been folded into Strength; its final behaviour remains to be designed separately.

## Tests and CI

Synthetic tests cover:
- YIN estimates at 82.41, 110, 220, 440 and 880 Hz, a missing-fundamental harmonic signal, silence and invalid frame sizes.
- Note tracking through isolated octave glitches, persistent octave transitions and silence.
- Scheduler fill, hop timing, chronological wrap and reset.
- Scale selection, key transposition, custom scales, reference tuning and correction direction.
- Correction smoothing, Strength, Speed and mode response ordering.
- Timed absolute pitch-mark analysis plus streaming PSOLA scheduling, source history, grain extraction/lookahead, pending-event queue, overlap-add normalization and a block-level renderer coordinator.

**CI is not currently green.** Completed runs have passed the new timed-mark, streaming scheduler, source-history, grain, pending-queue, overlap-add and block-renderer tests, including a synthetic 200 Hz to 400 Hz streaming pitch-shift check. The workflow currently stops on two correction-region detector assertions (stable-vowel wet level and one-frame consonant release). A separate offline PSOLA 2x-upshift test has also failed in earlier runs. None of these tests is hardware validation.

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

See [docs/architecture.md](docs/architecture.md), [docs/pitch-shifter-evaluation.md](docs/pitch-shifter-evaluation.md) and [docs/build-and-test.md](docs/build-and-test.md).

## Current status

Committed:
- Initial project and DSP architecture documentation.
- MPC VST2 effect manifest and initial UI.
- C++ effect entry point and parameter definitions.
- Transparent pass-through with bypass and output gain.
- Independent YIN detector, note tracker, analysis scheduler, timed pitch-mark analyzer, scale quantizer, correction smoother and Strength/Speed correction-control stage.
- Experimental streaming PSOLA scheduler, history, grain generator, pending queue, overlap-add buffer and block renderer.
- Synthetic unit tests and GitHub Actions for DSP tests plus native/ARM builds.

Not yet done:
- Integration of analysis and correction modules into the audio callback.
- A production-quality pitch-shifting algorithm and formant processing; the current streaming PSOLA renderer is experimental and not integrated.
- Functional mode behaviours, Humanize and preset loading/storage.
- ARM32 runtime profiling, end-to-end latency measurement and real-vocal listening tests.
- Installation and testing on an actual MPC Live II.

The scaffold must not be treated as a usable vocal tuner yet.
