# Frost Capture Model

The NAM-labelled capture block plays FCM approximations of supported NAM A2
captures. It does not run native NAM. Browser conversion lives in
web/converter/; record packing/validation is mirrored in tools/fcm_bank.py.

| Source | Purpose |
|---|---|
| fcm_effect.* | Runtime block, model selection and transfer integration |
| fcm_iir.* | IIR-based capture model processing |
| fcm.* | Direct-form reference implementation |
| fcm_fast.* | FIR/FFT reference and optimization implementation |

Model records carry their own coefficients and integrity checks. No private
generated model bank belongs in this directory. The built-in fallback and
synthetic test models are distinct from a user's converted capture.

The runtime preserves weak signals in the saturation curve without subtracting
nearly equal floats. Larger-signal shaping, record layout and the 2x
oversampling rate of QUALITY ENHANCED remain unchanged. QUALITY STANDARD
(formerly LITE; `lite` in the code) runs each saturation stage at
1x with first-order antiderivative anti-aliasing (the mean of the curve between
consecutive samples, from its exact antiderivative), using an accurate
exponential; see the comment in `fcm_iir.c`. Offline it leaves less non-harmonic
residual than ENHANCED at about half the cost; sound and pedal timing need separate
validation. Symmetric anti-alias taps use the folded
kernel; non-symmetric records use the full FIR for both interpolation and
reduction. Numerical reference and partition checks live in
`tests/test_dsp_precision.py`; sound and pedal timing need separate validation.

For user workflows see [User Guide](../../docs/User%20Guide.md). For building
and code organization see [Build Firmware](../../docs/Build%20Firmware.md).
