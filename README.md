# TUNE-X

Real-time vocal pitch-correction effect for standalone Akai MPC hardware, starting with the MPC Live II.

> **Project status:** initial plugin scaffold committed. The current effect is a transparent pass-through with parameter/UI scaffolding; pitch correction is not implemented yet.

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

The preset selector and preset storage are planned but not implemented in the current scaffold.

## DSP direction

The processing engine will be kept independent from the MPC plugin wrapper and UI.

Initial investigation areas:
1. Fundamental-frequency estimation and confidence tracking.
2. Note tracking, octave-error rejection, and transition handling.
3. Scale-aware correction with independent Strength and Speed controls.
4. Low-latency pitch shifting and optional formant compensation.

YIN is a candidate for the initial detector, not a final locked decision. Pitch-shifting approaches will be benchmarked for audio quality, latency, and CPU on the ARM32 target before selection.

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
- Main and Advanced UI pages using rotary knobs.
- C++ effect entry point and parameter definitions.
- Transparent pass-through with bypass and output gain.

Not yet done:
- Pitch detection and note tracking.
- Pitch correction and pitch shifting.
- Formant processing.
- Functional mode behaviours and preset loading.
- Automated DSP tests.
- SDK build, validator run, and MPC hardware testing.

The scaffold must not be treated as a usable vocal tuner yet.
