#ifndef FROST_KNOB_VIEW_H
#define FROST_KNOB_VIEW_H
/* Block settings as knobs (slot_editor.h render): three numeric parameters a page, each a knob in
 * the effect's colour on a grey 270-degree track, its name over it, the selected one framed in the
 * effect's colour. Integer maths only (no float or libm on the controller). Needs
 * pixel/rect/line/text/length (draw.h), text_bold, round_box, round_fill, chain_dim (chain_view.h)
 * and the colours BG/INK. */

/* sin(d) * 1024 for d = 0..90 degrees */
static const uint16_t knob_sin_q10[91] = {
    0,    18,   36,   54,   71,   89,   107,  125,  143,  160,  178, 195, 213, 230, 248,  265,
    282,  299,  316,  333,  350,  367,  384,  400,  416,  433,  449, 465, 481, 496, 512,  527,
    543,  558,  573,  587,  602,  616,  630,  644,  658,  672,  685, 698, 711, 724, 737,  749,
    761,  773,  784,  796,  807,  818,  828,  839,  849,  859,  868, 878, 887, 896, 904,  912,
    920,  928,  935,  943,  949,  956,  962,  968,  974,  979,  984, 989, 994, 998, 1002, 1005,
    1008, 1011, 1014, 1016, 1018, 1020, 1022, 1023, 1023, 1024, 1024};
static int knob_sin(int d) /* d in degrees, any value */
{
    d %= 360;
    if (d < 0) {
        d += 360;
    }
    if (d <= 90) {
        return knob_sin_q10[d];
    }
    if (d <= 180) {
        return knob_sin_q10[180 - d];
    }
    if (d <= 270) {
        return -(int)knob_sin_q10[d - 180];
    }
    return -(int)knob_sin_q10[360 - d];
}
/* The point at angle `a` (0 = straight up, clockwise) and radius r around (cx, cy). */
static void knob_point(int cx, int cy, int a, int r, int *x, int *y)
{
    int s = knob_sin(a);
    int c;
    *x = cx + (s * r + (s >= 0 ? 512 : -512)) / 1024; /* rounds to the nearest pixel */
    c = knob_sin(a + 90);
    *y = cy - (c * r + (c >= 0 ? 512 : -512)) / 1024;
}
static void knob_disc(int cx, int cy, int r, uint16_t color)
{
    int dy;
    for (dy = -r; dy <= r; ++dy) {
        int dx = 0;
        while ((dx + 1) * (dx + 1) + dy * dy <= r * r + r) {
            ++dx;
        }
        rect(cx - dx, cy + dy, 2 * dx + 1, 1, color);
    }
}
static void knob_ring(int cx, int cy, int r, uint16_t color)
{
    int a;
    for (a = 0; a < 360; a += 4) {
        int x;
        int y;
        knob_point(cx, cy, a, r, &x, &y);
        pixel(x, y, color);
    }
}
#define KNOB_TRACK COLOR(52, 60, 72)
/* One knob: centre (cx, cy), `permille` 0..1000 of its range, `R` the outer radius of its track
 * (the track is 3 px wide, R-2..R; the body is two thirds of R; the pointer reaches the body's
 * edge). */
static void knob_draw(int cx, int cy, unsigned permille, uint16_t color, uint16_t ink, int R)
{
    int a;
    int r;
    int x;
    int y;
    int at;
    int body = R * 2 / 3;
    if (permille > 1000u) {
        permille = 1000u;
    }
    at = -135 + (int)permille * 270 / 1000;
    for (a = -135; a <= 135; a += 2) {
        for (r = R - 2; r <= R; ++r) {
            knob_point(cx, cy, a, r, &x, &y);
            pixel(x, y, KNOB_TRACK);
        }
    }
    for (r = -1; r <= 1; ++r) {
        knob_point(cx, cy, -135 + 135 * (r + 1), R, &x, &y);
        rect(x - 1, y - 1, 2, 2, KNOB_TRACK);
    } /* ends and the middle mark */
    for (a = at - 4; a <= at + 4; a += 2) {
        for (r = R - 3; r <= R + 1; ++r) {
            knob_point(cx, cy, a, r, &x, &y);
            pixel(x, y, color);
        } /* the value mark on the track */
    }
    knob_disc(cx, cy, body, color);
    knob_ring(cx, cy, body - 3, chain_dim(color));
    for (r = 0; r <= body - 1; ++r) {
        knob_point(cx, cy, at, r, &x, &y);
        rect(x, y, 2, 2, ink);
    } /* the pointer, 2 px wide */
}
/* A parameter with labels as a switch in the knobs' look: `n` positions, `at` the current one
 * (0..n-1), centred on cx. Two positions: a slide toggle (a pill track, the thumb in the effect's
 * colour left on the first word, right on the second, the track lit dim then), in y 34..51. More: a
 * rotary selector (the knob's body, a tick per position, the chosen one lit and the pointer on it),
 * in y 25..59. The caller writes the word under it (y SWITCH_WORD_Y(n)). */
#define SWITCH_WORD_Y(n) ((n) == 2u ? 63 : 66)
static void switch_draw(int cx, unsigned n, unsigned at, uint16_t color, uint16_t ink)
{
    if (n < 2u) {
        n = 2u;
    }
    if (at >= n) {
        at = n - 1u;
    }
    if (n == 2u) {
        int x = cx - 20;
        int y = 34;
        int w = 40;
        int h = 18;
        int cy = y + h / 2;
        int tx = at ? x + w - 10 : x + 9;
        round_fill(x, y, w, h, h / 2, at ? chain_dim(color) : KNOB_TRACK);
        knob_disc(tx, cy, 7, color);
        rect(tx - 2, cy - 3, 1, 7, chain_dim(color));
        rect(tx + 1, cy - 3, 1, 7, chain_dim(color)); /* the thumb's grip */
    } else {
        int cy = 44;
        int R = 17;
        int span = (int)(n - 1u) * 60 > 270 ? 270 : (int)(n - 1u) * 60;
        int body = 12;
        int a;
        int r;
        int x;
        int y;
        unsigned i;
        for (i = 0; i < n; ++i) {
            int ang = -span / 2 + (int)i * span / (int)(n - 1u);
            int lit = i == at; /* the ticks */
            for (r = R - 4; r <= R + lit; ++r) {
                knob_point(cx, cy, ang, r, &x, &y);
                rect(x - lit, y - lit, 2 + lit, 2 + lit, lit ? color : KNOB_TRACK);
            }
        }
        a = -span / 2 + (int)at * span / (int)(n - 1u);
        knob_disc(cx, cy, body, color);
        knob_ring(cx, cy, body - 3, chain_dim(color));
        for (r = 0; r <= body - 1; ++r) {
            knob_point(cx, cy, a, r, &x, &y);
            rect(x, y, 2, 2, ink);
        } /* the pointer */
    }
}

/* ---- the block menu's other controls, in the knobs' look (centre cx, the picture in y 26..60)
 * ---- */
/* POSITION: the block's place in the chain, big in the middle, and one sphere a slot around it (the
 * chain order, input at the left end of the arc), each in its block's colour, an empty slot dark;
 * the place shown is ringed. */
static void
pos_dial(int cx, int cy, unsigned shown, unsigned count, const uint16_t *colors, const uint8_t *lit)
{
    unsigned i;
    int x;
    int y;
    char num[3] = {0, 0, 0};
    for (i = 0; i < count; ++i) {
        unsigned swept = count > 1u ? i * 270u / (count - 1u) : 0u;
        int a = -135 + (int)swept;
        knob_point(cx, cy, a, 20, &x, &y);
        if (i == shown) {
            knob_disc(x, y, 4, INK);
        }
        knob_disc(x, y, i == shown ? 2 : 3, lit[i] ? colors[i] : BG);
        if (!lit[i] && i != shown) {
            knob_ring(x, y, 3, CHAIN_DOT);
        }
    }
    num[0] = (char)('1' + shown);
    text_big(cx - (1 * 18 - 3) / 2, cy - 10, num, INK, 3);
}
/* REMOVE: a trash can as tall as a knob, lines 3 px wide like the knobs' track (y cy-22..cy+18). */
static void icon_trash(int cx, int cy, uint16_t color)
{
    rect(cx - 5, cy - 22, 10, 3, color);
    rect(cx - 5, cy - 22, 3, 6, color);
    rect(cx + 2, cy - 22, 3, 6, color);   /* handle */
    rect(cx - 14, cy - 17, 28, 3, color); /* lid */
    rect(cx - 11, cy - 12, 3, 30, color);
    rect(cx + 8, cy - 12, 3, 30, color);
    rect(cx - 11, cy + 16, 22, 3, color); /* bin */
    rect(cx - 5, cy - 8, 3, 21, color);
    rect(cx + 2, cy - 8, 3, 21, color); /* ribs */
}
/* BACK: an X in a circle as big as a knob (its track's radius `R`, 3 px wide like the track). */
static void icon_back(int cx, int cy, int R, uint16_t color)
{
    int a;
    int r;
    int x;
    int y;
    int k;
    for (a = 0; a < 360; a += 2) {
        for (r = R - 2; r <= R; ++r) {
            knob_point(cx, cy, a, r, &x, &y);
            pixel(x, y, color);
        }
    }
    for (k = -8; k <= 8; ++k) {
        rect(cx + k - 1, cy + k - 1, 3, 3, color);
        rect(cx + k - 1, cy - k - 1, 3, 3, color);
    }
}
#endif
