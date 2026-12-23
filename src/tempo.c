/*
 * Copyright (c) 2026 akira-toriyama
 *
 * SPDX-License-Identifier: MIT
 *
 * The pick of the tempo (canon t-6ttk): whether the effects run faster the
 * faster the user types (the bits of src/tempo.h, on or off, one a pick),
 * chosen by the host on the central's port (src/port.c), kept by the
 * central and every half in their settings across boots and read by the key
 * LEDs at every frame that reads the hits (src/hits.c: on for the on bit,
 * off for the off bit, and with no pick stored, or neither bit in it, the
 * Kconfig default LANTERN_TEMPO_DEFAULT). An instance of the pick (src/pick.h,
 * which says how it is stored, sent and resent): the node
 * lantern,behavior-tempo, named tempo on every device, the key
 * "lantern/tempo/mask", one bit a pick and no argument, and nothing to do on
 * a half when it changes, since the next frame reads it.
 */

#define DT_DRV_COMPAT lantern_behavior_tempo

#include <stddef.h>

#include <zephyr/devicetree.h>
#include <zephyr/sys/util.h>

#include "node_name.h"
#include "pick.h"
#include "tempo.h"

BUILD_ASSERT(DT_NUM_INST_STATUS_OKAY(DT_DRV_COMPAT) == 1,
             "CONFIG_LANTERN_TEMPO_PICK needs exactly one lantern,behavior-tempo node");
LANTERN_ASSERT_NODE_NAME(DT_DRV_INST(0));

LANTERN_PICK_DEFINE(tempo, LANTERN_TEMPO_ALL, 0, true, NULL);
