/* The intro pick on the host (canon t-qvgv): which intro the boot light plays
 * and for how long, from the pick the central's host stored: none (the Kconfig
 * default), the bands, a bit this image does not build (the default again),
 * two bits (the first in the table's order), a change between two boot lights,
 * and the press rule during each (no hit while it plays, a hit after). Built
 * with the product flags; EXPECT_DEFAULT_BANDS=1 when the choice names the
 * bands (-DCONFIG_LANTERN_INTRO_DEFAULT_BANDS=1 in place of the star waves'). */
#include "engine.h"

#ifndef EXPECT_DEFAULT_BANDS
#define EXPECT_DEFAULT_BANDS 0
#endif

/* The frame is the bands: each LED its key's slot's shade at the picture's level. */
static bool frame_bands(void) {
    for (size_t i = 0; i < LED_COUNT; i++) {
        struct led_rgb want = frame_shades.at_level[frame_shades.rank[key_slot(led_key(i))]];
        if (!same(&strip_out[i], &want)) {
            return false;
        }
    }
    return true;
}

static bool show(uint32_t t) {
    bool moving;
    frame(t, &moving, NULL);
    return moving;
}

/* One boot light from base, as the rail rule drives it: the state on (the
 * length the engine hands back), the light, frames through it, the state off,
 * the picture's frame, a blank. */
static void boot_light(const char *name, uint32_t base, uint32_t expect_ms, bool expect_bands) {
    fake_now = base;
    uint32_t ms = lantern_keys_boot_light(true);
    CHECK(ms == expect_ms, "%s: length %u, not %u", name, ms, expect_ms);
    lantern_keys_light();
    bool moving = show(base);
    CHECK(moving == !expect_bands, "%s: moving %d at the start", name, moving);
    CHECK(frame_bands() == expect_bands, "%s: bands %d at the start", name, frame_bands());
    press(positions[3]);
    CHECK(live_hits() == 0, "%s: a press during the intro left a hit", name);
    moving = show(base + ms / 2);
    CHECK(moving == !expect_bands, "%s: moving %d half-way", name, moving);
    CHECK(frame_bands() == expect_bands, "%s: bands %d half-way", name, frame_bands());
    CHECK(lit_leds() > 0, "%s: black half-way", name);
    if (!expect_bands) {
        moving = show(base + ms);
        CHECK(!moving && lit_leds() == 0, "%s: the script's end is not black and still (moving %d)",
              name, moving);
    }
    (void)lantern_keys_boot_light(false);
    show(base + ms + 5);
    CHECK(lit_leds() == 0, "%s: the no picture is not black after the boot light", name);
    press(positions[3]);
    CHECK(live_hits() == 1, "%s: a press after the intro noted %d hits", name, live_hits());
    fake_now = base + ms + 10;
    lantern_keys_blank();
    paint(NULL);
}

int main(void) {
    palette_five();
    fake_cycles = 0x1234567u;

    const uint32_t bands_ms = lantern_intro_bands.length_ms, star_ms = lantern_intro_star_waves.length_ms;
    CHECK(bands_ms == 1000 && star_ms == 10000, "lengths %u / %u", bands_ms, star_ms);
    const uint32_t default_ms = EXPECT_DEFAULT_BANDS ? bands_ms : star_ms;

    fake_intro_have = false;
    boot_light("no pick", 5000, default_ms, EXPECT_DEFAULT_BANDS);
    fake_intro_have = true;
    fake_intro = LANTERN_INTRO_BANDS;
    boot_light("bands", 30000, bands_ms, true);
    fake_intro = LANTERN_INTRO_STAR_WAVES;
    boot_light("star waves", 50000, star_ms, false);
    fake_intro = BIT(7);
    boot_light("unbuilt bit", 80000, default_ms, EXPECT_DEFAULT_BANDS);
    fake_intro = LANTERN_INTRO_BANDS | LANTERN_INTRO_STAR_WAVES;
    boot_light("two bits", 100000, bands_ms, true);
    /* a change while one plays shows at the next boot light */
    fake_intro = LANTERN_INTRO_STAR_WAVES;
    fake_now = 120000;
    uint32_t ms = lantern_keys_boot_light(true);
    lantern_keys_light();
    fake_intro = LANTERN_INTRO_BANDS;
    bool moving = show(120000 + 500);
    CHECK(ms == star_ms && moving && !frame_bands(), "a pick mid-intro changed the playing intro");
    (void)lantern_keys_boot_light(false);
    lantern_keys_blank();
    paint(NULL);
    boot_light("after the change", 140000, bands_ms, true);
    /* a pick stored as none again: the default */
    fake_intro_have = false;
    boot_light("pick gone", 160000, default_ms, EXPECT_DEFAULT_BANDS);

    printf("intro pick: default %u ms, fails %d\n", default_ms, fails);
    return fails != 0;
}
