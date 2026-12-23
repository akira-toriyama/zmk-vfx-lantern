/* The countdown on the host: the real src/keys.c with the bands, painted and
 * ticked by the engine's own timers on a fake clock (run_until()), from the
 * last key to the idle timeout and past a blank. What it checks: the picture
 * of each stage and the millisecond it changes at, two colours that paint
 * alike counted once, a key bringing the bands back and the other half's not,
 * one frame a stage and none between, the blank stopping the tick, and the
 * clock a light finds.
 * What is expected is written out here, never read from the tables or the
 * functions under test. Built with the crossing ring over canon's halves, and
 * as README's least on the stubs' ten-key keyboard (PHYSICAL_LAYOUT, NO_SLOTS):
 * no effect, every key in slot 0. run.sh sets a stage of 10 s and an idle
 * timeout of 300 s. */
#include <stdlib.h>

#include "sources.inc"

#define STAGE 10000u
#define TIMEOUT 300000u

static int fails;
static const char *scenario;
#define CHECK(c, ...)                                                                              \
    do {                                                                                           \
        if (!(c)) {                                                                                \
            fails++;                                                                               \
            fprintf(stderr, "FAIL %s, at %u ms: ", scenario, fake_now);                            \
            fprintf(stderr, __VA_ARGS__);                                                          \
            fputc('\n', stderr);                                                                   \
        }                                                                                          \
    } while (0)

/* Each LED's slot, as harness_picture.c has it. */
#if defined(NO_SLOTS)
static uint8_t want_slot(size_t i) {
    (void)i;
    return 0;
}
#elif defined(HALF_RIGHT)
static uint8_t want_slot(size_t i) { return i < 11 ? 3 : i < 23 ? 4 : 2; }
#else
static uint8_t want_slot(size_t i) { return i < 11 ? 1 : i < 23 ? 0 : 2; }
#endif

/* The palettes, and what they paint at the picture's 16 %. */
static const struct led_rgb red = {41, 0, 0}, green = {0, 41, 0}, blue = {0, 0, 41},
                            yellow = {41, 41, 0}, cyan = {0, 41, 41}, white = {41, 41, 41},
                            dark = {0, 0, 0};

static void palette(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f) {
    const uint32_t p[6] = {a, b, c, d, e, f};
    fake_have = true;
    memcpy(fake_palette, p, sizeof(fake_palette));
}
static void palette_five(void) { palette(0xFF0000, 0x00FF00, 0x0000FF, 0xFFFF00, 0x00FFFF, 0); }

static bool all(struct led_rgb want) {
    for (size_t i = 0; i < LED_COUNT; i++) {
        if (!same(&strip_out[i], &want)) {
            return false;
        }
    }
    return true;
}

/* The strip shows the bands, slot s in by_slot[s]. */
static bool bands(const struct led_rgb by_slot[6]) {
    for (size_t i = 0; i < LED_COUNT; i++) {
        if (!same(&strip_out[i], &by_slot[want_slot(i)])) {
            return false;
        }
    }
    return true;
}
static bool bands_five(void) {
    const struct led_rgb p[6] = {red, green, blue, yellow, cyan, red};
    return bands(p);
}

/* ZMK's work queues: a submit paints at once, an armed item runs when due. */
static int frames; /* painted */
static int painted_to;
static void drain(void) {
    if (submits != painted_to) {
        painted_to = submits;
        frames++;
        paint(NULL);
    }
}
static void run_until(uint32_t t) {
    for (int ran = 0;; ran++) {
        struct k_work_delayable *next = tick_work.pending && tick_work.due <= t ? &tick_work : NULL;
#if IS_ENABLED(CONFIG_LANTERN_FRAMES)
        if (frame_work.pending && frame_work.due <= t && (next == NULL || frame_work.due < next->due)) {
            next = &frame_work;
        }
#endif
        if (next == NULL) {
            break;
        }
        if (ran > 20000) {
            CHECK(false, "a timer re-arms itself without the clock moving on");
            printf("countdown fails %d\n", fails);
            exit(1);
        }
        fake_now = next->due;
        next->pending = false;
        if (next == &tick_work) {
            tick(NULL);
            drain();
        } else {
            frames++;
            paint(NULL);
        }
    }
    fake_now = t;
}
static void light(void) {
    lantern_keys_light();
    drain();
}
static void blank(void) {
    lantern_keys_blank();
    drain();
}

/* A key down or up: of this half, or with the other half's slot as its source,
 * as a split central gets it. */
static void key_from(uint8_t source, bool down) {
    static struct zmk_position_state_changed ev;
    static int64_t events; /* a timestamp of its own, as engine.h's press() */
    ev = (struct zmk_position_state_changed){.source = source,
                                             .position = lantern_positions[3],
                                             .state = down,
                                             .timestamp = ++events};
    fake_event = &ev;
    zmk_event_t e = {0};
    key_listener(&e);
    fake_event = NULL;
    drain();
}
static void key(bool down) { key_from(ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL, down); }

int main(void) {
    palette_five();

    /* from the boot, no key yet: the bands, then each colour after the first,
     * then the bands again, to the last millisecond before the idle rule's
     * blank; one frame at the light and one a stage */
    scenario = "the cycle";
    fake_now = 1000;
    light();
    for (uint32_t k = 0; k < TIMEOUT / STAGE; k++) {
        const struct led_rgb shade[5] = {red, green, blue, yellow, cyan};
        for (int end = 0; end < 2; end++) {
            run_until(end ? (k + 1) * STAGE - 1 : MAX(k * STAGE, 1000));
            CHECK(k % 5 == 0 ? bands_five() : all(shade[k % 5]), "stage %u does not show picture %u", k,
                  k % 5);
            CHECK(tick_work.pending && tick_work.due == (k + 1) * STAGE,
                  "stage %u: the tick is due at %u (armed %d)", k, tick_work.due, tick_work.pending);
            CHECK(frames == (int)k + 1, "stage %u: %d frames, want %u", k, frames, k + 1);
        }
    }

    /* a key brings the bands back and restarts the clock; its release in the
     * bands sends no frame */
    scenario = "a key";
    run_until(TIMEOUT + 25000);
    CHECK(all(blue), "not at the third picture before the key");
    key(false);
    CHECK(bands_five(), "the key did not bring the bands back");
    CHECK(tick_work.due == TIMEOUT + 25000 + STAGE, "the tick is due at %u", tick_work.due);
    run_until(TIMEOUT + 25000 + STAGE - 1);
    CHECK(bands_five(), "the bands cut short");
    run_until(TIMEOUT + 25000 + STAGE);
    CHECK(all(green), "no second picture a stage after the key");
    key(false);
    int before = frames;
    run_until(fake_now + 500);
    key(false);
    CHECK(frames == before, "a key in the bands sent %d frames", frames - before);
    CHECK(tick_work.due == fake_now + STAGE, "a key in the bands did not restart the clock");

    /* the other half's key, down and up, at a split central: no key of this
     * clock, lit (the stage and its end stay, and no frame) or dark (the light
     * finds the stage this half's own key says) */
    scenario = "the other half's key";
    uint32_t at = fake_now;
    run_until(at + STAGE + 500);
    before = frames;
    key_from(0, true);
    key_from(0, false);
    CHECK(all(green) && frames == before, "it sent %d frames, or moved the picture", frames - before);
    CHECK(tick_work.due == at + 2 * STAGE, "it moved the clock: due at %u", tick_work.due);
    blank();
    run_until(at + STAGE + 1000);
    key_from(0, true);
    key_from(0, false);
    light();
    CHECK(all(green), "in the dark it moved the clock");
    key(false);
    CHECK(bands_five() && tick_work.due == fake_now + STAGE, "this half's key did not: due at %u",
          tick_work.due);

    /* two colours that paint alike are one picture: red, its half brightness,
     * green, red again, a cleared slot and blue are three */
    scenario = "colours alike";
    at = fake_now;
    palette(0xFF0000, 0x800000, 0x00FF00, 0xFF0000, 0, 0x0000FF);
    lantern_keys_refresh();
    CHECK(tick_work.due == fake_now, "a new palette did not run the tick");
    run_until(fake_now);
    drain();
    const struct led_rgb alike[6] = {red, red, green, red, red, blue};
    CHECK(bands(alike), "not the new palette's bands");
    CHECK(tick_work.due == at + STAGE, "a new palette moved the clock: due at %u", tick_work.due);
    for (uint32_t k = 1; k <= 7; k++) {
        run_until(at + k * STAGE);
        CHECK(k % 3 == 0 ? bands(alike) : all(k % 3 == 1 ? green : blue),
              "stage %u does not show picture %u of three", k, k % 3);
    }
    /* stage 7 of five colours is the third picture */
    palette_five();
    lantern_keys_refresh();
    run_until(fake_now);
    drain();
    CHECK(all(blue), "stage 7 after the palette grew to five colours");

    scenario = "one colour";
    palette(0x0000FF, 0, 0x000080, 0, 0, 0);
    lantern_keys_refresh();
    for (uint32_t k = 8; k <= 13; k++) {
        run_until(at + k * STAGE);
        CHECK(all(blue), "stage %u is not the one colour", k);
    }
    scenario = "no colour";
    fake_have = false;
    lantern_keys_refresh();
    for (uint32_t k = 14; k <= 19; k++) {
        run_until(at + k * STAGE);
        CHECK(all(white), "stage %u is not white", k);
    }
    palette_five();
    lantern_keys_refresh();
    run_until(fake_now);
    drain();

    /* the blank stops the tick, a queued run of it arms nothing, and a key
     * while dark sends no frame */
    scenario = "the blank";
    blank();
    CHECK(all(dark), "not black");
    CHECK(!tick_work.pending, "the tick is still armed");
    before = frames;
    tick(NULL);
    drain();
    CHECK(!tick_work.pending && frames == before, "a tick while dark (armed %d, %d frames)",
          tick_work.pending, frames - before);
    run_until(fake_now + 3 * STAGE);
    key(false);
    at = fake_now;
    CHECK(!tick_work.pending && frames == before, "a key while dark (armed %d, %d frames)",
          tick_work.pending, frames - before);

    /* a light keeps the keys' clock: a stage and a half after that key it
     * shows the second picture, for the half stage left */
    scenario = "a light within the timeout";
    run_until(at + STAGE + STAGE / 2);
    light();
    CHECK(all(green), "not the stage the keys say");
    run_until(at + 2 * STAGE - 1);
    CHECK(all(green), "the stage cut short");
    run_until(at + 2 * STAGE);
    CHECK(all(blue), "not the next stage");
    /* the last millisecond before the timeout is still stage 29: over four
     * colours the second picture, where the timeout's own stage, 30, would be
     * the third and not the bands of a clock that restarts */
    blank();
    palette(0xFF0000, 0x00FF00, 0x0000FF, 0xFFFF00, 0, 0);
    run_until(at + TIMEOUT - 1);
    light();
    CHECK(all(green), "not stage 29 at the timeout's last millisecond");
    blank();
    scenario = "a light past the timeout";
    run_until(at + TIMEOUT);
    light();
    const struct led_rgb four[6] = {red, green, blue, yellow, red, red};
    CHECK(bands(four), "the clock did not restart");
    CHECK(tick_work.due == at + TIMEOUT + STAGE, "the tick is due at %u", tick_work.due);
    blank();
    palette_five();

    /* a cable plugged in a stage and a half after a key: the boot light's
     * bands for its second, then the stage the keys say */
    scenario = "the boot light";
    key(false);
    at = fake_now;
    run_until(at + STAGE + STAGE / 2);
    uint32_t ms = lantern_keys_boot_light(true);
    light();
    CHECK(ms == 1000 && bands_five(), "not the boot light's bands (%u ms)", ms);
    run_until(at + STAGE + STAGE / 2 + ms);
    CHECK(bands_five(), "the boot light cut short");
    lantern_keys_boot_light(false);
    drain();
    CHECK(all(green), "not the stage the keys say after the boot light");

#if IS_ENABLED(CONFIG_LANTERN_EFFECTS)
    /* a press's ring runs over the bands it brought back, and leaves them */
    scenario = "a press under the ring";
    key(true);
    at = fake_now;
    run_until(at + 300);
    CHECK(!bands_five() && !all(green), "no ring over the picture");
    run_until(at + 2000);
    CHECK(bands_five() && !frame_work.pending, "the ring left something behind (moving %d)",
          frame_work.pending);
    CHECK(tick_work.due == at + STAGE, "the tick is due at %u", tick_work.due);
    /* a relayed press is no key of this clock: its ring crosses the stage's
     * end, which comes on time */
    scenario = "a relayed press";
    run_until(at + STAGE - 300);
#ifdef HALF_RIGHT
    lantern_keys_hit(17);
#else
    lantern_keys_hit(18);
#endif
    drain();
    CHECK(tick_work.due == at + STAGE, "the relayed press moved the clock: due at %u", tick_work.due);
    run_until(at + STAGE + 2000);
    CHECK(all(green) && !frame_work.pending, "not the second picture after the ring");
#endif

    printf("countdown: %d frames, fails %d\n", frames, fails);
    return fails != 0;
}
