# drives2

Four more pedal-inspired drive models (Frost DSP, not exact or endorsed
emulations), built the same way as [drives](../drives/README.md): YELLOW
(SD-1 style), MEGA (MT-2 style), SAW (HM-2 style) and BLAST (FZ-2 style).
Each kernel is its own overlay module; state stays per slot in
FrostEffectState (no workspace). Controls and inspirations:
[Effects list](../../docs/Effects%20list.md). Host tested
(tests/test_drives2.py); the DSP cost in engine/load_budget.h is an estimate
and physical sound/CPU qualification is pending.
