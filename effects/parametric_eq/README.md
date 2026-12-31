# 3-Band Parametric EQ (PEQ-3)

Three serial bands at 48 kHz, with ten controls:

| Index | Control |
|---|---|
| 0 | SHELVES (0–3) |
| 1, 2, 3 | Band 1 Q / Shelf, Frequency, Gain |
| 4, 5, 6 | Band 2 Q / Shelf, Frequency, Gain |
| 7, 8, 9 | Band 3 Q / Shelf, Frequency, Gain |

SHELVES selects Bell/Bell/Bell (0), Shelf/Bell/Bell (1),
Shelf/Bell/Shelf (2), or Shelf/Shelf/Shelf (3). Each shelf independently
selects LOW or HIGH with its Shelf control. Shelves use a fixed smooth
Q of 1/sqrt(2); bells have adjustable Q 0.25–10. Gain is -18 to +18 dB,
with reciprocal boost and cut. A band's 0 dB setting is flat; there is no
separate Off type. All three bands share the 20–18000 Hz frequency range.
Defaults are zero gain, Q 0.71 and 250 / 1000 / 4000 Hz, with SHELVES 0.

The dual control stores integer Q hundredths (25–1000) for a bell, or
0=LOW / 1=HIGH for a shelf. Its canonical metadata range is 0–1000 with
scale 1. The pedal and website display the contextual Q or Shelf.
Activating the last shelf in PEQ-2 or PEQ-3 selects HIGH when the control
still holds Q. Other newly activated shelves default to LOW. An explicit
LOW or HIGH is reused, and loading a preset uses its stored values. Changing
a shelf back to a bell uses Q 0.71 until edited if its Q was replaced by a
shelf shape. Other controls retain their values when SHELVES changes.
Frequency is stored in Hz; gain is a DSP float in dB (human integer tenths).
PEQ-3 is effect 117 in the 48 kHz catalog. PEQ-1, PEQ-2, the two new graphic
EQs and LHSHELF occupy the other new IDs. The upstream effect IDs are
retained. Presets from the older development branch use different EQ IDs
and need to be recreated.

The pedal and browser show frequencies below 1,000 Hz in Hz and higher
frequencies in kHz with two decimal places. Frequency adjusts in 10 Hz steps
and gain in 0.1 dB steps. The browser graph shows all three bands,
including their combined response. Drag a numbered point for frequency/gain;
scroll for Q on a bell or Shelf (Low/High) on a shelf. Arrow keys adjust
frequency/gain; Alt+Up/Down adjusts Q or Shelf. Home restores 0 dB.
Shift changes the adjustment size. Bypass displays the configured response.
Device writes during a drag are paced at 5 Hz; local redraws at 20 fps.

The standalone TPT implementation uses no allocation, external workspace,
lookahead or added buffering. All three band histories and coefficient
caches occupy 148 bytes, fitting the unchanged 152-byte pedal / 160-byte
host slot state. Coefficients and denormal
cleanup follow a 32-sample clock, independent of callback sizes. Shape
changes clear that band's history and can cause an audible discontinuity.
Sample and block processing are bit-identical. The PEQ and fixed graphic entry points share a single DSP overlay.

Tests cover response, shelves mapping, neutral bands, live controls,
instance isolation, bypass, all ten stored parameters, controller editing,
and browser graph interactions. Admission cost is an ARM emulator estimate;
physical pedal timing and listening qualification are still required.
