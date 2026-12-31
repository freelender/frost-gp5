# PLATE

Status: **implemented experimental**, stable type ID **123**, 24,000 Hz core inside the 48 kHz chain, mono in,
mono plus STEREO side out.

The PLATE reverb of the synthesis.guru effects rack (sg-fx.js, class `Plate`), written by Shay Shezifi and
contributed to Frost under the MIT license. A figure-of-eight tank in the manner of Jon Dattorro's plate
("Effect Design, Part 1", J. AES 1997): a high-passed (150 Hz) and low-passed (5 kHz) input, a ten-stage
dispersion chain and four input diffusers, then two cross-fed branches, each a slowly modulated allpass, a long
delay, TONE damping and a second allpass. Seven output taps a side make the stereo image.

| Parameter | Range | Default |
| --- | --- | --- |
| DECAY | 0–100: loop gain 0.35 + 0.62 x DECAY^0.6 (as the original), to the power 0.74 for the smaller tank | 60 |
| TONE | 0–100: damping low-pass 1.5–6 kHz | 55 |
| MOD | 0–100: allpass modulation, 25 = the original (0.5 ms), 100 = 4 x | 25 |
| MIX | 0–100: wet up to 1.4 x; dry at unity up to 50, then down to 0 at 100 (the original's law) | 30 |
| PREDELAY | 0–200 ms, the tap glides (50 ms) | 0 |
| TAIL | OFF / ON (handled by the engine) | OFF |

**Memory.** One window of 18,432 int16 words at the start of the delay ring (FROST_ANTDLY_OFF), one pointer.
The original tank (Dattorro's lengths at 29,761 Hz) is scaled to 24,000 Hz and to 74 % so the tank, the
200 ms pre-delay and their margins fit; the line gain is raised to the power 0.74 so the decay time stays the
original's. ANT DELAY's tail (the last 3,656 words) is never read or written (tests/test_antdly.py), so ANT
DELAY, or one DIGI, TAPE or BBD in that room, fits beside PLATE. Words are IEEE half floats of value x 2,048
(effects/reverb/reverb16.h); values under 3e-8 are stored as +0 so a fading tail ends in exact silence. After a
reset the window is cleared in pieces over 1,024 samples, dry only meanwhile.

**Differences from the browser original.** 74 % tank size (above), a 200 ms pre-delay at most (the original's reaches 650 ms); 24 kHz core with Frost's half-band
resampling; fixed LFO rates (0.55 and 0.71 Hz) and a parabolic sine instead of random rates and sin(); a mono
output that is the mean of the two sides. The original's on/off fade and KICK are the engine's or absent.

**Cost.** Pedal, 2026-12-31, over the empty chain: 61,200 to 66,000 cycles a 64-sample block in MONO, 66,800 to
69,300 in STEREO, single blocks up to 72,000. engine/load_costs.h carries 70,000, about 27% of the DSP.

Tests: tests/test_plate.py (registry, block = sample bit for bit in any chunk size, mid = mono output, silence,
decay, pre-delay, bounds, exact silence at the end), tests/test_antdly.py (ANT DELAY's tail untouched).
