/* Host stubs for zmk-vfx-lantern's src/latency.c, src/hit.c and src/relay.c
 * (force-included; stubinc/ holds empty stand-ins for the headers they name):
 * the one devicetree node, ZMK's key event and Zephyr's Bluetooth links, over
 * what the split's sources share (stubs_split.h). Built by run.sh link as a
 * half (harness_latency.c, harness_hit.c), and as the split central without
 * and with key LEDs (harness_hit.c). */
#pragma once
#include "../stubs_split.h"

/* devicetree: the hit's node, under the name every device gives it */
#define DT_DRV_INST(n) "hit"
#define DT_NUM_INST_STATUS_OKAY(compat) 1
#define DEVICE_DT_NAME(node) node

/* three halves, one more than canon's, so that a press has two others to go to */
#define ZMK_SPLIT_CENTRAL_PERIPHERAL_COUNT 3

/* ZMK's key event */
struct zmk_position_state_changed {
    uint8_t source;
    uint32_t position;
    bool state;
    int64_t timestamp;
};
static struct zmk_position_state_changed fake_key_ev;
static inline const struct zmk_position_state_changed *
as_zmk_position_state_changed(const zmk_event_t *eh) {
    return eh->kind == 3 ? &fake_key_ev : NULL;
}

/* Bluetooth (zephyr/bluetooth/conn.h): the links this device has, in the
 * order bt_conn_foreach() walks them: every one the host still holds an object
 * for, connected or not */
enum { BT_CONN_TYPE_LE = 1 };
enum { BT_CONN_ROLE_CENTRAL, BT_CONN_ROLE_PERIPHERAL };
enum bt_conn_state {
    BT_CONN_STATE_DISCONNECTED,
    BT_CONN_STATE_CONNECTING,
    BT_CONN_STATE_CONNECTED,
    BT_CONN_STATE_DISCONNECTING,
};
struct bt_conn {
    bool held; /* the host holds the object */
    int slot;  /* on the central: the half's slot in ZMK's table, -1 for a link to a host */
    uint8_t role;
    enum bt_conn_state state;
    uint16_t interval, latency, timeout;
    int refs; /* the source's own */
};
struct bt_conn_info {
    uint8_t role;
    enum bt_conn_state state;
    struct {
        uint16_t interval, latency, timeout;
    } le;
};
static struct bt_conn fake_links[4];
/* a test's hook, run at each walk of the links */
static void (*fake_on_walk)(void);
static inline int bt_conn_get_info(const struct bt_conn *conn, struct bt_conn_info *info) {
    *info = (struct bt_conn_info){.role = conn->role,
                                  .state = conn->state,
                                  .le = {conn->interval, conn->latency, conn->timeout}};
    return 0;
}
static inline struct bt_conn *bt_conn_ref(struct bt_conn *conn) {
    conn->refs++;
    return conn;
}
static inline void bt_conn_unref(struct bt_conn *conn) { conn->refs--; }
static inline void bt_conn_foreach(int type, void (*fn)(struct bt_conn *, void *), void *data) {
    (void)type;
    if (fake_on_walk != NULL) {
        fake_on_walk();
    }
    for (size_t i = 0; i < ARRAY_SIZE(fake_links); i++) {
        if (fake_links[i].held) {
            fn(&fake_links[i], data);
        }
    }
}
struct bt_le_conn_param {
    uint16_t interval_min, interval_max, latency, timeout;
};
#define BT_LE_CONN_PARAM(int_min, int_max, lat, to)                                                \
    ((struct bt_le_conn_param[]){{(int_min), (int_max), (lat), (to)}})
/* the half's request, the program's own model of the host (harness_latency.c) */
int bt_conn_le_param_update(struct bt_conn *conn, const struct bt_le_conn_param *param);
