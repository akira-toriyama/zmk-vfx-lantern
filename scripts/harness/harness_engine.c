/* What the engine (src/keys.c) does for every effect that a press starts,
 * checked over a table of them: a press draws and moves for the effect's life
 * and is gone at it; no frame passes the cap; with the crossing ring both
 * draw, each to its own life, and the frame moves until the longer ends; a
 * change of the pick and a blank drop the presses; and a spent press stays gone
 * when the ring's 18-bit time comes round to it again. What an effect looks like
 * is its own program's to check. */
#include "engine.h"

/* One line an effect, its life the design's: on canon's board no effect's
 * life is the board's. The layer keys are not here: no press starts them, and
 * their life is 0 (harness_layer.c). */
static const struct {
    const char *name;
    uint32_t bit, life;
} table[] = {
    {"thin ring", LANTERN_EFFECT_THIN_RING, RING_MS},
    {"disc", LANTERN_EFFECT_DISC, DISC_MS},
    {"stain", LANTERN_EFFECT_STAIN, RING_MS},
    {"cross ring", LANTERN_EFFECT_CROSS_RING, CROSS_MS},
    {"beams", LANTERN_EFFECT_BEAMS, BEAMS_MS},
    {"water", LANTERN_EFFECT_WATER, WATER_MS},
    {"dart", LANTERN_EFFECT_DART, DART_MS},
    {"heatmap", LANTERN_EFFECT_HEATMAP, HEATMAP_MS},
    {"pinwheel", LANTERN_EFFECT_PINWHEEL, PINWHEEL_MS},
    {"bars", LANTERN_EFFECT_BARS, BARS_MS},
};

/* A press from base: the frames through its life and at its end. The dye is
 * the stain's alone, and outlives its ring. */
static void life(const char *name, uint32_t key, uint32_t ms, uint32_t base) {
    bool m;
    fake_now = base;
    press(key);
    size_t lit_n = frame(base + 100, &m, NULL);
    CHECK(lit_n > 1 && m, "%s: %zu lit at 100 ms, moving %d", name, lit_n, m);
    frame(base + ms - 10, &m, NULL);
    CHECK(live_hits() == 1 && m, "%s: %d hits, moving %d just before its life", name, live_hits(), m);
    lit_n = frame(base + ms, &m, NULL);
    CHECK(live_hits() == 0 && !m && lit_n == (size_t)dyed(), "%s: %d hits, moving %d, %zu lit at its life",
          name, live_hits(), m, lit_n);
    /* the time comes round: the press would read 300 ms old */
    lit_n = frame(base + HIT_TIME + 1 + 300, &m, NULL);
    CHECK(live_hits() == 0 && !m && lit_n == (size_t)dyed(),
          "%s: %d hits, moving %d, %zu lit after the time wrapped", name, live_hits(), m, lit_n);
}

/* As many presses at once as the ring holds, without a palette, so white:
 * more than the cap allows, held just under it. */
static void cap(const char *name, uint32_t ms, uint32_t base) {
    uint32_t sum, most = 0;
    palette_none();
    fake_now = base;
    for (size_t i = 0; i < HITS; i++) {
        press(positions[i]);
    }
    for (uint32_t t = 0; t <= ms; t += 10) {
        frame(base + t, NULL, &sum);
        most = MAX(most, sum);
    }
    CHECK(most <= CAP && most > CAP - 3 * LED_COUNT, "%s: sum %u at most, CAP %u", name, most, (unsigned)CAP);
    palette_five();
}

/* With the crossing ring, against each of the two alone. */
static void with_cross(const char *name, uint32_t key, uint32_t bit, uint32_t ms, uint32_t base) {
    struct led_rgb ring[LED_COUNT];
    struct led_rgb alone[LED_COUNT];
    uint32_t longer = MAX(ms, (uint32_t)CROSS_MS);
    bool m;
    pick(true, LANTERN_EFFECT_CROSS_RING);
    fake_now = base;
    press(key);
    frame(base + 100, NULL, NULL);
    memcpy(ring, strip_out, sizeof(ring));
    pick(true, bit);
    fake_now = base;
    press(key);
    frame(base + 100, NULL, NULL);
    memcpy(alone, strip_out, sizeof(alone));
    pick(true, bit | LANTERN_EFFECT_CROSS_RING);
    fake_now = base;
    press(key);
    frame(base + 100, &m, NULL);
    CHECK(m && (bit == LANTERN_EFFECT_CROSS_RING || memcmp(ring, strip_out, sizeof(ring)) != 0),
          "%s: moving %d at 100 ms with the crossing ring, or nothing but the ring", name, m);
    CHECK(bit == LANTERN_EFFECT_CROSS_RING || memcmp(alone, strip_out, sizeof(alone)) != 0,
          "%s: the crossing ring beside it not drawn", name);
    /* the ring has left the half by then, so a shorter life than its shows here:
     * the press is still live, and the effect past its life draws nothing of it */
    size_t lit_n = frame(base + longer - 10, &m, NULL);
    CHECK(m, "%s: not moving with the crossing ring at %u ms", name, longer - 10);
    CHECK(ms >= longer - 10 || lit_n == (size_t)dyed(), "%s: %zu lit past its life, the press live for the crossing ring",
          name, lit_n);
    frame(base + longer, &m, NULL);
    CHECK(!m, "%s: moving with the crossing ring at %u ms", name, longer);
}

/* A change of the pick mid-way, to another effect and back. */
static void repick(const char *name, uint32_t key, uint32_t bit, uint32_t base) {
    bool m;
    fake_now = base;
    press(key);
    size_t lit_n = frame(base + 100, NULL, NULL);
    CHECK(lit_n > 1, "%s: %zu lit before a change of the pick", name, lit_n);
    pick(true, bit == LANTERN_EFFECT_DISC ? LANTERN_EFFECT_BEAMS : LANTERN_EFFECT_DISC);
    CHECK(live_hits() == 0, "%s: %d hits after a change of the pick", name, live_hits());
    lit_n = frame(base + 130, &m, NULL);
    CHECK(lit_n == 0 && !m, "%s: %zu lit, moving %d after a change of the pick", name, lit_n, m);
    pick(true, bit);
    lit_n = frame(base + 160, &m, NULL);
    CHECK(lit_n == 0 && !m, "%s: %zu lit, moving %d with the pick back", name, lit_n, m);
}

/* A blank mid-way, and the light again. */
static void blank(const char *name, uint32_t key, uint32_t base) {
    bool m;
    fake_now = base;
    press(key);
    frame(base + 100, NULL, NULL);
    lantern_keys_blank();
    paint(NULL);
    CHECK(live_hits() == 0 && lit_leds() == 0, "%s: %d hits, %zu lit after a blank", name, live_hits(),
          lit_leds());
    lantern_keys_light();
    size_t lit_n = frame(base + 200, &m, NULL);
    CHECK(lit_n == 0 && !m, "%s: %zu lit, moving %d in the light after a blank", name, lit_n, m);
}

int main(void) {
    const uint32_t key = positions[LED_COUNT / 2];
    uint32_t base = 5000, bits = 0;

    palette_five();
    lantern_keys_light();
    frame(base, NULL, NULL);
    for (size_t r = 0; r < ARRAY_SIZE(table); r++) {
        const char *name = table[r].name;
        uint32_t bit = table[r].bit, ms = table[r].life;
        bits |= bit;
        CHECK(effects_life(bit) == ms, "%s: life %u, the design's %u", name, effects_life(bit), ms);
        pick(true, bit);
        base += 10000;
        cap(name, ms, base);
        base += 10000;
        with_cross(name, key, bit, ms, base);
        pick(true, bit);
        base += 10000;
        repick(name, key, bit, base);
        base += 10000;
        blank(name, key, base);
        base += 10000;
        life(name, key, ms, base);
        base += HIT_TIME + 1;
    }
    CHECK(bits == EFFECTS_BUILT, "the table has %08x, the build %08x", bits, (unsigned)EFFECTS_BUILT);

    printf("engine: %zu effects, %d submits, fails %d\n", ARRAY_SIZE(table), submits, fails);
    return fails != 0;
}
