/*
 * Copyright (c) 2026 akira-toriyama
 *
 * SPDX-License-Identifier: MIT
 *
 * The thin ring (CONFIG_LANTERN_THIN_RING; the pick's thin-ring) and the
 * stain (CONFIG_LANTERN_STAIN; the pick's stain), the thin ring that dyes:
 * two entries of the effects' table (src/frame.h). The stain's bit draws the
 * ring with the dye, the thin ring's bit the ring alone, and both together the
 * dyeing ring. The ring's entry draws for both bits (its serves names the
 * stain's), so that the ring is drawn once, and first, whichever is picked;
 * the stain's entry keeps the dye, paints it into the picture and clears it.
 *
 * - The thin ring: from a pressed key a ring one key wide spreads at RING_SPEED
 *   key units a second and fades out over its life (RING_MS, or the half's
 *   crossing when longer, ring_life()), so it has crossed the half when it is
 *   gone; each press takes the palette's next shade (the press's number mod the
 *   shade count), at HI_LEVEL, and an LED under two rings shows the stronger
 *   one's colour at their summed strength. Each half numbers the presses for
 *   itself, its own and the relayed ones, while it is lit and plays no intro
 *   (src/keys.c), so a ring in from the other half takes this half's next
 *   shade, which need not be the shade it has there; the stain dyes in the
 *   same shade. The idea is zmk-rgb-matrix's ripple, written from its
 *   description (its code is no clean room, its author says).
 *   The distances are the geometry's (src/frame.h: the keys' places, an integer
 *   square root), so the ring is round on the board, not in the matrix.
 * - The stain: the thin ring dyes the keys it passes. An LED within the
 *   stain's reach of the press keeps the ring's shade as its picture colour,
 *   at the picture's level like a band, from the frame in which the ring's
 *   crest reaches it, so the half is painted over in the day's colours as the
 *   user types; zmk-pk-underglow's rainbow ripple, from its idea. The reach is
 *   where the crest still has STAIN_LEAST of full strength (the ring fades as
 *   it spreads), the design's 0.6; it is judged by the crest's position, not
 *   by the strength a frame happens to sample, because the crest is narrow and
 *   frames 30 ms apart (the engine's FRAME_MS) miss it beyond about three
 *   units. The newest ring to have passed an LED dyes it. The dye is the frame
 *   thread's alone (stains[], written where the ring is drawn), goes into the
 *   picture before any effect draws and goes when the countdown moves the
 *   picture (the next key brings it back, and its ring dyes it afresh), when
 *   the pick changes and when the LEDs blank (the entry's clear). It indexes
 *   the shades, so a new palette recolours the dye with it, and a dye past the
 *   new shade count shows the picture.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <zephyr/sys/util.h>

#include "../effect.h"
#include "../frame.h"

/* The ring's life, how long after the press it still draws: the design's
 * second, or the ring's crossing of this half, its farthest two keys and the
 * ring's width at its speed, when longer (ring_life()). */
#define RING_MS 1000
/* Key units a second the ring's radius grows, the design's twelve. */
#define RING_SPEED 12
/* Hundredths of a key unit from the radius at which the ring is gone: full
 * on the radius, one key wide at half strength. */
#define RING_WIDTH 100
BUILD_ASSERT(RING_MS <= LANTERN_EFFECT_LIFE_MAX_MS, "the thin ring outlives a hit");

#if IS_ENABLED(CONFIG_LANTERN_STAIN)
/* The least strength, of 256, a ring's crest must still have to dye: the
 * design's 0.6. */
#define STAIN_LEAST 154
/* How far the crest of a ring living life ms keeps that strength, in
 * hundredths of a key unit: it reaches distance d at age d x 10 /
 * RING_SPEED, with 256 x (life - age) / life of its strength (the header). */
#define STAIN_REACH_OF(life) (((life) - ((life) * STAIN_LEAST + 255) / 256) * RING_SPEED / 10)
BUILD_ASSERT(STAIN_REACH_OF(RING_MS) > 0, "STAIN_LEAST leaves the ring no reach");

/* The frame's thread: each LED's dye, a shade's rank + 1, 0 for none (the
 * header). */
static uint8_t stains[LED_COUNT];
#endif

/* The ring's life, the design's or the board's (frame.h), from which the
 * stain's reach follows. Each half measures its own keys, so on halves of
 * unequal size a ring relayed across the split (src/hit.c) fades and dyes by
 * the half it is drawn on. */
static uint32_t ring_life(void) {
    return lantern_life(RING_MS, (lantern_board()->half_span + RING_WIDTH) * 10 / RING_SPEED);
}

/* Each hit's ring (the header): its radius RING_SPEED x the hit's age, full
 * on the radius and gone RING_WIDTH from it, fading out over its life, in
 * the shade the hit's number picks. An LED under several rings takes the
 * strongest one's colour at their summed strength. With stain, the ring dyes
 * the LEDs its crest reaches (the stain's bit in the pick). */
static void thin_ring(struct led_rgb px[], const struct shades *sh, const struct hit live[],
                      size_t n, bool stain) {
#if !IS_ENABLED(CONFIG_LANTERN_STAIN)
    ARG_UNUSED(stain);
#endif
    uint32_t life = ring_life();
#if IS_ENABLED(CONFIG_LANTERN_STAIN)
    uint32_t reach = STAIN_REACH_OF(life);
#endif

    for (size_t i = 0; i < LED_COUNT; i++) {
        unsigned int w = 0, strongest = 0;
        size_t pick = 0;
#if IS_ENABLED(CONFIG_LANTERN_STAIN)
        size_t dye = 0; /* the newest hit whose crest has reached this LED within the reach, + 1 */
#endif

        for (size_t h = 0; h < n; h++) {
            if (live[h].age >= life) {
                continue;
            }
            /* ms x units/s / 1000 x 100 hundredths */
            uint32_t r = (uint32_t)live[h].age * RING_SPEED / 10;
            uint32_t d = distance(led_key(i), live[h].key);
#if IS_ENABLED(CONFIG_LANTERN_STAIN)
            if (stain && r >= d && d <= reach && (dye == 0 || live[h].age < live[dye - 1].age)) {
                dye = h + 1;
            }
#endif
            uint32_t off = d > r ? d - r : r - d;
            if (off >= RING_WIDTH) {
                continue;
            }
            unsigned int s = (RING_WIDTH - off) * 256 / RING_WIDTH;
            s = s * (life - live[h].age) / life;
            if (s > strongest) {
                strongest = s;
                pick = h;
            }
            w += s;
        }
        if (w > 0) {
            px[i] = mix(px[i], shade_hi(sh, live[pick].seq % sh->n), MIN(w, 256));
        }
#if IS_ENABLED(CONFIG_LANTERN_STAIN)
        if (dye != 0) {
            stains[i] = (uint8_t)(live[dye - 1].seq % sh->n + 1);
        }
#endif
    }
}

static void thin_ring_draw(struct led_rgb px[], const struct shades *sh, const struct hit live[],
                           size_t n, uint32_t picked) {
    thin_ring(px, sh, live, n, (picked & LANTERN_EFFECT_STAIN) != 0);
}

const struct lantern_effect_entry lantern_effect_thin_ring = {
    .serves = LANTERN_EFFECT_STAIN,
    .life = ring_life,
    .tempo = true,
    .draw = thin_ring_draw,
};

#if IS_ENABLED(CONFIG_LANTERN_STAIN)

/* The dye into the picture: a dyed LED shows its shade at the picture's
 * level; a dye past the shade count shows the picture. */
static void stain_picture(struct led_rgb px[], const struct shades *sh) {
    for (size_t i = 0; i < LED_COUNT; i++) {
        if (stains[i] != 0 && stains[i] <= sh->n) {
            px[i] = sh->at_level[stains[i] - 1];
        }
    }
}

static void stain_clear(void) { memset(stains, 0, sizeof(stains)); }

const struct lantern_effect_entry lantern_effect_stain = {
    .life = ring_life,
    .picture = stain_picture,
    .clear = stain_clear,
};

#endif /* IS_ENABLED(CONFIG_LANTERN_STAIN) */
