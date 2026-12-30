# MPC hardware knob assignments

TUNE-X declares six physical-knob assignments in `plugin.json` for hosts that
read the MPC Sample Knob FX metadata. The first three are the normal state;
the remaining three are available with SHIFT.

| State | Knob | Parameter index (zero-based) | Control |
|---|---:|---:|---|
| Normal | 1 | 2 | Strength |
| Normal | 2 | 3 | Speed |
| Normal | 3 | 6 | Mix |
| SHIFT | 1 | 4 | Humanize |
| SHIFT | 2 | 7 | Output |
| SHIFT | 3 | 11 | Transition |

The indices are tied to the `TuneX::Params` enum in `src/TuneX.cpp`.
Keep this table and the `plugin.json` mappings synchronized whenever
parameters are inserted, removed, or reordered.

The mapping deliberately avoids Formant and Formant Shift: those controls are
not yet implemented in the audio path. Key, Scale, Mode, and Preset remain
available through the plugin's on-screen controls and Q-Link UI.

This metadata is for the MPC Sample Knob FX mapping described by the MPC Plugin
Builder SDK validator. It does not claim that every MPC model exposes the same
physical-knob workflow; verify the target host's behavior on the actual device.
