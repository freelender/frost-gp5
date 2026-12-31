/* Original low-resolution equipment art; model-inspired, not product logos.
 * Indexed by Frost runtime effect type; palette/profile mirrors Virtual Rig. */
enum {
    GEAR_COMPACT,
    GEAR_HINGED,
    GEAR_CENTAUR,
    GEAR_WIDE,
    GEAR_RAT,
    GEAR_ROUND,
    GEAR_RACK,
    GEAR_WAH,
    GEAR_EQ,
    GEAR_SCREEN,
    GEAR_TAPE,
    GEAR_COMBO,
    GEAR_TWIN,
    GEAR_DIAMOND,
    GEAR_JAZZ,
    GEAR_HEAD,
    GEAR_METAL,
    GEAR_STRIPE,
    GEAR_CAB,
    GEAR_CAB2,
    GEAR_CAB1,
    GEAR_ORANGE,
    GEAR_TWEED
};
typedef struct {
    uint8_t shape;
    uint16_t paint;
} GearLook;
#define LOOK(s, r, g, b) {GEAR_##s, COLOR(r, g, b)}
static const GearLook gear_looks[FROST_EFFECTS] = {
    LOOK(COMPACT, 233, 229, 217), /* 0 GAIN */
    LOOK(SCREEN, 74, 80, 87),     /* 1 GATE */
    LOOK(EQ, 117, 131, 139),      /* 2 EQ */
    LOOK(CAB, 50, 52, 55),        /* 3 IR */
    LOOK(COMPACT, 183, 104, 40),  /* 4 DRIVE */
    LOOK(SCREEN, 70, 108, 69),    /* 5 DELAY */
    LOOK(WIDE, 50, 107, 106),     /* 6 CHORUS */
    LOOK(WIDE, 50, 107, 106),     /* 7 FLANGE */
    LOOK(RACK, 228, 228, 223),    /* 8 REVERB */
    LOOK(COMPACT, 56, 119, 68),   /* 9 SCREAM */
    LOOK(HINGED, 46, 98, 173),    /* 10 BLUESY */
    LOOK(CENTAUR, 199, 165, 96),  /* 11 HORSE */
    LOOK(WIDE, 36, 36, 39),       /* 12 BREAK */
    LOOK(COMPACT, 230, 224, 208), /* 13 OBSESS */
    LOOK(HINGED, 221, 99, 32),    /* 14 ORANGE */
    LOOK(RAT, 36, 38, 41),        /* 15 MOUSE */
    LOOK(COMPACT, 217, 175, 40),  /* 16 PLUS */
    LOOK(HINGED, 241, 238, 227),  /* 17 DIGI */
    LOOK(HINGED, 183, 78, 120),   /* 18 BBD */
    LOOK(HINGED, 23, 25, 26),     /* 19 SPACE */
    LOOK(RACK, 170, 148, 105),    /* 20 SPRING */
    LOOK(COMPACT, 223, 123, 40),  /* 21 PHASE */
    LOOK(HINGED, 83, 178, 207),   /* 22 WARM */
    LOOK(WIDE, 191, 194, 181),    /* 23 LADY */
    LOOK(WIDE, 114, 123, 131),    /* 24 JET */
    LOOK(WIDE, 36, 35, 35),       /* 25 VIBE */
    LOOK(HINGED, 67, 106, 179),   /* 26 WARBLE */
    LOOK(HINGED, 57, 128, 74),    /* 27 TREM */
    LOOK(WIDE, 184, 189, 185),    /* 28 OCTAVE */
    LOOK(COMPACT, 186, 46, 50),   /* 29 SQUASH */
    LOOK(COMPACT, 48, 61, 71),    /* 30 BLEND */
    LOOK(EQ, 164, 169, 172),      /* 31 EQ-9 */
    LOOK(HINGED, 229, 225, 211),  /* 32 NOISE */
    LOOK(RACK, 169, 176, 185),    /* 33 NAM */
    LOOK(WIDE, 95, 128, 65),      /* 34 DROP */
    LOOK(HINGED, 216, 220, 224),  /* 35 NOISEX */
    LOOK(RACK, 92, 113, 121),     /* 36 MB-CMP */
    LOOK(RACK, 158, 171, 173),    /* 37 HLPF */
    LOOK(SCREEN, 74, 80, 87),     /* 38 LPF */
    LOOK(HINGED, 176, 161, 62),   /* 39 ENVWAH */
    LOOK(WIDE, 139, 140, 128),    /* 40 RANGER */
    LOOK(WIDE, 191, 156, 91),     /* 41 FOXY */
    LOOK(TAPE, 82, 110, 74),      /* 42 TAPE */
    LOOK(ROUND, 198, 59, 50),     /* 43 FACE */
    LOOK(HINGED, 227, 199, 90),   /* 44 ACOUST */
    LOOK(COMBO, 38, 40, 44),      /* 45 US-DLX */
    LOOK(TWIN, 38, 40, 44),       /* 46 US-DBL */
    LOOK(DIAMOND, 169, 138, 89),  /* 47 CHIME */
    LOOK(JAZZ, 54, 60, 64),       /* 48 JAZZ */
    LOOK(HEAD, 196, 166, 107),    /* 49 UK-800 */
    LOOK(METAL, 174, 178, 181),   /* 50 CALI */
    LOOK(STRIPE, 222, 221, 212),  /* 51 BROWN */
    LOOK(WIDE, 50, 107, 106),     /* 52 ROTARY */
    LOOK(WIDE, 50, 107, 106),     /* 53 RING */
    LOOK(RAT, 169, 54, 55),       /* 54 CRUSH */
    LOOK(WIDE, 50, 107, 106),     /* 55 H-TREM */
    LOOK(WIDE, 185, 183, 173),    /* 56 BIG PI */
    LOOK(COMPACT, 183, 104, 40),  /* 57 BOOST */
    LOOK(HINGED, 38, 39, 42),     /* 58 SWELL */
    LOOK(EQ, 41, 44, 48),         /* 59 CALIEQ */
    LOOK(SCREEN, 70, 108, 69),    /* 60 PING */
    LOOK(HEAD, 218, 217, 203),    /* 61 SL-100 */
    LOOK(HINGED, 219, 170, 25),   /* 62 YELLOW */
    LOOK(HINGED, 36, 36, 37),     /* 63 MEGA */
    LOOK(HINGED, 41, 42, 43),     /* 64 SAW */
    LOOK(HINGED, 161, 163, 162),  /* 65 BLAST */
    LOOK(HINGED, 134, 92, 53),    /* 66 BASS */
    LOOK(WAH, 37, 39, 42),        /* 67 WAH */
    LOOK(RACK, 228, 228, 223),    /* 68 SHIMMER */
    LOOK(COMPACT, 183, 104, 40),  /* 69 TAPESAT */
    LOOK(COMPACT, 188, 179, 174), /* 70 FREEZE */
    LOOK(RACK, 228, 228, 223),    /* 71 REVERSE */
    LOOK(TAPE, 167, 130, 88),     /* 72 LOFI */
    LOOK(RACK, 228, 228, 223),    /* 73 VERBITY2 */
    LOOK(RACK, 228, 228, 223),    /* 74 DUCKVERB */
    LOOK(RACK, 100, 116, 125),    /* 75 CLEARCOAT */
    LOOK(RAT, 169, 54, 55),       /* 76 CLIPPER */
    LOOK(COMPACT, 224, 223, 216), /* 77 DOUBLER */
    LOOK(SCREEN, 222, 223, 224),  /* 78 LINESEL */
    LOOK(SCREEN, 96, 133, 164),   /* 79 RAINSEL */
    LOOK(SCREEN, 87, 99, 109),    /* 80 DUALECHO */
    LOOK(WIDE, 216, 214, 202),    /* 81 OCTAVIA */
    LOOK(HINGED, 115, 165, 190),  /* 82 SLICER */
    LOOK(RACK, 185, 187, 186),    /* 83 OPTO */
    LOOK(SCREEN, 76, 115, 122),   /* 84 SPLIT */
    LOOK(HEAD, 164, 175, 177),    /* 85 BASSAMP */
    LOOK(HINGED, 152, 107, 64),   /* 86 SUBOCT */
    LOOK(COMPACT, 72, 100, 119),  /* 87 BASSWAH */
    LOOK(COMPACT, 197, 167, 124), /* 88 CLEARDRV */
    LOOK(RACK, 161, 166, 176),    /* 89 DEESS */
    LOOK(COMPACT, 149, 61, 53),   /* 90 EXCITER */
    LOOK(WIDE, 50, 107, 106),     /* 91 STUTTER */
    LOOK(WIDE, 50, 107, 106),     /* 92 TAPESTOP */
    LOOK(WIDE, 50, 107, 106),     /* 93 GLITCH */
    LOOK(RAT, 169, 54, 55),       /* 94 FRACTURE */
    LOOK(WIDE, 50, 107, 106),     /* 95 AUTOPAN */
    LOOK(SCREEN, 70, 108, 69),    /* 96 PITCHDLY */
    LOOK(WIDE, 183, 49, 41),      /* 97 RICOCHET */
    LOOK(WIDE, 50, 107, 106),     /* 98 FILTRAMP */
    LOOK(WIDE, 50, 107, 106),     /* 99 HAVOC */
    LOOK(COMPACT, 183, 104, 40),  /* 100 BASSDRV */
    LOOK(WIDE, 95, 128, 65),      /* 101 FREQOUT */
    LOOK(COMPACT, 149, 61, 53),   /* 102 POINT */
    LOOK(COMPACT, 149, 61, 53),   /* 103 GATELOPE */
    LOOK(COMPACT, 149, 61, 53),   /* 104 POWERSAG */
    LOOK(WIDE, 95, 128, 65),      /* 105 NASTY */
    LOOK(WIDE, 50, 107, 106),     /* 106 ENSEMBLE */
    LOOK(WIDE, 50, 107, 106),     /* 107 FLUTTER */
    LOOK(WIDE, 50, 107, 106),     /* 108 FORMANT */
    LOOK(COMPACT, 190, 121, 95),  /* 109 ANTDLY */
    LOOK(WIDE, 50, 107, 106),     /* 110 STEPS */
    LOOK(WIDE, 144, 157, 157),    /* 111 SYNTH */
    LOOK(WAH, 183, 52, 45),       /* 112 WHAMMY */
    LOOK(WIDE, 228, 223, 208),    /* 113 GRAIN */
    LOOK(WIDE, 155, 175, 168),    /* 114 PAD */
    LOOK(WIDE, 53, 103, 147),     /* 115 HARMNY */
    LOOK(EQ, 172, 154, 96),       /* 116 BASSEQ */
    LOOK(EQ, 115, 156, 174),      /* 117 PARAMETRIC EQ */
    LOOK(EQ, 117, 131, 139),      /* 118 GE5 */
    LOOK(EQ, 172, 154, 96),       /* 119 GE7 */
    LOOK(EQ, 115, 156, 174),      /* 120 PEQ1 */
    LOOK(EQ, 115, 156, 174),      /* 121 PEQ2 */
    LOOK(EQ, 115, 156, 174),      /* 122 LH SHELF */
    LOOK(RACK, 195, 162, 112),    /* 123 PLATE */
};

/* Match only unambiguous tokens from the visible stored name; unrecognized
 * captures keep a neutral capture rack. No audio/storage mutation. */
static int gear_token(const char *s, const char *word)
{
    unsigned i, j;
    for (i = 0; s[i]; ++i) {
        if (i && s[i - 1] != ' ' && s[i - 1] != '-' && s[i - 1] != '_' && s[i - 1] != '.') {
            continue;
        }
        for (j = 0; word[j] && s[i + j] == word[j]; ++j)
            ;
        if (!word[j] && (!s[i + j] || s[i + j] == ' ' || s[i + j] == '-' || s[i + j] == '_' ||
                         s[i + j] == '.')) {
            return 1;
        }
    }
    return 0;
}
static GearLook gear_capture(const char *s)
{
    static const struct {
        const char *name;
        GearLook look;
    } known[] = {{"JCM", LOOK(HEAD, 196, 166, 107)},
                 {"JCM800", LOOK(HEAD, 196, 166, 107)},
                 {"JUBILEE", LOOK(HEAD, 190, 192, 190)},
                 {"PLEXI", LOOK(HEAD, 196, 166, 107)},
                 {"MARSHALL", LOOK(HEAD, 196, 166, 107)},
                 {"DELUXE", LOOK(COMBO, 38, 40, 44)},
                 {"TWIN", LOOK(TWIN, 38, 40, 44)},
                 {"FENDER", LOOK(COMBO, 38, 40, 44)},
                 {"TWEED", LOOK(TWEED, 184, 151, 90)},
                 {"5E3", LOOK(TWEED, 184, 151, 90)},
                 {"VOX", LOOK(DIAMOND, 169, 138, 89)},
                 {"AC30", LOOK(DIAMOND, 169, 138, 89)},
                 {"JC120", LOOK(JAZZ, 54, 60, 64)},
                 {"ROLAND", LOOK(JAZZ, 54, 60, 64)},
                 {"RECTIFIER", LOOK(METAL, 174, 178, 181)},
                 {"MESA", LOOK(METAL, 174, 178, 181)},
                 {"5150", LOOK(STRIPE, 222, 221, 212)},
                 {"6505", LOOK(STRIPE, 222, 221, 212)},
                 {"SOLDANO", LOOK(HEAD, 218, 217, 203)},
                 {"SLO100", LOOK(HEAD, 218, 217, 203)},
                 {"ORANGE", LOOK(ORANGE, 224, 113, 40)},
                 {"ROCKER", LOOK(ORANGE, 224, 113, 40)},
                 {"HIWATT", LOOK(HEAD, 224, 222, 210)},
                 {"FRIEDMAN", LOOK(HEAD, 191, 161, 98)},
                 {"BLACKSTAR", LOOK(HEAD, 43, 45, 48)},
                 {"BOGNER", LOOK(HEAD, 188, 161, 102)},
                 {"DIEZEL", LOOK(METAL, 172, 179, 183)},
                 {"ENGL", LOOK(METAL, 70, 74, 77)},
                 {"MATCHLESS", LOOK(DIAMOND, 218, 209, 175)},
                 {"DUMBLE", LOOK(HEAD, 148, 155, 158)},
                 {"AMPEG", LOOK(HEAD, 164, 175, 177)}};
    unsigned i, found = 0;
    GearLook look = gear_looks[FROST_NAM];
    if (gear_token(s, "TWEED") || gear_token(s, "5E3")) {
        GearLook tweed = LOOK(TWEED, 184, 151, 90);
        return tweed;
    }
    if (gear_token(s, "TWIN") && gear_token(s, "FENDER")) {
        GearLook twin = LOOK(TWIN, 38, 40, 44);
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
static GearLook gear_cab(const char *s)
{
    GearLook look = gear_looks[FROST_IR];
    if (gear_token(s, "1X12")) {
        look.shape = GEAR_CAB1;
    } else if (gear_token(s, "2X12")) {
        look.shape = GEAR_CAB2;
    } else if (gear_token(s, "4X12")) {
        look.shape = GEAR_CAB;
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
static GearLook gear_slot_look(unsigned slot)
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
        GearLook empty = LOOK(COMPACT, 100, 100, 100);
        return empty;
    }
}
/* 32x32 logical units. Rectangles are scaled to a 32 or 64 pixel icon;
 * no framebuffer allocations, floating point, parameter writes or bitmap ROM. */
static void gear_draw(int x, int y, int scale, GearLook look, unsigned on)
{
    const uint16_t silver = COLOR(189, 197, 200), black = COLOR(22, 24, 26),
                   shadow = COLOR(5, 8, 11);
    uint16_t paint = look.paint, lit = on ? COLOR(105, 255, 126) : COLOR(90, 96, 99);
    int i, j;
#define R(a, b, w, h, c) rect(x + (a) * scale, y + (b) * scale, (w) * scale, (h) * scale, (c))
    if (look.shape >= GEAR_COMBO) {
        int head = look.shape == GEAR_HEAD || look.shape == GEAR_METAL ||
                   look.shape == GEAR_STRIPE || look.shape == GEAR_ORANGE;
        int cab = look.shape == GEAR_CAB || look.shape == GEAR_CAB2 || look.shape == GEAR_CAB1;
        int top = head ? 8 : 3, height = head ? 17 : 26;
        uint16_t body =
            look.shape == GEAR_ORANGE || look.shape == GEAR_TWEED || cab ? paint : black;
        R(2, top + 1, 29, height, shadow);
        R(1, top, 30, height, body);
        R(2, top + 1, 28, height - 2, black);
        R(3, top + 2, 26, 1, silver);
        if (!cab) {
            int panel = head ? top + height - 7 : top + 2;
            R(3, panel, 26, 5, paint);
            for (i = 0; i < 5; ++i) {
                R(5 + i * 4, panel + 1, 2, 2, black);
                R(5 + i * 4, panel + 1, 1, 1, silver);
            }
            R(26, panel + 2, 2, 2, lit);
        }
        if (head) {
            R(4, top + 3, 24, 6, look.shape == GEAR_METAL ? silver : black);
            for (i = 5; i < 28; i += 3) {
                R(i, top + 4, 1, 3, look.shape == GEAR_METAL ? black : COLOR(62, 65, 68));
            }
            if (look.shape == GEAR_STRIPE) {
                R(15, top + 3, 4, 6, paint);
            }
        } else {
            int gy = cab ? top + 3 : top + 8;
            R(3, gy, 26, top + height - gy - 2, COLOR(64, 64, 60));
            for (j = gy; j < top + height - 2; j += 2) {
                for (i = 3; i < 29; i += 2) {
                    R(i + ((j - gy) / 2 % 2),
                      j,
                      1,
                      1,
                      look.shape == GEAR_DIAMOND ? paint : COLOR(119, 119, 112));
                }
            }
            if (look.shape == GEAR_JAZZ || look.shape == GEAR_TWIN || look.shape == GEAR_CAB2) {
                R(6, gy + 3, 8, 8, black);
                R(18, gy + 3, 8, 8, black);
                R(8, gy + 5, 4, 4, silver);
                R(20, gy + 5, 4, 4, silver);
            } else if (look.shape == GEAR_CAB1 || look.shape == GEAR_COMBO ||
                       look.shape == GEAR_TWEED) {
                R(11, gy + 2, 10, 10, black);
                R(13, gy + 4, 6, 6, COLOR(113, 113, 108));
            } else if (look.shape == GEAR_CAB) {
                for (i = 0; i < 2; ++i) {
                    for (j = 0; j < 2; ++j) {
                        R(7 + 12 * i, gy + 2 + 9 * j, 7, 7, black);
                        R(9 + 12 * i, gy + 4 + 9 * j, 3, 3, COLOR(101, 102, 101));
                    }
                }
            }
        }
        R(4, top + height, 4, 1, shadow);
        R(24, top + height, 4, 1, shadow);
    } else if (look.shape == GEAR_WAH) {
        R(7, 3, 18, 28, shadow);
        R(6, 2, 20, 28, paint);
        R(8, 3, 16, 23, black);
        R(9, 4, 14, 21, COLOR(51, 54, 56));
        for (i = 5; i < 24; i += 3) {
            R(9, i, 14, 1, COLOR(118, 120, 121));
        }
        R(8, 25, 16, 3, black);
        R(15, 26, 2, 2, lit);
    } else if (look.shape == GEAR_ROUND) {
        round_fill(x + 2 * scale, y + 3 * scale, 28 * scale, 26 * scale, 12 * scale, shadow);
        round_fill(x + 2 * scale, y + 2 * scale, 27 * scale, 26 * scale, 12 * scale, paint);
        R(9, 9, 5, 5, black);
        R(18, 9, 5, 5, black);
        R(10, 9, 2, 1, silver);
        R(19, 9, 2, 1, silver);
        R(13, 20, 6, 6, black);
        R(14, 21, 4, 4, silver);
        R(15, 15, 2, 2, lit);
    } else {
        int wide = look.shape == GEAR_CENTAUR || look.shape == GEAR_WIDE ||
                   look.shape == GEAR_RAT || look.shape == GEAR_EQ || look.shape == GEAR_SCREEN ||
                   look.shape == GEAR_RACK || look.shape == GEAR_TAPE;
        int l = wide ? 2 : 6, w = wide ? 28 : 20;
        R(l + 1, 3, w, 28, shadow);
        R(l, 2, w, 28, paint);
        R(l + 1, 3, w - 2, 1, silver);
        R(l - 1, 13, 2, 5, silver);
        R(l + w - 1, 13, 2, 5, silver);
        if (look.shape == GEAR_EQ) {
            for (i = 0; i < 7; ++i) {
                R(4 + i * 3, 6, 1, 15, black);
                R(3 + i * 3, 9 + (i % 3) * 3, 3, 2, silver);
            }
        } else if (look.shape == GEAR_SCREEN || look.shape == GEAR_TAPE ||
                   look.shape == GEAR_RACK) {
            R(l + 3, 6, w - 6, 8, black);
            R(l + 5, 8, w - 10, 1, COLOR(116, 191, 189));
            for (i = 0; i < 3; ++i) {
                R(l + 4 + i * 6, 17, 4, 4, black);
                R(l + 5 + i * 6, 17, 2, 1, silver);
            }
        } else {
            int k = look.shape == GEAR_HINGED ? 3 : wide ? 4 : 3;
            for (i = 0; i < k; ++i) {
                int at = l + 2 + i * (w - 4) / k;
                R(at, 6, 4, 4, black);
                R(at + 1, 6, 2, 1, silver);
            }
            R(l + 3, 13, w - 6, 1, black);
            R(l + 5, 15, w - 10, 1, black);
        }
        if (look.shape == GEAR_HINGED) {
            R(l + 2, 19, w - 4, 9, black);
            R(l + 3, 20, w - 6, 1, COLOR(73, 76, 78));
            R(l + w / 2 - 1, 27, 2, 1, silver);
        } else {
            R(13, 23, 6, 5, black);
            R(14, 24, 4, 3, silver);
        }
        R(15, 17, 2, 2, lit);
    }
#undef R
}
#undef LOOK
