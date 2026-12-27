/* Runs the real src/keys.c (engine.h) through the bars on the host, a press of
 * each of the board's keys, own or relayed as the half under test has it. Each
 * LED against the design's formula in floating point (a two-colour palette,
 * from which an LED's strength and its colour's place along the shades decode):
 * a formula of the board alone, so the two halves' programs passing it draw one
 * press alike. The same for a run of presses that add up. Then what the formula
 * says in plain frames: how a bar rises, falls and goes out, the columns beside
 * it, the columns' feet, two presses, the colours up a column and at every
 * press, a thumb's bar on the other half, one shade. */
#include <math.h>

#include "engine.h"

/* A press: its key and time. */
struct note {
    uint32_t key, at;
};

/* The height of a press's bar in its own column t ms after it, in key units. */
static double height(double t) {
    if (t < 60) {
        return 0.9 + 1.8 * t / 60;
    }
    return t < 900 ? 2.7 * (900 - t) / 840 : 0;
}

/* The design's formula for key k at now under n presses: how high k's column
 * stands, half of a bar a unit off and nothing two off, and how far that covers
 * the key above its column's lowest one, of all the board's keys less than half
 * a unit off its x; and the colour's place, the last shade three units up.
 * Returns the strength. */
static double model(uint32_t k, uint32_t now, const struct note *notes, size_t n, double *place) {
    double x = coords[2 * k], y = coords[2 * k + 1], foot = y, top = 0;

    for (uint32_t j = 0; j < KEY_COUNT; j++) {
        if (fabs(coords[2 * j] - x) < 50) {
            foot = fmax(foot, coords[2 * j + 1]);
        }
    }
    for (size_t h = 0; h < n; h++) {
        if (now >= notes[h].at) {
            double off = fabs(coords[2 * notes[h].key] - x) / 100;
            top += height(now - notes[h].at) * fmax(0, 1 - off / 2);
        }
    }
    double up = (foot - y) / 100;
    *place = fmin(1, up / 3);
    return fmax(0, fmin(1, top - up));
}

/* A pixel of the two-colour palette, red to blue: its strength (the brightest
 * channel of 255) and the colour's place, as harness_dart.c has it. */
static void decode(struct led_rgb px, double *strength, double *place) {
    *strength = MAX(px.r, px.b) / 255.0;
    *place = px.r + px.b > 0 ? (double)px.b / (px.r + px.b) : 0.0;
}

static void note(uint32_t k) {
    if (led_of(k) >= 0) {
        press(k);
    } else {
        relayed(k);
    }
}

/* Every LED of the frame just drawn against the formula, or false, nothing
 * checked, when the formula's frame is near the cap, which would dim it. The
 * code rounds each bar down twice, a hundredth of a key each. */
static bool as_designed(uint32_t now, const struct note *notes, size_t n, size_t live) {
    double want[LED_COUNT], at[LED_COUNT], sum = 0;

    for (size_t i = 0; i < LED_COUNT; i++) {
        want[i] = model(positions[i], now, notes, n, &at[i]);
        /* the brightest channel is full, the other in its proportion */
        sum += 255 * want[i] / fmax(at[i], 1 - at[i]);
    }
    if (sum > CAP - 100) {
        return false;
    }
    for (size_t i = 0; i < LED_COUNT; i++) {
        double s, p;
        decode(strip_out[i], &s, &p);
        CHECK(strip_out[i].g == 0, "at %u ms: LED %zu has green %u", now, i, strip_out[i].g);
        CHECK(s >= want[i] - 0.01 - 0.02 * (double)live && s <= want[i] + 0.005,
              "at %u ms, key %u last: LED %zu (key %u) strength %.3f, the design's %.3f", now, notes[n - 1].key, i,
              positions[i], s, want[i]);
        if (s > 0.2) {
            CHECK(fabs(p - at[i]) <= 0.02, "at %u ms, key %u last: LED %zu (key %u) place %.3f, the design's %.3f",
                  now, notes[n - 1].key, i, positions[i], p, at[i]);
        }
    }
    return true;
}

/* A press of key k at base, frames every 10 ms through its life and past it;
 * returns the most LEDs a frame lit. */
static size_t one_press(uint32_t k, uint32_t base) {
    const struct note one = {k, base};
    size_t most = 0;

    fake_now = base;
    note(k);
    for (uint32_t t = 0; t <= BARS_MS + 200; t += 10) {
        bool m;
        most = MAX(most, frame(base + t, &m, NULL));
        CHECK(m == (t < BARS_MS), "key %u at %u ms: moving %d", k, t, m);
        CHECK(as_designed(base + t, &one, 1, 1), "key %u at %u ms: near the cap", k, t);
    }
    CHECK(dyed() == 0, "key %u: %d dyed", k, dyed());
    CHECK(live_hits() == 0, "key %u: %d hits after its life", k, live_hits());
    return most;
}

/* What the LED of key shows in the frame at now. */
static double strength_of(uint32_t key, double *place) {
    double s, p;
    decode(strip_out[led_of(key)], &s, &p);
    if (place != NULL) {
        *place = p;
    }
    return s;
}

static bool near(double a, double b) { return fabs(a - b) <= 0.03; }

/* The four keys of a column from its lowest, in the frame at now. */
static void column(const char *what, uint32_t now, const uint32_t keys[4], double a, double b, double c, double d) {
    frame(now, NULL, NULL);
    const double want[4] = {a, b, c, d};
    for (size_t j = 0; j < 4; j++) {
        double s = strength_of(keys[j], NULL);
        CHECK(near(s, want[j]), "%s: key %u, %zu up its column, %.3f, want %.3f", what, keys[j], j, s, want[j]);
    }
}

int main(void) {
    /* columns of four from their lowest keys: one, those beside it, and the
     * lowest keys two units from it; the inner column of three, and the two keys
     * of the thumbs' column half a unit off it; a thumb of the other half and
     * this half's lowest key in the column nearest it, an inner key of the other
     * half */
#ifdef HALF_RIGHT
    const uint32_t mid[4] = {42, 32, 20, 8}, before[4] = {41, 31, 19, 7}, after[4] = {43, 33, 21, 9};
    const uint32_t two_off[2] = {30, 44}, inner[3] = {30, 18, 6}, beside_inner[2] = {57, 51};
    const uint32_t far_thumb = 48, near_foot = 55, far_inner = 17;
#else
    const uint32_t mid[4] = {38, 26, 14, 2}, before[4] = {37, 25, 13, 1}, after[4] = {39, 27, 15, 3};
    const uint32_t two_off[2] = {36, 40}, inner[3] = {29, 17, 5}, beside_inner[2] = {52, 46};
    const uint32_t far_thumb = 49, near_foot = 54, far_inner = 18;
#endif
    uint32_t base = 5000;

    CHECK((EFFECTS_BUILT & LANTERN_EFFECT_BARS) != 0, "built %08x lacks the bars", (unsigned)EFFECTS_BUILT);
    CHECK(LANTERN_EFFECT_BARS == BIT(12), "bit %08x", (unsigned)LANTERN_EFFECT_BARS);

    palette_two();
    lantern_keys_light();
    frame(base, NULL, NULL);
    base += 100;
    pick(true, LANTERN_EFFECT_BARS);

    /* every key of the board, own and relayed */
    size_t most[KEY_COUNT];
    for (uint32_t k = 0; k < KEY_COUNT; k++) {
        most[k] = one_press(k, base);
        if (led_of(k) >= 0) {
            CHECK(most[k] > 3, "key %u: %zu lit at most", k, most[k]);
        }
        base += 10000;
    }
    CHECK(most[far_inner] == 0, "an inner key of the other half lit %zu here", most[far_inner]);
    CHECK(most[far_thumb] > 0, "a thumb of the other half lit nothing here");

    /* a run of presses, now a key of the half and now one of the other, 110 ms
     * apart: the bars that reach a column add up, whatever the ring's order */
    {
        struct note notes[24];
        size_t told = 0, n = 0;
        for (uint32_t t = 0; t < 24 * 110 + BARS_MS; t += 10) {
            if (t % 110 == 0 && n < ARRAY_SIZE(notes)) {
                notes[n] = (struct note){(uint32_t)(n * 23 + n / 3) % KEY_COUNT, base + t};
                fake_now = base + t;
                note(notes[n++].key);
            }
            uint32_t sum;
            frame(base + t, NULL, &sum);
            CHECK(sum <= CAP, "the run at %u ms: sum %u > CAP %u", t, sum, (unsigned)CAP);
            told += as_designed(base + t, notes, n, 4);
        }
        CHECK(told > 200, "the run: %zu frames told", told);
        base += 10000;
    }

    /* the rise, a key a frame, from the press's own frame; the fall; the end: at
     * the engine's 30 ms a frame no key moves by a tenth, so none goes out from
     * brighter than that */
    fake_now = base;
    note(mid[3]);
    column("at the press", base, mid, 0.9, 0, 0, 0);
    column("a frame on", base + 30, mid, 1, 0.8, 0, 0);
    column("at the top", base + 60, mid, 1, 1, 0.7, 0);
    column("half-way down", base + 480, mid, 1, 0.35, 0, 0);
    {
        struct led_rgb last[LED_COUNT];
        frame(base + 480, NULL, NULL);
        for (uint32_t t = 510; t <= 900; t += 30) {
            memcpy(last, strip_out, sizeof(last));
            frame(base + t, NULL, NULL);
            for (size_t i = 0; i < LED_COUNT; i++) {
                int fell = (int)maxch(last[i]) - (int)maxch(strip_out[i]);
                CHECK(fell >= 0 && fell <= 27, "the fall at %u ms: LED %zu by %d", t, i, fell);
            }
        }
        CHECK(lit_leds() == 0, "at the bar's end: %zu lit", lit_leds());
    }
    base += 10000;

    /* the columns beside it stand half as high, those two off not at all */
    fake_now = base;
    note(mid[1]);
    column("the column before", base + 60, before, 1, 0.35, 0, 0);
    column("the column after", base + 60, after, 1, 0.35, 0, 0);
    CHECK(strength_of(two_off[0], NULL) == 0 && strength_of(two_off[1], NULL) == 0, "two units off: lit");
    base += 10000;

    /* any key of the column stands the same bar */
    {
        struct led_rgb first[LED_COUNT];
        for (size_t j = 0; j < 4; j++) {
            fake_now = base;
            note(mid[j]);
            frame(base + 60, NULL, NULL);
            if (j == 0) {
                memcpy(first, strip_out, sizeof(first));
            }
            CHECK(memcmp(first, strip_out, sizeof(first)) == 0, "key %u: not the bar of key %u", mid[j], mid[0]);
            base += 10000;
        }
    }

    /* a column's foot is its own lowest key: the inner column's a row up, the
     * thumbs' at the bottom, three quarters of the bar half a unit off */
    {
        double p;
        fake_now = base;
        note(inner[0]);
        frame(base + 60, NULL, NULL);
        CHECK(near(strength_of(inner[0], &p), 1) && p == 0, "the inner column's foot: place %.3f", p);
        CHECK(near(strength_of(inner[1], NULL), 1) && near(strength_of(inner[2], NULL), 0.7),
              "the inner column: %.3f and %.3f", strength_of(inner[1], NULL), strength_of(inner[2], NULL));
        CHECK(near(strength_of(beside_inner[0], &p), 1) && p == 0, "the thumbs' foot beside it: place %.3f", p);
        CHECK(near(strength_of(beside_inner[1], NULL), 1), "the thumb above it: %.3f",
              strength_of(beside_inner[1], NULL));
        base += 10000;
    }

    /* two presses add up: a column between two pressed ones stands as a pressed
     * one, and one pressed twice stands to its top, in the first colour at its
     * foot and the last on its fourth key, at every press alike */
    fake_now = base;
    note(before[0]);
    note(after[0]);
    column("between two", base + 60, mid, 1, 1, 0.7, 0);
    base += 10000;
    for (int again = 0; again < 2; again++) {
        fake_now = base;
        note(mid[0]);
        fake_now = base + 100;
        note(mid[0]);
        column("pressed twice", base + 160, mid, 1, 1, 1, 1);
        for (size_t j = 0; j < 4; j++) {
            double p;
            strength_of(mid[j], &p);
            CHECK(fabs(p - (double)j / 3) <= 0.01, "press %d: %zu up, place %.3f", again, j, p);
        }
        base += 10000;
    }

    /* the other half's thumb, a unit and a half from this half's nearest column:
     * a quarter of its bar */
    fake_now = base;
    note(far_thumb);
    CHECK(frame(base + 60, NULL, NULL) == 1 && near(strength_of(near_foot, NULL), 0.675),
          "relayed thumb: %zu lit, %.3f at the foot", lit_leds(), strength_of(near_foot, NULL));
    base += 10000;

    /* one shade: that colour all the way up */
    palette_one();
    fake_now = base;
    note(mid[0]);
    note(mid[1]);
    for (uint32_t t = 0; t < BARS_MS; t += 10) {
        frame(base + t, NULL, NULL);
        for (size_t i = 0; i < LED_COUNT; i++) {
            CHECK(strip_out[i].r == 0 && strip_out[i].b == 0, "one shade at %u ms: LED %zu is %u,%u,%u", t, i,
                  strip_out[i].r, strip_out[i].g, strip_out[i].b);
        }
    }

    printf("bars: built %08x, %d submits, fails %d\n", (unsigned)EFFECTS_BUILT, submits, fails);
    return fails != 0;
}
