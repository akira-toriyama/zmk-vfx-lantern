/*
 * Copyright (c) 2026 akira-toriyama
 *
 * SPDX-License-Identifier: MIT
 *
 * The pick of the intro (canon t-qvgv): which of the intros built into a
 * half's image the boot light plays (the bits of src/intro.h, one a pick),
 * chosen by the host on the central's port (src/port.c), kept by the
 * central and every half in their settings across boots and read by the key
 * LEDs when the boot light opens (src/keys.c: the first built bit of the pick
 * in the table's order, and with none of them built, or no pick stored, the
 * one the Kconfig choice LANTERN_INTRO_DEFAULT names). An instance of the pick
 * (src/pick.h, which says how it is stored, sent and resent): the node
 * lantern,behavior-intro, named intro on every device, the key
 * "lantern/intro/mask", one bit a pick and no argument, and nothing to do on a
 * half when it changes, since the next boot light reads it.
 */

#define DT_DRV_COMPAT lantern_behavior_intro

#include <stddef.h>

#include <zephyr/devicetree.h>
#include <zephyr/sys/util.h>

#include "intro.h"
#include "node_name.h"
#include "pick.h"

BUILD_ASSERT(DT_NUM_INST_STATUS_OKAY(DT_DRV_COMPAT) == 1,
             "CONFIG_LANTERN_INTRO needs exactly one lantern,behavior-intro node");
LANTERN_ASSERT_NODE_NAME(DT_DRV_INST(0));

LANTERN_PICK_DEFINE(intro, LANTERN_INTRO_ALL, 0, true, NULL);
