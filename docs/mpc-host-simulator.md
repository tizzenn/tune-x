# MPC host simulator workflow (Linux)

TUNE-X uses the official MPC Plugin Builder SDK host simulator as its first host-level validation target. It is a command-line VST2 host that loads the native Linux shared library, exercises the MPC-style lifecycle, renders audio, probes parameters and state, tests in-place processing, and reports non-finite output and timing.

## Arch Linux setup

Requirements: Git, Python 3.9+, and a C++17 compiler. The SDK fetches its Zig toolchain on the first build unless a supported compiler setup is supplied.

```sh
git clone --depth 1 https://github.com/inmusic-software/mpc-plugin-builder-sdk.git
cd mpc-plugin-builder-sdk
mkdir -p plugins
ln -s /path/to/tune-x/plugins/TuneX plugins/TuneX
python3 tools/build.py plugins/TuneX --verbose
```

Replace `/path/to/tune-x` with the local checkout path. The SDK build produces the native Linux plugin, builds the simulator into `.sdk-tools/host_sim`, and performs a parameter dump. It also builds the MPC ARM32 and ARM64 targets. The full simulator test is a separate command, shown below.

To run the simulator manually after a successful native build:

```sh
../.sdk-tools/host_sim plugins/TuneX/build/native/tune-x.so test --seconds 4 --sr 44100 --block 128 --wav /tmp/tune-x-host-test.wav
```

The default native library name is `tune-x.so` from the `TUNE-X` manifest slug. Run the command from the SDK checkout root. The WAV can be opened in any audio editor for listening tests.

## What this proves — and what it does not

A passing host-sim run checks the plugin's VST2 entry point, host lifecycle, parameter access, state round-trip, block-size changes, finite audio output, in-place processing and basic render behavior. It is suitable for catching host-contract mistakes before installing anything on the MPC.

It does **not** emulate the MPC Live II's ARM CPU, touchscreen, Q-Link hardware, audio drivers, real-time scheduling or actual standalone firmware. Desktop timing is only indicative. A successful simulator run is not proof of real-time performance on the MPC Live II.

## Current TUNE-X limitation

The plugin entry point in `plugins/TuneX/src/TuneX.cpp` is still a transparent pass-through scaffold. The PSOLA analysis/rendering components have standalone DSP and end-to-end tests, but they are not yet connected to the plugin's real-time `process()` callback. Therefore, a host-sim PASS at this stage validates the plugin wrapper and host contract — not audible pitch correction.

The dual-delay `StreamingPitchShifter` remains an experimental prototype and is not the production correction path. The intended production path is streaming PSOLA.
