# Factory preset bank

The first factory preset matrix is implemented as provisional parameter snapshots for all three modes:

- Musical: Natural, Tight, Strong, Extreme, Robot.
- Melodic: Natural, Tight, Strong, Extreme, Robot.
- Hard Tune: Natural, Tight, Strong, Extreme, Robot.

The bank supplies Strength, Speed, Humanize, Formant, Mix and Output starting values. Formant is held at its neutral midpoint (50%), Mix at 100%, and Output at 0 dB for every preset until the formant processor and gain staging are validated. These values are engineering defaults, not final sound-design decisions.

Applying a preset changes only Strength, Speed and Humanize in the pitch-correction settings. It does not change Mode, Key, Scale, Reference or Fine Tune. The caller handles Formant, Mix and Output through their own processing stages.
