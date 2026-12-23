/* What the programs over the whole engine share (unity.c): the effects' pick
 * faked, the presses, a frame and what it shows, and the palettes. A program
 * keeps its own model and scenes, and lays its own form over these where it
 * needs another (harness_heatmap.c's skewed clock, harness_layer.c's sum). */
#pragma once
#include <stdlib.h>

#include "check.h"
#include "unity.c"

/* src/effect.c's store, faked: none by default, so the Kconfig default draws. */
static bool fake_pick_have;
static uint32_t fake_pick, fake_colour;
bool lantern_effect_get(uint32_t *mask, uint32_t *colour) {
    if (fake_pick_have) {
        *mask = fake_pick;
        if (colour != NULL) {
            *colour = fake_colour;
        }
    }
    return fake_pick_have;
}

/* A pick stored (or none), its colour fake_colour as it stands. */
static inline void pick(bool have, uint32_t mask) {
    fake_pick_have = have;
    fake_pick = mask;
    lantern_keys_effect_changed();
}

/* A press at fake_now, of this half's key or with the other half's slot as its
 * source, as a split central gets it. */
static inline void press_at(uint8_t source, uint32_t position, int64_t timestamp) {
    static struct zmk_position_state_changed ev;
    ev = (struct zmk_position_state_changed){
        .source = source, .position = position, .state = true, .timestamp = timestamp};
    fake_event = &ev;
    zmk_event_t e = {0};
    key_listener(&e);
    fake_event = NULL;
}

/* A press of this half's key, at fake_now. Each has a timestamp of its own,
 * never 0: on a keyboard two events with one position and one timestamp are
 * one press, which a combo raised twice (src/press.h). */
static inline void press(uint32_t position) {
    static int64_t presses;
    press_at(ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL, position, ++presses);
}

/* A press of the other half's key, as the central relays it. */
static inline void relayed(uint32_t position) { lantern_keys_hit((uint8_t)position); }

static inline int live_hits(void) {
    int n = 0;
    for (size_t j = 0; j < HITS; j++) {
        n += hits[j] != 0;
    }
    return n;
}

/* The LEDs the stain has dyed. */
static inline int dyed(void) {
    int n = 0;
    for (size_t i = 0; i < LED_COUNT; i++) {
        n += stains[i] != 0;
    }
    return n;
}

static inline bool black(struct led_rgb p) { return p.r == 0 && p.g == 0 && p.b == 0; }
static inline unsigned int maxch(struct led_rgb p) { return MAX(p.r, MAX(p.g, p.b)); }

/* The LEDs the strip shows lit. */
static inline size_t lit_leds(void) {
    size_t n = 0;
    for (size_t i = 0; i < LED_COUNT; i++) {
        n += !black(strip_out[i]);
    }
    return n;
}

/* The LED under key, or -1 when it is the other half's. */
static inline int led_of(uint32_t key) {
    for (size_t i = 0; i < LED_COUNT; i++) {
        if (positions[i] == key) {
            return (int)i;
        }
    }
    return -1;
}

/* A frame at t, composed whether the LEDs are lit or not: the strip after it,
 * how many LEDs lit, whether it moves and the channel sum. */
static inline size_t frame(uint32_t t, bool *moving, uint32_t *sum) {
    fake_now = t;
#if defined(LANTERN_STUB_SKEW)
    clock_calls = 0;
#endif
    bool m = compose(0);
    led_strip_update_rgb(strip, pixels, LED_COUNT);
    if (moving) {
        *moving = m;
    }
    if (sum) {
        *sum = 0;
        for (size_t i = 0; i < LED_COUNT; i++) {
            *sum += strip_out[i].r + strip_out[i].g + strip_out[i].b;
        }
    }
    return lit_leds();
}

/* The host's palette: red to blue, one green, or five colours; none is white. */
static inline void palette_set(const uint32_t rgb[6]) {
    fake_have = true;
    memcpy(fake_palette, rgb, sizeof(fake_palette));
}
static inline void palette_two(void) { palette_set((const uint32_t[6]){0xFF0000, 0x0000FF}); }
static inline void palette_one(void) { palette_set((const uint32_t[6]){0x00FF00}); }
static inline void palette_five(void) {
    palette_set((const uint32_t[6]){0xFF0000, 0x00FF00, 0x0000FF, 0xFFFF00, 0x00FFFF});
}
static inline void palette_none(void) { fake_have = false; }
