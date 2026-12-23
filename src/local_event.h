/*
 * Copyright (c) 2026 akira-toriyama
 *
 * SPDX-License-Identifier: MIT
 *
 * The event of an invocation that the module's own code makes where the keymap
 * runs, for the four files that make one: the palette (src/palette.c) and the
 * picks (src/pick.c), both through src/send.h, the hit (src/hit.c) and the
 * layer (src/layer.c). Each sends by itself.
 */

#pragma once

#include <stdint.h>

#include <zephyr/kernel.h>

#include <zmk/behavior.h>
#include <zmk/events/position_state_changed.h>

/* An event of this device's own, now, at position: a byte on the wire of
 * ZMK's split transport, which the hit and the layer give a meaning, and 0 for
 * the others. ZMK's event has a source only on a split
 * (app/include/zmk/behavior.h). */
static inline struct zmk_behavior_binding_event lantern_local_event(uint32_t position) {
    return (struct zmk_behavior_binding_event){
        .layer = 0,
        .position = position,
        .timestamp = k_uptime_get(),
#if IS_ENABLED(CONFIG_ZMK_SPLIT)
        .source = ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL,
#endif
    };
}
