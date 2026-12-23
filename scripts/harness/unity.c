/* The key LEDs as one translation unit (sources.inc) with canon's halves'
 * effects and intros, the names the harness programs knew from the one-file
 * keys.c, and the picks' stores of the intro and the tempo faked
 * (fake_intro_have / fake_intro: none by default, so the Kconfig default
 * plays). The programs read it through engine.h. */
#include "sources.inc"
#define positions lantern_positions
#define slots lantern_slots
#define coords lantern_coords
#define HIT_LIFE_MS MAX(RING_MS, MAX(DISC_MS, MAX(CROSS_MS, MAX(BEAMS_MS, MAX(WATER_MS, DART_MS)))))
#define LANTERN_INTRO_MS STAR_WAVES_MS
static bool fake_intro_have;
static uint32_t fake_intro;
bool lantern_intro_get(uint32_t *mask, uint32_t *arg) {
    if (fake_intro_have) {
        *mask = fake_intro;
        if (arg != NULL) {
            *arg = 0;
        }
    }
    return fake_intro_have;
}

#if defined(CONFIG_LANTERN_TEMPO_PICK)
/* the tempo pick's store, faked: none by default, so the Kconfig default runs */
static bool fake_tempo_have;
static uint32_t fake_tempo;
bool lantern_tempo_get(uint32_t *mask, uint32_t *arg) {
    if (fake_tempo_have) {
        *mask = fake_tempo;
        if (arg != NULL) {
            *arg = 0;
        }
    }
    return fake_tempo_have;
}
#endif
