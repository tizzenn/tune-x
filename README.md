# TUNE-X

Real-time vocal pitch-correction effect for standalone Akai MPC hardware, starting with the MPC Live II.

> **Project status:** design and initial implementation setup. No audio-processing engine has been validated on hardware yet.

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

The project will use the official [MPC Plugin Builder SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk). The SDK builds the native host-simulator target and the ARM plugin binaries from one C++ codebase.

## User interface principles

- Main page: Mode, Preset, Strength, Speed, Humanize, Formant, Mix, Output, Key, and Scale.
- Percentage-based parameters use rotary knobs rather than slider bars.
- Advanced page: detection, tracking, transition, vibrato, vocal range, reference tuning, fine tuning, and detailed formant controls.
- Presets load parameter values without changing the selected Mode.
- Editing a preset marks it as modified; factory presets are never overwritten by user presets.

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

See [docs/architecture.md](docs/architecture.md) for the initial technical design.

## Current status

The repository starts with project documentation. DSP implementation, automated tests, native builds, ARM builds, and MPC hardware validation are still pending.
