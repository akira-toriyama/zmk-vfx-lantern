/* The engine of the tree -I names (run.sh: this repository's src/, or a base
 * tree for run.sh equiv) and the intros and the effects whose symbols the -D
 * flags set, as CMake does, in one translation unit: for unity.c, combo.c and
 * the programs of a build without every effect. A new effect or intro joins
 * the list here; its symbol keeps it out where a tree lacks its file. */
#include "keys.c"
#if !defined(ENGINE_IN_KEYS_C) /* unity.c, for a base tree */
#include "board.c"
#if IS_ENABLED(CONFIG_LANTERN_EFFECTS)
#include "hits.c"
#endif
#endif
#if IS_ENABLED(CONFIG_LANTERN_INTRO_BANDS)
#include "intros/bands.c"
#endif
#if IS_ENABLED(CONFIG_LANTERN_INTRO_STAR_WAVES)
#include "intros/star_waves.c"
#endif
#if IS_ENABLED(CONFIG_LANTERN_THIN_RING)
#include "effects/thin_ring.c" /* the stain's too */
#endif
#if IS_ENABLED(CONFIG_LANTERN_DISC)
#include "effects/disc.c"
#endif
#if IS_ENABLED(CONFIG_LANTERN_CROSS_RING)
#include "effects/cross_ring.c"
#endif
#if IS_ENABLED(CONFIG_LANTERN_BEAMS)
#include "effects/beams.c"
#endif
#if IS_ENABLED(CONFIG_LANTERN_WATER)
#include "effects/water.c"
#endif
#if IS_ENABLED(CONFIG_LANTERN_DART)
#include "effects/dart.c"
#endif
#if IS_ENABLED(CONFIG_LANTERN_HEATMAP)
#include "effects/heatmap.c"
#endif
#if IS_ENABLED(CONFIG_LANTERN_PINWHEEL)
#include "effects/pinwheel.c"
#endif
#if IS_ENABLED(CONFIG_LANTERN_BARS)
#include "effects/bars.c"
#endif
#if IS_ENABLED(CONFIG_LANTERN_LAYER_KEYS)
#include "effects/layer_keys.c"
#endif
