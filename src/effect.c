/*
 * Copyright (c) 2026 akira-toriyama
 *
 * SPDX-License-Identifier: MIT
 *
 * The pick of the effects (canon t-5hqx): which of the effects built into a
 * half's image draw, a mask of the bits src/effect.h gives them, and in which
 * colour (canon t-rgp5: the behavior's param2, 0xRRGGBB, or 0 for the effects'
 * own colours, the palette's), chosen by the host on the central's port
 * (src/port.c) or by a key of the central's keymap bound to this behavior
 * (`&effect <mask> <colour>`; src/effect_next.c cycles the mask from a key),
 * kept by the central and every half in their settings across boots, and read
 * by the key LEDs at every frame (src/keys.c: the bits built there draw, and
 * with none of them built, or no pick stored, the one the Kconfig choice
 * LANTERN_EFFECT_DEFAULT names, in the colour LANTERN_EFFECT_COLOUR names). An
 * instance of the pick (src/pick.h, which says how it is stored, sent and
 * resent): the node lantern,behavior-effect, named effect on every device, the
 * key "lantern/effect/mask" (the mask, then the colour), one or more bits a
 * pick (the grammar allows several, which draw together; canon sends one at a
 * time), and on a half a changed pick clears the effects' state and repaints
 * (lantern_keys_effect_changed(), src/keys.c): a ring half-way out would
 * otherwise turn into the new effect's shape, or keep the old colour.
 */

#define DT_DRV_COMPAT lantern_behavior_effect

#include <zephyr/devicetree.h>
#include <zephyr/sys/util.h>

#include "effect.h"
#include "keys.h"
#include "node_name.h"
#include "pick.h"

BUILD_ASSERT(DT_NUM_INST_STATUS_OKAY(DT_DRV_COMPAT) == 1,
             "CONFIG_LANTERN_EFFECT needs exactly one lantern,behavior-effect node");
LANTERN_ASSERT_NODE_NAME(DT_DRV_INST(0));

static void changed(void) { lantern_keys_effect_changed(); }

LANTERN_PICK_DEFINE(effect, LANTERN_EFFECT_ALL, LANTERN_EFFECT_COLOUR_MAX, false, changed);
