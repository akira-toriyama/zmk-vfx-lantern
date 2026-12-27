/* Runs the real src/keys.c (engine.h) through the pinwheel on the host, a press
 * of each of the board's keys, own or relayed as the half under test has it.
 * Each LED against the design's formula in floating point (a two-colour
 * palette, from which an LED's strength and its colour's place along the shades
 * decode): a formula of the board alone, so the two halves' programs passing it
 * draw one press alike. Then what the formula says in plain frames: which way
 * the arms turn and how fast, their length, the colours round the key and at
 * every press, a thumb's arms on the other half, two presses, one shade. */
#include <math.h>

#include "engine.h"

/* The middle of canon's board, whose keys' x run from 0 to 1650. */
#define MIDDLE 825.0

/* A turn in the code's steps, and the code's own error in an angle: the octant's
 * ratio is at most 2.9 steps (4.1 degrees) off the arc tangent and none at a
 * multiple of 45 degrees, and it and the arms' turn are each rounded down. */
#define TURN 256.0
#define RATIO_OFF 2.9
#define ROUNDED 1.0

static double true_direction(double dx, double dy) {
    double a = atan2(dy, dx) * TURN / (2 * M_PI);
    return a < 0 ? a + TURN : a;
}

/* The angle between a and b, both in steps, on a circle of period steps. */
static double between(double a, double b, double period) {
    double d = fmod(fabs(a - b), period);
    return fmin(d, period - d);
}

/* The design's formula for LED i under one hit at key k aged t ms: full on an
 * arm's line, gone an eighth of a turn from it, full to 3 units from the key and
 * gone at 4.5, fading out over the turn; and the colour's place, 0 to the right
 * and 1 to the left. Each as the range the code's angle leaves it. */
struct range {
    double least, most;
};
static void model(uint32_t k, size_t i, double t, struct range *strength, struct range *place) {
    double dx = (double)coords[2 * positions[i]] - coords[2 * k];
    double dy = (double)coords[2 * positions[i] + 1] - coords[2 * k + 1];
    double fade = t < 1000 ? 1 - t / 1000 : 0;

    if (dx == 0 && dy == 0) {
        *strength = (struct range){fade, fade};
        *place = (struct range){0, 0};
        return;
    }
    double a = true_direction(dx, dy);
    double arm = (coords[2 * k] < MIDDLE ? 1 : -1) * t * TURN / 1000;
    double off = between(a, arm + 4 * TURN, TURN / 2);
    double ratio = dx == 0 || dy == 0 || fabs(dx) == fabs(dy) ? 0 : RATIO_OFF + ROUNDED;
    double angle = ratio + ROUNDED;
    double reach = fmax(0, fmin(1, (450 - hypot(dx, dy)) / 150));
    double round_to = between(a, 0, TURN) / (TURN / 2);

    *strength = (struct range){fmax(0, 1 - (off + angle) / 32) * reach * fade,
                               fmin(1, 1 - (off - angle) / 32) * reach * fade};
    strength->most = fmax(0, strength->most);
    *place = (struct range){round_to - ratio / (TURN / 2), round_to + ratio / (TURN / 2)};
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

/* A press of key k at base, frames every 10 ms through the turn and past it;
 * returns the most LEDs a frame lit. */
static size_t one_press(uint32_t k, uint32_t base) {
    size_t most = 0;

    fake_now = base;
    note(k);
    for (uint32_t t = 0; t <= PINWHEEL_MS + 200; t += 10) {
        uint32_t sum;
        bool m;
        most = MAX(most, frame(base + t, &m, &sum));
        CHECK(sum <= CAP, "key %u at %u ms: sum %u > CAP %u", k, t, sum, (unsigned)CAP);
        CHECK(m == (t < PINWHEEL_MS), "key %u at %u ms: moving %d", k, t, m);
        for (size_t i = 0; i < LED_COUNT; i++) {
            struct range ms, mp;
            double s, p;
            model(k, i, t, &ms, &mp);
            decode(strip_out[i], &s, &p);
            CHECK(strip_out[i].g == 0, "key %u at %u ms: LED %zu has green %u", k, t, i, strip_out[i].g);
            /* the code's 256ths round down at each of three factors */
            CHECK(s >= ms.least - 0.015 && s <= ms.most + 0.005,
                  "key %u at %u ms: LED %zu (key %u) strength %.3f, the design's %.3f to %.3f", k, t, i,
                  positions[i], s, ms.least, ms.most);
            if (s > 0.2) {
                CHECK(p >= mp.least - 0.02 && p <= mp.most + 0.02,
                      "key %u at %u ms: LED %zu (key %u) place %.3f, the design's %.3f to %.3f", k, t, i,
                      positions[i], p, mp.least, mp.most);
            }
        }
    }
    CHECK(dyed() == 0, "key %u: %d dyed", k, dyed());
    return most;
}

/* What an LED of this half shows at t ms after the press. */
static double strength_at(uint32_t base, uint32_t t, uint32_t key, double *place) {
    double s, p;
    frame(base + t, NULL, NULL);
    decode(strip_out[led_of(key)], &s, &p);
    if (place != NULL) {
        *place = p;
    }
    return s;
}

int main(void) {
    /* a key of the main block with all eight neighbours, by where they are; the
     * outer key of its row and the row inwards from it; a thumb of the other
     * half and this half's nearest to it; an inner key of the other half */
#ifdef HALF_RIGHT
    const uint32_t mid = 20, right = 21, down_right = 33, down = 32, down_left = 31, left = 19, up = 8;
    const uint32_t up_right = 9, up_left = 7;
    const uint32_t row[6] = {23, 22, 21, 20, 19, 18};
    const uint32_t far_thumb = 48, near_thumb = 49, far_inner = 17;
    const bool clockwise = false;
#else
    const uint32_t mid = 14, right = 15, down_right = 27, down = 26, down_left = 25, left = 13, up = 2;
    const uint32_t up_right = 3, up_left = 1;
    const uint32_t row[6] = {12, 13, 14, 15, 16, 17};
    const uint32_t far_thumb = 49, near_thumb = 48, far_inner = 18;
    const bool clockwise = true;
#endif
    uint32_t base = 5000;

    CHECK((EFFECTS_BUILT & LANTERN_EFFECT_PINWHEEL) != 0, "built %08x lacks the pinwheel",
          (unsigned)EFFECTS_BUILT);
    CHECK(LANTERN_EFFECT_PINWHEEL == BIT(11), "bit %08x", (unsigned)LANTERN_EFFECT_PINWHEEL);

    /* the angle itself, between every two keys of the board */
    double worst = 0;
    for (uint32_t k = 0; k < KEY_COUNT; k++) {
        for (uint32_t j = 0; j < KEY_COUNT; j++) {
            int32_t dx = (int32_t)coords[2 * j] - (int32_t)coords[2 * k];
            int32_t dy = (int32_t)coords[2 * j + 1] - (int32_t)coords[2 * k + 1];
            if (j != k) {
                double off = between(direction(dx, dy), true_direction(dx, dy), TURN);
                bool exact = dx == 0 || dy == 0 || abs(dx) == abs(dy);
                CHECK(off <= (exact ? 1e-9 : RATIO_OFF + ROUNDED), "keys %u to %u: %.2f steps off", k, j, off);
                worst = fmax(worst, off);
            }
        }
    }

    palette_two();
    lantern_keys_light();
    frame(base, NULL, NULL);
    base += 100;
    pick(true, LANTERN_EFFECT_PINWHEEL);

    /* every key of the board, own and relayed */
    size_t most[KEY_COUNT];
    for (uint32_t k = 0; k < KEY_COUNT; k++) {
        most[k] = one_press(k, base);
        CHECK(live_hits() == 0, "key %u: %d hits after the turn", k, live_hits());
        if (led_of(k) >= 0) {
            CHECK(most[k] > 3, "key %u: %zu lit at most", k, most[k]);
        }
        base += 10000;
    }
    CHECK(most[far_inner] == 0, "an inner key of the other half lit %zu here", most[far_inner]);
    CHECK(most[far_thumb] > 0, "a thumb of the other half lit nothing here");

    /* the way the arms turn, and the turn's time: along the row at the press, an
     * eighth of a turn on over one diagonal and not the other, a quarter on the
     * column, a half on the row again, each arm at the other's place */
    fake_now = base;
    note(mid);
    CHECK(strength_at(base, 0, right, NULL) >= 0.99 && strength_at(base, 0, left, NULL) >= 0.99,
          "at the press: the row not lit");
    CHECK(strength_at(base, 0, up, NULL) == 0 && strength_at(base, 0, down, NULL) == 0,
          "at the press: the column lit");
    {
        const uint32_t to[2] = {clockwise ? down_right : down_left, clockwise ? up_left : up_right};
        const uint32_t not_to[2] = {clockwise ? up_right : up_left, clockwise ? down_left : down_right};
        for (size_t j = 0; j < 2; j++) {
            double s = strength_at(base, 125, to[j], NULL);
            CHECK(s >= 0.86 && s <= 0.88, "an eighth of a turn: key %u at %.3f, want 0.875", to[j], s);
            CHECK(strength_at(base, 125, not_to[j], NULL) == 0, "an eighth of a turn: key %u lit", not_to[j]);
        }
    }
    CHECK(strength_at(base, 250, up, NULL) >= 0.74 && strength_at(base, 250, down, NULL) >= 0.74,
          "a quarter of a turn: the column not lit");
    CHECK(strength_at(base, 250, right, NULL) == 0 && strength_at(base, 250, left, NULL) == 0,
          "a quarter of a turn: the row lit");
    CHECK(strength_at(base, 500, right, NULL) >= 0.49 && strength_at(base, 500, left, NULL) >= 0.49,
          "half a turn: the row not lit");
    /* between two neighbours the arms light both, as much together as one */
    {
        const uint32_t beside = clockwise ? down_right : down_left;
        double a = strength_at(base, 63, clockwise ? right : left, NULL), c = strength_at(base, 63, beside, NULL);
        CHECK(fabs(a + c - 0.937) <= 0.02 && fabs(a - c) <= 0.01, "between two: %.3f and %.3f", a, c);
    }
    base += 10000;

    /* the length: three keys full, the fourth a third, the fifth dark */
    fake_now = base;
    note(row[0]);
    {
        const double want[6] = {1, 1, 1, 1, 1.0 / 3, 0};
        for (size_t j = 0; j < 6; j++) {
            double s = strength_at(base, 0, row[j], NULL);
            CHECK(fabs(s - want[j]) <= 0.01, "%zu keys along the row: %.3f, want %.3f", j, s, want[j]);
        }
    }
    base += 10000;

    /* the colours: the first to the right, the last to the left, half-way above
     * and below; the same at the next press, whatever the count */
    for (int again = 0; again < 2; again++) {
        double p;
        fake_now = base;
        note(mid);
        strength_at(base, 0, mid, &p);
        CHECK(p == 0, "press %d: the key's place %.3f", again, p);
        strength_at(base, 0, right, &p);
        CHECK(p == 0, "press %d: the right's place %.3f", again, p);
        strength_at(base, 0, left, &p);
        CHECK(p == 1, "press %d: the left's place %.3f", again, p);
        strength_at(base, 250, up, &p);
        CHECK(fabs(p - 0.5) <= 0.01, "press %d: above, place %.3f", again, p);
        strength_at(base, 250, down, &p);
        CHECK(fabs(p - 0.5) <= 0.01, "press %d: below, place %.3f", again, p);
        base += 10000;
    }

    /* the other half's thumb, 1.5 units from this half's: along its row at the
     * press, fully, in the colour of its side */
    {
        double p;
        fake_now = base;
        note(far_thumb);
        CHECK(strength_at(base, 0, near_thumb, &p) >= 0.99, "relayed thumb: not full here");
        CHECK(p == (clockwise ? 1 : 0), "relayed thumb: place %.3f", p);
        base += 10000;
    }

    /* two presses, the key beside both under an arm of each, at their summed
     * strength and in the stronger one's colour: the later press's, and then the
     * earlier's, whose arm is on the key as the later one's comes near it */
    {
        double s, p;
        fake_now = base;
        note(left);
        fake_now = base + 500;
        note(right);
        s = strength_at(base, 500, mid, &p);
        CHECK(s >= 0.99, "two: strength %.3f, want the sum, full", s);
        CHECK(p == 1, "two: place %.3f, want the later press's left", p);
        base += 10000;
        fake_now = base;
        note(left);
        fake_now = base + 320;
        note(down);
        s = strength_at(base, 500, mid, &p);
        CHECK(fabs(s - 0.86) <= 0.02, "two, the earlier the stronger: strength %.3f, want the sum, 0.86", s);
        CHECK(p == 0, "two, the earlier the stronger: place %.3f, want its right", p);
        base += 10000;
    }

    /* one shade: the wheel is that colour all round */
    palette_one();
    fake_now = base;
    note(mid);
    for (uint32_t t = 0; t < PINWHEEL_MS; t += 10) {
        frame(base + t, NULL, NULL);
        for (size_t i = 0; i < LED_COUNT; i++) {
            CHECK(strip_out[i].r == 0 && strip_out[i].b == 0, "one shade at %u ms: LED %zu is %u,%u,%u", t, i,
                  strip_out[i].r, strip_out[i].g, strip_out[i].b);
        }
    }

    printf("pinwheel: built %08x, %d submits, the angle at most %.2f steps off, fails %d\n",
           (unsigned)EFFECTS_BUILT, submits, worst, fails);
    return fails != 0;
}
