/*
 * Copyright (c) 2026 akira-toriyama
 *
 * SPDX-License-Identifier: MIT
 *
 * The board: the tables src/frame.h declares, from the consumer's lantern,keys
 * node (the key position under each LED, each key position's palette slot and,
 * with CONFIG_LANTERN_GEOMETRY, its place), what they must hold, asserted
 * here, and the board's measure over those places. Layer contract: written at
 * build time and at boot, only read after; nothing here knows the strip, a
 * colour, a press or a frame. src/keys.c asserts what the tables share with
 * the strip, an LED a positions entry.
 */

#define DT_DRV_COMPAT lantern_keys

#include <stddef.h>
#include <stdint.h>

#include <zephyr/devicetree.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

#include "frame.h"
#include "palette.h"

#define NODE DT_DRV_INST(0)

BUILD_ASSERT(COND_CODE_1(DT_INST_NODE_HAS_PROP(0, slots), (DT_INST_PROP_LEN(0, slots)),
                         (KEY_COUNT)) == KEY_COUNT,
             "lantern,keys: slots needs one entry per key position of the keymap");
BUILD_ASSERT(KEY_COUNT <= 256, "lantern,keys: a key position is stored in a byte");
#define POSITION_IN_RANGE(node_id, prop, idx)                                                     \
    BUILD_ASSERT(DT_PROP_BY_IDX(node_id, prop, idx) < KEY_COUNT,                                  \
                 "lantern,keys: a positions entry is no key position of the keymap");
DT_FOREACH_PROP_ELEM(NODE, positions, POSITION_IN_RANGE)

#define SLOT_IN_RANGE(node_id, prop, idx)                                                         \
    BUILD_ASSERT(DT_PROP_BY_IDX(node_id, prop, idx) < LANTERN_PALETTE_SLOTS,                      \
                 "lantern,keys: a slots entry is no palette slot (0 to 5)");
COND_CODE_1(DT_INST_NODE_HAS_PROP(0, slots), (DT_FOREACH_PROP_ELEM(NODE, slots, SLOT_IN_RANGE)), ())

#if IS_ENABLED(CONFIG_LANTERN_GEOMETRY)
/* Where each key is (frame.h): the node's coords, or without them the
 * keyboard's physical layout, the chosen one (else the first), each key's
 * centre in its hundredths of a key unit, a rotated key's as if unrotated.
 * The board is measured over the keys that have a place: every key position
 * with coords, the layout's keys with a layout (a longer layout of the same
 * keyboard fills ZMK_KEYMAP_LEN beyond them, with (0, 0); positions must not
 * name one). The tables follow the chosen layout at build time: ZMK can
 * select another at run time (ZMK Studio, kept in its settings and sent to
 * the peripherals), whose positions then number the keys differently, so
 * the LEDs and the effects land a key off until the chosen layout is
 * selected again (canon t-41g7: not followed, by design). 30000 keeps a
 * squared distance, 2 x 30000^2, inside 32 bits. */
#if DT_INST_NODE_HAS_PROP(0, coords)
#define BOARD_KEYS KEY_COUNT
BUILD_ASSERT(DT_INST_PROP_LEN(0, coords) == 2 * KEY_COUNT,
             "lantern,keys: coords needs an x and a y per key position of the keymap");
#define COORD_IN_RANGE(node_id, prop, idx)                                                        \
    BUILD_ASSERT(DT_PROP_BY_IDX(node_id, prop, idx) <= 30000,                                     \
                 "lantern,keys: a coords entry is at most 30000 hundredths of a key unit");
DT_FOREACH_PROP_ELEM(NODE, coords, COORD_IN_RANGE)
#elif DT_HAS_COMPAT_STATUS_OKAY(zmk_physical_layout)
#if DT_HAS_CHOSEN(zmk_physical_layout)
#define LAYOUT DT_CHOSEN(zmk_physical_layout)
#else
#define LAYOUT DT_INST(0, zmk_physical_layout)
#endif
#define BOARD_KEYS DT_PROP_LEN_OR(LAYOUT, keys, 0)
BUILD_ASSERT(BOARD_KEYS > 0 && BOARD_KEYS <= KEY_COUNT,
             "what measures the board (CONFIG_LANTERN_GEOMETRY) needs the physical layout's keys, "
             "or lantern,keys coords");
#define LAYOUT_X(i)                                                                                \
    ((int32_t)DT_PHA_BY_IDX(LAYOUT, keys, i, x) + (int32_t)DT_PHA_BY_IDX(LAYOUT, keys, i, width) / 2)
#define LAYOUT_Y(i)                                                                                \
    ((int32_t)DT_PHA_BY_IDX(LAYOUT, keys, i, y) + (int32_t)DT_PHA_BY_IDX(LAYOUT, keys, i, height) / 2)
#define LAYOUT_IN_RANGE(i, _)                                                                      \
    BUILD_ASSERT(LAYOUT_X(i) >= 0 && LAYOUT_X(i) <= 30000 && LAYOUT_Y(i) >= 0 && LAYOUT_Y(i) <= 30000, \
                 "zmk,physical-layout: a key's centre is outside 0 to 30000 hundredths of a key unit")
LISTIFY(BOARD_KEYS, LAYOUT_IN_RANGE, (;));
#define LAYOUT_COORDS(i, _) (uint16_t)LAYOUT_X(i), (uint16_t)LAYOUT_Y(i)
#define POSITION_ON_LAYOUT(node_id, prop, idx)                                                    \
    BUILD_ASSERT(DT_PROP_BY_IDX(node_id, prop, idx) < BOARD_KEYS,                                  \
                 "lantern,keys: a positions entry is no key of the physical layout");
DT_FOREACH_PROP_ELEM(NODE, positions, POSITION_ON_LAYOUT)
#else
BUILD_ASSERT(0, "what measures the board (CONFIG_LANTERN_GEOMETRY: an effect that measures it, the "
                "gradient or the intro) needs lantern,keys coords, or a zmk,physical-layout with keys");
#endif
#endif

/* The tables (frame.h declares them for the effects and the intro): the
 * node's, and without slots every key slot 0. */
const uint8_t lantern_positions[LED_COUNT] = DT_INST_PROP(0, positions);
const uint8_t lantern_slots[KEY_COUNT] =
    COND_CODE_1(DT_INST_NODE_HAS_PROP(0, slots), (DT_INST_PROP(0, slots)), ({0}));
#if IS_ENABLED(CONFIG_LANTERN_GEOMETRY)
/* Each key position's x and y, in hundredths of a key unit (frame.h): the
 * node's coords, or the physical layout's key centres (above). */
#if DT_INST_NODE_HAS_PROP(0, coords)
const uint16_t lantern_coords[2 * KEY_COUNT] = DT_INST_PROP(0, coords);
#else
const uint16_t lantern_coords[2 * KEY_COUNT] = {LISTIFY(BOARD_KEYS, LAYOUT_COORDS, (,))};
#endif

/* The board (frame.h): written at boot, read by the frame's thread. */
static struct lantern_board board;

const struct lantern_board *lantern_board(void) { return &board; }

/* The spans on squared distances, rooted once. */
const struct lantern_board *lantern_board_measure(void) {
    uint16_t left = UINT16_MAX, right = 0, bottom = 0;
    uint32_t span2 = 0, half2 = 0;

    for (size_t k = 0; k < BOARD_KEYS; k++) {
        left = MIN(left, key_x(k));
        right = MAX(right, key_x(k));
        bottom = MAX(bottom, key_y(k));
        for (size_t j = k + 1; j < BOARD_KEYS; j++) {
            span2 = MAX(span2, distance2((uint8_t)k, (uint8_t)j));
        }
    }
    for (size_t i = 0; i < LED_COUNT; i++) {
        for (size_t j = i + 1; j < LED_COUNT; j++) {
            half2 = MAX(half2, distance2(led_key(i), led_key(j)));
        }
    }
    board = (struct lantern_board){
        .left = left,
        .right = right,
        .bottom = bottom,
        .width = (uint32_t)(right - left),
        .span = isqrt(span2),
        .half_span = isqrt(half2),
    };
    return &board;
}

/* The measure at boot, on the main thread's stack: the frame's thread (768
 * bytes, shared with ZMK's battery sampling) then only reads it, and the
 * pair loops never sit under an effect's frame. */
static int board_init(void) {
    (void)lantern_board_measure();
    return 0;
}

SYS_INIT(board_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

#endif /* IS_ENABLED(CONFIG_LANTERN_GEOMETRY) */
