# Factory preset bank

The first factory preset matrix is implemented as provisional parameter snapshots for all three modes:

- Musical: Natural, Tight, Strong, Extreme, Robot.
- Melodic: Natural, Tight, Strong, Extreme, Robot.
- Hard Tune: Natural, Tight, Strong, Extreme, Robot.

The bank supplies Strength, Speed, Humanize, Formant, Mix and Output starting values. Formant is held at its neutral midpoint (50%), Mix at 100%, and Output at 0 dB for every preset until the formant processor and gain staging are validated. These values are engineering defaults, not final sound-design decisions.

The MPC main page exposes Mode and Preset as separate selectors, giving 15 mode/preset combinations. Changing Preset applies the selected snapshot within the current Mode; changing Mode keeps the selected preset name and loads that preset’s values for the new mode. Neither selector changes Key, Scale, Reference or Fine Tune. The plugin updates Strength, Speed and Humanize from the snapshot. Formant, Mix and Output remain independently controlled by their own parameters and processing stages.
