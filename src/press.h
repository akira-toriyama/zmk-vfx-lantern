/*
 * Copyright (c) 2026 akira-toriyama
 *
 * SPDX-License-Identifier: MIT
 *
 * One press counted once, for the listeners on zmk_position_state_changed
 * that count presses: the key LEDs' (src/keys.c) and the relay's (src/hit.c).
 * ZMK's combo holds back the presses that may yet complete one. Of those it
 * does not use, it lets the first go on and raises the later ones again from
 * the first listener (combo.c's release_pressed_keys()), so a listener ahead
 * of the combo's gets these twice. An event keeps the timestamp it was given
 * once (physical_layouts.c for the device's own keys, split/central.c for a
 * half's), so the position and the timestamp name the press, and a listener
 * remembers the last PRESSES_SEEN pairs it took, as zmk-vfx-beacon's status
 * broadcaster does. A second press of one key within the same millisecond, in
 * a burst of events raised at once, is taken for a repeat too: one ring the
 * fewer.
 *
 * Each listener has a struct presses_seen of its own: every event reaches
 * both, so with one between them the second would drop what the first took.
 * No lock: a listener runs on the system work queue, where ZMK raises the
 * events.
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <zmk/events/position_state_changed.h>

#define PRESSES_SEEN 8

/* Zeroed at the start: no press has the timestamp 0, the first ms of uptime. */
struct presses_seen {
    struct {
        uint32_t position;
        int64_t timestamp;
    } last[PRESSES_SEEN];
    size_t next;
};

/* True for a press already taken; a new one is remembered. */
static inline bool seen_before(struct presses_seen *seen,
                               const struct zmk_position_state_changed *ev) {
    for (size_t i = 0; i < PRESSES_SEEN; i++) {
        if (seen->last[i].position == ev->position && seen->last[i].timestamp == ev->timestamp) {
            return true;
        }
    }
    seen->last[seen->next].position = ev->position;
    seen->last[seen->next].timestamp = ev->timestamp;
    seen->next = (seen->next + 1) % PRESSES_SEEN;
    return false;
}
