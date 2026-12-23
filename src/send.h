/*
 * Copyright (c) 2026 akira-toriyama
 *
 * SPDX-License-Identifier: MIT
 *
 * What the sends of the palette (src/palette.c) and of the picks
 * (src/pick.c) share where the keymap runs, a split central or a keyboard
 * that is not a split: the event their invocations carry (src/local_event.h,
 * the hit's and the layer's too); and, on a split central, the resend to a
 * half that is back, the battery report that asks for it and the wait before
 * it (src/palette.c says why that report and why the wait). Those two files
 * alone include it.
 */

#pragma once

#include <stddef.h>

#include <zephyr/sys/util.h>

#include "local_event.h"

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)

#include <zmk/event_manager.h>
#include <zmk/events/battery_state_changed.h>

/* From a half's battery report to the resend to it. */
#define LANTERN_RESEND_DELAY_MS 1000

/* The half a resend goes to after the event eh: the slot of a half's battery
 * report, whatever its level (src/palette.c says why 0 too), below count, the
 * caller's resends; -1 for any other event, and for a report from no half,
 * which ZMK raises when another link of the central's goes, a host's. */
static inline int lantern_resend_slot(const zmk_event_t *eh, size_t count) {
    const struct zmk_peripheral_battery_state_changed *ev =
        as_zmk_peripheral_battery_state_changed(eh);

    if (ev == NULL || ev->source >= count) {
        return -1;
    }
    return ev->source;
}

#endif /* IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL) */
