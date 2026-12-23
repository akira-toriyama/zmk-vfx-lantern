/*
 * Copyright (c) 2026 akira-toriyama
 *
 * SPDX-License-Identifier: MIT
 *
 * The length of a behavior node's name, checked at build time where the split
 * central sends the behavior to the halves (src/palette.c, src/effect.c,
 * src/intro.c, src/tempo.c, src/hit.c, src/layer.c, once each). ZMK's
 * Bluetooth split names the behavior by its node, in a field of
 * ZMK_SPLIT_RUN_BEHAVIOR_DEV_LEN bytes, the terminator included. A longer name
 * is cut there with a line in the central's log
 * (app/src/split/bluetooth/central.c), and no half has a behavior of the cut
 * name, so nothing would reach the halves from an image that builds.
 */

#pragma once

#include <zephyr/device.h>
#include <zephyr/sys/util.h>

#if IS_ENABLED(CONFIG_ZMK_SPLIT_BLE)
#include <zmk/split/bluetooth/service.h>

#define LANTERN_ASSERT_NODE_NAME(node)                                                             \
    BUILD_ASSERT(sizeof(DEVICE_DT_NAME(node)) <= ZMK_SPLIT_RUN_BEHAVIOR_DEV_LEN,                   \
                 "the node name \"" DEVICE_DT_NAME(node) "\" is longer than the 8 characters "     \
                 "ZMK's Bluetooth split carries: give the node a shorter one, the same on every "  \
                 "device of the split")
#else
#define LANTERN_ASSERT_NODE_NAME(node) BUILD_ASSERT(1, "no Bluetooth split carries the name")
#endif
