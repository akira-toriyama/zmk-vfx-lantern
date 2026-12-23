/*
 * Copyright (c) 2026 akira-toriyama
 *
 * SPDX-License-Identifier: MIT
 *
 * The presses the effects draw (src/hits.c), for the frame's engine
 * (src/keys.c): the ring of the last ones, both halves', and their ages, on
 * the tempo for an entry that asks (CONFIG_LANTERN_TEMPO). Layer contract:
 * the engine says which presses count (while lit, no intro playing), how long
 * one lives and when all go; nothing here knows the strip, the picture, the
 * board or which effects draw. The note and the clear are any thread's, the
 * rest the frame's alone (ZMK's low priority work queue), so nothing locks.
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <zephyr/sys/util.h>

#include "frame.h"

#if IS_ENABLED(CONFIG_LANTERN_EFFECTS)

/* A press now of the key at position, below KEY_COUNT; a full ring drops the
 * oldest. Any thread. */
void lantern_hits_note(uint8_t position);

/* Every hit goes; with_beats, the presses the tempo counts go too: the
 * blank's, where a change of the effects' pick keeps them (the typing goes
 * on). Any thread. */
void lantern_hits_clear(bool with_beats);

/* The hits less than life ms old, into live in the ring's order, each with its
 * real age; returns how many. life is the picked effects', at most
 * LANTERN_EFFECT_LIFE_MAX_MS. Once a frame: it steps the tempo. */
size_t lantern_hits_read(struct hit live[LANTERN_HITS], uint32_t life);

#if IS_ENABLED(CONFIG_LANTERN_TEMPO)

/* The ages of this frame's n hits, as lantern_hits_read() left them in live, on
 * the tempo (on_tempo) or the engine's clock, for the entry about to draw. */
void lantern_hits_ages(struct hit live[], size_t n, bool on_tempo);

/* The blank's frame: the next lit one starts the tempo from rest. */
void lantern_hits_rest(void);

#else

static inline void lantern_hits_ages(struct hit live[], size_t n, bool on_tempo) {
    ARG_UNUSED(live);
    ARG_UNUSED(n);
    ARG_UNUSED(on_tempo);
}

static inline void lantern_hits_rest(void) {}

#endif /* IS_ENABLED(CONFIG_LANTERN_TEMPO) */

#endif /* IS_ENABLED(CONFIG_LANTERN_EFFECTS) */
