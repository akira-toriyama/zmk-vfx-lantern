/* Host stubs for zmk-vfx-lantern's src/layer.c (force-included; stubinc/ holds empty
 * stand-ins for the headers it names): the devicetree it reads, ZMK's layer
 * event and keymap over a table (canon's, generated from the dongle's
 * zephyr.dts, or a synthetic one with -DSYNTH76), over what the split's
 * sources share (stubs_split.h: the work item run by the harness, the split
 * transport recorded). Built by run.sh central as the central
 * (CONFIG_ZMK_SPLIT_ROLE_CENTRAL), the central with key LEDs
 * (+ CONFIG_LANTERN_LAYER_KEYS) and the half (only CONFIG_LANTERN_LAYER_KEYS),
 * over canon's keymap or the synthetic one. */
#pragma once
#include "../stubs_split.h"

/* devicetree: the one node (NODE = DT_DRV_INST(0)), its name and layers */
#define DT_DRV_INST(n) NODE_layer
#define DT_NUM_INST_STATUS_OKAY(compat) 1
#define DEVICE_DT_NAME(node) DEVICE_DT_NAME_##node
#define DEVICE_DT_NAME_NODE "layer"
#define DEVICE_DT_NAME_NODE_none "none"
#define DEVICE_DT_NAME_NODE_trans "transparent"
#define DT_FOREACH_PROP_ELEM(node, prop, fn)
#define DT_NODE_HAS_PROP(node, prop) 1
#define DT_PROP_LEN_OR(node, prop, d) DT_PROP_LEN(node, prop)
#define DT_FOREACH_STATUS_OKAY(compat, fn) DT_FOREACH_OKAY_##compat(fn)
#define DT_FOREACH_OKAY_zmk_behavior_none(fn) fn(NODE_none)
#ifdef SYNTH76
#define DT_FOREACH_OKAY_zmk_behavior_transparent(fn) fn(NODE_trans)
#else
#define DT_FOREACH_OKAY_zmk_behavior_transparent(fn)
#endif
#define DT_PROP_LEN(node, prop) (ARRAY_SIZE((int[])FAKE_LAYERS))
#define DT_PROP(node, prop) FAKE_LAYERS
#ifdef SYNTH76
/* layers 1 and 2 shown, slots 2 and 5; layer 3 listed too (the default
 * layer 0 is listed only with -DLIST_DEFAULT) */
#ifdef LIST_DEFAULT
#define FAKE_LAYERS {1, 2, 2, 5, 0, 4}
#else
#define FAKE_LAYERS {1, 2, 2, 5}
#endif
#else
/* canon's (config/imprint_behaviors.dtsi): Num 0, Sym1 1, Sym2 3, Fn 4, LL LM 1, RM RR 3 */
#define FAKE_LAYERS {1, 0, 2, 1, 3, 3, 4, 4, 9, 1, 10, 1, 11, 3, 12, 3}
#endif

/* Bluetooth: a link is its slot (or -1, no half's) */
struct bt_conn {
    int slot;
};

/* ZMK's layer event */
struct zmk_layer_state_changed {
    uint8_t layer;
    bool state;
    bool locked;
    int64_t timestamp;
};
static struct zmk_layer_state_changed fake_layer_ev;
static inline const struct zmk_layer_state_changed *as_zmk_layer_state_changed(const zmk_event_t *eh) {
    return eh->kind == 1 ? &fake_layer_ev : NULL;
}

#define ZMK_SPLIT_CENTRAL_PERIPHERAL_COUNT 2

/* the keymap */
typedef uint8_t zmk_keymap_layer_id_t;
typedef uint8_t zmk_keymap_layer_index_t;
#define ZMK_KEYMAP_LAYER_ID_INVAL UINT8_MAX
#ifdef SYNTH76
#define ZMK_KEYMAP_LEN 76
#define ZMK_KEYMAP_LAYERS_LEN 4
#else
#define ZMK_KEYMAP_LEN 58
#define ZMK_KEYMAP_LAYERS_LEN 13
#endif
static uint32_t fake_layers; /* the active layers but the default, a bit a layer id */
typedef uint32_t zmk_keymap_layers_state_t;
static inline zmk_keymap_layers_state_t zmk_keymap_layer_state(void) { return fake_layers; }
static uint8_t fake_order[ZMK_KEYMAP_LAYERS_LEN]; /* index -> id, identity unless a test sets it */
static bool fake_reordered;
static inline zmk_keymap_layer_id_t zmk_keymap_layer_default(void) { return 0; }
static inline zmk_keymap_layer_id_t zmk_keymap_layer_index_to_id(zmk_keymap_layer_index_t i) {
    if (i >= ZMK_KEYMAP_LAYERS_LEN) {
        return ZMK_KEYMAP_LAYER_ID_INVAL;
    }
    return fake_reordered ? fake_order[i] : i;
}
static const struct zmk_behavior_binding *fake_binding(zmk_keymap_layer_id_t l, uint16_t k);
static inline const struct zmk_behavior_binding *
zmk_keymap_get_layer_binding_at_idx(zmk_keymap_layer_id_t l, uint16_t k) {
    if (k >= ZMK_KEYMAP_LEN || l >= ZMK_KEYMAP_LAYERS_LEN) {
        return NULL;
    }
    return fake_binding(l, k);
}
