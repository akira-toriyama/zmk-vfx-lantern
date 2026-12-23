/* What every set of stubs takes from Zephyr and ZMK in the same form: the
 * util macros, the atomics and the message queue of a program with one thread,
 * and the behaviors' structs. Read by stubs.h (the engine), stubs_split.h (the
 * split's sources), port/pstub_port.h (the picks and the port) and policy.c
 * (the rail rule). The clock, the work queues and the logging stay each set's
 * own: each models what its program checks. */
#pragma once
#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Zephyr's IS_ENABLED trick */
#define IS_ENABLED(config_macro) Z_IS_ENABLED1(config_macro)
#define Z_IS_ENABLED1(config_macro) Z_IS_ENABLED2(_XXXX##config_macro)
#define _XXXX1 _YYYY,
#define Z_IS_ENABLED2(one_or_two_args) Z_IS_ENABLED3(one_or_two_args 1, 0)
#define Z_IS_ENABLED3(ignore_this, val, ...) val

/* Zephyr's COND_CODE_1 (util_macro.h, util_internal.h): the flag may be
 * undefined, as an unset Kconfig symbol is. */
#define COND_CODE_1(_flag, _if_1_code, _else_code) Z_COND_CODE_1(_flag, _if_1_code, _else_code)
#define Z_COND_CODE_1(_flag, _if_1_code, _else_code) __COND_CODE(_XXXX##_flag, _if_1_code, _else_code)
#define __COND_CODE(one_or_two_args, _if_code, _else_code) __GET_ARG2_DEBRACKET(one_or_two_args _if_code, _else_code)
#define __GET_ARG2_DEBRACKET(ignore_this, val, ...) __DEBRACKET val
#define __DEBRACKET(...) __VA_ARGS__

#define BUILD_ASSERT(cond, ...) _Static_assert(cond, "" __VA_ARGS__)
#define MAX(a, b) (((a) > (b)) ? (a) : (b))
#define MIN(a, b) (((a) < (b)) ? (a) : (b))
#define CLAMP(val, low, high) (((val) <= (low)) ? (low) : MIN(val, high))
#define ARG_UNUSED(x) (void)(x)
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define BIT(n) (1UL << (n))
#define DIV_ROUND_UP(n, d) (((n) + (d) - 1) / (d))

/* atomics */
typedef long atomic_t;
typedef long atomic_val_t;
#define ATOMIC_INIT(v) (v)
static inline atomic_val_t atomic_get(const atomic_t *p) { return *p; }
static inline atomic_val_t atomic_set(atomic_t *p, atomic_val_t v) {
    atomic_val_t o = *p;
    *p = v;
    return o;
}
static inline atomic_val_t atomic_clear(atomic_t *p) { return atomic_set(p, 0); }
static inline atomic_val_t atomic_inc(atomic_t *p) { return atomic_set(p, *p + 1); }
static inline atomic_val_t atomic_or(atomic_t *p, atomic_val_t v) { return atomic_set(p, *p | v); }
static inline bool atomic_cas(atomic_t *p, atomic_val_t o, atomic_val_t n) {
    if (*p != o) {
        return false;
    }
    *p = n;
    return true;
}

/* message queues, never waited on */
struct k_msgq {
    char *buf;
    size_t size;
    size_t max;
    size_t head;
    size_t used;
};
#define K_MSGQ_DEFINE(name, msg_size, max_msgs, align)                                             \
    static char name##_buf[(msg_size) * (max_msgs)];                                               \
    static struct k_msgq name = {.buf = name##_buf, .size = (msg_size), .max = (max_msgs)}
static inline int k_msgq_put(struct k_msgq *q, const void *data, int64_t timeout) {
    ARG_UNUSED(timeout);
    if (q->used == q->max) {
        return -ENOMSG;
    }
    memcpy(q->buf + ((q->head + q->used) % q->max) * q->size, data, q->size);
    q->used++;
    return 0;
}
static inline int k_msgq_get(struct k_msgq *q, void *data, int64_t timeout) {
    ARG_UNUSED(timeout);
    if (q->used == 0) {
        return -ENOMSG;
    }
    memcpy(data, q->buf + q->head * q->size, q->size);
    q->head = (q->head + 1) % q->max;
    q->used--;
    return 0;
}

/* behaviors; the binding event has a source only on a split, as in ZMK
 * (app/include/zmk/behavior.h) */
enum behavior_locality {
    BEHAVIOR_LOCALITY_CENTRAL,
    BEHAVIOR_LOCALITY_EVENT_SOURCE,
    BEHAVIOR_LOCALITY_GLOBAL,
};
struct zmk_behavior_binding {
    const char *behavior_dev;
    uint32_t param1;
    uint32_t param2;
};
struct zmk_behavior_binding_event {
    int layer;
    uint32_t position;
    int64_t timestamp;
#if IS_ENABLED(CONFIG_ZMK_SPLIT)
    uint8_t source;
#endif
};
#define ZMK_BEHAVIOR_OPAQUE 0
#define ZMK_BEHAVIOR_TRANSPARENT 1
struct behavior_driver_api {
    enum behavior_locality locality;
    int (*binding_pressed)(struct zmk_behavior_binding *, struct zmk_behavior_binding_event);
    int (*binding_released)(struct zmk_behavior_binding *, struct zmk_behavior_binding_event);
};
