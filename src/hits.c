/*
 * Copyright (c) 2026 akira-toriyama
 *
 * SPDX-License-Identifier: MIT
 *
 * The presses the effects draw, and the tempo that ages them (src/hits.h: who
 * calls what, and on which thread).
 *
 * - The ring (CONFIG_LANTERN_EFFECTS): the last HITS presses, this half's own
 *   and the other half's that the split central relays (src/hit.c), each a key
 *   position, the press's number (the count of presses, cycling) and the low
 *   18 bits of the press's uptime in one atomic, written while lit (the key
 *   listener on the system work queue, a relayed press on the Bluetooth
 *   receive queue, or on the system work queue on a central with key LEDs:
 *   the ring's index and the count advance by compare-and-set, so no lock; a
 *   full ring drops the oldest, which with both halves' presses in it and the
 *   crossing ring's life takes about ten presses a second) and read by the
 *   frame, which clears each hit past the picked effects' life, so an 18-bit
 *   time never wraps into a live one (cleared only at the longest built life,
 *   a hit the picked effects had finished with sat in the ring until a frame
 *   ran, and after 262 s of lit silence read as fresh: Opus review,
 *   2026-10-26); the blank clears them all.
 * - The tempo (CONFIG_LANTERN_TEMPO, canon t-6ttk): the effects run faster
 *   the faster the user types. The beats are the times of the last
 *   TEMPO_FULL presses (both halves' where the hit relays them, as the
 *   ring's), and each frame counts those within TEMPO_WINDOW_MS: the
 *   tempo is 1 + count / TEMPO_FULL, at most 2 (the survey's rate over the
 *   last two seconds against eight presses a second), eased toward over the
 *   frames (a TEMPO_SMOOTH-th of the way each, a time constant of about a
 *   quarter second at src/keys.c's FRAME_MS) so that a press, or a beat leaving the
 *   window, changes no ring's speed by a step. Each hit's age on the tempo
 *   advances by the tempo times the frame's period (tempo_count, one a slot
 *   of the ring, restarted when the slot takes a new press, at its real age
 *   so far times the tempo), so a change of tempo bends a ring's speed from
 *   then on and never jumps its radius, as scaling the real age would. An
 *   entry that says so (frame.h: tempo) is handed the tempo's ages, the
 *   others the real ones (the heatmap keeps its own clock and counts
 *   presses by number; the layer keys draw no press). A hit lives its real
 *   life in the ring, so a frame keeps moving as long as without the tempo,
 *   and an entry on the tempo skips a hit whose tempo age has reached its
 *   life, as it skips any past its life. The first frame after a rest (no
 *   live hit at the last frame, or longer than the window since it) takes
 *   the count's tempo as it stands, without the easing; the blank drops the
 *   beats with the hits and its frame puts the tempo at rest; a change of
 *   the effects' pick keeps the beats (the typing goes on). Whether the
 *   tempo runs is the pick of the tempo (src/tempo.c: on, off, or without
 *   one CONFIG_LANTERN_TEMPO_DEFAULT), read at every frame that reads the
 *   hits: off, the beats are still noted and every entry is handed the real
 *   ages, and the tempo rests, so a pick of on starts from the count. The
 *   beats are read as the hits are, the clock after each, so a
 *   press noted meanwhile is never cleared as stale; a beat keeps the whole
 *   32-bit clock, since the frames stop under the window and leave beats
 *   unread for as long as the half is lit (beats, below). About 270 bytes
 *   of RAM, nothing on the frame's stack.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>

#include "frame.h"
#include "hits.h"
#include "palette.h"
#include "tempo.h"

/* The presses an effect still draws: with the hit (src/hit.c) both halves'
 * presses share the ring, and with the crossing ring's 1.6 s life eight held
 * only five presses a second before the oldest, still on the board, went in
 * one frame (Opus review, 2026-10-26). The limit is HITS over the longest
 * picked life, both halves together: ten presses a second on canon's halves
 * with the crossing ring, eight with the disc, and fewer on a larger board,
 * whose lives are longer (frame.h: lantern_life()); past it the oldest
 * press's effect goes in one frame. A larger ring costs RAM and, through
 * live[] in compose() (src/keys.c), the frame thread's stack (a struct hit a
 * slot, and with the heatmap a byte more a slot, its fresh[] in a frame under
 * compose()).
 * Sixteen is the product's (canon t-gwsw, 2026-11-02: the trial's eight was
 * raised after the review above, and nothing since asked for more); frame.h
 * holds the number, LANTERN_HITS, for the entries handed the live hits. */
#define HITS LANTERN_HITS
/* A hit in one atomic: (position + 1) << 24 | seq << HIT_SEQ_SHIFT | the
 * press's time, the low 18 bits of k_uptime_get_32() in ms (262 s). seq is
 * the count of presses mod HIT_SEQ_CYCLE: an effect that gives each press the
 * palette's next shade reads seq mod the shade count, which skips no shade at
 * the wrap while the cycle is a multiple of every count 1..6. */
#define HIT_TIME 0x3FFFFu
#define HIT_SEQ_SHIFT 18
#define HIT_SEQ_MASK 0x3Fu
#define HIT_SEQ_CYCLE LANTERN_HIT_SEQ_CYCLE
BUILD_ASSERT(KEY_COUNT <= 255, "lantern,keys: a hit stores its key position + 1 in a byte");
BUILD_ASSERT(HIT_SEQ_CYCLE <= HIT_SEQ_MASK + 1, "a hit's seq is stored in 6 bits");
BUILD_ASSERT(LANTERN_PALETTE_SLOTS == 6 && HIT_SEQ_CYCLE % 60 == 0,
             "HIT_SEQ_CYCLE must be a multiple of every shade count, 1 to LANTERN_PALETTE_SLOTS");
/* No effect lives past LANTERN_EFFECT_LIFE_MAX_MS (frame.h; each asserts its
 * own), which the ring's fields hold. */
BUILD_ASSERT(LANTERN_EFFECT_LIFE_MAX_MS <= UINT16_MAX, "a hit's age is kept in 16 bits");
BUILD_ASSERT(LANTERN_EFFECT_LIFE_MAX_MS < HIT_TIME / 2,
             "a hit's age must be told from a wrapped time");
#if IS_ENABLED(CONFIG_LANTERN_TEMPO)
/* The tempo (the header): the presses it counts and the window it counts
 * them in, its top in 256ths of the engine's clock, reached at TEMPO_FULL
 * presses in the window, and the easing, a TEMPO_SMOOTH-th of the way to the
 * count's tempo each frame. */
#define TEMPO_FULL 16
#define TEMPO_WINDOW_MS 2000
#define TEMPO_TOP 512
#define TEMPO_SMOOTH 8
BUILD_ASSERT(LANTERN_EFFECT_LIFE_MAX_MS * TEMPO_TOP / 256 <= UINT16_MAX,
             "a hit's age on the tempo is kept in 16 bits");
#endif

/* The ring of the last HITS presses (the header), packed as HIT_TIME says; 0
 * is no hit. Written from any thread: the next index and the count of
 * presses advance by compare-and-set, and the frame clears a spent hit the
 * same way. */
static atomic_t hits[HITS];
static atomic_t hit_next;
static atomic_t hit_seq; /* the count of presses noted, mod HIT_SEQ_CYCLE */

/* counter's value, and counter advanced to the next, mod cycle, by
 * compare-and-set: two threads never take one value. */
static uint32_t take_next(atomic_t *counter, uint32_t cycle) {
    atomic_val_t v;

    do {
        v = atomic_get(counter);
    } while (!atomic_cas(counter, v, (v + 1) % (atomic_val_t)cycle));
    return (uint32_t)v;
}

#if IS_ENABLED(CONFIG_LANTERN_TEMPO)

/* The beats (the header): the last TEMPO_FULL presses' times, the whole of
 * k_uptime_get_32() in ms (a 0 stored as 1), not a hit's 18 bits: the frames
 * stop at the last hit's life, under the window, so a beat can sit here unread
 * for as long as the half stays lit, and 18 bits would bring it back into the
 * window every 262 s (Opus review, 2026-11-02); 32 wrap in 49.7 days. 0 is
 * none. Written from any thread as the ring is; the frame clears one past the
 * window. */
static atomic_t beats[TEMPO_FULL];
static atomic_t beat_next;

/* The frame's thread: the tempo in 256ths of the engine's clock, the clock at
 * the last frame that ran it and whether that frame had a live hit; the ring's
 * value each slot's count follows and the count, the slot's hit's age on the
 * tempo in 256ths of a ms; and this frame's live hits' ages both ways. */
static uint32_t tempo_f = 256;
static uint32_t tempo_at;
static bool tempo_running;
static atomic_val_t tempo_seen[HITS];
static uint32_t tempo_count[HITS];
static uint16_t real_ages[HITS], tempo_ages[HITS];

/* Any thread. A full ring drops the oldest. */
static void beat_note(void) {
    uint32_t now = k_uptime_get_32();

    atomic_set(&beats[take_next(&beat_next, TEMPO_FULL)], (atomic_val_t)(now == 0 ? 1 : now));
}

/* Any thread. */
static void beats_clear(void) {
    for (size_t j = 0; j < TEMPO_FULL; j++) {
        atomic_set(&beats[j], 0);
    }
}

/* The frame's thread: the beats within the window, the clock read after each
 * as lantern_hits_read() reads it (the header); one past the window is
 * cleared, unless a newer press took its place meanwhile. */
static uint32_t beats_count(void) {
    uint32_t count = 0;

    for (size_t j = 0; j < TEMPO_FULL; j++) {
        atomic_val_t v = atomic_get(&beats[j]);
        if (v == 0) {
            continue;
        }
        if (k_uptime_get_32() - (uint32_t)v < TEMPO_WINDOW_MS) {
            count++;
        } else {
            (void)atomic_cas(&beats[j], v, 0);
        }
    }
    return count;
}

/* The frame's thread, before the ring is read: this frame's tempo, eased from
 * the last frame's toward the count's, or the count's as it stands after a
 * rest (the header), when every slot's count restarts too (a hit still live
 * across a stall of frames longer than the window, a life past it, would
 * otherwise keep a count the stall never advanced); returns the ms since the
 * last frame that ran it, 0 after a rest. */
static uint32_t tempo_step(uint32_t now) {
    /* at most TEMPO_FULL beats exist */
    uint32_t target = 256 + (TEMPO_TOP - 256) * beats_count() / TEMPO_FULL;
    uint32_t dt = now - tempo_at;

    tempo_at = now;
    if (!tempo_running || dt > TEMPO_WINDOW_MS) {
        tempo_f = target;
        memset(tempo_seen, 0, sizeof(tempo_seen));
        return 0;
    }
    if (target > tempo_f) {
        tempo_f += (target - tempo_f + TEMPO_SMOOTH - 1) / TEMPO_SMOOTH;
    } else if (target < tempo_f) {
        tempo_f -= (tempo_f - target + TEMPO_SMOOTH - 1) / TEMPO_SMOOTH;
    }
    return dt;
}

/* The frame's thread: slot j holds v, a hit age ms old, and this frame is dt
 * ms after the last that ran the tempo; the hit's age on the tempo. */
static uint16_t tempo_age(size_t j, atomic_val_t v, uint32_t age, uint32_t dt) {
    if (tempo_seen[j] != v) {
        tempo_seen[j] = v;
        tempo_count[j] = age * tempo_f;
    } else {
        tempo_count[j] += dt * tempo_f;
    }
    return (uint16_t)MIN(tempo_count[j] >> 8, UINT16_MAX);
}

/* Whether the tempo runs (the header): the pick's state, or the Kconfig
 * default without a pick or with neither state in it. */
static bool tempo_picked(void) {
    uint32_t pick;

    if (lantern_tempo_get(&pick, NULL) && (pick & LANTERN_TEMPO_ALL) != 0) {
        return (pick & LANTERN_TEMPO_ON) != 0;
    }
    return IS_ENABLED(CONFIG_LANTERN_TEMPO_DEFAULT);
}

void lantern_hits_ages(struct hit live[], size_t n, bool on_tempo) {
    for (size_t h = 0; h < n; h++) {
        live[h].age = on_tempo ? tempo_ages[h] : real_ages[h];
    }
}

void lantern_hits_rest(void) { tempo_running = false; }

#endif /* IS_ENABLED(CONFIG_LANTERN_TEMPO) */

void lantern_hits_note(uint8_t position) {
    uint32_t seq = take_next(&hit_seq, HIT_SEQ_CYCLE);
    uint32_t v = (((uint32_t)position + 1) << 24) | (seq << HIT_SEQ_SHIFT) |
                 (k_uptime_get_32() & HIT_TIME);

    atomic_set(&hits[take_next(&hit_next, HITS)], (atomic_val_t)v);
#if IS_ENABLED(CONFIG_LANTERN_TEMPO)
    beat_note();
#endif
}

void lantern_hits_clear(bool with_beats) {
    for (size_t j = 0; j < HITS; j++) {
        atomic_set(&hits[j], 0);
    }
#if IS_ENABLED(CONFIG_LANTERN_TEMPO)
    if (with_beats) {
        beats_clear();
    }
#else
    ARG_UNUSED(with_beats);
#endif
}

/* A hit past life is cleared, unless a newer press took its place meanwhile
 * (the compare-and-set): cleared only at the longest built life, a hit the
 * picked effects had finished with sat in the ring until a frame ran, and
 * after HIT_TIME ms of lit silence read as fresh (the header). The clock is
 * read after the hit, so a press noted while this runs is never later than
 * now: read before, the press could be later, and its age would wrap to an
 * expired one. */
size_t lantern_hits_read(struct hit live[LANTERN_HITS], uint32_t life) {
    size_t n = 0;
#if IS_ENABLED(CONFIG_LANTERN_TEMPO)
    bool tempo = tempo_picked();
    uint32_t dt = tempo ? tempo_step(k_uptime_get_32()) : 0;
#endif

    for (size_t j = 0; j < HITS; j++) {
        atomic_val_t v = atomic_get(&hits[j]);
        if (v == 0) {
#if IS_ENABLED(CONFIG_LANTERN_TEMPO)
            tempo_seen[j] = 0;
#endif
            continue;
        }
        uint32_t now = k_uptime_get_32() & HIT_TIME;
        uint32_t age = (now - ((uint32_t)v & HIT_TIME)) & HIT_TIME;
        if (age >= life) {
            (void)atomic_cas(&hits[j], v, 0);
            continue;
        }
#if IS_ENABLED(CONFIG_LANTERN_TEMPO)
        real_ages[n] = (uint16_t)age;
        tempo_ages[n] = tempo ? tempo_age(j, v, age, dt) : (uint16_t)age;
#endif
        live[n++] = (struct hit){.key = (uint8_t)(((uint32_t)v >> 24) - 1),
                                 .seq = (uint8_t)(((uint32_t)v >> HIT_SEQ_SHIFT) & HIT_SEQ_MASK),
                                 .age = (uint16_t)age};
    }
#if IS_ENABLED(CONFIG_LANTERN_TEMPO)
    tempo_running = tempo && n > 0;
#endif
    return n;
}
