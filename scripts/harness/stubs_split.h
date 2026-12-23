/* What the stubs over the split's own sources share: central/cstub_central.h
 * (src/layer.c) and link/lstub_link.h (src/hit.c, src/relay.c, src/latency.c).
 * Zephyr's work queue as a model of its flags, the logging's warnings counted,
 * the one SYS_INIT, USB power, ZMK's events and the split transport, whose
 * invocations are recorded. The devicetree, the links and the other events are
 * each set's own. */
#pragma once
#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "zephyr_util.h"

/* behaviors */
#define BEHAVIOR_DT_INST_DEFINE(...)

/* logging */
static int warnings;
#define LOG_MODULE_REGISTER(...)
#define LOG_LEVEL_INF 3
#define LOG_INF(...)
#define LOG_WRN(...) (warnings++, fprintf(stderr, "WRN: " __VA_ARGS__), fputc('\n', stderr))

/* time and work: a model of Zephyr's kernel/work.c (after the Opus review's
 * probe of 2026-10-28): the QUEUED, DELAYED and RUNNING flags of
 * submit_to_queue_locked(), schedule_for_queue_locked(), unschedule_locked(),
 * work_timeout() and work_queue_main(), one queue and one delayable item a
 * program, FIFO. A reschedule leaves a queued item queued; a schedule leaves a
 * queued or delayed item alone; a queue not started takes nothing. */
static int64_t fake_now;
static inline int64_t k_uptime_get(void) { return fake_now; }
typedef int k_timeout_t;
#define K_MSEC(ms) (ms)
#define K_NO_WAIT 0
#define K_WORK_RUNNING (1u << 0)
#define K_WORK_CANCELING (1u << 1)
#define K_WORK_QUEUED (1u << 2)
#define K_WORK_DELAYED (1u << 3)
struct k_work {
    void (*handler)(struct k_work *);
    unsigned flags;
};
struct k_work_delayable {
    struct k_work work;
    int64_t due;
    int scheduled; /* how many times (re)scheduled with a delay or at once */
    int last_delay;
};
struct k_work_q {
    struct k_work *pending[16];
    int n;
    bool started;
};
struct k_work_queue_config {
    const char *name;
};
#define K_THREAD_STACK_DEFINE(name, size) static char name[size]
#define K_THREAD_STACK_SIZEOF(name) sizeof(name)
#define K_LOWEST_APPLICATION_THREAD_PRIO 14
static inline void k_work_queue_start(struct k_work_q *q, char *stack, size_t stack_size, int prio,
                                      const struct k_work_queue_config *config) {
    (void)stack, (void)stack_size, (void)prio, (void)config;
    q->started = true;
}
#define K_WORK_DEFINE(name, fn) struct k_work name = {.handler = fn}
#define K_WORK_DELAYABLE_DEFINE(name, fn) struct k_work_delayable name = {.work = {.handler = fn}}
static struct k_work_q *fake_q_used;
static struct k_work_delayable *fake_dwork;
static struct k_work_q *fake_dwork_q;
static int submit_locked(struct k_work_q *q, struct k_work *w) {
    if (w->flags & K_WORK_CANCELING) {
        return -EBUSY;
    }
    if (!(w->flags & K_WORK_QUEUED)) {
        int ret = (w->flags & K_WORK_RUNNING) ? 2 : 1;
        if (!q->started) {
            return -ENODEV;
        }
        q->pending[q->n++] = w;
        w->flags |= K_WORK_QUEUED;
        return ret;
    }
    return 0;
}
static inline int k_work_submit_to_queue(struct k_work_q *q, struct k_work *w) {
    fake_q_used = q;
    return submit_locked(q, w);
}
static inline int k_work_reschedule_for_queue(struct k_work_q *q, struct k_work_delayable *dw,
                                              k_timeout_t d) {
    fake_q_used = q;
    fake_dwork = dw;
    fake_dwork_q = q;
    dw->scheduled++;
    dw->last_delay = d;
    dw->work.flags &= ~K_WORK_DELAYED;
    if (d == 0) {
        return submit_locked(q, &dw->work);
    }
    dw->work.flags |= K_WORK_DELAYED;
    dw->due = fake_now + d;
    return 1;
}
static inline int k_work_schedule_for_queue(struct k_work_q *q, struct k_work_delayable *dw,
                                            k_timeout_t d) {
    fake_q_used = q;
    fake_dwork = dw;
    fake_dwork_q = q;
    if ((dw->work.flags & ~K_WORK_RUNNING) != 0) {
        return 0;
    }
    dw->scheduled++;
    dw->last_delay = d;
    if (d == 0) {
        return submit_locked(q, &dw->work);
    }
    dw->work.flags |= K_WORK_DELAYED;
    dw->due = fake_now + d;
    return 1;
}
/* a test's hook, run as the flags are read: a thread that preempts the
 * relay's there (round 2 of the Opus review, 2026-10-28) */
static void (*fake_before_busy_get)(void);
static inline int k_work_delayable_busy_get(const struct k_work_delayable *dw) {
    if (fake_before_busy_get != NULL) {
        void (*hook)(void) = fake_before_busy_get;
        fake_before_busy_get = NULL;
        hook();
    }
    return (int)dw->work.flags;
}
static void fake_timers(int64_t now) {
    fake_now = now;
    if (fake_dwork != NULL && (fake_dwork->work.flags & K_WORK_DELAYED) && fake_dwork->due <= now) {
        fake_dwork->work.flags &= ~K_WORK_DELAYED;
        submit_locked(fake_dwork_q, &fake_dwork->work);
    }
}
/* the queue's thread at now: the due timer, then every queued item, FIFO;
 * how many runs */
static int fake_queue_run(struct k_work_q *q, int64_t now) {
    int ran = 0;
    fake_timers(now);
    while (q->n > 0) {
        struct k_work *w = q->pending[0];
        for (int i = 1; i < q->n; i++) {
            q->pending[i - 1] = q->pending[i];
        }
        q->n--;
        w->flags |= K_WORK_RUNNING;
        w->flags &= ~K_WORK_QUEUED;
        w->handler(w);
        w->flags &= ~K_WORK_RUNNING;
        ran++;
    }
    return ran;
}

/* init: the harness calls the one SYS_INIT itself */
#define POST_KERNEL 0
#define APPLICATION 1
#define CONFIG_KERNEL_INIT_PRIORITY_DEFAULT 40
#define CONFIG_APPLICATION_INIT_PRIORITY 90
#define SYS_INIT(fn, level, prio)                                                                  \
    static int (*const fake_sys_init)(void) = fn;                                                  \
    static const int fake_sys_init_level = level

/* Bluetooth: the connection callbacks, called by the harness; a link is each
 * set's own struct bt_conn */
struct bt_conn;
struct bt_conn_cb {
    void (*connected)(struct bt_conn *conn, uint8_t err);
    void (*disconnected)(struct bt_conn *conn, uint8_t reason);
    void (*le_param_updated)(struct bt_conn *conn, uint16_t interval, uint16_t latency,
                             uint16_t timeout);
};
#define BT_CONN_CB_DEFINE(name) static const struct bt_conn_cb name

/* ZMK events */
typedef struct {
    int kind; /* 1: a layer change, 2: USB's, 3: a key's */
} zmk_event_t;
#define ZMK_EV_EVENT_BUBBLE 0
#define ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL 255
#define ZMK_LISTENER(...)
#define ZMK_SUBSCRIPTION(...)

/* USB power, for the half */
static bool fake_usb_powered = true;
struct zmk_usb_conn_state_changed {
    int conn_state;
};
static struct zmk_usb_conn_state_changed fake_usb_ev;
static inline bool zmk_usb_is_powered(void) { return fake_usb_powered; }
static inline const struct zmk_usb_conn_state_changed *
as_zmk_usb_conn_state_changed(const zmk_event_t *eh) {
    return eh->kind == 2 ? &fake_usb_ev : NULL;
}

/* the split's transport, on the central */
struct sent_cmd {
    uint8_t slot;
    char dev[16];
    uint32_t param1, param2, position;
    bool state;
};
static struct sent_cmd sends[256];
static int nsends;
static int fake_invoke_err;
static inline int zmk_split_central_invoke_behavior(uint8_t source, struct zmk_behavior_binding *b,
                                                    struct zmk_behavior_binding_event e, bool state) {
    if (fake_invoke_err != 0) {
        return fake_invoke_err;
    }
    struct sent_cmd *c = &sends[nsends++ % 256];
    c->slot = source;
    snprintf(c->dev, sizeof(c->dev), "%s", b->behavior_dev);
    c->param1 = b->param1;
    c->param2 = b->param2;
    c->position = e.position;
    c->state = state;
    return 0;
}
