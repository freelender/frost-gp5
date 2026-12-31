/* Original low-resolution equipment art; model-inspired, not product logos.
 * Indexed by Frost runtime effect type; palette/profile mirrors Virtual Rig. */
enum {
    FROST_GEAR_COMPACT,
    FROST_GEAR_HINGED,
    FROST_GEAR_CENTAUR,
    FROST_GEAR_WIDE,
    FROST_GEAR_RAT,
    FROST_GEAR_ROUND,
    FROST_GEAR_RACK,
    FROST_GEAR_WAH,
    FROST_GEAR_EQ,
    FROST_GEAR_SCREEN,
    FROST_GEAR_TAPE,
    FROST_GEAR_COMBO,
    FROST_GEAR_TWIN,
    FROST_GEAR_DIAMOND,
    FROST_GEAR_JAZZ,
    FROST_GEAR_HEAD,
    FROST_GEAR_METAL,
    FROST_GEAR_STRIPE,
    FROST_GEAR_CAB,
    FROST_GEAR_CAB2,
    FROST_GEAR_CAB1,
    FROST_GEAR_ORANGE,
    FROST_GEAR_TWEED
};
typedef struct {
    uint8_t shape;
    uint16_t paint;
} FrostGearLook;
#define FROST_GEAR_LOOK(s, r, g, b) {FROST_GEAR_##s, COLOR(r, g, b)}
static const FrostGearLook gear_looks[FROST_EFFECTS] = {
    FROST_GEAR_LOOK(COMPACT, 233, 229, 217), /* 0 GAIN */
    FROST_GEAR_LOOK(SCREEN, 74, 80, 87),     /* 1 GATE */
    FROST_GEAR_LOOK(EQ, 117, 131, 139),      /* 2 EQ */
    FROST_GEAR_LOOK(CAB, 50, 52, 55),        /* 3 IR */
    FROST_GEAR_LOOK(COMPACT, 183, 104, 40),  /* 4 DRIVE */
    FROST_GEAR_LOOK(SCREEN, 70, 108, 69),    /* 5 DELAY */
    FROST_GEAR_LOOK(WIDE, 50, 107, 106),     /* 6 CHORUS */
    FROST_GEAR_LOOK(WIDE, 50, 107, 106),     /* 7 FLANGE */
    FROST_GEAR_LOOK(RACK, 228, 228, 223),    /* 8 REVERB */
    FROST_GEAR_LOOK(COMPACT, 56, 119, 68),   /* 9 SCREAM */
    FROST_GEAR_LOOK(HINGED, 46, 98, 173),    /* 10 BLUESY */
    FROST_GEAR_LOOK(CENTAUR, 199, 165, 96),  /* 11 HORSE */
    FROST_GEAR_LOOK(WIDE, 36, 36, 39),       /* 12 BREAK */
    FROST_GEAR_LOOK(COMPACT, 230, 224, 208), /* 13 OBSESS */
    FROST_GEAR_LOOK(HINGED, 221, 99, 32),    /* 14 ORANGE */
    FROST_GEAR_LOOK(RAT, 36, 38, 41),        /* 15 MOUSE */
    FROST_GEAR_LOOK(COMPACT, 217, 175, 40),  /* 16 PLUS */
    FROST_GEAR_LOOK(HINGED, 241, 238, 227),  /* 17 DIGI */
    FROST_GEAR_LOOK(HINGED, 183, 78, 120),   /* 18 BBD */
    FROST_GEAR_LOOK(HINGED, 23, 25, 26),     /* 19 SPACE */
    FROST_GEAR_LOOK(RACK, 170, 148, 105),    /* 20 SPRING */
    FROST_GEAR_LOOK(COMPACT, 223, 123, 40),  /* 21 PHASE */
    FROST_GEAR_LOOK(HINGED, 83, 178, 207),   /* 22 WARM */
    FROST_GEAR_LOOK(WIDE, 191, 194, 181),    /* 23 LADY */
    FROST_GEAR_LOOK(WIDE, 114, 123, 131),    /* 24 JET */
    FROST_GEAR_LOOK(WIDE, 36, 35, 35),       /* 25 VIBE */
    FROST_GEAR_LOOK(HINGED, 67, 106, 179),   /* 26 WARBLE */
    FROST_GEAR_LOOK(HINGED, 57, 128, 74),    /* 27 TREM */
    FROST_GEAR_LOOK(WIDE, 184, 189, 185),    /* 28 OCTAVE */
    FROST_GEAR_LOOK(COMPACT, 186, 46, 50),   /* 29 SQUASH */
    FROST_GEAR_LOOK(COMPACT, 48, 61, 71),    /* 30 BLEND */
    FROST_GEAR_LOOK(EQ, 164, 169, 172),      /* 31 EQ-9 */
    FROST_GEAR_LOOK(HINGED, 229, 225, 211),  /* 32 NOISE */
    FROST_GEAR_LOOK(RACK, 169, 176, 185),    /* 33 NAM */
    FROST_GEAR_LOOK(WIDE, 95, 128, 65),      /* 34 DROP */
    FROST_GEAR_LOOK(HINGED, 216, 220, 224),  /* 35 NOISEX */
    FROST_GEAR_LOOK(RACK, 92, 113, 121),     /* 36 MB-CMP */
    FROST_GEAR_LOOK(RACK, 158, 171, 173),    /* 37 HLPF */
    FROST_GEAR_LOOK(SCREEN, 74, 80, 87),     /* 38 LPF */
    FROST_GEAR_LOOK(HINGED, 176, 161, 62),   /* 39 ENVWAH */
    FROST_GEAR_LOOK(WIDE, 139, 140, 128),    /* 40 RANGER */
    FROST_GEAR_LOOK(WIDE, 191, 156, 91),     /* 41 FOXY */
    FROST_GEAR_LOOK(TAPE, 82, 110, 74),      /* 42 TAPE */
    FROST_GEAR_LOOK(ROUND, 198, 59, 50),     /* 43 FACE */
    FROST_GEAR_LOOK(HINGED, 227, 199, 90),   /* 44 ACOUST */
    FROST_GEAR_LOOK(COMBO, 38, 40, 44),      /* 45 US-DLX */
    FROST_GEAR_LOOK(TWIN, 38, 40, 44),       /* 46 US-DBL */
    FROST_GEAR_LOOK(DIAMOND, 169, 138, 89),  /* 47 CHIME */
    FROST_GEAR_LOOK(JAZZ, 54, 60, 64),       /* 48 JAZZ */
    FROST_GEAR_LOOK(HEAD, 196, 166, 107),    /* 49 UK-800 */
    FROST_GEAR_LOOK(METAL, 174, 178, 181),   /* 50 CALI */
    FROST_GEAR_LOOK(STRIPE, 222, 221, 212),  /* 51 BROWN */
    FROST_GEAR_LOOK(WIDE, 50, 107, 106),     /* 52 ROTARY */
    FROST_GEAR_LOOK(WIDE, 50, 107, 106),     /* 53 RING */
    FROST_GEAR_LOOK(RAT, 169, 54, 55),       /* 54 CRUSH */
    FROST_GEAR_LOOK(WIDE, 50, 107, 106),     /* 55 H-TREM */
    FROST_GEAR_LOOK(WIDE, 185, 183, 173),    /* 56 BIG PI */
    FROST_GEAR_LOOK(COMPACT, 183, 104, 40),  /* 57 BOOST */
    FROST_GEAR_LOOK(HINGED, 38, 39, 42),     /* 58 SWELL */
    FROST_GEAR_LOOK(EQ, 41, 44, 48),         /* 59 CALIEQ */
    FROST_GEAR_LOOK(SCREEN, 70, 108, 69),    /* 60 PING */
    FROST_GEAR_LOOK(HEAD, 218, 217, 203),    /* 61 SL-100 */
    FROST_GEAR_LOOK(HINGED, 219, 170, 25),   /* 62 YELLOW */
    FROST_GEAR_LOOK(HINGED, 36, 36, 37),     /* 63 MEGA */
    FROST_GEAR_LOOK(HINGED, 41, 42, 43),     /* 64 SAW */
    FROST_GEAR_LOOK(HINGED, 161, 163, 162),  /* 65 BLAST */
    FROST_GEAR_LOOK(HINGED, 134, 92, 53),    /* 66 BASS */
    FROST_GEAR_LOOK(WAH, 37, 39, 42),        /* 67 WAH */
    FROST_GEAR_LOOK(RACK, 228, 228, 223),    /* 68 SHIMMER */
    FROST_GEAR_LOOK(COMPACT, 183, 104, 40),  /* 69 TAPESAT */
    FROST_GEAR_LOOK(COMPACT, 188, 179, 174), /* 70 FREEZE */
    FROST_GEAR_LOOK(RACK, 228, 228, 223),    /* 71 REVERSE */
    FROST_GEAR_LOOK(TAPE, 167, 130, 88),     /* 72 LOFI */
    FROST_GEAR_LOOK(RACK, 228, 228, 223),    /* 73 VERBITY2 */
    FROST_GEAR_LOOK(RACK, 228, 228, 223),    /* 74 DUCKVERB */
    FROST_GEAR_LOOK(RACK, 100, 116, 125),    /* 75 CLEARCOAT */
    FROST_GEAR_LOOK(RAT, 169, 54, 55),       /* 76 CLIPPER */
    FROST_GEAR_LOOK(COMPACT, 224, 223, 216), /* 77 DOUBLER */
    FROST_GEAR_LOOK(SCREEN, 222, 223, 224),  /* 78 LINESEL */
    FROST_GEAR_LOOK(SCREEN, 96, 133, 164),   /* 79 RAINSEL */
    FROST_GEAR_LOOK(SCREEN, 87, 99, 109),    /* 80 DUALECHO */
    FROST_GEAR_LOOK(WIDE, 216, 214, 202),    /* 81 OCTAVIA */
    FROST_GEAR_LOOK(HINGED, 115, 165, 190),  /* 82 SLICER */
    FROST_GEAR_LOOK(RACK, 185, 187, 186),    /* 83 OPTO */
    FROST_GEAR_LOOK(SCREEN, 76, 115, 122),   /* 84 SPLIT */
    FROST_GEAR_LOOK(HEAD, 164, 175, 177),    /* 85 BASSAMP */
    FROST_GEAR_LOOK(HINGED, 152, 107, 64),   /* 86 SUBOCT */
    FROST_GEAR_LOOK(COMPACT, 72, 100, 119),  /* 87 BASSWAH */
    FROST_GEAR_LOOK(COMPACT, 197, 167, 124), /* 88 CLEARDRV */
    FROST_GEAR_LOOK(RACK, 161, 166, 176),    /* 89 DEESS */
    FROST_GEAR_LOOK(COMPACT, 149, 61, 53),   /* 90 EXCITER */
    FROST_GEAR_LOOK(WIDE, 50, 107, 106),     /* 91 STUTTER */
    FROST_GEAR_LOOK(WIDE, 50, 107, 106),     /* 92 TAPESTOP */
    FROST_GEAR_LOOK(WIDE, 50, 107, 106),     /* 93 GLITCH */
    FROST_GEAR_LOOK(RAT, 169, 54, 55),       /* 94 FRACTURE */
    FROST_GEAR_LOOK(WIDE, 50, 107, 106),     /* 95 AUTOPAN */
    FROST_GEAR_LOOK(SCREEN, 70, 108, 69),    /* 96 PITCHDLY */
    FROST_GEAR_LOOK(WIDE, 183, 49, 41),      /* 97 RICOCHET */
    FROST_GEAR_LOOK(WIDE, 50, 107, 106),     /* 98 FILTRAMP */
    FROST_GEAR_LOOK(WIDE, 50, 107, 106),     /* 99 HAVOC */
    FROST_GEAR_LOOK(COMPACT, 183, 104, 40),  /* 100 BASSDRV */
    FROST_GEAR_LOOK(WIDE, 95, 128, 65),      /* 101 FREQOUT */
    FROST_GEAR_LOOK(COMPACT, 149, 61, 53),   /* 102 POINT */
    FROST_GEAR_LOOK(COMPACT, 149, 61, 53),   /* 103 GATELOPE */
    FROST_GEAR_LOOK(COMPACT, 149, 61, 53),   /* 104 POWERSAG */
    FROST_GEAR_LOOK(WIDE, 95, 128, 65),      /* 105 NASTY */
    FROST_GEAR_LOOK(WIDE, 50, 107, 106),     /* 106 ENSEMBLE */
    FROST_GEAR_LOOK(WIDE, 50, 107, 106),     /* 107 FLUTTER */
    FROST_GEAR_LOOK(WIDE, 50, 107, 106),     /* 108 FORMANT */
    FROST_GEAR_LOOK(COMPACT, 190, 121, 95),  /* 109 ANTDLY */
    FROST_GEAR_LOOK(WIDE, 50, 107, 106),     /* 110 STEPS */
    FROST_GEAR_LOOK(WIDE, 144, 157, 157),    /* 111 SYNTH */
    FROST_GEAR_LOOK(WAH, 183, 52, 45),       /* 112 WHAMMY */
    FROST_GEAR_LOOK(WIDE, 228, 223, 208),    /* 113 GRAIN */
    FROST_GEAR_LOOK(WIDE, 155, 175, 168),    /* 114 PAD */
    FROST_GEAR_LOOK(WIDE, 53, 103, 147),     /* 115 HARMNY */
    FROST_GEAR_LOOK(EQ, 172, 154, 96),       /* 116 BASSEQ */
    FROST_GEAR_LOOK(EQ, 115, 156, 174),      /* 117 PARAMETRIC EQ */
    FROST_GEAR_LOOK(EQ, 117, 131, 139),      /* 118 GE5 */
    FROST_GEAR_LOOK(EQ, 172, 154, 96),       /* 119 GE7 */
    FROST_GEAR_LOOK(EQ, 115, 156, 174),      /* 120 PEQ1 */
    FROST_GEAR_LOOK(EQ, 115, 156, 174),      /* 121 PEQ2 */
    FROST_GEAR_LOOK(EQ, 115, 156, 174),      /* 122 LH SHELF */
    FROST_GEAR_LOOK(RACK, 195, 162, 112),    /* 123 PLATE */
};

/* Match only unambiguous tokens from the visible stored name; unrecognized
 * captures keep a neutral capture rack. No audio/storage mutation. */
static int gear_token(const char *s, const char *word)
{
    unsigned i;
    unsigned j;
    for (i = 0; s[i]; ++i) {
        if (i && s[i - 1] != ' ' && s[i - 1] != '-' && s[i - 1] != '_' && s[i - 1] != '.') {
            continue;
        }
        for (j = 0; word[j] && s[i + j] == word[j]; ++j) {
        }
        if (!word[j] && (!s[i + j] || s[i + j] == ' ' || s[i + j] == '-' || s[i + j] == '_' ||
                         s[i + j] == '.')) {
            return 1;
        }
    }
    return 0;
}
static FrostGearLook gear_capture(const char *s)
{
    static const struct {
        const char *name;
        FrostGearLook look;
    } known[] = {{"JCM", FROST_GEAR_LOOK(HEAD, 196, 166, 107)},
                 {"JCM800", FROST_GEAR_LOOK(HEAD, 196, 166, 107)},
                 {"JUBILEE", FROST_GEAR_LOOK(HEAD, 190, 192, 190)},
                 {"PLEXI", FROST_GEAR_LOOK(HEAD, 196, 166, 107)},
                 {"MARSHALL", FROST_GEAR_LOOK(HEAD, 196, 166, 107)},
                 {"DELUXE", FROST_GEAR_LOOK(COMBO, 38, 40, 44)},
                 {"TWIN", FROST_GEAR_LOOK(TWIN, 38, 40, 44)},
                 {"FENDER", FROST_GEAR_LOOK(COMBO, 38, 40, 44)},
                 {"TWEED", FROST_GEAR_LOOK(TWEED, 184, 151, 90)},
                 {"5E3", FROST_GEAR_LOOK(TWEED, 184, 151, 90)},
                 {"VOX", FROST_GEAR_LOOK(DIAMOND, 169, 138, 89)},
                 {"AC30", FROST_GEAR_LOOK(DIAMOND, 169, 138, 89)},
                 {"JC120", FROST_GEAR_LOOK(JAZZ, 54, 60, 64)},
                 {"ROLAND", FROST_GEAR_LOOK(JAZZ, 54, 60, 64)},
                 {"RECTIFIER", FROST_GEAR_LOOK(METAL, 174, 178, 181)},
                 {"MESA", FROST_GEAR_LOOK(METAL, 174, 178, 181)},
                 {"5150", FROST_GEAR_LOOK(STRIPE, 222, 221, 212)},
                 {"6505", FROST_GEAR_LOOK(STRIPE, 222, 221, 212)},
                 {"SOLDANO", FROST_GEAR_LOOK(HEAD, 218, 217, 203)},
                 {"SLO100", FROST_GEAR_LOOK(HEAD, 218, 217, 203)},
                 {"ORANGE", FROST_GEAR_LOOK(ORANGE, 224, 113, 40)},
                 {"ROCKER", FROST_GEAR_LOOK(ORANGE, 224, 113, 40)},
                 {"HIWATT", FROST_GEAR_LOOK(HEAD, 224, 222, 210)},
                 {"FRIEDMAN", FROST_GEAR_LOOK(HEAD, 191, 161, 98)},
                 {"BLACKSTAR", FROST_GEAR_LOOK(HEAD, 43, 45, 48)},
                 {"BOGNER", FROST_GEAR_LOOK(HEAD, 188, 161, 102)},
                 {"DIEZEL", FROST_GEAR_LOOK(METAL, 172, 179, 183)},
                 {"ENGL", FROST_GEAR_LOOK(METAL, 70, 74, 77)},
                 {"MATCHLESS", FROST_GEAR_LOOK(DIAMOND, 218, 209, 175)},
                 {"DUMBLE", FROST_GEAR_LOOK(HEAD, 148, 155, 158)},
                 {"AMPEG", FROST_GEAR_LOOK(HEAD, 164, 175, 177)}};
    unsigned i;
    unsigned found = 0;
    FrostGearLook look = gear_looks[FROST_NAM];
    if (gear_token(s, "TWEED") || gear_token(s, "5E3")) {
        FrostGearLook tweed = FROST_GEAR_LOOK(TWEED, 184, 151, 90);
        return tweed;
    }
    if (gear_token(s, "TWIN") && gear_token(s, "FENDER")) {
        FrostGearLook twin = FROST_GEAR_LOOK(TWIN, 38, 40, 44);
        return twin;
    }
    for (i = 0; i < sizeof known / sizeof known[0]; ++i) {
        if (gear_token(s, known[i].name)) {
            if (found && (look.shape != known[i].look.shape || look.paint != known[i].look.paint)) {
                return gear_looks[FROST_NAM];
            }
            look = known[i].look;
            found = 1;
        }
    }
    return look;
}
static FrostGearLook gear_cab(const char *s)
{
    FrostGearLook look = gear_looks[FROST_IR];
    if (gear_token(s, "1X12")) {
        look.shape = FROST_GEAR_CAB1;
    } else if (gear_token(s, "2X12")) {
        look.shape = FROST_GEAR_CAB2;
    } else if (gear_token(s, "4X12")) {
        look.shape = FROST_GEAR_CAB;
    }
    if (gear_token(s, "ORANGE")) {
        look.paint = COLOR(224, 113, 40);
    } else if (gear_token(s, "TWEED")) {
        look.paint = COLOR(184, 151, 90);
    } else if (gear_token(s, "VOX")) {
        look.paint = COLOR(169, 138, 89);
    }
    return look;
}
static FrostGearLook gear_slot_look(unsigned slot)
{
    unsigned type = editor.types[slot];
    char name[11];
    if (type == FROST_NAM) {
        int n = editor_integer(&editor, slot, 0);
        if (n > 0 && n <= FROST_CAPTURE_SLOTS && pick_name(0, (unsigned)n, name)) {
            return gear_capture(name);
        }
    } else if (type == FROST_IR && ir_cabs[slot] && pick_name(1, ir_cabs[slot], name)) {
        return gear_cab(name);
    }
    if (type < FROST_EFFECTS) {
        return gear_looks[type];
    }
    {
        FrostGearLook empty = FROST_GEAR_LOOK(COMPACT, 100, 100, 100);
        return empty;
    }
}
/* 32x32 logical units. Rectangles are scaled to a 32 or 64 pixel icon;
 * no framebuffer allocations, floating point, parameter writes or bitmap ROM. */
static void gear_draw(int x, int y, int scale, FrostGearLook look, unsigned on)
{
    const uint16_t silver = COLOR(189, 197, 200);
    const uint16_t black = COLOR(22, 24, 26);
    const uint16_t shadow = COLOR(5, 8, 11);
    uint16_t paint = look.paint;
    uint16_t lit = on ? COLOR(105, 255, 126) : COLOR(90, 96, 99);
    int i;
    int j;
#define FROST_GEAR_RECT(a, b, w, h, c)                                                             \
    rect(x + (a) * scale, y + (b) * scale, (w) * scale, (h) * scale, (c))
    if (look.shape >= FROST_GEAR_COMBO) {
        int head = look.shape == FROST_GEAR_HEAD || look.shape == FROST_GEAR_METAL ||
                   look.shape == FROST_GEAR_STRIPE || look.shape == FROST_GEAR_ORANGE;
        int cab = look.shape == FROST_GEAR_CAB || look.shape == FROST_GEAR_CAB2 ||
                  look.shape == FROST_GEAR_CAB1;
        int top = head ? 8 : 3;
        int height = head ? 17 : 26;
        uint16_t body = look.shape == FROST_GEAR_ORANGE || look.shape == FROST_GEAR_TWEED || cab
                            ? paint
                            : black;
        FROST_GEAR_RECT(2, top + 1, 29, height, shadow);
        FROST_GEAR_RECT(1, top, 30, height, body);
        FROST_GEAR_RECT(2, top + 1, 28, height - 2, black);
        FROST_GEAR_RECT(3, top + 2, 26, 1, silver);
        if (!cab) {
            int panel = head ? top + height - 7 : top + 2;
            FROST_GEAR_RECT(3, panel, 26, 5, paint);
            for (i = 0; i < 5; ++i) {
                FROST_GEAR_RECT(5 + i * 4, panel + 1, 2, 2, black);
                FROST_GEAR_RECT(5 + i * 4, panel + 1, 1, 1, silver);
            }
            FROST_GEAR_RECT(26, panel + 2, 2, 2, lit);
        }
        if (head) {
            FROST_GEAR_RECT(4, top + 3, 24, 6, look.shape == FROST_GEAR_METAL ? silver : black);
            for (i = 5; i < 28; i += 3) {
                FROST_GEAR_RECT(
                    i, top + 4, 1, 3, look.shape == FROST_GEAR_METAL ? black : COLOR(62, 65, 68));
            }
            if (look.shape == FROST_GEAR_STRIPE) {
                FROST_GEAR_RECT(15, top + 3, 4, 6, paint);
            }
        } else {
            int gy = cab ? top + 3 : top + 8;
            FROST_GEAR_RECT(3, gy, 26, top + height - gy - 2, COLOR(64, 64, 60));
            for (j = gy; j < top + height - 2; j += 2) {
                for (i = 3; i < 29; i += 2) {
                    FROST_GEAR_RECT(i + ((j - gy) / 2 % 2),
                                    j,
                                    1,
                                    1,
                                    look.shape == FROST_GEAR_DIAMOND ? paint
                                                                     : COLOR(119, 119, 112));
                }
            }
            if (look.shape == FROST_GEAR_JAZZ || look.shape == FROST_GEAR_TWIN ||
                look.shape == FROST_GEAR_CAB2) {
                FROST_GEAR_RECT(6, gy + 3, 8, 8, black);
                FROST_GEAR_RECT(18, gy + 3, 8, 8, black);
                FROST_GEAR_RECT(8, gy + 5, 4, 4, silver);
                FROST_GEAR_RECT(20, gy + 5, 4, 4, silver);
            } else if (look.shape == FROST_GEAR_CAB1 || look.shape == FROST_GEAR_COMBO ||
                       look.shape == FROST_GEAR_TWEED) {
                FROST_GEAR_RECT(11, gy + 2, 10, 10, black);
                FROST_GEAR_RECT(13, gy + 4, 6, 6, COLOR(113, 113, 108));
            } else if (look.shape == FROST_GEAR_CAB) {
                for (i = 0; i < 2; ++i) {
                    for (j = 0; j < 2; ++j) {
                        FROST_GEAR_RECT(7 + 12 * i, gy + 2 + 9 * j, 7, 7, black);
                        FROST_GEAR_RECT(9 + 12 * i, gy + 4 + 9 * j, 3, 3, COLOR(101, 102, 101));
                    }
                }
            }
        }
        FROST_GEAR_RECT(4, top + height, 4, 1, shadow);
        FROST_GEAR_RECT(24, top + height, 4, 1, shadow);
    } else if (look.shape == FROST_GEAR_WAH) {
        FROST_GEAR_RECT(7, 3, 18, 28, shadow);
        FROST_GEAR_RECT(6, 2, 20, 28, paint);
        FROST_GEAR_RECT(8, 3, 16, 23, black);
        FROST_GEAR_RECT(9, 4, 14, 21, COLOR(51, 54, 56));
        for (i = 5; i < 24; i += 3) {
            FROST_GEAR_RECT(9, i, 14, 1, COLOR(118, 120, 121));
        }
        FROST_GEAR_RECT(8, 25, 16, 3, black);
        FROST_GEAR_RECT(15, 26, 2, 2, lit);
    } else if (look.shape == FROST_GEAR_ROUND) {
        round_fill(x + 2 * scale, y + 3 * scale, 28 * scale, 26 * scale, 12 * scale, shadow);
        round_fill(x + 2 * scale, y + 2 * scale, 27 * scale, 26 * scale, 12 * scale, paint);
        FROST_GEAR_RECT(9, 9, 5, 5, black);
        FROST_GEAR_RECT(18, 9, 5, 5, black);
        FROST_GEAR_RECT(10, 9, 2, 1, silver);
        FROST_GEAR_RECT(19, 9, 2, 1, silver);
        FROST_GEAR_RECT(13, 20, 6, 6, black);
        FROST_GEAR_RECT(14, 21, 4, 4, silver);
        FROST_GEAR_RECT(15, 15, 2, 2, lit);
    } else {
        int wide = look.shape == FROST_GEAR_CENTAUR || look.shape == FROST_GEAR_WIDE ||
                   look.shape == FROST_GEAR_RAT || look.shape == FROST_GEAR_EQ ||
                   look.shape == FROST_GEAR_SCREEN || look.shape == FROST_GEAR_RACK ||
                   look.shape == FROST_GEAR_TAPE;
        int l = wide ? 2 : 6;
        int w = wide ? 28 : 20;
        FROST_GEAR_RECT(l + 1, 3, w, 28, shadow);
        FROST_GEAR_RECT(l, 2, w, 28, paint);
        FROST_GEAR_RECT(l + 1, 3, w - 2, 1, silver);
        FROST_GEAR_RECT(l - 1, 13, 2, 5, silver);
        FROST_GEAR_RECT(l + w - 1, 13, 2, 5, silver);
        if (look.shape == FROST_GEAR_EQ) {
            for (i = 0; i < 7; ++i) {
                FROST_GEAR_RECT(4 + i * 3, 6, 1, 15, black);
                FROST_GEAR_RECT(3 + i * 3, 9 + (i % 3) * 3, 3, 2, silver);
            }
        } else if (look.shape == FROST_GEAR_SCREEN || look.shape == FROST_GEAR_TAPE ||
                   look.shape == FROST_GEAR_RACK) {
            FROST_GEAR_RECT(l + 3, 6, w - 6, 8, black);
            FROST_GEAR_RECT(l + 5, 8, w - 10, 1, COLOR(116, 191, 189));
            for (i = 0; i < 3; ++i) {
                FROST_GEAR_RECT(l + 4 + i * 6, 17, 4, 4, black);
                FROST_GEAR_RECT(l + 5 + i * 6, 17, 2, 1, silver);
            }
        } else {
            int k = look.shape == FROST_GEAR_HINGED ? 3 : wide ? 4 : 3;
            for (i = 0; i < k; ++i) {
                int at = l + 2 + i * (w - 4) / k;
                FROST_GEAR_RECT(at, 6, 4, 4, black);
                FROST_GEAR_RECT(at + 1, 6, 2, 1, silver);
            }
            FROST_GEAR_RECT(l + 3, 13, w - 6, 1, black);
            FROST_GEAR_RECT(l + 5, 15, w - 10, 1, black);
        }
        if (look.shape == FROST_GEAR_HINGED) {
            FROST_GEAR_RECT(l + 2, 19, w - 4, 9, black);
            FROST_GEAR_RECT(l + 3, 20, w - 6, 1, COLOR(73, 76, 78));
            FROST_GEAR_RECT(l + w / 2 - 1, 27, 2, 1, silver);
        } else {
            FROST_GEAR_RECT(13, 23, 6, 5, black);
            FROST_GEAR_RECT(14, 24, 4, 3, silver);
        }
        FROST_GEAR_RECT(15, 17, 2, 2, lit);
    }
#undef FROST_GEAR_RECT
}
#undef FROST_GEAR_LOOK
