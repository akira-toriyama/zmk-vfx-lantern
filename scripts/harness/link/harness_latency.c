/* Runs the real src/latency.c on the host: a split half on USB power and on
 * battery over one link to the central, the times and the latencies it asks
 * for, and what reaches the link. Under it, a model of what Zephyr does with a
 * half's request. The host (subsys/bluetooth/host/conn.c, hci_core.c): the
 * first HOLD_MS of a connection only the last request is kept, and sent at
 * their end; later ones are sent at once, refused when a link may not have the
 * parameters. The link layer (subsys/bluetooth/controller/ll_sw/ull_llcp.c):
 * one request at a time, a request sent meanwhile waiting its turn, not
 * refused; REPLY_MS after its turn comes the link's parameters are reported,
 * the asked ones or, from a central that refuses, the unchanged ones. "fails
 * 0" is a pass. */
#include <stdlib.h>

#include "latency.c"

#include "../check.h"

#define HOLD_MS CONFIG_BT_CONN_PARAM_UPDATE_TIMEOUT
#define REPLY_MS 50
#define PROCEDURES 6 /* CONFIG_BT_CTLR_LLCP_LOCAL_PROC_CTX_BUF_NUM of a half */
#define LONG_MS 600000 /* past every wait of the source */

/* the half's link to the central; the first of fake_links is an older one's */
static struct bt_conn *const central = &fake_links[1];

struct request {
    int64_t at;
    int latency;
};
#define LOG_MAX 64
struct log {
    const char *name;
    struct request all[LOG_MAX];
    int n;
};
/* what the source asked, and what the host sent the link layer */
static struct log asked_log = {.name = "asked"}, sent_log = {.name = "sent"};
static const char *scene;
static int64_t scene_at; /* the times of a scene are from here */

static void note(struct log *log, uint16_t latency) {
    if (log->n == LOG_MAX) {
        fprintf(stderr, "FAIL: %s: %d requests %s\n", scene, log->n, log->name);
        exit(2);
    }
    log->all[log->n++] = (struct request){fake_now, latency};
}

/* the log's requests since the last expect(): these, at these times */
static void expect(struct log *log, const struct request *want, size_t n) {
    bool same = (size_t)log->n == n;
    for (size_t i = 0; same && i < n; i++) {
        same = log->all[i].at - scene_at == want[i].at && log->all[i].latency == want[i].latency;
    }
    CHECK(same, "%s: %d requests %s, not the %zu expected:", scene, log->n, log->name, n);
    for (int i = 0; !same && i < log->n; i++) {
        fprintf(stderr, "  latency %d at %lld\n", log->all[i].latency,
                (long long)(log->all[i].at - scene_at));
    }
    log->n = 0;
}
#define EXPECT(log, ...)                                                                           \
    expect(&(log), (const struct request[]){__VA_ARGS__},                                          \
           sizeof((const struct request[]){__VA_ARGS__}) / sizeof(struct request))
#define ASKED(...) EXPECT(asked_log, __VA_ARGS__)
#define SENT(...) EXPECT(sent_log, __VA_ARGS__)

/* the host and the link layer */
static int64_t hold_ends = -1, reply_at = -1;
static bool kept;
static struct bt_le_conn_param kept_param;
/* the latencies sent and not yet reported, the first under way */
static uint16_t turns[PROCEDURES];
static int nturns;
static bool refuses;    /* the central refuses what it is sent */
static int send_errors; /* the next sends to fail */
/* a test's hook, one shot, run as the source asks: a thread that preempts it */
static void (*on_ask)(void);

static int send_request(const struct bt_le_conn_param *p) {
    /* bt_le_conn_params_valid(); the half asks for the interval and the
     * timeout the link has */
    if (p->latency > 499 || p->timeout * 4U <= (1U + p->latency) * p->interval_max) {
        return -EINVAL;
    }
    CHECK(p->interval_min == central->interval && p->interval_max == central->interval &&
              p->timeout == central->timeout,
          "%s: sent interval %u to %u, timeout %u", scene, p->interval_min, p->interval_max, p->timeout);
    if (send_errors > 0) {
        send_errors--;
        return -EIO;
    }
    if (nturns == PROCEDURES) {
        return -EACCES;
    }
    note(&sent_log, p->latency);
    turns[nturns++] = p->latency;
    if (nturns == 1) {
        reply_at = fake_now + REPLY_MS;
    }
    return 0;
}

int bt_conn_le_param_update(struct bt_conn *conn, const struct bt_le_conn_param *param) {
    CHECK(conn == central && conn->refs == 1, "%s: asked on another link, or one not held", scene);
    note(&asked_log, param->latency);
    if (on_ask != NULL) {
        void (*hook)(void) = on_ask;
        on_ask = NULL;
        hook();
    }
    if (hold_ends < 0) {
        return send_request(param);
    }
    kept = true;
    kept_param = *param;
    return 0;
}

/* the link's parameters as the link layer reports them */
static void report(uint16_t interval, uint16_t latency, uint16_t timeout) {
    central->interval = interval;
    central->latency = latency;
    central->timeout = timeout;
    lantern_latency_conn.le_param_updated(central, interval, latency, timeout);
}

static void host_runs(void) {
    if (hold_ends >= 0 && hold_ends <= fake_now) {
        hold_ends = -1;
        if (kept) {
            kept = false;
            send_request(&kept_param); /* Zephyr logs an error, and drops the request */
        }
    }
    if (reply_at >= 0 && reply_at <= fake_now) {
        uint16_t latency = turns[0];
        nturns--;
        memmove(turns, turns + 1, (size_t)nturns * sizeof(turns[0]));
        reply_at = nturns > 0 ? fake_now + REPLY_MS : -1;
        report(central->interval, refuses ? central->latency : latency, central->timeout);
    }
}

/* the clock to t ms into the scene, each thing due on the way in its turn */
static void run_to(int64_t t) {
    int64_t end = scene_at + t;
    for (;;) {
        fake_queue_run(&latency_q, fake_now);
        int64_t next = end + 1;
        if (step_work.work.flags & K_WORK_DELAYED) {
            next = MIN(next, step_work.due);
        }
        if (hold_ends >= 0) {
            next = MIN(next, hold_ends);
        }
        if (reply_at >= 0) {
            next = MIN(next, reply_at);
        }
        if (next > end) {
            break;
        }
        fake_now = next;
        host_runs();
    }
    fake_now = end;
    CHECK(central->refs == 0, "%s: %d references kept", scene, central->refs);
}

static void usb(bool powered) {
    fake_usb_powered = powered;
    zmk_event_t e = {.kind = 2};
    usb_listener(&e);
}

static void connect(uint16_t latency) {
    *central = (struct bt_conn){.held = true,
                                .role = BT_CONN_ROLE_PERIPHERAL,
                                .state = BT_CONN_STATE_CONNECTED,
                                .interval = 6,
                                .latency = latency,
                                .timeout = 400};
    hold_ends = fake_now + HOLD_MS;
    lantern_latency_conn.connected(central, 0);
}

static void disconnect(void) {
    central->held = false;
    central->state = BT_CONN_STATE_DISCONNECTED;
    hold_ends = reply_at = -1;
    nturns = 0;
    kept = false;
}

/* A scene from the link as the last left it, long after it: nothing more was
 * asked. */
static void begin(const char *name) {
    scene_at = fake_now;
    run_to(LONG_MS);
    ASKED();
    sent_log.n = 0;
    scene = name;
    scene_at = fake_now;
}
/* A scene from a new connection at the central's latency, the last scene
 * looked at for as long before its link goes. */
static void begin_connected(const char *name, bool powered) {
    begin(name);
    disconnect();
    usb(powered);
    begin(name);
    connect(30);
}
/* A scene past the hold, the half on USB power at latency 0 or on battery at
 * the central's. */
static void begin_settled(const char *name, bool powered) {
    begin_connected(name, powered);
    run_to(HOLD_MS + REPLY_MS);
    asked_log.n = sent_log.n = 0;
    CHECK(central->latency == (powered ? 0 : 30), "%s: latency %u before it", name, central->latency);
    begin(name);
}

#define LATENCY(want)                                                                              \
    CHECK(central->latency == (want), "%s: the link at latency %u, %d expected", scene,            \
          central->latency, (want))

static void hook_unplug(void) { usb(false); }

int main(void) {
    int before;

    /* the queue runs before ZMK's USB and Bluetooth come up */
    scene = "init";
    CHECK(fake_sys_init_level == POST_KERNEL, "the queue starts at level %d", fake_sys_init_level);
    fake_sys_init();
    CHECK(latency_q.started, "the queue did not start");

    /* USB power before the first connection: nothing to ask; then latency 0
     * at once, which the host holds, once */
    scene = "boot on USB";
    usb(true);
    run_to(1000);
    ASKED();
    begin("boot on USB");
    connect(30);
    run_to(HOLD_MS - 1);
    ASKED({0, 0});
    SENT();
    LATENCY(30);
    run_to(HOLD_MS + REPLY_MS);
    SENT({HOLD_MS, 0});
    LATENCY(0);

    /* the cable out and in: the connection's latency, and 0 again, at once */
    begin("unplugged");
    usb(false);
    run_to(REPLY_MS);
    ASKED({0, 30});
    SENT({0, 30});
    LATENCY(30);
    begin("plugged");
    usb(true);
    run_to(REPLY_MS);
    ASKED({0, 0});
    SENT({0, 0});
    LATENCY(0);

    /* a USB event without a change of the power, and another event */
    begin("no change of the power");
    before = step_work.scheduled;
    usb(true);
    usb_listener(&(zmk_event_t){.kind = 1});
    CHECK(step_work.scheduled == before, "%s: a look scheduled", scene);

    /* the cable out with no link; the next connection, on battery, is at the
     * central's latency already: what the last one asked is forgotten */
    begin("reconnected on battery");
    disconnect();
    usb(false);
    run_to(1000);
    connect(30);
    run_to(LONG_MS);
    ASKED();
    LATENCY(30);
    /* and again on USB power, from a central of another latency: its own is
     * the battery's */
    begin_connected("another central's latency", true);
    disconnect();
    connect(20);
    run_to(HOLD_MS + REPLY_MS);
    ASKED({0, 0});
    SENT({HOLD_MS, 0});
    run_to(20000);
    usb(false);
    run_to(20000 + REPLY_MS);
    ASKED({20000, 20});
    LATENCY(20);

    /* the power changes in the hold: the last wins */
    begin_connected("plugged in the hold", false);
    run_to(2000);
    ASKED();
    usb(true);
    run_to(HOLD_MS + REPLY_MS);
    ASKED({2000, 0});
    SENT({HOLD_MS, 0});
    LATENCY(0);
    begin_connected("unplugged in the hold", true);
    run_to(2000);
    usb(false);
    run_to(HOLD_MS + REPLY_MS);
    ASKED({0, 0}, {2000, 30});
    SENT({HOLD_MS, 30});
    LATENCY(30);

    /* the host loses the held request: asked again at the look after the hold */
    begin_connected("the held request lost", true);
    send_errors = 1;
    run_to(CHECK_MS + REPLY_MS);
    ASKED({0, 0}, {CHECK_MS, 0});
    SENT({CHECK_MS, 0});
    LATENCY(0);

    /* errors: again a second after each */
    begin_settled("errors", true);
    before = warnings;
    send_errors = 2;
    usb(false);
    run_to(2 * RETRY_MS + REPLY_MS);
    ASKED({0, 30}, {RETRY_MS, 30}, {2 * RETRY_MS, 30});
    SENT({2 * RETRY_MS, 30});
    CHECK(warnings == before + 2, "%s: %d warnings", scene, warnings - before);
    LATENCY(30);

    /* a central that refuses latency 0: MAX_ASKS requests, one warning, and
     * none until the power changes, whatever else happens on the link */
    begin_settled("latency 0 refused", false);
    before = warnings;
    refuses = true;
    usb(true);
    run_to(LONG_MS);
    ASKED({0, 0}, {CHECK_MS, 0}, {2 * CHECK_MS, 0}, {3 * CHECK_MS, 0}, {4 * CHECK_MS, 0});
    CHECK(warnings == before + 1, "%s: %d warnings", scene, warnings - before);
    usb(true);
    report(8, 30, 400);
    run_to(2 * LONG_MS);
    ASKED();
    CHECK(warnings == before + 1, "%s: warned again", scene);
    report(6, 30, 400);
    /* the link is at 30 already on battery, but the last asked is 0 */
    begin("the power changed after the refusals");
    usb(false);
    run_to(CHECK_MS);
    ASKED({0, 30});
    refuses = false;
    usb(true);
    run_to(CHECK_MS + REPLY_MS);
    ASKED({CHECK_MS, 0});
    LATENCY(0);

    /* a new connection counts anew, and the report of its first refusal is no
     * change of its parameters, though the last link's were others */
    begin_settled("given up, then reconnected", false);
    refuses = true;
    usb(true);
    run_to(LONG_MS);
    asked_log.n = 0;
    disconnect();
    connect(30);
    run_to(LONG_MS + CHECK_MS);
    ASKED({LONG_MS, 0}, {LONG_MS + CHECK_MS, 0});
    refuses = false;
    begin_settled("reconnected and refused", true);
    disconnect();
    refuses = true;
    connect(30);
    run_to(CHECK_MS + REPLY_MS);
    ASKED({0, 0}, {CHECK_MS, 0});
    refuses = false;
    run_to(2 * CHECK_MS + REPLY_MS);
    ASKED({2 * CHECK_MS, 0});
    LATENCY(0);

    /* a central that refuses the battery's latency: MAX_ASKS requests, then
     * one a minute until it agrees, never none */
    begin_settled("the battery's latency refused", true);
    refuses = true;
    usb(false);
    run_to(4 * CHECK_MS + 3 * BACKOFF_MS + REPLY_MS);
    ASKED({0, 30}, {CHECK_MS, 30}, {2 * CHECK_MS, 30}, {3 * CHECK_MS, 30}, {4 * CHECK_MS, 30},
          {4 * CHECK_MS + BACKOFF_MS, 30}, {4 * CHECK_MS + 2 * BACKOFF_MS, 30},
          {4 * CHECK_MS + 3 * BACKOFF_MS, 30});
    LATENCY(0);
    refuses = false;
    run_to(4 * CHECK_MS + 4 * BACKOFF_MS + REPLY_MS);
    ASKED({4 * CHECK_MS + 4 * BACKOFF_MS, 30});
    LATENCY(30);

    /* the central raises the latency on USB power: asked again a second later,
     * each time, an agreement ending the count */
    begin_settled("raised by the central", true);
    for (int i = 0; i <= MAX_ASKS; i++) {
        begin("raised by the central");
        report(6, 30, 400);
        run_to(RETRY_MS + REPLY_MS);
        ASKED({RETRY_MS, 0});
        LATENCY(0);
    }

    /* a link whose interval and timeout forbid the central's latency: the
     * most they allow (4 x 100 > (1 + 8) x 40), and the central's own once
     * they do */
    begin_settled("the most the link allows", true);
    report(40, 0, 100);
    usb(false);
    run_to(RETRY_MS + REPLY_MS);
    ASKED({0, 8});
    LATENCY(8);
    begin("the central's own again");
    report(6, 8, 400);
    run_to(RETRY_MS + REPLY_MS);
    ASKED({RETRY_MS, 30});
    LATENCY(30);

    /* the cable out as latency 0 is asked: the battery's latency is asked at
     * once, though the link still has it, and the link layer takes the two
     * requests in turn */
    begin_settled("unplugged as it asks", false);
    on_ask = hook_unplug;
    usb(true);
    run_to(REPLY_MS);
    CHECK(on_ask == NULL, "%s: the hook did not run", scene);
    LATENCY(0);
    run_to(2 * REPLY_MS);
    ASKED({0, 0}, {0, 30});
    SENT({0, 0}, {0, 30});
    LATENCY(30);

    /* the old link's object outlives it, or another link comes first on which
     * this half is the central: the half's own is asked on */
    for (int i = 0; i < 2; i++) {
        begin_connected(i == 0 ? "an old link's object" : "a link as the central", true);
        fake_links[0] = *central;
        if (i == 0) {
            fake_links[0].state = BT_CONN_STATE_DISCONNECTED;
        } else {
            fake_links[0].role = BT_CONN_ROLE_CENTRAL;
        }
        run_to(HOLD_MS + REPLY_MS);
        ASKED({0, 0});
        LATENCY(0);
        fake_links[0].held = false;
    }

    /* a connection that failed, and a link on which this half is the central */
    begin("not the half's link");
    before = step_work.scheduled;
    lantern_latency_conn.connected(central, 0x3e);
    struct bt_conn other = *central;
    other.role = BT_CONN_ROLE_CENTRAL;
    lantern_latency_conn.connected(&other, 0);
    lantern_latency_conn.le_param_updated(&other, 6, 30, 400);
    CHECK(step_work.scheduled == before, "%s: a look scheduled", scene);
    begin("end");

    CHECK(fake_q_used == &latency_q, "not the file's own queue");
    printf("latency: %d warnings, fails %d\n", warnings, fails);
    return fails != 0;
}
