/* Shared bounded RGB565 drawing and value formatting for both editor profiles. */
static unsigned length(const char *s)
{
    unsigned n = 0;
    while (s[n]) {
        ++n;
    }
    return n;
}
static int draw_dy; /* moves what is drawn up or down (the block menu places its pictures with it);
                       0 otherwise */
static void pixel(int x, int y, uint16_t color)
{
    y += draw_dy;
    if (x >= 0 && x < 160 && y >= 0 && y < 80) {
        framebuffer[y * 160 + x] = color;
    }
}
/* Clipped once, then written row by row: the same pixels as calling pixel() for each one, without
 * its bounds check per pixel (2026-12-05: the cards and the stretched letters are mostly rects). */
static void rect(int x, int y, int width, int height, uint16_t color)
{
    int i;
    int j;
    y += draw_dy;
    if (x < 0) {
        width += x;
        x = 0;
    }
    if (y < 0) {
        height += y;
        y = 0;
    }
    if (x + width > 160) {
        width = 160 - x;
    }
    if (y + height > 80) {
        height = 80 - y;
    }
    for (j = 0; j < height; ++j) {
        uint16_t *p = framebuffer + (y + j) * 160 + x;
        for (i = 0; i < width; ++i) {
            p[i] = color;
        }
    }
}
static void line(int x, int y, int end_x, int end_y, uint16_t color)
{
    int dx = end_x - x;
    int dy = end_y - y;
    int step_x = dx < 0 ? -1 : 1;
    int step_y = dy < 0 ? -1 : 1;
    int error;
    int e2;
    if (dx < 0) {
        dx = -dx;
    }
    if (dy < 0) {
        dy = -dy;
    }
    error = dx - dy;
    for (;;) {
        pixel(x, y, color);
        if (x == end_x && y == end_y) {
            break;
        }
        e2 = 2 * error;
        if (e2 > -dy) {
            error -= dy;
            x += step_x;
        }
        if (e2 < dx) {
            error += dx;
            y += step_y;
        }
    }
}
static void arrow(int x, int y, int end_x, int end_y)
{
    line(x, y, end_x, end_y, WIRE);
    if (y == end_y) {
        int d = end_x > x ? 1 : -1;
        line(end_x, end_y, end_x - 3 * d, end_y - 2, WIRE);
        line(end_x, end_y, end_x - 3 * d, end_y + 2, WIRE);
    } else {
        line(end_x, end_y, end_x - 2, end_y - 3, WIRE);
        line(end_x, end_y, end_x + 2, end_y - 3, WIRE);
    }
}
static void text_advance(int x, int y, const char *s, uint16_t color, int advance)
{
    for (; *s; x += advance) {
        unsigned c = (unsigned char)*s++;
        unsigned col;
        unsigned row;
        if (c < ' ' || c > 'z') {
            continue;
        }
        for (col = 0; col < 5; ++col) {
            for (row = 0; row < 7; ++row) {
                if (frost_font[c - ' '][col] & (1u << row)) {
                    pixel(x + (int)col, y + (int)row, color);
                }
            }
        }
    }
}
static void text(int x, int y, const char *s, uint16_t color)
{
    text_advance(x, y, s, color, 6);
}
static char *number(char *p, unsigned n)
{
    char reversed[12];
    unsigned count = 0;
    do {
        reversed[count++] = (char)('0' + n % 10);
        n /= 10;
    } while (n);
    while (count) {
        *p++ = reversed[--count];
    }
    return p;
}
static void formatted(char *out, const Parameter *p, int value)
{
    char *s = out;
    unsigned n = value < 0 ? (unsigned)-value : (unsigned)value;
    if (p->labels && value >= p->minimum && value <= p->maximum) {
        const char *label = p->labels[value - p->minimum];
        while (*label) {
            *s++ = *label++;
        }
        *s = 0;
        return;
    }
    if (value < 0) {
        *s++ = '-';
    }
    s = number(s, n / (unsigned)p->scale);
    if (p->scale > 1) {
        unsigned divisor = (unsigned)p->scale / 10;
        *s++ = '.';
        while (divisor) {
            *s++ = (char)('0' + (n / divisor) % 10);
            divisor /= 10;
        }
    }
    {
        const char *unit = p->unit;
        while (*unit) {
            *s++ = *unit++;
        }
    }
    *s = 0;
}

/* EQ readouts share SI units across the graph, block cards and settings.
 * Work on a copy so the display never changes the underlying knob value. */
static inline void eq_formatted(char *out, const Parameter *p, int value)
{
    Parameter shown = *p;
    if (p->unit[0] == 'D' && p->unit[1] == 'B' && !p->unit[2]) {
        shown.unit = " dB";
    }
    if (p->unit[0] == 'H' && p->unit[1] == 'Z' && !p->unit[2]) {
        shown.unit = " Hz";
        if (value >= 1000 * shown.scale) {
            value = (value + 50 * shown.scale) / (100 * shown.scale);
            shown.scale = 10;
            shown.unit = " kHz";
        }
    }
    formatted(out, &shown, value);
    /* The filter slope switches carry their unit in the option label. */
    if (p->labels) {
        const unsigned n = length(out);
        if (n >= 3u && out[n - 3u] == ' ' && out[n - 2u] == 'D' && out[n - 1u] == 'B') {
            out[n - 2u] = 'd';
        }
    }
}
