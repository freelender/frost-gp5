# drives

Part of the pedal-inspired model library (Frost DSP, not exact or endorsed emulations).
Model notes, sources, controls, resources and test coverage: [docs/User%20Guide.md](../../docs/User%20Guide.md).

BLUESY, HORSE, BREAK, MOUSE and PLUS provide settled block entries. Knob
checks and coefficient setup run once per block; the scalar entries retain
per-sample parameter updates during smoothing. Both paths share the same
filter and antialiased clipping steps, with no added buffering or latency.
The overlay loader maps both entries from the same drive module.

Reset invalidates the shared knob cache as well as clearing filter history.
Effect state storage survives slot replacement, so identical knob values must
not reuse coefficients belonging to the previous drive model.

`test_effect_library.py` checks block/scalar output and final state across
random block boundaries and control changes, plus drive model replacement
with matching knob values. DSP savings require separate pedal measurement;
the admission cost table stays unchanged until hardware qualification.

The shared germanium ADAA arithmetic keeps small terms explicit rather than
subtracting values near one. This preserves weak-signal decay in HORSE, PLUS
and the other germanium-clipping models without changing their intended curve,
history length or controls. `tests/test_dsp_precision.py` checks that behavior
against an independent antiderivative reference.
