/* Runs the real src/keys.c (engine.h) through the tempo on the host
 * (CONFIG_LANTERN_TEMPO): one press at rest (the tempo as the count stands, a
 * sixteenth up), a burst to the top (twice the engine's clock, eased there),
 * each live hit's tempo age advancing by the tempo times the frame's period and
 * never jumping, the crossing ring drawn at the tempo's radius, the tempo
 * falling back as the beats leave the window and snapping at the next rest, the
 * heatmap untouched (its heat on the real clock), the blank dropping the beats,
 * stale beats cleared, and none coming back when the hits' 18-bit clock wraps
 * (a beat keeps the whole clock), a press noted while the beats are counted
 * never cleared as stale, the beams, the dart, the stain's ring, the disc and
 * the pinwheel under the tempo within the cap, a press that a combo raises twice
 * counted once, in the hits, their numbers and the beats, and the water and the
 * bars drawing the same frames with the tempo picked on and off. */
#include <math.h>

#include "engine.h"

static int live_beats(void) {
    int n = 0;
    for (size_t j = 0; j < TEMPO_FULL; j++) {
        n += beats[j] != 0;
    }
    return n;
}

/* The brightest LED of the last frame, or -1 when none is lit. */
static int brightest(void) {
    int best = -1;
    unsigned int w = 0;
    for (size_t i = 0; i < LED_COUNT; i++) {
        unsigned int s = strip_out[i].r + strip_out[i].g + strip_out[i].b;
        if (s > w) {
            w = s;
            best = (int)i;
        }
    }
    return best;
}

static uint32_t off(uint32_t d, uint32_t r) { return d > r ? d - r : r - d; }

/* The crossing ring of a single live hit of key was drawn at the tempo's
 * radius, not the real one: the brightest LED sits nearer the tempo's radius
 * where the two differ by more than a key. False when they do not, or no LED
 * is lit: the frame tells nothing, and nothing was checked. */
static bool check_ring_at_tempo(uint32_t key, const char *what) {
    uint32_t rt = (uint32_t)tempo_ages[0] * CROSS_SPEED / 10, rr = (uint32_t)real_ages[0] * CROSS_SPEED / 10;
    int i = brightest();
    if (off(rt, rr) <= 100 || i < 0) {
        return false;
    }
    uint32_t d = distance(led_key((size_t)i), (uint8_t)key);
    CHECK(off(d, rt) < off(d, rr), "%s: brightest LED %d at %u from key %u: tempo radius %u, real %u", what,
          i, d, key, rt, rr);
    return true;
}

/* A home-row key of this half, and another. */
#ifdef HALF_RIGHT
#define K1 31
#define K2 33
#else
#define K1 28
#define K2 26
#endif

static uint32_t race_t;
static void race_hook(void) { press(K2); }

/* The effect picked from a dark start at t: sixteen presses 50 ms apart, a frame
 * after each, then a frame every 30 ms until it is still. Each frame's LEDs into
 * out, at most BURST_FRAMES; returns how many, and the tempo after the last
 * press in top. */
#define BURST_FRAMES 100
static size_t burst(uint32_t effect, uint32_t t, struct led_rgb out[BURST_FRAMES][LED_COUNT], uint32_t *top) {
    lantern_keys_blank();
    paint(NULL);
    lantern_keys_light();
    fake_now = t;
    pick(true, effect);
    size_t n = 0;
    bool moving = true;
    for (uint32_t p = 0; p < 16; p++) {
        fake_now = t + 50 * p;
        press(p % 2 == 0 ? K1 : K2);
        frame(t + 50 * p + 30, &moving, NULL);
        memcpy(out[n++], strip_out, sizeof(strip_out));
    }
    *top = tempo_f;
    for (uint32_t k = 1; moving && n < BURST_FRAMES; k++) {
        frame(t + 780 + 30 * k, &moving, NULL);
        memcpy(out[n++], strip_out, sizeof(strip_out));
    }
    CHECK(!moving, "11: pick %x still moves after %zu frames", effect, n);
    return n;
}

int main(void) {
    palette_two();
    lantern_keys_light();
    pick(true, LANTERN_EFFECT_CROSS_RING);

    /* 1. one press at rest: the tempo is the count's, 1 + 1/16, from the
     * first frame; the hit's tempo age is its real age at that tempo, within
     * a ms of the frame's rounding, and grows with the frames. */
    uint32_t t = 1000;
    fake_now = t;
    press(K1);
    bool moving;
    frame(t + 30, &moving, NULL);
    CHECK(moving, "1: a press moves the frame");
    CHECK(tempo_f == 272, "1: tempo at one beat %u, want 272", tempo_f);
    CHECK(real_ages[0] == 30, "1: real age %u", real_ages[0]);
    CHECK(tempo_ages[0] == 30 * 272 / 256, "1: tempo age %u, want %u", tempo_ages[0], 30 * 272 / 256);
    uint32_t last = tempo_ages[0];
    for (uint32_t k = 2; k <= 20; k++) {
        frame(t + 30 * k, NULL, NULL);
        CHECK(tempo_f == 272, "1: tempo held at 272, got %u at frame %u", tempo_f, k);
        double want = 30.0 * k * 272 / 256;
        CHECK(fabs((double)tempo_ages[0] - want) <= 1.0, "1: frame %u tempo age %u, want %.1f", k,
              tempo_ages[0], want);
        CHECK(tempo_ages[0] >= last, "1: tempo age fell");
        last = tempo_ages[0];
    }
    /* the hit goes at its real life, not sooner */
    uint32_t life = cross_life();
    frame(t + life - 1, &moving, NULL);
    CHECK(moving && live_hits() == 1, "1: the hit lives its real life (%u ms)", life);
    frame(t + life, &moving, NULL);
    CHECK(!moving && live_hits() == 0, "1: the hit goes at its real life");
    CHECK(!tempo_running, "1: at rest after the hit went");

    /* 2. a burst: sixteen presses 50 ms apart with frames between, the tempo
     * eased up to twice (every beat still in the window) and no hit's tempo
     * age jumping (each frame adds the tempo times the period, within a ms);
     * the ring at the tempo's radius. */
    t = 10000;
    uint32_t f_last = 0, prev_now = 0;
    uint16_t age_last[HITS] = {0};
    atomic_val_t v_last[HITS] = {0};
    for (uint32_t p = 0; p < 16; p++) {
        fake_now = t + 50 * p;
        press(p % 2 == 0 ? K1 : K2);
        for (uint32_t k = 1; k <= 1; k++) {
            uint32_t now = t + 50 * p + 30 * k;
            /* the frames fall 50 ms apart (a press between each two) */
            uint32_t dt = prev_now == 0 ? 0 : now - prev_now;
            prev_now = now;
            frame(now, &moving, NULL);
            CHECK(moving, "2: moving at %u", now);
            uint32_t want_target = 256 + 256 * MIN(p + 1, 16u) / 16;
            CHECK(tempo_f <= want_target, "2: tempo %u above the count's %u at %u", tempo_f, want_target, now);
            CHECK(tempo_f >= f_last, "2: tempo fell from %u to %u at %u while the beats grew", f_last, tempo_f,
                  now);
            f_last = tempo_f;
            /* each slot's age advanced by dt x tempo, where the slot kept its hit */
            size_t n = 0;
            for (size_t j = 0; j < HITS; j++) {
                if (hits[j] == 0) {
                    continue;
                }
                /* the live[] order is the slot order (hits_read) */
                if (v_last[j] == hits[j]) {
                    double want = age_last[j] + (double)dt * tempo_f / 256;
                    CHECK(fabs((double)tempo_ages[n] - want) <= 1.5, "2: slot %zu tempo age %u, want %.1f at %u", j,
                          tempo_ages[n], want, now);
                }
                CHECK(tempo_ages[n] >= real_ages[n], "2: tempo age %u under real %u", tempo_ages[n], real_ages[n]);
                CHECK(tempo_ages[n] <= 2 * real_ages[n] + 1, "2: tempo age %u over twice real %u", tempo_ages[n],
                      real_ages[n]);
                age_last[j] = tempo_ages[n];
                v_last[j] = hits[j];
                n++;
            }
        }
    }
    CHECK(tempo_f >= 400, "2: tempo after sixteen presses %u, not near the top", tempo_f);
    /* frames on, no press: the tempo reaches the top and holds while the
     * beats are in the window (the first beat leaves it at t + 2000) */
    for (uint32_t k = 1; k <= 38; k++) {
        frame(t + 800 + 30 * k, NULL, NULL);
    }
    CHECK(tempo_f == 512, "2: tempo at the top %u, want 512", tempo_f);
    /* a single fresh press now: its ring runs at the tempo's radius */
    fake_now = t + 2000;
    pick(true, LANTERN_EFFECT_CROSS_RING); /* the hits go, the beats stay */
    CHECK(live_hits() == 0 && live_beats() == 16, "2: a pick change keeps the beats (%d) and drops the hits (%d)",
          live_beats(), live_hits());
    press(K1);
    int told = 0;
    for (uint32_t k = 1; k <= 8; k++) {
        frame(t + 2000 + 30 * k, NULL, NULL);
        told += check_ring_at_tempo(K1, "2: ring");
    }
    CHECK(told > 0, "2: no frame told the tempo's radius from the real one");

    /* 3. the beats leave the window: the tempo eases down while frames run,
     * and the next press after a rest takes the count's tempo at once. */
    uint32_t f_before = tempo_f;
    for (uint32_t k = 9; k <= 100; k++) {
        frame(t + 2000 + 30 * k, &moving, NULL);
        if (!moving) {
            break;
        }
    }
    CHECK(tempo_f < f_before, "3: tempo did not fall as the beats aged (%u -> %u)", f_before, tempo_f);
    CHECK(!tempo_running && live_hits() == 0, "3: at rest after the ring");
    fake_now = t + 8000;
    press(K2);
    frame(t + 8030, NULL, NULL);
    CHECK(tempo_f == 272, "3: after a rest the count's tempo at once, got %u", tempo_f);
    CHECK(live_beats() == 1, "3: the beats past the window cleared (%d left)", live_beats());
    frame(t + 8000 + cross_life(), &moving, NULL);
    CHECK(!moving, "3: quiet");

    /* 4. the heatmap keeps the real clock: eight presses of one key 100 ms
     * apart warm it to 8 x 0.125 less 0.7 s x 0.15 of cooling at the eighth,
     * then cool on; a tempo age (twice the real) would double the cooling. */
    t = 30000;
    fake_now = t;
    pick(true, LANTERN_EFFECT_HEATMAP);
    for (uint32_t p = 0; p < 8; p++) {
        fake_now = t + 100 * p;
        press(K1);
        frame(t + 100 * p + 30, NULL, NULL);
    }
    CHECK(tempo_f > 256, "4: the tempo rose during the burst (%u)", tempo_f);
    double want = 8 * 0.125 - 0.15 * 0.73;
    double got = heat[led_of(K1)] / 65536.0;
    CHECK(fabs(got - want) <= 0.01, "4: heat %.4f, want %.4f (real clock)", got, want);
    for (uint32_t k = 1; k <= 300; k++) {
        frame(t + 730 + 30 * k, &moving, NULL);
        if (!moving) {
            break;
        }
    }
    CHECK(!moving, "4: the heatmap cooled");

    /* 5. the blank drops the beats: a burst, a blank, a light and one press
     * read as one beat. */
    t = 50000;
    pick(true, LANTERN_EFFECT_CROSS_RING);
    for (uint32_t p = 0; p < 10; p++) {
        fake_now = t + 50 * p;
        press(K1);
    }
    frame(t + 500, NULL, NULL);
    CHECK(tempo_f > 272, "5: tempo up (%u)", tempo_f);
    lantern_keys_blank();
    paint(NULL);
    CHECK(live_beats() == 0 && live_hits() == 0, "5: the blank dropped the beats (%d) and the hits (%d)", live_beats(),
          live_hits());
    lantern_keys_light();
    fake_now = t + 600;
    press(K2);
    frame(t + 630, NULL, NULL);
    CHECK(tempo_f == 272, "5: after the blank one beat, tempo %u", tempo_f);
    frame(t + 600 + cross_life(), &moving, NULL);
    CHECK(!moving, "5: quiet");

    /* 6. stale beats: the frames stop at the ring's life, under the window,
     * so a burst's last beats sit unread; a press one 18-bit clock (262 s)
     * and a little later must read them as stale, not fresh (beats of 18 bits
     * would give 1.5x). */
    for (uint32_t p = 0; p < 12; p++) {
        fake_now = t + 1000 + 60 * p;
        press(K1);
        frame(t + 1000 + 60 * p + 30, NULL, NULL);
    }
    for (uint32_t k = 1; k <= 100; k++) {
        frame(t + 1720 + 30 * k, &moving, NULL);
        if (!moving) {
            break;
        }
    }
    CHECK(!moving && live_beats() > 0, "6: at rest with %d beats unread", live_beats());
    uint32_t wrapped = t + 1660 + (HIT_TIME + 1) + 100;
    fake_now = wrapped;
    press(K1);
    frame(wrapped + 30, NULL, NULL);
    CHECK(live_beats() == 1, "6: stale beats cleared across the 18-bit wrap, %d left", live_beats());
    CHECK(tempo_f == 272, "6: tempo after the wrap %u, want 272", tempo_f);
    frame(wrapped + cross_life(), &moving, NULL);
    CHECK(!moving, "6: quiet");

    /* 7. a press noted while the beats are counted (the clock read after the
     * beat the frame is on) is never cleared as stale: the beats stand at
     * two after the frame, and the frame counted at least the one it had. */
    t = 200000;
    fake_now = t;
    press(K1);
    race_t = t + 30;
    clock_hook = race_hook;
    /* the first clock reading of hits_read() is tempo_step()'s, the second
     * beats_count()'s after the one beat: the hook fires there */
    clock_hook_at = 2;
    frame(t + 30, NULL, NULL);
    CHECK(clock_hook == NULL, "7: the hook fired");
    CHECK(live_beats() == 2, "7: beats after the race %d, want 2", live_beats());
    CHECK(live_hits() == 2, "7: hits after the race %d, want 2", live_hits());
    frame(t + 60, NULL, NULL);
    CHECK(live_beats() == 2, "7: beats a frame on %d, want 2", live_beats());
    CHECK(tempo_f >= 272, "7: tempo %u", tempo_f);

    /* 8. the effects on the tempo but the crossing ring (above): a burst,
     * frames to the end, every frame within the cap, and dark but for the dye
     * once the tempo has taken every live hit past the effect's life (each skips
     * such a hit before any fade). */
    const uint32_t picks[] = {LANTERN_EFFECT_BEAMS, LANTERN_EFFECT_DART,
                              LANTERN_EFFECT_THIN_RING | LANTERN_EFFECT_STAIN, LANTERN_EFFECT_DISC,
                              LANTERN_EFFECT_PINWHEEL};
    for (size_t q = 0; q < ARRAY_SIZE(picks); q++) {
        t = 300000 + 20000 * (uint32_t)q;
        fake_now = t;
        pick(true, picks[q]);
        for (uint32_t p = 0; p < 16; p++) {
            fake_now = t + 50 * p;
            press(p % 2 == 0 ? K1 : K2);
            uint32_t sum;
            frame(t + 50 * p + 30, NULL, &sum);
            CHECK(sum <= CAP, "8: pick %x sum %u > CAP at press %u", picks[q], sum, p);
        }
        CHECK(tempo_f >= 400, "8: pick %x tempo %u", picks[q], tempo_f);
        told = 0;
        for (uint32_t k = 1; k <= 400; k++) {
            uint32_t sum, youngest = UINT32_MAX;
            size_t lit_n = frame(t + 800 + 30 * k, &moving, &sum);
            CHECK(sum <= CAP, "8: pick %x sum %u > CAP at frame %u", picks[q], sum, k);
            for (int h = 0; h < live_hits(); h++) {
                youngest = MIN(youngest, tempo_ages[h]);
            }
            if (moving && youngest >= effects_life(picks[q])) {
                CHECK(lit_n == (size_t)dyed(), "8: pick %x: %zu lit at frame %u, past the life", picks[q], lit_n, k);
                told++;
            }
            if (!moving) {
                break;
            }
        }
        CHECK(!moving, "8: pick %x still moving", picks[q]);
        CHECK(told > 0, "8: pick %x: no frame with every hit past the life", picks[q]);
    }

    /* 9. the pick: off hands every entry the real ages and rests the tempo,
     * whatever the beats; on starts from the count; a pick with neither
     * state (a bit this image's list lacks) is the Kconfig default, on. */
    t = 500000;
    fake_now = t;
    pick(true, LANTERN_EFFECT_CROSS_RING);
    fake_tempo_have = true;
    fake_tempo = LANTERN_TEMPO_OFF;
    for (uint32_t p = 0; p < 12; p++) {
        fake_now = t + 50 * p;
        press(p % 2 == 0 ? K1 : K2);
        frame(t + 50 * p + 30, NULL, NULL);
        size_t n = 0;
        for (size_t j = 0; j < HITS; j++) {
            if (hits[j] != 0) {
                CHECK(tempo_ages[n] == real_ages[n], "9: off: tempo age %u, real %u", tempo_ages[n], real_ages[n]);
                n++;
            }
        }
        CHECK(!tempo_running, "9: off: the tempo runs");
    }
    /* at least these twelve: beats older than the window stay until the
     * tempo next counts them (off, nothing counts) */
    CHECK(live_beats() >= 12, "9: off: the beats are still noted (%d)", live_beats());
    fake_tempo = LANTERN_TEMPO_ON;
    fake_now = t + 600;
    pick(true, LANTERN_EFFECT_CROSS_RING); /* the hits go, the beats stay: one ring */
    press(K1);
    frame(t + 630, NULL, NULL);
    CHECK(tempo_f == 256 + 256 * 13 / 16, "9: on: the count's tempo at once, got %u", tempo_f);
    CHECK(tempo_running, "9: on: the tempo runs");
    told = 0;
    for (uint32_t k = 2; k <= 8; k++) {
        frame(t + 600 + 30 * k, NULL, NULL);
        told += check_ring_at_tempo(K1, "9: on");
    }
    CHECK(told > 0, "9: on: no frame told the tempo's radius from the real one");
    fake_tempo = BIT(5);
    frame(t + 870, NULL, NULL);
    CHECK(tempo_running, "9: a pick with neither state: the default, on");
    fake_tempo_have = false;
    frame(t + 900, NULL, NULL);
    CHECK(tempo_running, "9: no pick: the default, on");
    for (uint32_t k = 1; k <= 100; k++) {
        frame(t + 900 + 30 * k, &moving, NULL);
        if (!moving) {
            break;
        }
    }
    CHECK(!moving, "9: quiet");

    /* 10. a combo raises its second press again, 30 ms late (src/press.h): one
     * hit, one number and one beat a press, at the time it came first. The same
     * key later is a new press, and the other half's, which a split central
     * gets here too, is none. */
    const uint8_t own = ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL;
    t = 600000;
    lantern_keys_blank(); /* no beat left */
    paint(NULL);
    lantern_keys_light();
    uint32_t number = (uint32_t)atomic_get(&hit_seq);
    fake_now = t;
    press_at(own, K1, t);
    fake_now = t + 20;
    press_at(own, K2, t + 20);
    fake_now = t + 50;
    press_at(own, K2, t + 20);
    uint32_t numbers = ((uint32_t)atomic_get(&hit_seq) + HIT_SEQ_CYCLE - number) % HIT_SEQ_CYCLE;
    CHECK(live_hits() == 2 && numbers == 2 && live_beats() == 2,
          "10: two presses, one raised twice: %d hits, %u numbers, %d beats", live_hits(), numbers, live_beats());
    frame(t + 60, NULL, NULL);
    CHECK(MAX(real_ages[0], real_ages[1]) == 60 && MIN(real_ages[0], real_ages[1]) == 40,
          "10: the presses are %u and %u ms old, want 60 and 40", real_ages[0], real_ages[1]);
    fake_now = t + 100;
    press_at(own, K2, t + 100);
    CHECK(live_hits() == 3 && live_beats() == 3, "10: the key pressed again: %d hits, %d beats", live_hits(),
          live_beats());
    press_at(0, K1, t + 100);
    CHECK(live_hits() == 3 && live_beats() == 3, "10: the other half's key: %d hits, %d beats", live_hits(),
          live_beats());

    /* 11. the water and the bars keep their own time: a burst that takes the
     * tempo near its top draws the frames it draws with the tempo picked off. */
    static struct led_rgb burst_off[BURST_FRAMES][LED_COUNT], burst_on[BURST_FRAMES][LED_COUNT];
    const uint32_t own_time[] = {LANTERN_EFFECT_WATER, LANTERN_EFFECT_BARS};
    for (size_t q = 0; q < ARRAY_SIZE(own_time); q++) {
        uint32_t top;
        t = 700000 + 40000 * (uint32_t)q;
        fake_tempo_have = true;
        fake_tempo = LANTERN_TEMPO_OFF;
        size_t n_off = burst(own_time[q], t, burst_off, &top);
        fake_tempo = LANTERN_TEMPO_ON;
        size_t n_on = burst(own_time[q], t + 20000, burst_on, &top);
        fake_tempo_have = false;
        CHECK(top >= 400, "11: pick %x: the tempo after the burst %u, not near the top", own_time[q], top);
        CHECK(n_on == n_off, "11: pick %x: %zu frames with the tempo on, %zu off", own_time[q], n_on, n_off);
        size_t lit = 0, differ = 0;
        for (size_t f = 0; f < MIN(n_on, n_off); f++) {
            for (size_t i = 0; i < LED_COUNT; i++) {
                lit += !black(burst_off[f][i]);
            }
            differ += memcmp(burst_on[f], burst_off[f], sizeof(burst_on[f])) != 0;
        }
        CHECK(lit > 0, "11: pick %x lit nothing", own_time[q]);
        CHECK(differ == 0, "11: pick %x: %zu of %zu frames differ with the tempo on", own_time[q], differ, n_off);
    }

    printf("tempo fails %d\n", fails);
    return fails == 0 ? 0 : 1;
}
