/*
 * Copyright (c) 2026 akira-toriyama
 *
 * SPDX-License-Identifier: MIT
 *
 * The pinwheel (CONFIG_LANTERN_PINWHEEL; the pick's pinwheel), an entry of the
 * effects' table (src/frame.h): two opposite arms start along a pressed key's
 * row and turn once round the key in PINWHEEL_MS, fading out as they turn:
 * clockwise round a key left of the board's middle, the other way round one
 * right of it (the dart's rule). An arm is full on its line, gone
 * PINWHEEL_WIDTH from it, and PINWHEEL_REACH long; the pressed key is lit
 * throughout. An LED under the arms of several presses takes the strongest
 * one's colour at their summed strength.
 *
 * - The colour is the LED's direction from the key along span()
 *   (src/frame.h): shade 0 to the right, where the pressed key's own is, the
 *   last shade to the left, and the shades between above and below alike. So
 *   the arms uncover a wheel of the palette's colours, the two of them in
 *   different ones, and both halves draw one press in the same colours,
 *   whatever each has counted.
 * - The width is the angle between two of a key's eight neighbours: the light
 *   that leaves one comes up on the next. A narrower arm's light dips each time
 *   it passes between two.
 * - It runs on the tempo. At the tempo's twice an arm turns 22 degrees a frame
 *   and takes eight frames to reach the other's place, so the way it turns
 *   still shows (the water, two frames a wave at that speed, keeps its own
 *   time).
 * - The reach is shorter than the 6.5 units between the inner columns of
 *   canon's Imprint, and longer than the 1.5 between its thumbs: with the hit
 *   a thumb's arms sweep the other half's thumbs too. Neither it nor the turn
 *   follows the board's size, so the life has no board term.
 * - The direction is an octant and a ratio in it, integers as src/frame.h asks:
 *   at most five and a half degrees off, which the arm's width hides.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <zephyr/sys/util.h>

#include "../frame.h"

/* How long a hit draws the arms: one turn, fading out over it. */
#define PINWHEEL_MS 1000
BUILD_ASSERT(PINWHEEL_MS <= LANTERN_EFFECT_LIFE_MAX_MS, "the pinwheel outlives a hit");
/* An arm is full on its line and gone this many 256ths of a turn from it, an
 * eighth of a turn (the header says why not less). */
#define PINWHEEL_WIDTH 32
/* An arm ends this many hundredths of a key unit from the pressed key, fading
 * over the last PINWHEEL_TIP of them. */
#define PINWHEEL_REACH 450
#define PINWHEEL_TIP 150

static uint32_t pinwheel_life(void) { return PINWHEEL_MS; }

/* The direction of (dx, dy) in 256ths of a turn, clockwise from the right (y
 * grows downwards); 0 for no distance at all. */
static unsigned int direction(int32_t dx, int32_t dy) {
    uint32_t ax = (uint32_t)(dx < 0 ? -dx : dx), ay = (uint32_t)(dy < 0 ? -dy : dy);
    uint32_t longer = MAX(ax, ay);
    unsigned int a = longer == 0 ? 0 : MIN(ax, ay) * 32 / longer;

    if (ay > ax) {
        a = 64 - a;
    }
    if (dx < 0) {
        a = 128 - a;
    }
    if (dy < 0) {
        a = 256 - a;
    }
    return a & 0xFF;
}

/* Each hit's arms (the header): turned by the hit's age, in span() of an LED's
 * direction from the pressed key. An LED under several hits' arms takes the
 * strongest one's colour at their summed strength. */
static void pinwheel_draw(struct led_rgb px[], const struct shades *sh, const struct hit live[],
                          size_t n, uint32_t picked) {
    ARG_UNUSED(picked);
    const struct lantern_board *b = lantern_board();

    for (size_t i = 0; i < LED_COUNT; i++) {
        unsigned int w = 0, strongest = 0, towards = 0;

        for (size_t h = 0; h < n; h++) {
            if (live[h].age >= PINWHEEL_MS) {
                continue;
            }
            int32_t from = key_x(live[h].key);
            int32_t dx = (int32_t)key_x(led_key(i)) - from;
            int32_t dy = (int32_t)key_y(led_key(i)) - (int32_t)key_y(live[h].key);
            unsigned int a = direction(dx, dy), s = 256;

            if (dx != 0 || dy != 0) {
                unsigned int turned = (unsigned int)live[h].age * 256 / PINWHEEL_MS;
                /* from the nearer arm's line: two arms, so within half a turn */
                unsigned int off = (2 * from < b->left + b->right ? a - turned : a + turned) & 0x7F;

                off = MIN(off, 128 - off);
                if (off >= PINWHEEL_WIDTH) {
                    continue; /* before the square root: most LEDs are off the arms */
                }
                uint32_t far = isqrt((uint32_t)(dx * dx + dy * dy));
                if (far >= PINWHEEL_REACH) {
                    continue;
                }
                s = (PINWHEEL_WIDTH - off) * 256 / PINWHEEL_WIDTH;
                s = s * MIN(PINWHEEL_REACH - far, PINWHEEL_TIP) / PINWHEEL_TIP;
            }
            s = s * (PINWHEEL_MS - live[h].age) / PINWHEEL_MS;
            if (s > strongest) {
                strongest = s;
                towards = a;
            }
            w += s;
        }
        if (w > 0) {
            /* 0 to the right, 256 to the left, either way round */
            unsigned int p = 2 * MIN(towards, 256 - towards);

            px[i] = mix(px[i], span(sh, p), MIN(w, 256));
        }
    }
}

const struct lantern_effect_entry lantern_effect_pinwheel = {
    .life = pinwheel_life,
    .tempo = true,
    .draw = pinwheel_draw,
};
