/*
 * Copyright (c) 2026 akira-toriyama
 *
 * SPDX-License-Identifier: MIT
 *
 * The bars (CONFIG_LANTERN_BARS; the pick's bars), an entry of the effects'
 * table (src/frame.h): each press stands a bar in its key's column, which
 * rises from the bottom of the column's lowest key to BARS_RISE in BARS_UP_MS
 * and falls to nothing by BARS_MS. The bars of a column's presses add up, so
 * that the columns stand the higher the faster they are typed, as a level
 * meter's do. A press lifts the columns beside its own too, the less the
 * farther they are: half as high at one key unit, nothing from BARS_REACH on.
 *
 * - A column is the keys within BARS_LINE of an LED's x, as the beams', and its
 *   foot the lowest of them under this half's LEDs. The thumbs of canon's
 *   Imprint, half a unit off the inner column, make columns of their own.
 * - The colour is the height alone, along span() (src/frame.h): shade 0 at the
 *   foot, the last shade BARS_LAST above it, the top row of canon's columns of
 *   four. So both halves draw one press in the same colours, whatever each has
 *   counted.
 * - A key is lit as far as the bar covers it, so a bar's end fades from key to
 *   key as it falls, less than a tenth of a key a frame, and out at the foot
 *   without a step.
 * - It rises over the frames of BARS_UP_MS, about a key each, and stands at
 *   BARS_START at the press, so that the press's own frame shows it. A bar at
 *   its full height at once is only ever seen to fall.
 * - It keeps its own time, off the tempo, which would let a bar fall the sooner
 *   the faster the typing, and so take back the height that shows it: at eight
 *   presses a second canon's columns stood at 0.35 of their keys on average,
 *   and at 0.19 on the tempo.
 * - The reach is longer than the 1.5 units between the thumbs of canon's
 *   Imprint and shorter than the 6.5 between its inner columns: with the hit the
 *   thumb nearest the split lifts the other half's nearest column by a quarter
 *   of its bar. Neither it nor the fall follows the board's size, so the life
 *   has no board term.
 */

#include <stddef.h>
#include <stdint.h>

#include <zephyr/sys/util.h>

#include "../frame.h"

/* How long a hit stands its bar: up for the first BARS_UP_MS of it, down for
 * the rest. */
#define BARS_MS 900
#define BARS_UP_MS 60
BUILD_ASSERT(BARS_MS <= LANTERN_EFFECT_LIFE_MAX_MS, "the bars outlive a hit");
/* A press's bar at its highest and at the press, in hundredths of a key unit
 * from the bottom of the column's lowest key: 2.7 keys, and the first of them. */
#define BARS_RISE 270
#define BARS_START (BARS_RISE / 3)
/* A press lifts a column this many hundredths of a unit away by nothing, and a
 * nearer one by more, to the whole bar in its own. */
#define BARS_REACH 200
/* A key is in an LED's column within this many hundredths of a unit of its x. */
#define BARS_LINE 50
/* The last shade's height above the foot's key, in hundredths of a unit. */
#define BARS_LAST 300

static uint32_t bars_life(void) { return BARS_MS; }

/* How high a bar stands age ms, below BARS_MS, after its press. */
static uint32_t bar(uint32_t age) {
    if (age < BARS_UP_MS) {
        return BARS_START + (BARS_RISE - BARS_START) * age / BARS_UP_MS;
    }
    return BARS_RISE * (BARS_MS - age) / (BARS_MS - BARS_UP_MS);
}

/* The hits' bars (the header): each LED's column stands as high as the bars
 * that reach it add up to, and the LED is lit as far as that covers its key, in
 * the shade of the key's height above the column's foot. */
static void bars_draw(struct led_rgb px[], const struct shades *sh, const struct hit live[],
                      size_t n, uint32_t picked) {
    ARG_UNUSED(picked);

    for (size_t i = 0; i < LED_COUNT; i++) {
        uint16_t x = key_x(led_key(i)), y = key_y(led_key(i)), foot = y;
        uint32_t top = 0;

        for (size_t h = 0; h < n; h++) {
            uint32_t off = apart(key_x(live[h].key), x);

            if (live[h].age < BARS_MS && off < BARS_REACH) {
                top += bar(live[h].age) * (BARS_REACH - off) / BARS_REACH;
            }
        }
        if (top == 0) {
            continue;
        }
        for (size_t j = 0; j < LED_COUNT; j++) {
            if (apart(key_x(led_key(j)), x) < BARS_LINE) {
                foot = MAX(foot, key_y(led_key(j)));
            }
        }
        uint32_t up = (uint32_t)(foot - y);

        if (top > up) {
            px[i] = mix(px[i], span(sh, MIN(up * 256 / BARS_LAST, 256)),
                        MIN((top - up) * 256 / 100, 256));
        }
    }
}

const struct lantern_effect_entry lantern_effect_bars = {
    .life = bars_life,
    .draw = bars_draw,
};
