# TUNE-X

Real-time vocal pitch-correction effect for standalone Akai MPC hardware, starting with the MPC Live II.

> **Project status:** MPC effect scaffold plus standalone pitch-detection and note-tracking prototypes. The plugin itself is still a transparent pass-through; pitch correction is not implemented or validated on MPC hardware.

## Goals

- Real-time monophonic vocal pitch correction.
- Strong correction that remains reliable with substantially out-of-tune input.
- Three distinct correction behaviours: **Musical**, **Melodic**, and **Hard Tune**.
- Five starting-point presets within each mode: **Natural**, **Tight**, **Strong**, **Extreme**, and **Robot**.
- Touchscreen controls using rotary knobs, with Q-Link assignments.
- Adjustable key and scale, formant handling, dry/wet mix, and output level.
- Low latency, predictable CPU use, and stable operation on MPC Live II.

## Target platform

The first hardware target is the **Akai MPC Live II**, a 32-bit ARM device. The official MPC Plugin Builder SDK supports it and requires MPC OS 3.10.1 or later with External Plugin Support enabled.

The project uses the official [MPC Plugin Builder SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk). The SDK builds the native host-simulator target and ARM plugin binaries from one C++ codebase.

## User interface principles

- Main page: Mode, Strength, Speed, Humanize, Formant, Mix, Output, Key, Scale, and Bypass.
- Percentage-based parameters use rotary knobs rather than slider bars.
- Advanced page: detection, tracking, transition, vibrato, vocal range, reference tuning, fine tuning, and detailed formant controls.
- Presets will load parameter values without changing the selected Mode.
- Editing a preset will mark it as modified; factory presets will never be overwritten by user presets.

The preset selector and preset storage are planned but not implemented yet.

## DSP status

Two standalone DSP prototypes are committed:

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

Synthetic tests cover 82.41, 110, 220, 440 and 880 Hz, a missing-fundamental harmonic signal, silence, undersized frames, isolated octave glitches, persistent octave transitions, and silence release.

Both test programs have passed local Linux compilation and execution. GitHub Actions also completed the DSP unit-test step successfully in run 12. The full MPC SDK build and validator step is still running / not yet confirmed.

Neither DSP module is connected to the plugin's audio callback. Frame scheduling, performance profiling, real-vocal testing, and ARM32 measurements remain outstanding.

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

See [docs/architecture.md](docs/architecture.md) and [docs/build-and-test.md](docs/build-and-test.md).

## Current status

Committed:
- Initial project and DSP architecture documentation.
- MPC VST2 effect manifest.
- Main and Advanced UI pages using the SDK's rotary knobs and switches.
- C++ effect entry point and parameter definitions.
- Transparent pass-through with bypass and output gain.
- Standalone YIN detector and note tracker with synthetic tests.
- GitHub Actions workflow for DSP tests and SDK native/ARM builds.

Not yet done:
- Scale-aware correction engine.
- Pitch shifting and formant processing.
- Functional mode behaviours and preset loading.
- Integration of the detector/tracker into the audio callback.
- Confirmed successful SDK build, validator run, and MPC hardware testing.

The scaffold must not be treated as a usable vocal tuner yet.
