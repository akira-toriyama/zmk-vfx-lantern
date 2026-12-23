/* The engine, the intros and the effects of one Kconfig combination
 * (sources.inc, run.sh's -D flags). Compiled -fsyntax-only (run.sh combos). */
#include "sources.inc"
#if IS_ENABLED(CONFIG_LANTERN_EFFECT)
bool lantern_effect_get(uint32_t *mask, uint32_t *colour) { (void)mask; (void)colour; return false; }
#endif
#if IS_ENABLED(CONFIG_LANTERN_INTRO)
bool lantern_intro_get(uint32_t *mask, uint32_t *arg) { (void)mask; (void)arg; return false; }
#endif
int main(void) {
    (void)lantern_keys_boot_light(true);
    lantern_keys_light();
    paint(NULL);
    (void)lantern_keys_boot_light(false);
    paint(NULL);
    lantern_keys_blank();
    paint(NULL);
    return 0;
}
