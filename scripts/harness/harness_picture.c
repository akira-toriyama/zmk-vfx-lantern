/* The still pictures on the host, one a build (the choice LANTERN_PICTURE:
 * the bands, the solid, the gradient, the scatter, the no picture), painted
 * by the real src/keys.c without an effect: each LED's colour, over a palette
 * of six colours, over one of two shades with slots cleared, and over
 * none; each later stage, the whole half in one shade; the boot light's
 * bands, whatever the picture; and the scatter's throws on the engine's own
 * timer. What is expected is written out here, by hand from the rules in
 * src/keys.c's header, and never read from the tables or the functions under
 * test. Built over canon's halves, and over the stubs' ten-key keyboard
 * (PHYSICAL_LAYOUT), whose keys' places come from a zmk,physical-layout, with
 * and without slots (NO_SLOTS). */
#include <stdlib.h>

#include "keys.c"
#if IS_ENABLED(CONFIG_LANTERN_INTRO_BANDS)
#include "intros/bands.c"
#endif

static int fails;
#define CHECK(c, ...)                                                                              \
    do {                                                                                           \
        if (!(c)) {                                                                                \
            fails++;                                                                               \
            fprintf(stderr, "FAIL: " __VA_ARGS__);                                                 \
            fputc('\n', stderr);                                                                   \
        }                                                                                          \
    } while (0)

/* Each LED's slot. canon's halves: the chain runs through the three inner
 * columns (11 LEDs), the three outer ones (12) and the thumbs (6). */
#if defined(NO_SLOTS)
static uint8_t want_slot(size_t i) {
    (void)i;
    return 0;
}
#elif defined(PHYSICAL_LAYOUT)
static uint8_t want_slot(size_t i) {
    static const uint8_t s[10] = {1, 1, 0, 0, 2, 2, 3, 5, 4, 4};
    return s[i];
}
#elif defined(HALF_RIGHT)
static uint8_t want_slot(size_t i) { return i < 11 ? 3 : i < 23 ? 4 : 2; }
#else
static uint8_t want_slot(size_t i) { return i < 11 ? 1 : i < 23 ? 0 : 2; }
#endif

/* A palette, what each slot paints at the picture's 16 % (the brightest
 * channel at 41 of 255), and its shades, the whole half's colour at each
 * stage after the first. */
struct palette_case {
    const char *name;
    bool have;
    uint32_t rgb[6];
    struct led_rgb slot[6];
    size_t n;
    struct led_rgb shade[6];
};
#define RED {41, 0, 0}
#define GREEN {0, 41, 0}
#define BLUE {0, 0, 41}
#define YELLOW {41, 41, 0}
#define ORANGE {41, 21, 0}
#define MAGENTA {41, 0, 41}
#define WHITE {41, 41, 41}
static const struct palette_case six = {
    "six colours", true, {0xFF0000, 0x00FF00, 0x0000FF, 0xFFFF00, 0xFF8000, 0xFF00FF},
    {RED, GREEN, BLUE, YELLOW, ORANGE, MAGENTA}, 6, {RED, GREEN, BLUE, YELLOW, ORANGE, MAGENTA}};
/* slot 3 is slot 1's hue at half its brightness: the same shade */
static const struct palette_case two = {
    "two colours", true, {0xFF0000, 0x00FF00, 0, 0x008000, 0, 0},
    {RED, GREEN, RED, GREEN, RED, RED}, 2, {RED, GREEN}};
static const struct palette_case none = {
    "no palette", false, {0}, {WHITE, WHITE, WHITE, WHITE, WHITE, WHITE}, 1, {WHITE}};

static bool is(struct led_rgb a, struct led_rgb b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

static void expect(const char *name, const char *what, size_t i, struct led_rgb want) {
    struct led_rgb p = strip_out[i];
    CHECK(is(p, want), "%s, %s: LED %zu is (%u %u %u), want (%u %u %u)", name, what, i, p.r, p.g, p.b,
          want.r, want.g, want.b);
}

#if IS_ENABLED(CONFIG_LANTERN_GRADIENT)
/* Each LED's place from the leftmost key of the board, and the blend there:
 * the place over the board's width in 1/256 shades, rounded down, the two
 * shades around it mixed at full scale and the mix brought to 41. */
#ifdef PHYSICAL_LAYOUT
/* from the leftmost centre, 50 */
static const uint16_t led_place[10] = {300, 200, 100, 0, 25, 150, 275, 300, 150, 0};
static const struct {
    uint16_t place;
    struct led_rgb six, two;
} blends[] = {
    {0, RED, RED},
    {25, {41, 29, 0}, {41, 3, 0}},
    {100, {0, 21, 41}, {41, 20, 0}},
    {150, WHITE, YELLOW},
    {200, {41, 34, 0}, {21, 41, 0}},
    {275, {41, 9, 24}, {4, 41, 0}},
    {300, MAGENTA, GREEN},
};
#else
#ifdef HALF_RIGHT
static const uint16_t led_place[29] = {1150, 1150, 1150, 1250, 1250, 1250, 1250, 1350, 1350, 1350,
                                       1350, 1450, 1450, 1450, 1450, 1550, 1550, 1550, 1550, 1650,
                                       1650, 1650, 1650, 1100, 1000, 900,  1100, 1000, 900};
#else
static const uint16_t led_place[29] = {500, 500, 500, 400, 400, 400, 400, 300, 300, 300,
                                       300, 200, 200, 200, 200, 100, 100, 100, 100, 0,
                                       0,   0,   0,   550, 650, 750, 550, 650, 750};
#endif
static const struct {
    uint16_t place;
    struct led_rgb six, two;
} blends[] = {
    {0, RED, RED},
    {100, {41, 17, 0}, {41, 2, 0}},
    {200, {27, 41, 0}, {41, 5, 0}},
    {300, {4, 41, 0}, {41, 9, 0}},
    {400, {0, 41, 11}, {41, 13, 0}},
    {500, {0, 39, 41}, {41, 17, 0}},
    {550, {0, 21, 41}, {41, 20, 0}},
    {650, {0, 1, 41}, {41, 26, 0}},
    {750, {15, 15, 41}, {41, 34, 0}},
    {900, {41, 41, 16}, {35, 41, 0}},
    {1000, YELLOW, {27, 41, 0}},
    {1100, {41, 34, 0}, {21, 41, 0}},
    {1150, {41, 31, 0}, {18, 41, 0}},
    {1250, {41, 25, 0}, {13, 41, 0}},
    {1350, {41, 19, 4}, {9, 41, 0}},
    {1450, {41, 13, 16}, {6, 41, 0}},
    {1550, {41, 6, 28}, {3, 41, 0}},
    {1650, MAGENTA, GREEN},
};
#endif
#endif

#if IS_ENABLED(CONFIG_LANTERN_SCATTER)
/* The shares of 29 LEDs by the node's 50, 20, 10, 5, 5 and 0 percent: slots
 * 1 to 5 rounded to the nearest, slot 0 the rest. */
static const int want_share[6] = {18, 6, 3, 1, 1, 0};

/* The last frame's LEDs by the palette's colour (LEDs that are none of them
 * fail), as counts, each LED's slot into thrown when the six are distinct. */
static void count_slots(const struct palette_case *p, const char *what, uint8_t thrown[]) {
    int n[6] = {0}, want[6] = {0};
    for (size_t i = 0; i < LED_COUNT; i++) {
        size_t s = 0;
        while (s < p->n && !is(strip_out[i], p->shade[s])) {
            s++;
        }
        CHECK(s < p->n, "%s, %s: LED %zu (%u %u %u) is no colour of the palette", p->name, what, i,
              strip_out[i].r, strip_out[i].g, strip_out[i].b);
        n[s % 6]++;
        thrown[i] = (uint8_t)s;
    }
    for (size_t s = 0; s < 6; s++) {
        size_t r = 0;
        while (!is(p->slot[s], p->shade[r])) {
            r++;
        }
        want[r] += want_share[s];
    }
    for (size_t r = 0; r < p->n; r++) {
        CHECK(n[r] == want[r], "%s, %s: %d LEDs in shade %zu, want %d", p->name, what, n[r], r, want[r]);
    }
}
#endif

/* The strip shows the picture itself. */
static void expect_picture(const struct palette_case *p, const char *what) {
#if IS_ENABLED(CONFIG_LANTERN_SCATTER)
    uint8_t thrown[LED_COUNT];
    count_slots(p, what, thrown);
#else
    for (size_t i = 0; i < LED_COUNT; i++) {
#if IS_ENABLED(CONFIG_LANTERN_BANDS)
        expect(p->name, what, i, p->slot[want_slot(i)]);
#elif IS_ENABLED(CONFIG_LANTERN_SOLID)
        expect(p->name, what, i, p->slot[0]);
#elif IS_ENABLED(CONFIG_LANTERN_NO_PICTURE)
        expect(p->name, what, i, (struct led_rgb){0, 0, 0});
#elif IS_ENABLED(CONFIG_LANTERN_GRADIENT)
        size_t b = 0;
        while (b < ARRAY_SIZE(blends) - 1 && blends[b].place != led_place[i]) {
            b++;
        }
        expect(p->name, what, i, p == &six ? blends[b].six : p == &two ? blends[b].two : p->slot[0]);
#endif
    }
#endif
}

/* The frame the engine paints at stage at. */
static void show(size_t at) {
    atomic_set(&stage, (atomic_val_t)at);
    memset(strip_out, 0xAA, sizeof(strip_out));
    paint(NULL);
}

/* The LEDs go lit: the scatter's throw, armed at once, then the frame. */
static void light(void) {
    lantern_keys_light();
#if IS_ENABLED(CONFIG_LANTERN_SCATTER)
    CHECK(scatter_work.pending && scatter_work.due == fake_now, "the light armed no throw");
    scatter_work.pending = false;
    scatter_tick(NULL);
#endif
    show(0);
}

static void set_palette(const struct palette_case *p) {
    fake_have = p->have;
    memcpy(fake_palette, p->rgb, sizeof(fake_palette));
}

static void picture(const struct palette_case *p) {
    set_palette(p);
    light();
    expect_picture(p, "the picture");
    for (size_t k = 1; k < p->n; k++) {
        show(k);
        for (size_t i = 0; i < LED_COUNT; i++) {
            expect(p->name, "a later stage", i, p->shade[k]);
        }
    }
    show(p->n);
    expect_picture(p, "the cycle's second round");
    lantern_keys_blank();
    show(0);
    for (size_t i = 0; i < LED_COUNT; i++) {
        expect(p->name, "the blank", i, (struct led_rgb){0, 0, 0});
    }

    /* the boot light: the bands for a second, then the picture */
    uint32_t ms = lantern_keys_boot_light(true);
    CHECK(ms == 1000, "%s: the boot light lasts %u ms, want 1000", p->name, ms);
    light();
    for (size_t i = 0; i < LED_COUNT; i++) {
        expect(p->name, "the boot light", i, p->slot[want_slot(i)]);
    }
    lantern_keys_boot_light(false);
    show(0);
    expect_picture(p, "after the boot light");
    lantern_keys_blank();
    show(0);
}

#if IS_ENABLED(CONFIG_LANTERN_SCATTER)
/* The throws on the engine's timer: one each CONFIG_LANTERN_SCATTER_MS while
 * lit, each with the same shares in other places, none after a blank. */
static void throws(void) {
    enum { THROWS = 400 };
    uint8_t last[LED_COUNT], now[LED_COUNT];
    int in_slot_1[LED_COUNT] = {0};
    int moved = 0;

    set_palette(&six);
    fake_now = 50000;
    light();
    count_slots(&six, "a throw", last);
    for (int t = 0; t < THROWS; t++) {
        CHECK(scatter_work.pending && scatter_work.due == fake_now + 10000,
              "throw %d: the next is due at %u, want %u", t, scatter_work.due, fake_now + 10000);
        show(0);
        count_slots(&six, "between two throws", now);
        CHECK(memcmp(now, last, sizeof(now)) == 0, "throw %d: the picture moved without a throw", t);
        fake_now += 10000;
        int sent = submits;
        scatter_work.pending = false;
        scatter_tick(NULL);
        CHECK(submits == sent + 1, "throw %d: %d frames sent, want 1", t, submits - sent);
        show(0);
        count_slots(&six, "a throw", now);
        moved += memcmp(now, last, sizeof(now)) != 0;
        for (size_t i = 0; i < LED_COUNT; i++) {
            in_slot_1[i] += now[i] == 1;
        }
        memcpy(last, now, sizeof(last));
    }
    CHECK(moved == THROWS, "%d of %d throws moved the picture", moved, THROWS);
    /* 6 of 29 LEDs: 83 throws of 400 on each, within five deviations */
    for (size_t i = 0; i < LED_COUNT; i++) {
        CHECK(in_slot_1[i] > 40 && in_slot_1[i] < 125, "LED %zu in slot 1 at %d of %d throws", i,
              in_slot_1[i], THROWS);
    }
    lantern_keys_blank();
    int sent = submits;
    scatter_work.pending = false;
    scatter_tick(NULL);
    CHECK(!scatter_work.pending && submits == sent, "a throw while dark (armed %d, %d frames)",
          scatter_work.pending, submits - sent);
}
#endif

#ifdef PHYSICAL_LAYOUT
/* The keys' places from the physical layout: each key's centre, the two keys
 * it lacks at (0, 0) and out of the board's measures. */
static void layout(void) {
#if IS_ENABLED(CONFIG_LANTERN_GEOMETRY)
    static const uint16_t centre[24] = {50, 50,  150, 50,  250, 50,  350, 50,  75, 150, 200, 150,
                                        325, 150, 50, 250, 200, 250, 350, 300, 0,  0,   0,   0};
    for (size_t k = 0; k < 24; k++) {
        CHECK(lantern_coords[k] == centre[k], "key %zu's %s is %u, want %u", k / 2, k % 2 ? "y" : "x",
              lantern_coords[k], centre[k]);
    }
    const struct lantern_board *b = lantern_board();
    CHECK(b->left == 50 && b->right == 350 && b->bottom == 300 && b->width == 300,
          "the board: left %u right %u bottom %u width %u", b->left, b->right, b->bottom, b->width);
    /* key 0's centre to key 9's: 300 across, 250 down */
    CHECK(b->span == 390 && b->half_span == 390, "the board: span %u half_span %u, want 390", b->span,
          b->half_span);
#endif
}
#endif

int main(void) {
#ifdef NO_SLOTS
    for (size_t k = 0; k < KEY_COUNT; k++) {
        CHECK(lantern_slots[k] == 0, "without slots key %zu is in slot %u", k, lantern_slots[k]);
    }
#endif
#ifdef PHYSICAL_LAYOUT
    layout();
#endif
    fake_now = 1000;
    picture(&six);
    picture(&two);
    picture(&none);
#if IS_ENABLED(CONFIG_LANTERN_SCATTER)
    throws();
#elif IS_ENABLED(CONFIG_LANTERN_GRADIENT)
    /* a key on a shade's place shows the shade: as a mix it would round twice, to (41 19 28) */
    set_palette(&six);
    fake_palette[0] = 0xFD77B0;
    light();
    for (size_t i = 0; i < LED_COUNT; i++) {
        if (led_place[i] == 0) expect("six colours", "a shade's place", i, (struct led_rgb){41, 19, 29});
    }
#endif

    printf("picture: %d LEDs, fails %d\n", (int)LED_COUNT, fails);
    return fails != 0;
}
