# Build and validation workflow

TUNE-X uses the official MPC Plugin Builder SDK. The SDK checkout is separate from this repository; the project itself lives in `plugins/TuneX`.

## Build on Arch Linux

```bash
git clone --depth 1 https://github.com/inmusic-software/mpc-plugin-builder-sdk.git
cd mpc-plugin-builder-sdk
mkdir -p plugins
ln -s /path/to/tune-x/plugins/TuneX plugins/TuneX
python3 tools/build.py plugins/TuneX --verbose
```

Replace `/path/to/tune-x` with the local checkout path. The SDK builds the native Linux library, ARM32 and ARM64 libraries, runs its validator and prepares the host simulator. It compiles only top-level `src/*.cpp` files, so TUNE-X includes small `Dsp*.cpp` translation units that bring the corresponding implementation from `src/dsp/*.cpp` into every SDK target.

The MPC Live II uses the ARM32 library. Keep ARM32 as the performance constraint even when developing on x86-64 Linux.

## Real-time signal path

The MPC effect callback now calls `RealtimeVocalCorrectionEngine`:

```text
Stereo input
  ├─ linked mono analysis (YIN + feature extraction)
  │    └─ note tracking + scale correction + absolute pitch/wet timeline
  ├─ left channel → streaming PSOLA → latency-aligned dry/wet mix
  └─ right channel → streaming PSOLA → latency-aligned dry/wet mix
Stereo output
```

The analysis decision and pitch landmarks are shared between channels; each channel has independent source history, grain rendering, overlap-add and dry-delay state. A fixed 2048-sample latency is declared in the plugin metadata and used to align the dry and wet paths. The analysis and rendering buffers are allocated/configured in `prepare()`; the callback itself performs no dynamic allocation, file access, logging or blocking locks.

The engine currently supports 8–48 kHz and block sizes up to 8192 samples. The fixed 2048-sample latency covers the configured 60 Hz lower vocal bound and PSOLA source lookahead within that sample-rate range. Unsupported sample rates or block sizes fall back to unprocessed input. The current callback maps Strength, Speed, Humanize, Vibrato, Mode, Key, Scale, Vocal Range, Detection, Tracking, Reference, Fine Tune, Mix, Output and Bypass. Vibrato preservation is experimental: a fixed-memory periodicity detector targets 3–9 Hz modulation in the raw-versus-tracked pitch residual. Detection and Tracking are connected to the analysis and note-tracking stages. Transition controls final wet-mix smoothing. Formant and Formant Shift remain UI-only; no dedicated spectral-envelope preservation or formant-shift stage is implemented.

## Validation sequence

1. Run the independent DSP unit tests.
2. Run the stereo-linked real-time engine test, which drives synthetic stereo audio through analysis, pitch correction, streaming PSOLA and dry/wet alignment.
3. Build and validate native, ARM32 and ARM64 SDK targets.
4. Run the official MPC host simulator and inspect its rendered WAV.
5. Profile worst-case callback time and memory on ARM32.
6. Listen to real vocal material and test consonants, glides, vibrato, large corrections, silence and stereo phase differences.
7. Only then install on an actual MPC Live II for a controlled smoke test.

The older offline PSOLA prototype test is retained as a non-blocking diagnostic. It still has known pitch-accuracy failures and is not the production streaming path. The streaming PSOLA renderer and full analysis-to-audio path have separate gating synthetic tests.

## Host simulator limitations

The official host simulator checks the plugin's VST2 entry point, lifecycle, parameter/state handling, block-size changes, finite audio output and basic rendering. It does not emulate the MPC Live II's ARM CPU, audio driver, touchscreen, Q-Link hardware, real-time scheduling or standalone firmware. A successful host-simulator test is not a hardware compatibility or real-time performance guarantee.

## Hardware prerequisites

- MPC Live II.
- MPC OS 3.10.1 or later.
- Enable Enhancements and External Plugin Support under Preferences → Enhancements (Beta).
- Install the generated plugin folder inside a folder named `VST2 Plugins` on USB, SD card or supported internal storage.

Third-party plugins run inside the MPC process and can cause audio glitches, freezes or crashes. Save projects before testing. Do not install a development build on the MPC until the native and ARM32 checks are clean and the user explicitly authorizes hardware testing.
