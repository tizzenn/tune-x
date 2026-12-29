# Build and validation workflow

TUNE-X uses the official MPC Plugin Builder SDK. The repository contains the plugin project under `plugins/TuneX`; the SDK itself is a separate checkout.

## 1. Get the SDK

```bash
git clone https://github.com/inmusic-software/mpc-plugin-builder-sdk.git
```

## 2. Build the TUNE-X scaffold

From the SDK checkout, make the TUNE-X project available under the SDK's `plugins/` directory (for example, as a sibling checkout or a symlink named `TuneX`), then run:

```bash
python3 tools/build.py plugins/TuneX --verbose
```

The first build downloads the Zig cross-compiler if it is not already available. The SDK builds a native host-simulator target and the ARM32/ARM64 plugin libraries, generates the MPC plugin folder, and runs its validator.

The MPC Live II uses the ARM32 library. Keep the ARM32 build as the performance constraint even if development is also tested on a desktop or a newer 64-bit MPC.

## 3. What the current scaffold does

The current C++ effect remains an intentionally transparent pass-through scaffold. It establishes:
- VST2 effect entry point and manifest.
- Main and Advanced parameter definitions.
- Rotary-knob UI layout and menu controls.
- A global bypass switch and output gain.

Independent DSP modules now exist for YIN pitch estimation, temporal note tracking, fixed-size analysis scheduling, scale quantization, cents-domain correction smoothing, and Strength/Speed correction control. Their synthetic tests run in CI.

These modules are **not connected to the plugin's audio callback**. The plugin does not yet shift audio pitch, preserve formants, or load presets. Do not treat this build as a usable vocal tuner.

## 4. Validation sequence

1. Run the DSP unit tests.
2. Run the SDK build and validator for native, ARM32 and ARM64.
3. Resolve all compiler and manifest/UI validation errors.
4. Run the native host simulator and confirm transparent audio pass-through.
5. Check parameter values, state recall, and UI pages.
6. Profile the detector and correction pipeline on ARM32 before callback integration.
7. Only after native validation and real-time profiling, install on the MPC for a controlled smoke test.

The current GitHub Actions workflow has passed the DSP test step and SDK build/validator for native, ARM32 and ARM64. This is a build result, not a hardware test or a real-time performance measurement.

The SDK's third-party plugins run inside the MPC process and can cause audio glitches, freezes, or crashes. Save projects before testing. Remove the plugin folder from the drive if it destabilizes the MPC.

## 5. Hardware prerequisites

- MPC Live II.
- MPC OS 3.10.1 or later.
- Enable Enhancements and External Plugin Support under Preferences → Enhancements (Beta).
- Install the generated plugin folder inside a folder named `VST2 Plugins` on a USB drive, SD card, or supported internal storage location.

Hardware installation and testing must be performed deliberately; a successful desktop build does not prove correct behaviour on the MPC.
