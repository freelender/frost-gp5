#ifndef FROST_CONTROL_CATALOG_H
#define FROST_CONTROL_CATALOG_H
#include "metadata.h"
#include "human_controls.h"
#include "library.h"
/* Shared UI catalog. Each parameter array has exactly count entries. */
typedef struct {
    const char *short_name;
    const char *name;
    unsigned count;
    const FrostControlParameter *p;
    const FrostParameter *dsp;
} FrostControlEffect;
static const FrostControlEffect frost_control_effects[FROST_EFFECTS] = {
    {FROST_GAIN_NAME,
     FROST_GAIN_TITLE,
     FROST_GAIN_PARAMETER_COUNT,
     (const FrostControlParameter[])FROST_HUMAN_GAIN,
     (const FrostParameter[]){FROST_GAIN_PARAMETERS(FROST_PARAMETER_DSP)}},
    {FROST_GATE_NAME,
     FROST_GATE_TITLE,
     FROST_GATE_PARAMETER_COUNT,
     (const FrostControlParameter[])FROST_HUMAN_GATE,
     (const FrostParameter[]){FROST_GATE_PARAMETERS(FROST_PARAMETER_DSP)}},
    {FROST_EQ_NAME,
     FROST_EQ_TITLE,
     FROST_EQ_PARAMETER_COUNT,
     (const FrostControlParameter[])FROST_HUMAN_EQ,
     (const FrostParameter[]){FROST_EQ_PARAMETERS(FROST_PARAMETER_DSP)}},
    {FROST_IR_NAME,
     FROST_IR_TITLE,
     FROST_IR_PARAMETER_COUNT,
     (const FrostControlParameter[])FROST_HUMAN_IR,
     (const FrostParameter[]){FROST_IR_PARAMETERS(FROST_PARAMETER_DSP)}},
    {FROST_OVERDRIVE_NAME,
     FROST_OVERDRIVE_TITLE,
     FROST_OVERDRIVE_PARAMETER_COUNT,
     (const FrostControlParameter[])FROST_HUMAN_OVERDRIVE,
     (const FrostParameter[]){FROST_OVERDRIVE_PARAMETERS(FROST_PARAMETER_DSP)}},
    {FROST_DELAY_NAME,
     FROST_DELAY_TITLE,
     FROST_DELAY_PARAMETER_COUNT,
     (const FrostControlParameter[])FROST_HUMAN_DELAY,
     (const FrostParameter[]){FROST_DELAY_PARAMETERS(FROST_PARAMETER_DSP)}},
    {FROST_CHORUS_NAME,
     FROST_CHORUS_TITLE,
     FROST_CHORUS_PARAMETER_COUNT,
     (const FrostControlParameter[])FROST_HUMAN_CHORUS,
     (const FrostParameter[]){FROST_CHORUS_PARAMETERS(FROST_PARAMETER_DSP)}},
    {FROST_FLANGER_NAME,
     FROST_FLANGER_TITLE,
     FROST_FLANGER_PARAMETER_COUNT,
     (const FrostControlParameter[])FROST_HUMAN_FLANGER,
     (const FrostParameter[]){FROST_FLANGER_PARAMETERS(FROST_PARAMETER_DSP)}},
    {FROST_REVERB_NAME,
     FROST_REVERB_TITLE,
     FROST_REVERB_PARAMETER_COUNT,
     (const FrostControlParameter[])FROST_HUMAN_REVERB,
     (const FrostParameter[]){FROST_REVERB_PARAMETERS(FROST_PARAMETER_DSP)}},
#define FROST_LIB_CONTROL_ENTRY(id, short_name, title, LIST, category)                             \
    {short_name,                                                                                   \
     title,                                                                                        \
     FROST_LIB_COUNT(LIST),                                                                        \
     (const FrostControlParameter[]){LIST(FROST_LIB_CONTROL)},                                     \
     (const FrostParameter[]){LIST(FROST_LIB_DSP)}},
    FROST_LIBRARY_MODELS(FROST_LIB_CONTROL_ENTRY)
#undef FROST_LIB_CONTROL_ENTRY
};
static const FrostControlEffect frost_empty_control = {"EMPTY", "EMPTY SLOT", 0, 0, 0};
#define FROST_ANTDLY_RANGE "40 .. 150 MS, AFTER SHIMMER TOO"
static inline const FrostControlEffect *frost_control_find(unsigned type)
{
    return type < FROST_EFFECTS  ? &frost_control_effects[type]
           : type == FROST_EMPTY ? &frost_empty_control
                                 : 0;
}
/* Category-then-model picker order. Original generic types stay selectable
 * (listed last in their category) so existing presets/routes keep working. */
static const unsigned char frost_picker_types[] = {
    FROST_TS,      FROST_BD2,          FROST_KLON,      FROST_BLUESBREAKER, FROST_OCD,
    FROST_SD1,     FROST_TIMMY,        FROST_OVERDRIVE, FROST_TREBLE_BOOST, FROST_TAPESAT,
    FROST_BASSDRV, FROST_DS1,          FROST_RAT,       FROST_DISTPLUS,     FROST_MT2,
    FROST_HM2,     FROST_VINTAGE_FUZZ, FROST_MUFF,      FROST_FZ2,          FROST_CRUSHER,
    FROST_CLIPPER, FROST_OCTAVIA,      FROST_FRACTURE,  FROST_DD3,          FROST_DM2,
    FROST_DELAY,   FROST_TAPE,         FROST_PINGPONG,  FROST_DUALECHO,     FROST_PITCHDLY,
    FROST_ANTDLY,  FROST_GRAIN,        FROST_PLATE,     FROST_RV6,          FROST_SPRING,
    FROST_REVERB,  FROST_SHIMMER,      FROST_FREEZE,    FROST_PAD,          FROST_REVERSE,
    FROST_LOFI,    FROST_VERBITY2,     FROST_DUCKVERB,  FROST_CLEARCOAT,    FROST_PHASE90,
    FROST_CE2,     FROST_MISTRESS,     FROST_M117,      FROST_UNIVIBE,      FROST_VB2,
    FROST_TR2,     FROST_HARMTREM,     FROST_ROTARY,    FROST_RINGMOD,      FROST_CHORUS,
    FROST_FLANGER, FROST_AUTOWAH,      FROST_BASSWAH,   FROST_WAH,          FROST_FOXX,
    FROST_DOUBLER, FROST_SLICER,       FROST_AUTOPAN,   FROST_STUTTER,      FROST_TAPESTOP,
    FROST_GLITCH,  FROST_RICOCHET,     FROST_FILTRAMP,  FROST_FORMANT,      FROST_STEPS,
    FROST_HAVOC,   FROST_ENSEMBLE,     FROST_FLUTTER,   FROST_DYNACOMP,     FROST_COMPPLUS,
    FROST_NS2,     FROST_NS1X,         FROST_MULTIBAND, FROST_SWELL,        FROST_OPTO,
    FROST_DEESS,   FROST_EXCITER,      FROST_POINT,     FROST_GATELOPE,     FROST_POWERSAG,
    FROST_GAIN,    FROST_GATE,         FROST_IR,        FROST_EMPTY,        FROST_ACOUSTIC,
    FROST_LINESEL, FROST_RAINSEL,      FROST_SPLIT,     FROST_DELUXE,       FROST_TWIN,
    FROST_AC30,    FROST_JC120,        FROST_JCM800,    FROST_RECTIFIER,    FROST_5150,
    FROST_SL100,   FROST_BASSAMP,      FROST_NAM,       FROST_DROP,         FROST_POG,
    FROST_BASS,    FROST_SUBOCT,       FROST_FREQOUT,   FROST_NASTY,        FROST_SYNTH,
    FROST_WHAMMY,  FROST_HARMNY,       FROST_HLPF,      FROST_LH_SHELF,     FROST_EQ,
    FROST_GE5,     FROST_GE7,          FROST_BASSEQ,    FROST_GE9,          FROST_PEQ1,
    FROST_PEQ2,    FROST_PARAMETRIC_EQ};
static const unsigned char frost_picker_start[FROST_CATEGORIES + 1] = {
    0, 11, 23, 32, 44, 73, 85, 93, 103, 112, 122};
static const char *const frost_category_names[FROST_CATEGORIES] = {"OVERDRIVE",
                                                                   "DISTORTION",
                                                                   "DELAY",
                                                                   "REVERB",
                                                                   "MODULATION",
                                                                   "DYNAMICS",
                                                                   "UTILITY / CAB",
                                                                   "AMP / CAPTURE",
                                                                   "PITCH",
                                                                   "EQ"};
/* RGB888 of the generated website catalog: the same colours as the pedal's screen (frost_screen_rgb
 * in firmware/controller/slot_editor.h), so a block has one colour on the pedal and on the website.
 */
static const unsigned long frost_category_rgb[FROST_CATEGORIES] = {0xFFAE1F,
                                                                   0xFF6A2B,
                                                                   0x1FD6C2,
                                                                   0x9C7BFF,
                                                                   0xF25CCB,
                                                                   0x3D8EFF,
                                                                   0xA9B6CC,
                                                                   0xFF4545,
                                                                   0xB8DC2E,
                                                                   0x52a9ecu};
/* UI mapping only. DSP floats retain their original precise values until an
 * actual knob edit; displaying or bypassing must never quantize a snapshot. */
static inline float frost_control_to_dsp(unsigned type, unsigned p, int knob)
{
    const FrostControlEffect *d = frost_control_find(type);
    const FrostControlParameter *c;
    float t;
    float value;
    if (!d || p >= d->count) {
        return 0.0f;
    }
    c = &d->p[p];
    if (knob < c->minimum) {
        knob = c->minimum;
    }
    if (knob > c->maximum) {
        knob = c->maximum;
    }
    /* Appended models store human units directly: exact, invertible. */
    if (type >= FROST_LEGACY_EFFECTS) {
        return (float)knob / (float)c->scale;
    }
    if (type == FROST_GATE) {
        return frost_gate_knob[knob];
    }
    if (type == FROST_EQ && p > 0u) {
        return p == 1u ? (float)knob * 0.1f : frost_eq_knob_gain(knob);
    }
    if (type == FROST_DELAY && p == 0) {
        return (float)knob;
    }
    if (type == FROST_IR && p) {
        return (float)knob; /* LOW/HIGH CUT: Hz */
    }
    if ((type == FROST_CHORUS || type == FROST_FLANGER) && p == 0) {
        return (float)knob / 100.0f;
    }
    t = (float)(knob - c->minimum) / (float)(c->maximum - c->minimum);
    if (type == FROST_REVERB && p == 1) {
        t = 1.0f - t; /* tone clockwise = brighter */
    }
    value = d->dsp[p].minimum + t * (d->dsp[p].maximum - d->dsp[p].minimum);
    if (value < d->dsp[p].minimum) {
        value = d->dsp[p].minimum;
    }
    if (value > d->dsp[p].maximum) {
        value = d->dsp[p].maximum;
    }
    return value;
}
static inline int frost_control_from_dsp(unsigned type, unsigned p, float value)
{
    const FrostControlEffect *d = frost_control_find(type);
    const FrostControlParameter *c;
    float t;
    float x;
    if (!d || p >= d->count) {
        return 0;
    }
    c = &d->p[p];
    if (type == FROST_GATE) {
        return frost_human_gate_value(value);
    }
    if (type == FROST_EQ && p >= 2u) {
        return frost_eq_gain_knob(value);
    }
    /* HIGH CUT stored as 0 (older presets) or below 1 kHz is off: show 20000. */
    if (type == FROST_IR && p == 2 && !(value >= 1000.0f)) {
        return c->maximum;
    }
    if (type >= FROST_LEGACY_EFFECTS || (type == FROST_IR && p)) {
        x = value * (float)c->scale;
        if (!(x > c->minimum)) {
            return c->minimum;
        }
        if (x >= c->maximum) {
            return c->maximum;
        }
        return (int)(x >= 0.0f ? x + .5f : x - .5f);
    }
    t = (value - d->dsp[p].minimum) / (d->dsp[p].maximum - d->dsp[p].minimum);
    if (type == FROST_REVERB && p == 1) {
        t = 1.0f - t;
    }
    x = (float)c->minimum + t * (float)(c->maximum - c->minimum);
    if (!(x > c->minimum)) {
        return c->minimum;
    }
    if (x >= c->maximum) {
        return c->maximum;
    }
    return (int)(x >= 0.0f ? x + .5f : x - .5f);
}
/* Contextual hints for appended models; NULL falls back to generic text. */
static inline const char *frost_library_hint(unsigned type, unsigned p)
{
    const FrostControlEffect *d = frost_control_find(type);
    const char *name;
    if (!d || p >= d->count) {
        return 0;
    }
    name = d->p[p].name;
#define FROST_IS(a) (name[0] == (a)[0] && name[1] == (a)[1] && name[2] == (a)[2])
    if (FROST_IS("TAI") && name[3] == 'L' && !name[4]) {
        return "ON: RINGS OUT WHEN OFF"; /* beta.10 */
    }
    if (FROST_IS("INS") && name[3] == 'T' && name[4] == 'R' && !name[5]) {
        return "BASS: LOWS CLEAN, FX ON TOP"; /* INSTR (BASS mode) */
    }
    if (type == FROST_RAT && p == 1) {
        return "CW BRIGHTER: RAT REVERSED";
    }
    if (type == FROST_RAT && p == 3) {
        return "DIRTY: EARLIER, SQUASHED";
    }
    if (type == FROST_BLUESBREAKER && p == 3) {
        return "DIST: HARD CLIP AFTER";
    }
    if (type == FROST_DD3 && p == 3) {
        return "FREEZE LOOP OF LAST TIME";
    }
    if (type == FROST_DD3 && p == 4) {
        return "HOLD = MOMENTARY FOOT";
    }
    if (type == FROST_VB2 && p == 3) {
        return "UNLATCH: ON WHILE HELD";
    }
    if (type == FROST_VB2 && p == 2) {
        return "TIME TO FULL DEPTH";
    }
    if (type == FROST_NS2 && p == 2) {
        return "MUTE: BLOCK ON = SILENCE";
    }
    if (type == FROST_NS2 && p == 1) {
        return "HIGHER = SLOWER RELEASE";
    }
    if (type == FROST_MISTRESS && p == 3) {
        return "ON: RANGE IS MANUAL SWEEP";
    }
    if (type == FROST_MISTRESS && p == 2) {
        return "FEEDBACK / RESONANCE";
    }
    if (type == FROST_M117 && p == 3) {
        return "FEEDBACK / RESONANCE";
    }
    if (type == FROST_RV6 && p == 3) {
        return "MODE CHANGE RESTARTS TAIL";
    }
    if (type == FROST_RV6 && p == 5) {
        return "GAP BEFORE THE REVERB";
    }
    if (type == FROST_SPRING && p == 4) {
        return "HIGHER = LONGER TAIL";
    }
    if (type == FROST_OCD && p == 3) {
        return "HP: MORE GAIN AND MIDS";
    }
    if (type == FROST_TS && p == 3) {
        return "TS9: HOTTER BRIGHTER OUT";
    }
    if (type == FROST_PHASE90 && p == 1) {
        return "BLOCK ADDS FEEDBACK";
    }
    if (type == FROST_UNIVIBE && p == 2) {
        return "VIBRATO = WET ONLY";
    }
    if (type == FROST_COMPPLUS && p == 4) {
        return "SINGLE / HUMBKR / BASS";
    }
    if (type == FROST_POG) {
        return p == 0   ? "DRY LEVEL"
               : p == 1 ? "SUB OCTAVE / EXPERIMENTAL"
                        : "OCTAVE UP / EXPERIMENTAL";
    }
    if (type == FROST_DROP) {
        return p == 0 ? "DOWN BY HALF STEPS" : "100 = DROPPED ONLY";
    }
    if (type == FROST_HLPF) {
        if (p == 0) {
            return "HP CUTOFF HZ";
        }
        if (p == 1) {
            return "HP Q (0.71 = BUTTERWORTH)";
        }
        if (p == 2) {
            return "LP CUTOFF HZ";
        }
        if (p == 3) {
            return "LP Q (0.71 = BUTTERWORTH)";
        }
        if (p == 4) {
            return "HP DB PER OCTAVE";
        }
        return "LP DB PER OCTAVE";
    }
    if (type == FROST_LOWPASS) {
        return p == 0   ? "CUTOFF FREQUENCY HZ (DEPRECATED)"
               : p == 1 ? "0.71 = BUTTERWORTH"
                        : "DB PER OCTAVE";
    }
    if (type == FROST_MULTIBAND) {
        if (p < 3) {
            return "250 / 2500 HZ CROSSOVERS";
        }
        if (p == 3) {
            return "1 = NO COMPRESSION";
        }
        if (p == 4) {
            return "ATTACK TIME MS";
        }
        if (p == 5) {
            return "RELEASE TIME MS";
        }
        if (p == 6) {
            return "0 DRY / 100 COMPRESSED";
        }
        return "50 = UNITY";
    }
    if (type == FROST_NS1X) {
        return p == 2   ? "MAXIMUM NOISE ATTENUATION"
               : p == 3 ? "FROST MULTIBAND / NOT MDP"
                        : "HIGHER = MORE SUPPRESSION";
    }
    if (type == FROST_AUTOWAH) {
        if (p == 6) {
            return "TEMPO MODE RATE HZ";
        }
        if (p == 4 || p == 5) {
            return "HUMAN MODE VOWEL";
        }
        if (p == 2) {
            return "ENVELOPE RELEASE MS";
        }
        if (p == 7) {
            return "0 DRY / 100 WAH";
        }
        return "ENVELOPE DRIVEN WAH";
    }
    if (type == FROST_FOXX) {
        return p == 3   ? "NUMBER OF PHASE STAGES"
               : p == 4 ? "FIXED POSITION IN MANUAL"
                        : "VINTAGE FOOT PHASER STYLE";
    }
    if (type == FROST_SL100) {
        if (p == 0) {
            return "CHANNEL / BRT = BRIGHT CAP";
        }
        if (p == 1) {
            return "PREAMP DRIVE";
        }
        if (p == 5) {
            return "UPPER AMP RESPONSE";
        }
        if (p == 6) {
            return "POWER DRIVE AND VOLUME";
        }
        if (p == 7) {
            return "OUTPUT LEVEL";
        }
        return "TONE STACK";
    }
    if (type == FROST_PINGPONG) {
        if (p == 0) {
            return "TIME BETWEEN ECHOES MS";
        }
        if (p == 3) {
            return "STEREO SPREAD / MONO OUT = DELAY";
        }
        if (p == 4) {
            return "ECHOES RING OUT WHEN OFF";
        }
        return "ECHOES ALTERNATE L / R";
    }
    if (type == FROST_TAPE) {
        if (p == 3) {
            return "WOW AND FLUTTER DEPTH";
        }
        if (p == 4) {
            return "HIGHER = DARKER REPEATS";
        }
        if (p == 5) {
            return "RECORDING SATURATION";
        }
        if (p == 0) {
            return "DELAY TIME MS";
        }
        if (p == 7) {
            return "STD: DARKER, HALF THE DSP";
        }
        return "MONO TAPE ECHO";
    }
    if (type == FROST_TREBLE_BOOST && p == 1) {
        return "HIGHER = MORE BASS CUT";
    }
    if (type == FROST_ROTARY) {
        if (p == 0) {
            return "ROTOR SPEED / GLIDES";
        }
        if (p == 2) {
            return "0 DRUM / 100 HORN";
        }
        if (p == 1) {
            return "MODULATION DEPTH";
        }
        return "50 = UNITY / NOMINAL";
    }
    if (type == FROST_RINGMOD && p == 0) {
        return "CARRIER FREQUENCY HZ";
    }
    if (type == FROST_CRUSHER) {
        if (p == 0) {
            return "FEWER = HARSHER";
        }
        if (p == 1) {
            return "SAMPLE RATE KHZ";
        }
        return "0 DRY / 100 CRUSHED";
    }
    if (type == FROST_MUFF && p == 1) {
        return "MIDDLE = SCOOPED MIDS";
    }
    if (type == FROST_SD1 && p == 0) {
        return "ASYMMETRIC CLIPPING";
    }
    if (type == FROST_MT2) {
        if (p == 0) {
            return "HIGH GAIN DISTORTION";
        }
        if (p == 3) {
            return "MIDDLE CENTRE HZ";
        }
        if (p == 5) {
            return "50 = UNITY / NOMINAL";
        }
        return "ACTIVE EQ DB / 0 = FLAT";
    }
    if (type == FROST_HM2) {
        return p == 1 || p == 2 ? "50 FLAT / 100 + 100 = SAW"
               : p == 0         ? "HIGH GAIN DISTORTION"
                                : "50 = UNITY / NOMINAL";
    }
    if (type == FROST_PAD) {
        if (p == 0) {
            return "HOLDS WHAT YOU PLAY";
        }
        if (p == 1) {
            return "FADE IN 10 MS .. 2 S";
        }
        if (p == 2) {
            return "FADE OUT 20 MS .. 4 S";
        }
        if (p == 3) {
            return "HIGHER = BRIGHTER PAD";
        }
        if (p == 4) {
            return "PAD OVER THE DRY GUITAR";
        }
        if (p == 5) {
            return "FOOTSWITCH: LATCH / HOLD";
        }
        if (p == 6) {
            return "NEW PAD KEEPS THE OLD ONE";
        }
        if (p == 7) {
            return "EACH NOTE MAKES A NEW PAD";
        }
        if (p == 8) {
            return "FILTER SWEEP DEPTH";
        }
        return "SWEEP 0.05 .. 5 HZ";
    }
    if (type == FROST_FREEZE) {
        if (p == 0) {
            return "HOLDS WHAT YOU PLAY";
        }
        if (p == 1) {
            return "FADE IN 10 MS .. 2 S";
        }
        if (p == 2) {
            return "FADE OUT 20 MS .. 4 S";
        }
        if (p == 3) {
            return "HIGHER = BRIGHTER PAD";
        }
        if (p == 4) {
            return "PAD OVER THE DRY GUITAR";
        }
        if (p == 5) {
            return "FOOTSWITCH: LATCH / HOLD";
        }
        return "NEW PAD KEEPS THE OLD ONE";
    }
    if (type == FROST_OCTAVIA) {
        if (p == 0) {
            return "GAIN INTO THE FUZZ";
        }
        if (p == 1) {
            return "0 PLAIN FUZZ / 100 OCTAVE UP";
        }
        if (p == 2) {
            return "HIGHER = BRIGHTER";
        }
        return "50 = UNITY";
    }
    if (type == FROST_SLICER) {
        if (p == 0) {
            return "WHICH SIXTEENTHS SOUND";
        }
        if (p == 1) {
            return "BEATS A SECOND / 2 = 120 BPM";
        }
        if (p == 2) {
            return "100 = SILENCE BETWEEN";
        }
        if (p == 3) {
            return "0 CHOPPER / 100 SOFT PULSE";
        }
        return "STEREO: PULSES SWAP SIDES";
    }
    if (type == FROST_OPTO) {
        if (p == 0) {
            return "HIGHER = MORE SQUASH";
        }
        if (p == 1) {
            return "LEVEL AFTER COMPRESSING DB";
        }
        if (p == 2) {
            return "0 DRY / 100 COMPRESSED";
        }
        return "TUBE COLOUR / 0 = CLEAN";
    }
    if (type == FROST_BASSAMP) {
        if (p == 0) {
            return "GAIN INTO THE PREAMP";
        }
        if (p == 1) {
            return "0 CLEAN DI / 100 PREAMP";
        }
        if (p == 2) {
            return "LOW SHELF 80 HZ 50 = FLAT";
        }
        if (p == 3) {
            return "PEAK 500 HZ 50 = FLAT";
        }
        if (p == 4) {
            return "HIGH SHELF 3.2 KHZ 50 = FLAT";
        }
        return "50 = UNITY";
    }
    if (type == FROST_SUBOCT) {
        if (p == 0) {
            return "CLEAN BASS LEVEL";
        }
        if (p == 1) {
            return "ONE OCTAVE DOWN LEVEL";
        }
        if (p == 2) {
            return "TWO OCTAVES DOWN LEVEL";
        }
        return "0 ROUND SUB / 100 SQUARE";
    }
    if (type == FROST_BASSWAH) {
        if (p == 0) {
            return "HOW FAR THE FILTER OPENS";
        }
        if (p == 1) {
            return "FILTER AT REST HZ";
        }
        if (p == 2) {
            return "PEAK, NEVER SELF-OSCILLATES";
        }
        if (p == 3) {
            return "ENVELOPE RELEASE MS";
        }
        return "0 DRY / 100 FILTER";
    }
    if (type == FROST_TIMMY) {
        if (p == 0) {
            return "GAIN INTO THE CLIPPER";
        }
        if (p == 1) {
            return "LOW-END WEIGHT";
        }
        if (p == 2) {
            return "TOP FROM 1.2 KHZ";
        }
        if (p == 3) {
            return "50 = UNITY";
        }
        return "CLEAR / ASYM EVEN / RAY";
    }
    if (type == FROST_DEESS) {
        if (p == 0) {
            return "ESS BAND 4..10 KHZ";
        }
        if (p == 1) {
            return "100 = MOST SENSITIVE";
        }
        if (p == 2) {
            return "HOW MUCH IT CUTS";
        }
        return "SPLIT: ESS ONLY / WIDE: ALL";
    }
    if (type == FROST_EXCITER) {
        if (p == 0) {
            return "WHERE THE AIR BAND STARTS";
        }
        if (p == 1) {
            return "HARMONICS INTO THE CLIPPER";
        }
        if (p == 2) {
            return "0 DRY / 100 HARMONICS";
        }
        return "AIR SOFT / CRISP BRIGHTER";
    }
    if (type == FROST_STUTTER) {
        if (p == 0) {
            return "CUTS WHILE ON";
        }
        if (p == 1) {
            return "2 .. 32 CUTS A SECOND";
        }
        if (p == 2) {
            return "0 KILLSWITCH / 100 OPEN";
        }
        if (p == 3) {
            return "0 SHARP / 100 SOFT EDGES";
        }
        if (p == 4) {
            return "RATE STEADY / RISES / FALLS";
        }
        return "BYPASS / LATCH / WHILE HELD";
    }
    if (type == FROST_TAPESTOP) {
        if (p == 0) {
            return "BRAKES WHILE ON";
        }
        if (p == 1) {
            return "TIME TO A FULL STOP";
        }
        if (p == 2) {
            return "SPIN UP, UNDER 40 = AT ONCE";
        }
        if (p == 3) {
            return "HOW DARK AS IT SLOWS";
        }
        if (p == 4) {
            return "PLATTER OR EVEN BRAKING";
        }
        return "BYPASS / LATCH / WHILE HELD";
    }
    if (type == FROST_GLITCH) {
        if (p == 0) {
            return "LOOPS WHILE ON";
        }
        if (p == 1) {
            return "LENGTH OF THE LOOP";
        }
        if (p == 2) {
            return "0 LOW / 50 SAME / 100 HIGH";
        }
        if (p == 3) {
            return "THE LOOP WANDERS";
        }
        if (p == 4) {
            return "0 DRY / 100 LOOP ONLY";
        }
        return "BYPASS / LATCH / WHILE HELD";
    }
    if (type == FROST_FRACTURE) {
        if (p == 0) {
            return "GAIN INTO THE FOLDER";
        }
        if (p == 1) {
            return "MORE STAGES = HARSHER FOLDS";
        }
        if (p == 2) {
            return "WHERE THE WAVE FOLDS BACK";
        }
        if (p == 3) {
            return "HIGHER = BRIGHTER";
        }
        if (p == 4) {
            return "0 DRY / 100 FOLDED";
        }
        return "50 = UNITY";
    }
    if (type == FROST_FREQOUT) {
        if (p == 0) {
            return "HARMONIC LEVEL AND DRIVE";
        }
        if (p == 1) {
            return "SWELL TIME 40 MS .. 1.8 S";
        }
        if (p == 2) {
            return "WHICH HARMONIC SINGS";
        }
        return "OFF: HARMONIC ONLY (EBOW)";
    }
    if (type == FROST_POINT) {
        return p == 0   ? "0 FLAT / + MORE PICK / - LESS"
               : p == 1 ? "PAST 40 IT FOLLOWS THE WAVE"
                        : "50 = UNITY";
    }
    if (type == FROST_GATELOPE) {
        if (p == 0) {
            return "10 = -60 DB / 50 = -18 DB";
        }
        if (p == 1) {
            return "HOW LONG THE TOP HOLDS";
        }
        if (p == 2) {
            return "HOW LONG THE BOTTOM HOLDS";
        }
        if (p == 3) {
            return "0 FAST / HIGHER = SOFTER OPEN";
        }
        return "0 DRY / 100 GATED";
    }
    if (type == FROST_POWERSAG) {
        return p == 0   ? "SHORT CHEWS / LONG SAGS"
               : p == 1 ? "0 DRY / - ONLY WHAT IT TOOK"
                        : "50 = UNITY";
    }
    if (type == FROST_BASSDRV) {
        if (p == 0) {
            return "TOP BAND, DRIVEN HARD PAST 80";
        }
        if (p == 1) {
            return "HIGH BAND DRIVE";
        }
        if (p == 2) {
            return "MID BAND DRIVE";
        }
        if (p == 3) {
            return "LOW BAND DRIVE";
        }
        if (p == 4) {
            return "ALL BANDS INTO THE LAST CLIP";
        }
        return "50 = AS THE ORIGINAL";
    }
    if (type == FROST_ANTDLY) {
        if (p == 0) {
            return FROST_ANTDLY_RANGE;
        }
        if (p == 1) {
            return "HOW LOUD THE SLAP";
        }
        if (p == 2) {
            return "0 ONE SLAP / 100 A FEW";
        }
        return "HIGHER = BRIGHTER SLAP";
    }
    if (type == FROST_PITCHDLY) {
        if (p == 0) {
            return "35 MS .. 743 MS";
        }
        if (p == 1) {
            return "REPEATS, PAST 70 IT GROWLS";
        }
        if (p == 2) {
            return "FILTER IN THE REPEATS";
        }
        if (p == 3) {
            return "0 WIDE / 100 RESONANT";
        }
        if (p == 4) {
            return "50 NONE, 86 OCT UP, 24 DOWN, <14 REVERSE";
        }
        return "50 FULL DRY AND FULL WET";
    }
    if (type == FROST_AUTOPAN) {
        if (p == 0) {
            return "PAN CYCLES A SECOND";
        }
        if (p == 1) {
            return "HOW FAR IT SWINGS";
        }
        if (p == 2) {
            return "0 PAN / 50 SWIRL / 100 TREMOLO";
        }
        return "0 STEADY / 100 WANDERING SPEED";
    }
    if (type == FROST_RICOCHET) {
        if (p == 0) {
            return "WHERE THE PITCH GOES";
        }
        if (p == 1) {
            return "TIME TO GET THERE";
        }
        if (p == 2) {
            return "TIME TO COME BACK";
        }
        if (p == 3) {
            return "0 DRY / 100 BENT";
        }
        if (p == 4) {
            return "BENDS WHILE ON";
        }
        return "BYPASS / LATCH / WHILE HELD";
    }
    if (type == FROST_FILTRAMP) {
        if (p == 0) {
            return "WHERE THE SWEEP ENDS";
        }
        if (p == 1) {
            return "HOW SHARP THE PEAK";
        }
        if (p == 2) {
            return "TIME OF THE SWEEP";
        }
        if (p == 3) {
            return "BAND / LOW / HIGH";
        }
        if (p == 4) {
            return "SWEEPS WHILE ON";
        }
        return "BYPASS / LATCH / WHILE HELD";
    }
    if (type == FROST_NASTY) {
        if (p == 0) {
            return "SEMITONES UP OR DOWN";
        }
        if (p == 1) {
            return "+/-100 = +/-1 OCTAVE";
        }
        if (p == 2) {
            return "0 SMOOTH / 100 BUZZY";
        }
        if (p == 3) {
            return "EACH PASS SHIFTS AGAIN";
        }
        if (p == 4) {
            return "0 DRY / 100 SHIFTED";
        }
        return "50 = UNITY";
    }
    if (type == FROST_ENSEMBLE) {
        return p == 0   ? "50 = 0.9 HZ / 100 = 7 HZ"
               : p == 1 ? "HOW FAR THE VOICES SPREAD"
                        : "0 DRY / 100 VOICES ONLY";
    }
    if (type == FROST_FLUTTER) {
        return p == 0   ? "HOW FAR THE TAPE WOBBLES"
               : p == 1 ? "RANDOM, UP TO THIS FAST"
                        : "0 DRY / 100 WOBBLE ONLY";
    }
    if (type == FROST_GRAIN) {
        if (p == 0) {
            return "HOW FAR BACK, TAP TEMPO";
        }
        if (p == 1) {
            return "LENGTH OF EACH GRAIN";
        }
        if (p == 2) {
            return "GRAINS AT ONCE";
        }
        if (p == 3) {
            return "SPEED OF EACH GRAIN";
        }
        if (p == 4) {
            return "% PLAYED BACKWARDS";
        }
        if (p == 5) {
            return "SCATTER THE START POINTS";
        }
        if (p == 6) {
            return "GRAINS PILE UP";
        }
        if (p == 7) {
            return "ECO 1 S / HQ 0.5 S";
        }
        return "0 DRY / 100 GRAINS ONLY";
    }
    if (type == FROST_BASSEQ) {
        return p == 0 ? "OUTPUT LEVEL DB" : "BAND GAIN DB / 0 = FLAT";
    }
    if (type == FROST_HARMNY) {
        if (p == 0) {
            return "THE SONG'S KEY";
        }
        if (p == 1) {
            return "THE SONG'S SCALE";
        }
        if (p == 2) {
            return "THE HARMONY NOTE";
        }
        if (p == 3) {
            return "HOW FAST IT FOLLOWS";
        }
        if (p == 4) {
            return "0 DRY / 100 HARMONY ONLY";
        }
        return "50 = UNITY";
    }
    if (type == FROST_WHAMMY) {
        if (p == 0) {
            return "THE SHIFT AT THE TOE";
        }
        if (p == 1) {
            return "HEEL NONE / TOE INTERVAL";
        }
        if (p == 2) {
            return "ON: EXPRESSION PEDAL";
        }
        if (p == 3) {
            return "DETUNE: UP TO 25 CENTS";
        }
        if (p == 4) {
            return "0 DRY / 100 SHIFTED";
        }
        return "50 = UNITY";
    }
    if (type == FROST_SYNTH) {
        if (p == 0) {
            return "SQR TRACKS INSTANTLY";
        }
        if (p == 1) {
            return "OCTAVES FROM THE NOTE";
        }
        if (p == 2) {
            return "FILTER AT REST";
        }
        if (p == 3) {
            return "HOW SHARP THE PEAK";
        }
        if (p == 4) {
            return "PICKING OPENS THE FILTER";
        }
        if (p == 5) {
            return "HOW LONG NOTES RING";
        }
        if (p == 6) {
            return "SLIDE BETWEEN NOTES";
        }
        if (p == 7) {
            return "0 DRY / 100 SYNTH ONLY";
        }
        return "50 = UNITY";
    }
    if (type == FROST_STEPS) {
        if (p == 0) {
            return "SIXTEENTHS IN THE PATTERN";
        }
        if (p == 1) {
            return "THE SHAPE OF THE STEPS";
        }
        if (p == 2) {
            return "BEATS A SECOND, TAP TEMPO";
        }
        if (p == 3) {
            return "CUTOFF AT THE LOWEST STEP";
        }
        if (p == 4) {
            return "0..5 OCTAVES ABOVE FREQ";
        }
        if (p == 5) {
            return "HOW SHARP THE PEAK";
        }
        if (p == 6) {
            return "SLIDE BETWEEN STEPS";
        }
        if (p == 7) {
            return "LOWPASS / BANDPASS";
        }
        return "0 DRY / 100 FILTER ONLY";
    }
    if (type == FROST_FORMANT) {
        if (p == 0) {
            return "A 0 / E 25 / I 50 / O 75 / U 100";
        }
        if (p == 1) {
            return "THE VOWEL IT GOES TO";
        }
        if (p == 2) {
            return "TIME TO GLIDE THERE";
        }
        if (p == 3) {
            return "HOW SHARP THE VOWELS";
        }
        if (p == 4) {
            return "GLIDES WHILE ON";
        }
        if (p == 5) {
            return "BYPASS / LATCH / WHILE HELD";
        }
        if (p == 6) {
            return "SEMITONES: MOUTH SIZE";
        }
        if (p == 7) {
            return "MORPH / ENGAGE / TOUCH";
        }
        if (p == 8) {
            return "0 DRY / 100 VOWEL ONLY";
        }
        return "50 = UNITY";
    }
    if (type == FROST_HAVOC) {
        if (p == 0) {
            return "LENGTH OF THE LOOP";
        }
        if (p == 1) {
            return "HOW WILD IT FEEDS BACK";
        }
        if (p == 2) {
            return "HIGHER = BRIGHTER WASH";
        }
        if (p == 3) {
            return "RING-OUT AFTER RELEASE";
        }
        if (p == 4) {
            return "RUNS AWAY WHILE ON";
        }
        return "BYPASS / LATCH / WHILE HELD";
    }
    if (type == FROST_DUALECHO) {
        if (p == 0) {
            return "ECHO A (LEFT), HQ UP TO 500 MS";
        }
        if (p == 1) {
            return "ECHO B (RIGHT), HQ UP TO 500 MS";
        }
        if (p == 2) {
            return "REPEATS OF ECHO A";
        }
        if (p == 3) {
            return "REPEATS OF ECHO B";
        }
        if (p == 4) {
            return "HIGHER = BRIGHTER REPEATS";
        }
        if (p == 5) {
            return "0 DRY / 100 ECHOES ONLY";
        }
        if (p == 6) {
            return "ON: ECHOES RING OUT WHEN OFF";
        }
        return "HQ: BRIGHTER, UP TO 500 MS";
    }
    if (type == FROST_REVERSE) {
        if (p == 0) {
            return "SWELL LENGTH, THEN IT STOPS";
        }
        if (p == 1) {
            return "0 GATED / 100 REVERSE SWELL";
        }
        if (p == 2) {
            return "0 DRY / 100 WASH ONLY";
        }
        if (p == 4) {
            return "HQ: DENSER, BRIGHTER WASH";
        }
        return "HIGHER = BRIGHTER WASH";
    }
    if (type == FROST_LINESEL) {
        return p == 0 ? "ON: LEVEL INTO THE NEXT BLOCKS" : "OFF: LEVEL STRAIGHT TO OUTPUT";
    }
    if (type == FROST_SPLIT) {
        return p == 0   ? "THE BLOCKS BEFORE THIS ONE"
               : p == 1 ? "THE BLOCKS AFTER THIS ONE"
                        : "STEREO: A LEFT, B RIGHT";
    }
    if (type == FROST_RAINSEL) {
        /* after a SPLIT it joins the paths */
        return p == 0 ? "CLEAN GUITAR / JOIN: PATH A" : "EFFECTS BEFORE / JOIN: PATH B";
    }
    if (type == FROST_DOUBLER) {
        if (p == 0) {
            return "0 TIGHT / 100 LOOSE TIMING";
        }
        if (p == 1) {
            return "HOW FAR THE PITCH WANDERS";
        }
        if (p == 2) {
            return "0 DRY / 50 BOTH / 100 DOUBLE";
        }
        return "STEREO: DRY LEFT, DOUBLE RIGHT";
    }
    if (type == FROST_CLIPPER) {
        if (p == 0) {
            return "GAIN INTO THE CLIPPER";
        }
        if (p == 1) {
            return "HIGHER = BRIGHTER";
        }
        if (p == 2) {
            return "50 = UNITY";
        }
        return "TANH SOFT / CLIP HARD / HEAVY";
    }
    if (type == FROST_CLEARCOAT) {
        if (p == 0) {
            return "ROOM SIZE: 96 SEATS .. 1541 HALL";
        }
        if (p == 1) {
            return "0 DRY / 100 WET";
        }
        if (p == 3) {
            return "HQ: FULL RATE, MORE DSP";
        }
        return "TAIL RINGS OUT WHEN OFF";
    }
    if (type == FROST_VERBITY2) {
        if (p == 0) {
            return "ROOM SIZE";
        }
        if (p == 1) {
            return "HOW LONG THE TAIL RINGS";
        }
        if (p == 2) {
            return "HIGHER = BRIGHTER TAIL";
        }
        if (p == 3) {
            return "0 DRY / 100 WET";
        }
        if (p == 4) {
            return "TAIL RINGS OUT WHEN OFF";
        }
        return "STD: LIGHTER DSP / HQ: FULL RATE";
    }
    if (type == FROST_PLATE) {
        return p == 0   ? "HOW LONG THE PLATE RINGS"
               : p == 1 ? "HIGHER = BRIGHTER TAIL"
               : p == 2 ? "TANK MOVEMENT, 25 = ORIGINAL"
               : p == 3 ? "WET UP; DRY FADES PAST 50"
               : p == 4 ? "GAP BEFORE THE REVERB"
                        : "TAIL RINGS OUT WHEN OFF";
    }
    if (type == FROST_DUCKVERB) {
        if (p == 0) {
            return "HOW LONG THE HALL RINGS";
        }
        if (p == 1) {
            return "HIGHER = BRIGHTER TAIL";
        }
        if (p == 2) {
            return "WET DROPS WHILE YOU PLAY";
        }
        if (p == 3) {
            return "HOW SLOWLY IT BLOOMS BACK";
        }
        if (p == 4) {
            return "0 DRY / 100 WET";
        }
        return "TAIL RINGS OUT WHEN OFF";
    }
    if (type == FROST_LOFI) {
        if (p == 0) {
            return "HOW LONG THE TAIL RINGS";
        }
        if (p == 1) {
            return "WOW, FLUTTER, SATURATION, HISS";
        }
        if (p == 2) {
            return "DARK CASSETTE .. WARM TAPE";
        }
        if (p == 3) {
            return "0 DRY / 100 WET";
        }
        if (p == 4) {
            return "ROOM SIZE";
        }
        if (p == 6) {
            return "HQ: FULL TANK, MORE DSP";
        }
        return "TAIL RINGS OUT WHEN OFF";
    }
    if (type == FROST_TAPESAT) {
        if (p == 0) {
            return "RECORD GAIN / MORE SATURATION";
        }
        if (p == 1) {
            return "0 = WARMER / 100 = SYMMETRIC";
        }
        if (p == 2) {
            return "GAP LOSS / HIGHER = BRIGHTER";
        }
        if (p == 3) {
            return "0 DRY / 100 TAPE";
        }
        return "50 = UNITY / NOMINAL";
    }
    if (type == FROST_SHIMMER) {
        if (p == 0) {
            return "HOW LONG THE TAIL RINGS";
        }
        if (p == 1) {
            return "OCTAVE UP / CLOUD: MOVEMENT";
        }
        if (p == 3) {
            return "HIGHER = BRIGHTER TAIL";
        }
        if (p == 4) {
            return "ROOM SIZE";
        }
        if (p == 5) {
            return "TAIL RINGS OUT WHEN OFF";
        }
        if (p == 6) {
            return "HQ: STEADIER, CLEANER OCTAVE";
        }
        if (p == 7) {
            return "NO OCTAVE: A SOFT, DRIFTING WASH";
        }
        return "THE TAIL CLIMBS AN OCTAVE";
    }
    if (type == FROST_WAH) {
        if (p == 0) {
            return "HEEL 0 / TOE 100";
        }
        if (p == 1) {
            return "RESONANCE / 50 = CLASSIC";
        }
        if (p == 2) {
            return "50 = UNITY / NOMINAL";
        }
        return "ON = EXPRESSION PEDAL CC 11";
    }
    if (type == FROST_BASS) {
        if (p == 0) {
            return "OCTAVE DOWN / SINGLE NOTES";
        }
        if (p == 1) {
            return "GUITAR / 0 = BASS ONLY";
        }
        if (p == 2) {
            return "DARK TO BRIGHT";
        }
        return "50 = UNITY / NOMINAL";
    }
    if (type == FROST_FZ2) {
        if (p == 4) {
            return "BOOST / I CLASSIC / II SCOOPED";
        }
        if (p == 1 || p == 2) {
            return "50 = FLAT";
        }
        if (p == 3) {
            return "50 = UNITY / NOMINAL";
        }
        return "FUZZ OR BOOST GAIN";
    }
    if (type == FROST_GAIN) {
        return p == 0 ? "-24 DB CUT .. +24 DB BOOST" : "TREBLE LIFT";
    }
    if (type == FROST_BOOST) {
        return p == 0 ? "CLEAN GAIN DB (DEPRECATED)" : "TREBLE LIFT";
    }
    if (type == FROST_SWELL) {
        return p == 0   ? "FADE-IN TIME MS"
               : p == 1 ? "HIGHER = QUIETER NOTES SWELL"
                        : "50 = UNITY / NOMINAL";
    }
    if (type == FROST_ACOUSTIC) {
        if (p == 0) {
            return "BODY RESONANCE";
        }
        if (p == 1) {
            return "PICK ATTACK / UPPER HARMONICS";
        }
        if (p == 2) {
            return "BODY MODEL / CLEAN INPUT";
        }
        if (p == 3) {
            return "0 DRY / 100 ACOUSTIC";
        }
        return "50 = UNITY / NOMINAL";
    }
    if (type >= FROST_DELUXE && type <= FROST_5150) {
        if (p == 0) {
            return "PREAMP DRIVE";
        }
        if (p == 4) {
            return type == FROST_AC30 ? "HIGHER = DARKER POWER TONE" : "UPPER AMP RESPONSE";
        }
        if (p == 5) {
            return "POWER DRIVE AND VOLUME";
        }
        if (p == 6) {
            return "OUTPUT TRIM / 50 = NOMINAL";
        }
        return "AMP HEAD ONLY / ADD IR CAB";
    }
    if (type == FROST_GE5 || type == FROST_GE7) {
        return p == 0u   ? "GUITAR / BASS FREQUENCIES"
               : p == 1u ? "OUTPUT LEVEL DB"
                         : "BAND GAIN DB / 0 = FLAT";
    }
    if (type == FROST_GE9) {
        return p == 0 ? "OUTPUT LEVEL DB" : "BAND GAIN DB / 0 = FLAT";
    }
    if (type == FROST_CALI_EQ) {
        return p == 5 ? "OUTPUT LEVEL DB" : "BAND GAIN DB / 0 = FLAT";
    }
    if (type == FROST_NAM) {
        if (p == 0) {
            return "CAPTURE SLOT / 0 = DEFAULT";
        }
        if (p == 1) {
            return "INPUT DRIVE DB / 0 = AS CAPTURED";
        }
        if (p == 2) {
            return "50 = UNITY / NOMINAL";
        }
        if (p < 6) {
            return "TONE DB / 0 = FLAT";
        }
        if (p == 6) {
            return "CAB VOLUME / 50 = UNITY";
        }
        if (p == 7) {
            return "CAB LOW CUT / 0 = OFF";
        }
        return "CAB HIGH CUT / 20000 = OFF";
    }
    if (FROST_IS("TIM") || (FROST_IS("RAT") && d->p[p].unit[0] == 'M')) {
        return "DELAY TIME IN MS";
    }
    if (d->p[p].unit[0] == 'H') {
        return "SPEED IN HZ";
    }
    if (FROST_IS("LEV") || FROST_IS("VOL") || FROST_IS("OUT")) {
        return "50 = UNITY / NOMINAL";
    }
    if (FROST_IS("E.L") || FROST_IS("ECH")) {
        return "EFFECT LEVEL / DRY STAYS";
    }
    if (FROST_IS("MIX")) {
        return "0 DRY / HIGHER ADDS WET";
    }
    if (FROST_IS("TON") || FROST_IS("TRE") || FROST_IS("FIL")) {
        return "HIGHER = BRIGHTER";
    }
    if (FROST_IS("F.B") || (FROST_IS("INT") && type == FROST_DM2)) {
        return "HIGHER = MORE REPEATS";
    }
    if (FROST_IS("DRI") || FROST_IS("GAI") || FROST_IS("DIS")) {
        return "HIGHER = MORE DRIVE";
    }
    if (FROST_IS("SUS") || FROST_IS("SEN")) {
        return "HIGHER = MORE SQUASH";
    }
    if (FROST_IS("BLE")) {
        return "0 DRY / 100 COMPRESSED";
    }
    if (FROST_IS("THR")) {
        return "HIGHER = MORE SUPPRESSION";
    }
    if (FROST_IS("WAV")) {
        return "0 TRIANGLE / 100 SQUARE";
    }
    if (FROST_IS("DEP") || FROST_IS("WID") || FROST_IS("RAN") || FROST_IS("INT")) {
        return "HIGHER = DEEPER";
    }
    if (FROST_IS("MAN")) {
        return "SWEEP CENTRE POSITION";
    }
    if (FROST_IS("REG")) {
        return "FEEDBACK / RESONANCE";
    }
    if (FROST_IS("DWE")) {
        return "SEND INTO SPRINGS";
    }
    return "PRESS TO CONFIRM";
#undef FROST_IS
}
static inline const char *frost_control_hint(unsigned type, unsigned p)
{
    if (type >= FROST_LEGACY_EFFECTS && type < FROST_EFFECTS) {
        return frost_library_hint(type, p);
    }
    if (type == FROST_GAIN) {
        return "25 = UNITY GAIN";
    }
    if (type == FROST_GATE) {
        return "HIGHER = MORE GATING";
    }
    if (type == FROST_EQ) {
        return p == 0u   ? "GUITAR / BASS FREQUENCIES"
               : p == 1u ? "OUTPUT LEVEL DB"
                         : "BAND GAIN DB / 0 = FLAT";
    }
    if (type == FROST_IR || (type == FROST_OVERDRIVE && p == 2)) {
        return "50 = UNITY VOLUME";
    }
    if (type == FROST_OVERDRIVE) {
        return p == 0 ? "HIGHER = MORE DRIVE" : "HIGHER = BRIGHTER";
    }
    if ((type == FROST_DELAY || type == FROST_CHORUS || type == FROST_REVERB) && p == 2) {
        return "0 DRY / 100 WET";
    }
    if (type == FROST_DELAY) {
        return p == 0 ? "DELAY TIME IN MS" : "HIGHER = MORE REPEATS";
    }
    if ((type == FROST_CHORUS || type == FROST_FLANGER) && p == 0) {
        return "MODULATION SPEED IN HZ";
    }
    if (type == FROST_CHORUS && p == 3) {
        return "BASS: LOWS CLEAN, FX ON TOP"; /* INSTR, as the library models */
    }
    if (type == FROST_FLANGER && p == 2) {
        return "SIGNED RESONANCE";
    }
    if (type == FROST_REVERB) {
        return p == 3   ? "STD: LIGHTER DSP / HQ: FULL RATE"
               : p == 0 ? "HIGHER = LONGER TAIL"
                        : "HIGHER = BRIGHTER";
    }
    return "HIGHER = DEEPER SWEEP";
}
#endif
