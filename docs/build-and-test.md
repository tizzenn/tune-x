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

The current C++ effect is intentionally a transparent pass-through scaffold. It establishes:
- VST2 effect entry point and manifest.
- Main and Advanced parameter definitions.
- Rotary-knob UI layout and menu controls.
- A global bypass switch.

It does **not** implement pitch detection, pitch correction, formant processing, or the planned preset system. Do not treat this build as a usable vocal tuner.

## 4. Validation sequence

1. Run the SDK build and validator.
2. Resolve all compiler and manifest/UI validation errors.
3. Run the native host simulator and confirm transparent audio pass-through.
4. Check parameter values, state recall, and UI pages.
5. Only after native validation, install on the MPC for a controlled smoke test.

The SDK's third-party plugins run inside the MPC process and can cause audio glitches, freezes, or crashes. Save projects before testing. Remove the plugin folder from the drive if it destabilizes the MPC.

## 5. Hardware prerequisites

- MPC Live II.
- MPC OS 3.10.1 or later.
- Enable Enhancements and External Plugin Support under Preferences → Enhancements (Beta).
- Install the generated plugin folder inside a folder named `VST2 Plugins` on a USB drive, SD card, or supported internal storage location.

Hardware installation and testing must be performed deliberately; a successful desktop build does not prove correct behaviour on the MPC.
