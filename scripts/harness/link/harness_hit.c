/* Runs the real src/hit.c on the host, over the real src/relay.c on the split
 * central: a key press from the event to the other halves (three halves and a
 * link to a host; which halves are lit, a press's way through the queue, a
 * combo's repeats, a burst, a failed send), without key LEDs and with them;
 * and a half's side, the relayed press handed to the key LEDs and the rail
 * rule. "fails 0" is a pass. */
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#include "relay.c"
#endif
#include "hit.c"

#include "../check.h"

#if IS_ENABLED(CONFIG_LANTERN_KEYS)
/* the key LEDs, faked: the presses this device was handed */
static int hits, hit_position = -1;
void lantern_keys_hit(uint8_t position) {
    hits++;
    hit_position = position;
}
#endif

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)

#define LOCAL ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL

/* ZMK's table of its halves (app/src/split/bluetooth/central.c) */
int peripheral_slot_index_for_conn(struct bt_conn *conn) {
    return conn->slot >= 0 ? conn->slot : -EINVAL;
}

/* the links: a host's first, then the halves by slot */
static struct bt_conn *const host = &fake_links[0], *const half = &fake_links[1];
static void link_up(struct bt_conn *conn, int slot, uint8_t role, uint16_t latency) {
    *conn = (struct bt_conn){.held = true,
                             .slot = slot,
                             .role = role,
                             .state = BT_CONN_STATE_CONNECTED,
                             .interval = 6,
                             .latency = latency,
                             .timeout = 400};
}

/* A key's event, as ZMK raises it on the system work queue. */
static void raise_at(uint8_t source, uint32_t position, bool state, int64_t timestamp) {
    fake_key_ev = (struct zmk_position_state_changed){source, position, state, timestamp};
    zmk_event_t e = {.kind = 3};
    CHECK(press_listener(&e) == ZMK_EV_EVENT_BUBBLE, "the event of key %u kept", position);
}
static void press(uint8_t source, uint32_t position) { raise_at(source, position, true, ++fake_now); }

/* The relay's thread gets the CPU. */
static int run(void) { return fake_queue_run(lantern_relay_queue(), fake_now); }

struct to {
    uint8_t slot;
    uint8_t position;
};
/* The sends since the last expect(): these, in this order. */
static void expect(const char *name, const struct to *want, size_t n) {
    CHECK((size_t)nsends == n, "%s: %d sends, %zu expected", name, nsends, n);
    for (size_t i = 0; i < n && i < (size_t)nsends; i++) {
        const struct sent_cmd *c = &sends[i];
        CHECK(c->slot == want[i].slot && c->param1 == want[i].position,
              "%s: send %zu: key %u to half %u, key %u to half %u expected", name, i, c->param1, c->slot,
              want[i].position, want[i].slot);
        CHECK(strcmp(c->dev, "hit") == 0 && c->param2 == 0 && c->position == c->param1 && c->state,
              "%s: send %zu: %s param2 %u position %u state %d", name, i, c->dev, c->param2, c->position,
              c->state);
    }
    nsends = 0;
}
#define EXPECT(name, ...)                                                                          \
    expect(name, (const struct to[]){__VA_ARGS__},                                                 \
           sizeof((const struct to[]){__VA_ARGS__}) / sizeof(struct to))

/* A test's hooks on the relay's walk of the links, once a queued press. */
static int walks;
static void hook_press(void) {
    if (++walks == 1) {
        press(LOCAL, 41);
    }
}
static void hook_unplug_half1(void) {
    if (++walks == 2) {
        half[1].latency = 30;
    }
}

int main(void) {
    int before;

    /* the queue runs before ZMK's Bluetooth and keys come up */
    CHECK(fake_sys_init_level == POST_KERNEL, "the queue starts at level %d", fake_sys_init_level);
    fake_sys_init();
    CHECK(lantern_relay_queue()->started, "the queue did not start");

    /* whom the relay calls lit: a half's link, connected, at latency 0 */
    CHECK(lantern_relay_lit() == 0, "lit without a link: %x", lantern_relay_lit());
    link_up(host, -1, BT_CONN_ROLE_PERIPHERAL, 0);
    CHECK(lantern_relay_lit() == 0, "a host's link lit: %x", lantern_relay_lit());
    for (int s = 0; s < 3; s++) {
        link_up(&half[s], s, BT_CONN_ROLE_CENTRAL, 30);
    }
    CHECK(lantern_relay_lit() == 0, "halves on battery lit: %x", lantern_relay_lit());
    half[0].latency = half[1].latency = 0;
    CHECK(lantern_relay_lit() == 0x3, "halves 0 and 1 on USB power: %x", lantern_relay_lit());
    half[1].state = BT_CONN_STATE_CONNECTING;
    CHECK(lantern_relay_lit() == 0x1, "half 1 still connecting: %x", lantern_relay_lit());
    half[1].state = BT_CONN_STATE_DISCONNECTED;
    CHECK(lantern_relay_lit() == 0x1, "half 1 gone: %x", lantern_relay_lit());
    half[1].state = BT_CONN_STATE_CONNECTED;
    CHECK(lantern_relay_slot(host) < 0 && lantern_relay_slot(&half[2]) == 2, "slots %d and %d",
          lantern_relay_slot(host), lantern_relay_slot(&half[2]));
    struct bt_conn past = {.slot = ZMK_SPLIT_CENTRAL_PERIPHERAL_COUNT};
    CHECK(lantern_relay_slot(&past) < 0, "a slot past the halves': %d", lantern_relay_slot(&past));

    /* a half's press: to the other lit half alone, neither back to its own
     * nor to the one on battery, and only once the relay's thread runs */
    press(0, 17);
    CHECK(nsends == 0, "sent from the event's own thread");
    run();
    EXPECT("half 0's press", {1, 17});
    press(1, 18);
    run();
    EXPECT("half 1's press", {0, 18});
    /* the half on battery pressed: to both others */
    press(2, 40);
    run();
    EXPECT("half 2's press", {0, 40}, {1, 40});
    /* the central's own key: to every lit half */
    press(LOCAL, 0);
    run();
    EXPECT("the central's press", {0, 0}, {1, 0});
    /* no half lit: nothing */
    half[0].latency = half[1].latency = 30;
    press(LOCAL, 1);
    run();
    EXPECT("every half on battery");
    half[0].latency = half[1].latency = 0;

    /* what is no press of a key the node can carry */
    raise_at(0, 17, false, ++fake_now);
    raise_at(0, 256, true, ++fake_now);
    CHECK(press_listener(&(zmk_event_t){.kind = 1}) == ZMK_EV_EVENT_BUBBLE, "another event kept");
    CHECK(run() == 0, "a release, key 256 or another event queued");
    EXPECT("a release, key 256 and another event");

    /* a combo's presses, raised again with their timestamps: once each; the
     * same key later, and another key at the same time, are new */
    int64_t at = ++fake_now;
    raise_at(0, 13, true, at);
    raise_at(0, 14, true, at);
    raise_at(0, 14, true, at);
    raise_at(0, 13, true, at);
    raise_at(0, 13, true, at + 1);
    fake_now = at + 1;
    run();
    EXPECT("a combo's repeats", {1, 13}, {1, 14}, {1, 13});
    /* the last PRESSES_SEEN presses are remembered, all of them */
    at = ++fake_now;
    for (uint32_t k = 0; k < 2 * PRESSES_SEEN; k++) {
        raise_at(0, k % PRESSES_SEEN, true, at);
    }
    run();
    EXPECT("PRESSES_SEEN presses twice", {1, 0}, {1, 1}, {1, 2}, {1, 3}, {1, 4}, {1, 5}, {1, 6}, {1, 7});

    /* a burst the relay does not get to: the first PRESSES_WAITING go out in
     * their order, the rest are dropped, each with a warning; then it goes on */
    before = warnings;
    for (uint32_t k = 0; k < PRESSES_WAITING + 3; k++) {
        press(0, 20 + k);
    }
    CHECK(warnings == before + 3, "a burst: %d warnings", warnings - before);
    CHECK(run() == 1, "a burst took more than one run");
    EXPECT("a burst", {1, 20}, {1, 21}, {1, 22}, {1, 23}, {1, 24}, {1, 25}, {1, 26}, {1, 27});
    press(0, 40);
    run();
    EXPECT("after the burst", {1, 40});

    /* a press while the relay sends another: sent too, once */
    walks = 0;
    fake_on_walk = hook_press;
    press(0, 5);
    run();
    fake_on_walk = NULL;
    EXPECT("a press during a send", {1, 5}, {0, 41}, {1, 41});
    /* the lit halves are read at each press: half 1 unplugged between two */
    walks = 0;
    fake_on_walk = hook_unplug_half1;
    press(LOCAL, 2);
    press(LOCAL, 3);
    run();
    fake_on_walk = NULL;
    EXPECT("half 1 unplugged between two presses", {0, 2}, {1, 2}, {0, 3});
    half[1].latency = 0;

    /* a send that fails: a warning a half, the other tried all the same, and
     * the next press goes out */
    before = warnings;
    fake_invoke_err = -EAGAIN;
    press(LOCAL, 4);
    run();
    fake_invoke_err = 0;
    CHECK(warnings == before + 2, "failed sends: %d warnings", warnings - before);
    press(LOCAL, 6);
    run();
    EXPECT("after a failed send", {0, 6}, {1, 6});

#if IS_ENABLED(CONFIG_LANTERN_KEYS)
    /* the central's own key LEDs (a stock half as the central): a half's press
     * is noted here too, a repeat, a release and the central's own are not */
    before = hits;
    press(1, 33);
    CHECK(hits == before + 1 && hit_position == 33, "a half's press: %d hits, key %d", hits - before,
          hit_position);
    raise_at(1, 33, true, fake_now);
    raise_at(1, 33, false, ++fake_now);
    press(LOCAL, 34);
    CHECK(hits == before + 1, "a repeat, a release or the central's own noted: %d", hits - before);
    run();
    EXPECT("with key LEDs", {0, 33}, {0, 34}, {1, 34});
#endif
    CHECK(fake_q_used == lantern_relay_queue(), "not the relay's queue");
    printf("hit central%s: %d warnings, fails %d\n",
           IS_ENABLED(CONFIG_LANTERN_KEYS) ? " with keys" : "", warnings, fails);
    return fails != 0;
}

#else /* the half */

static int rule_hits, hits_at_rule;
void lantern_rule_hit(void) {
    rule_hits++;
    hits_at_rule = hits;
}

int main(void) {
    struct zmk_behavior_binding b = {.behavior_dev = "hit", .param1 = 0};
    struct zmk_behavior_binding_event e = {.position = 0};

    /* the relayed press: the key LEDs, then the rule */
    CHECK(api.binding_pressed(&b, e) == ZMK_BEHAVIOR_OPAQUE && hits == 1 && hit_position == 0,
          "key 0: %d hits, key %d", hits, hit_position);
    CHECK(rule_hits == 1 && hits_at_rule == 1, "key 0: the rule told %d times, after %d hits", rule_hits,
          hits_at_rule);
    b.param1 = 255;
    CHECK(api.binding_pressed(&b, e) == ZMK_BEHAVIOR_OPAQUE && hits == 2 && hit_position == 255 &&
              rule_hits == 2,
          "key 255: %d hits, key %d, the rule %d", hits, hit_position, rule_hits);
    b.param1 = 256;
    CHECK(api.binding_pressed(&b, e) == -EINVAL && hits == 2 && rule_hits == 2, "key 256 taken");
    CHECK(warnings == 1, "key 256: %d warnings", warnings);
    b.param1 = 0;
    CHECK(api.binding_released(&b, e) == ZMK_BEHAVIOR_OPAQUE && hits == 2 && rule_hits == 2,
          "a release taken");
    CHECK(api.locality == BEHAVIOR_LOCALITY_GLOBAL, "locality");
    printf("hit half: %d warnings, fails %d\n", warnings, fails);
    return fails != 0;
}

#endif
