/*
 * Copyright (c) 2026 akira-toriyama
 *
 * SPDX-License-Identifier: MIT
 *
 * A pick (src/pick.c): a value the host chooses on the central (a split's,
 * or the keyboard itself when it is not a split), a mask of bits and, where
 * the instance has one, an argument (the effects' colour), kept by the
 * central and every half in their settings across boots and, on a split,
 * resent by the central to a half that is back. Three instances: the pick of
 * the effects (src/effect.c), the pick of the intro (src/intro.c) and the
 * pick of the tempo (src/tempo.c), each with a behavior node, a settings key
 * and a word on the port (src/port.c) of its own; the mechanism is this
 * file's and src/pick.c's, and only the instances include it. Layer contract:
 * an instance owns the Zephyr and ZMK registrations (the behavior, the settings
 * handler, the battery listener, the init), which LANTERN_PICK_DEFINE() below
 * writes into its file, each a wrapper handing the instance's struct
 * lantern_pick to src/pick.c, and says in the macro's arguments what is its
 * own; src/pick.c stores, saves, sends and resends, and never knows what
 * the bits mean; the port parses and replies and never stores.
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/settings/settings.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>

#include <drivers/behavior.h>
#include <zmk/behavior.h>

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#include <zmk/event_manager.h>
#include <zmk/events/battery_state_changed.h>
#include <zmk/split/central.h>
#endif

/* An instance. The first fields are the instance's, set in its initializer;
 * the rest are src/pick.c's. */
struct lantern_pick {
    const char *name;      /* the port's word, and the log's */
    const char *key;       /* the settings key, "lantern/<word>/mask": the mask, then the argument where the instance has one */
    const char *behavior;  /* the node's device name (DEVICE_DT_NAME), for the central's sends */
    uint32_t all;          /* every bit the instance's table knows */
    uint32_t arg_max;      /* the largest argument (the effects' colour, 0xFFFFFF); 0 = the instance has none */
    bool one;              /* a pick is exactly one bit (the intro, the tempo), else one or more (the effects) */
    void (*changed)(void); /* after a stored pick or argument changed, or the first arrived; NULL for none */

    atomic_t mask;   /* the host's bits as sent */
    atomic_t arg;    /* the argument as sent, at most arg_max; 0 without one */
    atomic_t have;   /* a pick is stored */
    atomic_t loaded; /* the settings have loaded: a send is refused before */
    struct k_work save_work;
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    struct lantern_pick_resend {
        struct k_work_delayable work;
        struct lantern_pick *pick;
        uint8_t source;
    } resends[ZMK_SPLIT_CENTRAL_PERIPHERAL_COUNT];
#endif
};

/* The work items; from the instance's SYS_INIT at APPLICATION, before the
 * settings load and before any behavior runs. */
void lantern_pick_init(struct lantern_pick *p);

/* The pick stored on this device, the host's bits as sent (built here or
 * not) and its argument (arg may be NULL). False while none has been stored,
 * and both are then left alone. Any thread. */
bool lantern_pick_get(struct lantern_pick *p, uint32_t *mask, uint32_t *arg);

/* The behavior's press, where ZMK runs behaviors: store mask and arg (saved
 * when either changed or the pick is the first, then the instance's changed
 * hook) and return 0; an empty mask, or arg above arg_max, is refused with
 * -EINVAL and nothing stored. The bits are stored as sent, those this
 * image's table lacks included (src/pick.c says why), and so is the
 * argument. */
int lantern_pick_pressed(struct lantern_pick *p, uint32_t mask, uint32_t arg);

/* The settings handler's set and commit, on the main thread inside
 * settings_load(): the stored value under the instance's subtree (the key
 * "mask": the mask, then the argument where the instance has one, or the
 * mask alone, read with the argument 0; a value of another size, an empty
 * mask or an argument above arg_max is ignored), and the load done. */
int lantern_pick_set(struct lantern_pick *p, const char *name, size_t len, settings_read_cb read_cb,
                     void *cb_arg);
void lantern_pick_commit(struct lantern_pick *p);

#if !IS_ENABLED(CONFIG_ZMK_SPLIT) || IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)

/* Where the keymap runs (a split central, or a keyboard that is not a
 * split), the system work queue (the port, a key's behavior): store mask and
 * arg here and, on a split central, send them to every half, one invocation
 * of the instance's behavior. mask is one or more bits of all, else -EINVAL;
 * one bit where the instance takes one, else -E2BIG; arg at most arg_max,
 * else -EINVAL; -EAGAIN until the settings have loaded at boot. 0 means this
 * device stored the pick and, on a split central, handed the halves'
 * invocations to ZMK's split transport, which confirms nothing: a half that
 * is away gets the pick when it is back (the resend). */
int lantern_pick_send(struct lantern_pick *p, uint32_t mask, uint32_t arg);

#endif /* where the keymap runs */

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)

/* The instance's battery listener's body: a half's battery report, the one
 * signal ZMK's central raises for a half that is back, schedules a resend of
 * the stored pick to that half (src/pick.c says when). */
void lantern_pick_resend_after(struct lantern_pick *p, const zmk_event_t *eh);

#endif /* IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL) */

/* The parts of LANTERN_PICK_DEFINE() that not every device has: a macro holds
 * no #if. */
#if !IS_ENABLED(CONFIG_ZMK_SPLIT) || IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#define LANTERN_PICK_SEND_(word)                                                                   \
    int lantern_##word##_send(uint32_t mask, uint32_t arg) {                                       \
        return lantern_pick_send(&pick, mask, arg);                                                \
    }
#else
#define LANTERN_PICK_SEND_(word)
#endif

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#define LANTERN_PICK_RESEND_(word)                                                                 \
    static int battery_listener(const zmk_event_t *eh) {                                           \
        lantern_pick_resend_after(&pick, eh);                                                      \
        return ZMK_EV_EVENT_BUBBLE;                                                                \
    }                                                                                              \
    ZMK_LISTENER(lantern_##word, battery_listener);                                                \
    ZMK_SUBSCRIPTION(lantern_##word, zmk_peripheral_battery_state_changed);
#else
#define LANTERN_PICK_RESEND_(word)
#endif

/* An instance, once in its file, which defines DT_DRV_COMPAT (its behavior's
 * node) first. word names it everywhere: the port's word, the settings key
 * "lantern/<word>/mask", lantern_<word>_get() and lantern_<word>_send(), which
 * its own header declares. The other arguments are struct lantern_pick's fields
 * all, arg_max, one and changed. */
#define LANTERN_PICK_DEFINE(word, all_, arg_max_, one_, changed_)                                  \
    static struct lantern_pick pick = {                                                            \
        .name = #word,                                                                             \
        .key = "lantern/" #word "/mask",                                                           \
        .behavior = DEVICE_DT_NAME(DT_DRV_INST(0)),                                                \
        .all = all_,                                                                               \
        .arg_max = arg_max_,                                                                       \
        .one = one_,                                                                               \
        .changed = changed_,                                                                       \
    };                                                                                             \
    bool lantern_##word##_get(uint32_t *mask, uint32_t *arg) {                                     \
        return lantern_pick_get(&pick, mask, arg);                                                 \
    }                                                                                              \
    static int on_binding_pressed(struct zmk_behavior_binding *binding,                            \
                                  struct zmk_behavior_binding_event event) {                       \
        ARG_UNUSED(event);                                                                         \
        int rc = lantern_pick_pressed(&pick, binding->param1, binding->param2);                    \
        return rc < 0 ? rc : ZMK_BEHAVIOR_OPAQUE;                                                  \
    }                                                                                              \
    /* not NULL: ZMK's behavior_keymap_binding_released() returns -ENOTSUP for it */               \
    static int on_binding_released(struct zmk_behavior_binding *binding,                           \
                                   struct zmk_behavior_binding_event event) {                      \
        ARG_UNUSED(binding);                                                                       \
        ARG_UNUSED(event);                                                                         \
        return ZMK_BEHAVIOR_OPAQUE;                                                                \
    }                                                                                              \
    static const struct behavior_driver_api api = {                                                \
        .locality = BEHAVIOR_LOCALITY_GLOBAL,                                                      \
        .binding_pressed = on_binding_pressed,                                                     \
        .binding_released = on_binding_released,                                                   \
    };                                                                                             \
    BEHAVIOR_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, POST_KERNEL,                                \
                            CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &api);                            \
    static int on_set(const char *name, size_t len, settings_read_cb read_cb, void *cb_arg) {      \
        return lantern_pick_set(&pick, name, len, read_cb, cb_arg);                                \
    }                                                                                              \
    static int on_commit(void) {                                                                   \
        lantern_pick_commit(&pick);                                                                \
        return 0;                                                                                  \
    }                                                                                              \
    SETTINGS_STATIC_HANDLER_DEFINE(lantern_##word, "lantern/" #word, NULL, on_set, on_commit,      \
                                   NULL);                                                          \
    LANTERN_PICK_SEND_(word)                                                                       \
    LANTERN_PICK_RESEND_(word)                                                                     \
    static int word##_init(void) {                                                                 \
        lantern_pick_init(&pick);                                                                  \
        return 0;                                                                                  \
    }                                                                                              \
    SYS_INIT(word##_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY)
