#!/usr/bin/env bash
#
# The host harness: the module's real sources compiled with clang for this
# machine, macOS or Linux, over stubbed Zephyr and ZMK, under AddressSanitizer
# and UndefinedBehaviorSanitizer, each program checking what it draws or sends
# and ending in a summary line ("fails 0", "0 failure(s)"). The stubs: stubs.h
# for the engine, central/cstub_central.h for src/layer.c and link/lstub_link.h
# for the hit, the relay and the latency, both over stubs_split.h,
# port/pstub_port.h for the palette, the picks and the port, and policy.c's own;
# what they all share is zephyr_util.h, and stubinc/ holds empty stand-ins for
# the headers the sources name. CI runs every step but equiv
# (.github/workflows/harness.yml); CLAUDE.md says when to run it by hand.
#
#   ./scripts/harness/run.sh                # every step below but equiv
#   ./scripts/harness/run.sh effects tempo  # the named steps
#   ./scripts/harness/run.sh equiv [REF]    # frames of REF's src (default: the
#                                           # merge base with origin/main)
#                                           # against this tree's
#
# Steps (the programs, both halves where a half matters; the flags are each
# program's Kconfig combination, written out here):
#   effects  harness_engine (what the engine does for every effect a press
#            starts), _effect, _dart, _water, _beams, _pinwheel, _bars,
#            _heatmap and _star_waves: canon's halves' effects and intros
#            without the tempo, the layer keys only in the heatmap's program
#   colour   harness_colour (the pick's colour) over the bands and the no
#            picture, and harness_next (the effect-next cycle)
#   colours  harness_colours: the conf's colours (CONFIG_LANTERN_COLOUR_0 to _5)
#   intro    harness_intro: the intro's pick, the star waves or the bands the
#            default
#   layer    harness_layer: the layer keys drawn from a state
#   tempo    harness_tempo
#   picture  harness_picture: each picture alone, no effect built, over
#            canon's halves; the gradient, and the bands without slots, over a
#            ten-key keyboard whose keys' places come from a physical layout
#   countdown harness_countdown: the bands' countdown on the engine's timers,
#            with the crossing ring over canon's halves, and as README's least
#            (no effect, no slots) over the ten-key keyboard
#   policy   policy.c over src/on_usb_power.c: the rail rule's 11 scenes and,
#            in a build with the wake, the wake's 10, in four builds (the wake
#            and the rail, each on and off); and without the idle rule, and
#            without an intro, each with the rail and not; every build with
#            the rail also runs the 4 of ZMK's power-off
#   combos   combo.c -fsyntax-only under Kconfig combinations, and the one the
#            engine refuses: an effect over a picture at full brightness
#   central  central/harness_central over src/layer.c: the central over
#            canon's keymap (central/canon_keymap.h, from central/gen_keymap.py)
#            or a synthetic 76-key one, and the half
#   link     link/harness_latency over src/latency.c: a half's requests for
#            its link's latency as USB power, the link and the central change;
#            link/harness_hit over src/hit.c: a key press from the split
#            central to the halves src/relay.c calls lit, without key LEDs and
#            with them, and its arrival on a half
#   lk76     harness_lk76: src/effects/layer_keys.c on a 76-key keymap
#   port     port/harness_port over src/palette.c, src/pick.c, the picks'
#            instances, src/effect_next.c and src/port.c, each its own
#            translation unit as the build compiles them (port/fake.c the
#            stubs' state): a keyboard that is not a split, a split central
#            without key LEDs and two halves, and a split half
#   equiv    harness_dump over unity.c with canon's halves' flags, but the
#            device a step brighter than the picture, once a picture (the
#            bands with the countdown), REF's src/ and this tree's: the same
#            frames to the byte, for a change to the engine, an effect or an
#            intro that must not move a pixel (harness_dump.c says what it
#            draws; not the rule nor the split's sources; REF has the tempo,
#            aeec40c, or later). An effect or an intro that REF has no file
#            for is left out of both, and named. Frames that are the same are
#            deleted, about 80 MB a tree, half and picture
#
# A step passes when it ran every program it built, at least one, and each
# exited 0 (each exits non-zero on a failed check). The builds' warnings are
# shown, with the file and line, but -Wunused-function's for the module's
# functions the stubs leave unused (they drop the handlers' registrations:
# key_listener, tick, scatter_tick, paint; on_usb_power.c's on_set and
# lantern_init in the policy builds) and for the programs' own helpers a build
# leaves unused.
#
# A new effect or intro: its file joins sources.inc; its symbol joins the flag
# lists here (EFFECTS_ALL; HALVES and the combos' `both` for an intro) with a
# combo line of its own; a program checks what it looks like, built and run in
# a step. An effect also joins harness_engine.c's table, with one line, and
# harness_tempo.c's picks[] when it runs on the tempo, or own_time[] when it
# draws a press by its age and does not, and harness_effect.c takes the new
# count; harness_colour.c and harness_dump.c
# read the effects from src/effect.h. An intro joins harness_intro.c's picks and
# its length check, and gets a build of its own in step_intro when it can be the
# default.
#
# A new picture: it joins PICTURES and picture_of, which step_picture and
# step_equiv read, and the combos, and harness_picture.c says what each LED
# shows.
#
# Exit 0 when every step passed, 1 when one failed (a compile error, a
# program's non-zero exit, frames that differ, a program built and not run),
# 2 for bad usage (an unknown step, a REF that names no commit, no merge base
# with origin/main for equiv's default), no $CC, outputs it cannot write, or
# another run on them. Outputs (the programs, their logs and outputs, the
# CSVs) go to $LANTERN_HARNESS_OUT, by default
# ~/.cache/zmk-vfx-lantern/harness/<checkout>-<hash of its physical path>, one
# directory a checkout and locked while a run uses it, never into the
# repository; nothing in them is personal (no keystroke, no palette of the
# day). sheet.py draws the star waves' frames as a contact sheet PNG:
#   python3 -I scripts/harness/sheet.py <OUT>/frames_star_waves_LEFT.csv \
#     <out.png> [every_ms] [cols] [from_ms] [to_ms]
#
# Environment: LANTERN_HARNESS_OUT, CC (default clang).
set -uo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)"
REPO="$(cd "$HERE/../.." && pwd -P)"
SRC="$REPO/src"
# shasum comes with a full perl, which a Linux may lack; sha1sum gives the same hash.
OUT="${LANTERN_HARNESS_OUT:-$HOME/.cache/zmk-vfx-lantern/harness/$(basename "$REPO")-$(printf '%s' "$REPO" |
  { shasum 2>/dev/null || sha1sum; } | cut -c1-8)}"
CC="${CC:-clang}"
CFLAGS=(-std=gnu11 -O1 -g -Wall -Wextra "-fsanitize=address,undefined" -fno-sanitize-recover=all)
FAILED=()
RAN=0
BUILT=0

usage() {
  awk 'NR>1 && /^#/{sub(/^# ?/,""); print; next} NR>1{exit}' "${BASH_SOURCE[0]}"
}

fail() { # step: a line, and the run fails
  echo "FAIL $*"
  FAILED+=("$1")
}

# warnings NAME LOG: each distinct warning of a build, its file and line, but
# the -Wunused-function ones the header names, one line each. Always true: a
# build with no warning is no failure, and `build && run` must not skip the
# run.
warnings() {
  grep 'warning:' "$2" |
    grep -v -E "unused function '(key_listener|tick|scatter_tick|paint|on_set|lantern_init)'" |
    awk -v h="$HERE/" 'index($0, h) == 1 && /\[-Wunused-function\]/ {next} {print}' |
    sed -E 's|^[^:]*/||' | sort -u | sed "s/^/warn $1: /"
  return 0
}

# The flags. A step writes what it adds to these alone.
COLOURS_0=(-DCONFIG_LANTERN_COLOUR_0=0 -DCONFIG_LANTERN_COLOUR_1=0 -DCONFIG_LANTERN_COLOUR_2=0
  -DCONFIG_LANTERN_COLOUR_3=0 -DCONFIG_LANTERN_COLOUR_4=0 -DCONFIG_LANTERN_COLOUR_5=0)
# ENGINE: every build of the engine; KEYS: every one without the conf's colours.
ENGINE=(-DCONFIG_LANTERN_KEYS=1 -DCONFIG_LANTERN_ON_USB_POWER=1 -DCONFIG_LANTERN_PALETTE=1
  -DCONFIG_LANTERN_BRIGHTNESS=16 -DCONFIG_LANTERN_PICTURE_BRIGHTNESS=16)
KEYS=("${ENGINE[@]}" "${COLOURS_0[@]}")
# The table's effects but the layer keys, whose symbol the steps add.
EFFECTS_ALL=(-DCONFIG_LANTERN_THIN_RING=1 -DCONFIG_LANTERN_DISC=1 -DCONFIG_LANTERN_STAIN=1
  -DCONFIG_LANTERN_CROSS_RING=1 -DCONFIG_LANTERN_BEAMS=1 -DCONFIG_LANTERN_WATER=1 -DCONFIG_LANTERN_DART=1
  -DCONFIG_LANTERN_HEATMAP=1 -DCONFIG_LANTERN_PINWHEEL=1 -DCONFIG_LANTERN_BARS=1)
STARS=-DCONFIG_LANTERN_INTRO_DEFAULT_STAR_WAVES=1
# canon's halves but the effects, the picture and the defaults a step sets.
HALVES=(-DCONFIG_LANTERN_INTRO=1 -DCONFIG_LANTERN_INTROS=1 -DCONFIG_LANTERN_INTRO_BANDS=1
  -DCONFIG_LANTERN_INTRO_STAR_WAVES=1 -DCONFIG_LANTERN_HIT=1 -DCONFIG_LANTERN_EFFECT=1
  -DCONFIG_LANTERN_EFFECT_DEFAULT_CROSS_RING=1 -DCONFIG_LANTERN_EFFECTS=1 -DCONFIG_LANTERN_FRAMES=1
  -DCONFIG_LANTERN_GEOMETRY=1)
TEMPO=(-DCONFIG_LANTERN_TEMPO=1 -DCONFIG_LANTERN_TEMPO_PICK=1 -DCONFIG_LANTERN_TEMPO_DEFAULT=1)
# canon's halves but the picture and the conf's colours.
PRODUCT=("${ENGINE[@]}" "${HALVES[@]}" "$STARS" "${EFFECTS_ALL[@]}" -DCONFIG_LANTERN_LAYER_KEYS=1 "${TEMPO[@]}"
  -DCONFIG_LANTERN_EFFECT_COLOUR=0x0)
BANDS_ALONE=(-DCONFIG_LANTERN_INTROS=1 -DCONFIG_LANTERN_INTRO_BANDS=1 -DCONFIG_LANTERN_INTRO_DEFAULT_BANDS=1)
# The device a step brighter than the picture, over ENGINE's equal two: a level
# taken for the other shows in the frame.
BRIGHTER=(-UCONFIG_LANTERN_BRIGHTNESS -DCONFIG_LANTERN_BRIGHTNESS=17)
COUNTDOWN=(-DCONFIG_LANTERN_COUNTDOWN=1 -DCONFIG_LANTERN_COUNTDOWN_STAGE_MS=10000
  -DCONFIG_ZMK_IDLE_TIMEOUT=300000)
PICTURES=(bands solid gradient scatter nopic)

# picture_of NAME: the flags of a picture of PICTURES, in PICTURE.
picture_of() {
  case "$1" in
    bands) PICTURE=(-DCONFIG_LANTERN_BANDS=1) ;;
    solid) PICTURE=(-DCONFIG_LANTERN_SOLID=1) ;;
    gradient) PICTURE=(-DCONFIG_LANTERN_GRADIENT=1) ;;
    scatter) PICTURE=(-DCONFIG_LANTERN_SCATTER=1 -DCONFIG_LANTERN_SCATTER_MS=10000) ;;
    nopic) PICTURE=(-DCONFIG_LANTERN_NO_PICTURE=1) ;;
  esac
}

# compile NAME ARGS...: ARGS (the flags and the sources) into $OUT/NAME, its
# messages in $OUT/NAME.log. False on a compile error, which fails the step.
compile() {
  local name=$1
  shift
  if ! "$CC" "${CFLAGS[@]}" "$@" -o "$OUT/$name" 2>"$OUT/$name.log"; then
    fail "$name: compile error: $(grep -m1 error "$OUT/$name.log")"
    return 1
  fi
  BUILT=$((BUILT + 1))
  warnings "$name" "$OUT/$name.log"
}

# build NAME STUBS SOURCE FLAGS...: compile SOURCE over the engine's stubs.
build() {
  local name=$1 stubs=$2 source=$3
  shift 3
  compile "$name" -I "$HERE/stubinc" -I "$SRC" -include "$HERE/$stubs" "$@" "$HERE/$source"
}

# run NAME ARGS...: run $OUT/NAME, its output in $OUT/NAME.txt; the line is the
# output's last, and a non-zero exit fails the step.
run() {
  local name=$1
  shift
  RAN=$((RAN + 1))
  if "$OUT/$name" "$@" >"$OUT/$name.txt" 2>&1; then
    echo "ok   $name | $(tail -1 "$OUT/$name.txt")"
  else
    fail "$name | $(tail -1 "$OUT/$name.txt")"
  fi
}

step_effects() {
  local fl=("${KEYS[@]}" "${HALVES[@]}" "$STARS" "${EFFECTS_ALL[@]}" -DCONFIG_LANTERN_NO_PICTURE=1
    -DCONFIG_LANTERN_EFFECT_COLOUR=0x0)
  local prog half
  for prog in engine effect dart water beams pinwheel bars; do
    for half in LEFT RIGHT; do
      build "h_${prog}_$half" stubs.h "harness_$prog.c" "-DHALF_$half" "${fl[@]}" && run "h_${prog}_$half"
    done
  done
  for half in LEFT RIGHT; do
    build "h_heatmap_$half" stubs_skew.h harness_heatmap.c "-DHALF_$half" "${fl[@]}" \
      -DCONFIG_LANTERN_LAYER_KEYS=1 && run "h_heatmap_$half"
    build "h_star_waves_$half" stubs.h harness_star_waves.c "-DHALF_$half" "${fl[@]}" &&
      run "h_star_waves_$half" "$OUT/frames_star_waves_$half.csv" 1 0x1234567
  done
}

step_colour() {
  local fl=("${KEYS[@]}" "${HALVES[@]}" "$STARS" "${EFFECTS_ALL[@]}")
  local half
  for half in LEFT RIGHT; do
    build "hc_bands_$half" stubs.h harness_colour.c "-DHALF_$half" "${fl[@]}" \
      -DCONFIG_LANTERN_BANDS=1 -DCONFIG_LANTERN_EFFECT_COLOUR=0x0 && run "hc_bands_$half"
    build "hc_nopic_$half" stubs.h harness_colour.c "-DHALF_$half" "${fl[@]}" \
      -DCONFIG_LANTERN_NO_PICTURE=1 -DCONFIG_LANTERN_EFFECT_COLOUR=0x0 && run "hc_nopic_$half"
    build "hc_nopic-red_$half" stubs.h harness_colour.c "-DHALF_$half" "${fl[@]}" \
      -DCONFIG_LANTERN_NO_PICTURE=1 -DCONFIG_LANTERN_EFFECT_COLOUR=0xFF0000 -DEXPECT_DEFAULT_RED=1 &&
      run "hc_nopic-red_$half"
  done
  build h_next stubs.h harness_next.c && run h_next
}

step_colours() {
  local fl=("${PRODUCT[@]}" -DCONFIG_LANTERN_BANDS=1)
  local rest=(-DCONFIG_LANTERN_COLOUR_2=0 -DCONFIG_LANTERN_COLOUR_3=0 -DCONFIG_LANTERN_COLOUR_4=0
    -DCONFIG_LANTERN_COLOUR_5=0)
  local half
  for half in LEFT RIGHT; do
    build "hc2_conf_$half" stubs.h harness_colours.c "-DHALF_$half" "${fl[@]}" \
      -DCONFIG_LANTERN_COLOUR_0=0xFF0000 -DCONFIG_LANTERN_COLOUR_1=0x00FF00 -DCONFIG_LANTERN_COLOUR_2=0x0000FF \
      -DCONFIG_LANTERN_COLOUR_3=0xFFFF00 -DCONFIG_LANTERN_COLOUR_4=0xFF00FF -DCONFIG_LANTERN_COLOUR_5=0x00FFFF &&
      run "hc2_conf_$half"
    build "hc2_two_$half" stubs.h harness_colours.c "-DHALF_$half" "${fl[@]}" \
      -DCONFIG_LANTERN_COLOUR_0=0xFF0000 -DCONFIG_LANTERN_COLOUR_1=0x00FF00 "${rest[@]}" && run "hc2_two_$half"
    build "hc2_zero_$half" stubs.h harness_colours.c "-DHALF_$half" "${fl[@]}" \
      -DCONFIG_LANTERN_COLOUR_0=0 -DCONFIG_LANTERN_COLOUR_1=0 "${rest[@]}" -DEXPECT_WHITE=1 &&
      run "hc2_zero_$half"
  done
}

step_intro() {
  local fl=("${KEYS[@]}" "${HALVES[@]}" "${EFFECTS_ALL[@]}" -DCONFIG_LANTERN_NO_PICTURE=1
    -DCONFIG_LANTERN_EFFECT_COLOUR=0x0)
  local half
  for half in LEFT RIGHT; do
    build "hi_STAR_WAVES_$half" stubs.h harness_intro.c "-DHALF_$half" "${fl[@]}" \
      -DCONFIG_LANTERN_INTRO_DEFAULT_STAR_WAVES=1 && run "hi_STAR_WAVES_$half"
    build "hi_BANDS_$half" stubs.h harness_intro.c "-DHALF_$half" "${fl[@]}" \
      -DCONFIG_LANTERN_INTRO_DEFAULT_BANDS=1 -DEXPECT_DEFAULT_BANDS=1 && run "hi_BANDS_$half"
  done
}

step_layer() {
  local fl=("${KEYS[@]}" "${HALVES[@]}" "$STARS" "${EFFECTS_ALL[@]}" -DCONFIG_LANTERN_LAYER_KEYS=1
    -DCONFIG_LANTERN_NO_PICTURE=1 -DCONFIG_LANTERN_EFFECT_COLOUR=0x0)
  local half
  for half in LEFT RIGHT; do
    build "h_layer_$half" stubs.h harness_layer.c "-DHALF_$half" "${fl[@]}" && run "h_layer_$half"
  done
}

step_tempo() {
  local half
  for half in LEFT RIGHT; do
    build "h_tempo_$half" stubs_skew.h harness_tempo.c "-DHALF_$half" "${PRODUCT[@]}" "${COLOURS_0[@]}" \
      -DCONFIG_LANTERN_NO_PICTURE=1 && run "h_tempo_$half"
  done
}

# The pictures without an effect: a consumer's build with one conf line, or
# none (README's least: the bands, no slots, the places the layout's).
step_picture() {
  local fl=("${KEYS[@]}" "${BRIGHTER[@]}" "${BANDS_ALONE[@]}") half name
  for name in "${PICTURES[@]}"; do
    picture_of "$name"
    [ "$name" != gradient ] || PICTURE+=(-DCONFIG_LANTERN_GEOMETRY=1)
    for half in LEFT RIGHT; do
      build "h_picture_${name}_$half" stubs.h harness_picture.c "-DHALF_$half" "${fl[@]}" \
        "${PICTURE[@]}" && run "h_picture_${name}_$half"
    done
  done
  build h_picture_layout stubs.h harness_picture.c -DPHYSICAL_LAYOUT "${fl[@]}" -DCONFIG_LANTERN_GRADIENT=1 \
    -DCONFIG_LANTERN_GEOMETRY=1 && run h_picture_layout
  build h_picture_least stubs.h harness_picture.c -DPHYSICAL_LAYOUT -DNO_SLOTS "${fl[@]}" \
    -DCONFIG_LANTERN_BANDS=1 && run h_picture_least
}

step_countdown() {
  local fl=("${KEYS[@]}" "${BANDS_ALONE[@]}" -DCONFIG_LANTERN_BANDS=1 "${COUNTDOWN[@]}")
  local half
  for half in LEFT RIGHT; do
    build "h_countdown_$half" stubs.h harness_countdown.c "-DHALF_$half" "${fl[@]}" \
      -DCONFIG_LANTERN_EFFECTS=1 -DCONFIG_LANTERN_FRAMES=1 -DCONFIG_LANTERN_GEOMETRY=1 \
      -DCONFIG_LANTERN_CROSS_RING=1 -DCONFIG_LANTERN_EFFECT_DEFAULT_CROSS_RING=1 \
      -DCONFIG_LANTERN_EFFECT_COLOUR=0x0 && run "h_countdown_$half"
  done
  build h_countdown_least stubs.h harness_countdown.c -DPHYSICAL_LAYOUT -DNO_SLOTS "${fl[@]}" &&
    run h_countdown_least
}

step_policy() {
  local fl=(-I "$HERE/stubinc" -I "$SRC" -DCONFIG_LANTERN_ON_USB_POWER=1 -DCONFIG_USB_DEVICE_STACK=1
    -DCONFIG_SETTINGS=1 -DCONFIG_ZMK_IDLE_TIMEOUT=300000)
  local name flags
  for name in wake-rail wake-norail nowake-rail nowake-norail noidle-rail noidle-norail \
      nointro-rail nointro-norail; do
    flags=()
    case "$name" in nointro-*) ;; *) flags+=(-DCONFIG_LANTERN_INTROS=1) ;; esac
    case "$name" in noidle-*) ;; *) flags+=(-DCONFIG_LANTERN_OFF_WHEN_IDLE=1) ;; esac
    case "$name" in wake-*) flags+=(-DCONFIG_LANTERN_WAKE_ON_HIT=1) ;; esac
    case "$name" in *-rail) flags+=(-DCONFIG_LANTERN_RAIL=1) ;; esac
    compile "p_$name" "${fl[@]}" "${flags[@]}" "$HERE/policy.c" && run "p_$name"
  done
}

# syntax NAME HALF FLAGS...: combo.c -fsyntax-only for a half, its messages in
# $OUT/combo_NAME_HALF.log.
syntax() {
  local name=$1 half=$2
  shift 2
  "$CC" -std=gnu11 -O1 -Wall -Wextra -fsyntax-only -I "$HERE/stubinc" -I "$SRC" -include "$HERE/stubs.h" \
    "-DHALF_$half" "${KEYS[@]}" "$@" "$HERE/combo.c" >"$OUT/combo_${name}_$half.log" 2>&1
}

# combo NAME FLAGS...: the combination compiles for both halves.
combo() {
  local name=$1 half
  shift
  for half in LEFT RIGHT; do
    if syntax "$name" "$half" "$@"; then
      RAN=$((RAN + 1))
      echo "ok   combo $name $half"
      warnings "combo $name $half" "$OUT/combo_${name}_$half.log"
    else
      fail "combo $name $half: $(grep -m1 error "$OUT/combo_${name}_$half.log")"
    fi
  done
}

# refused NAME MESSAGE FLAGS...: the combination does not compile for either
# half, and each error is the source's own with MESSAGE in it.
refused() {
  local name=$1 message=$2 half log
  shift 2
  for half in LEFT RIGHT; do
    log="$OUT/combo_${name}_$half.log"
    if syntax "$name" "$half" "$@"; then
      fail "combo $name $half: compiles, and the source should refuse it"
    elif ! grep -q 'error:' "$log" || grep 'error:' "$log" | grep -q -v -F "$message"; then
      fail "combo $name $half: another error than the refusal: $(grep 'error:' "$log" | grep -m1 -v -F "$message")"
    else
      RAN=$((RAN + 1))
      echo "ok   combo $name $half: refused"
    fi
  done
}

step_combos() {
  local eff=(-DCONFIG_LANTERN_EFFECT_COLOUR=0x0 -DCONFIG_LANTERN_EFFECTS=1 -DCONFIG_LANTERN_FRAMES=1
    -DCONFIG_LANTERN_GEOMETRY=1 -DCONFIG_LANTERN_EFFECT=1)
  local bands=("${BANDS_ALONE[@]}")
  local star=(-DCONFIG_LANTERN_INTROS=1 -DCONFIG_LANTERN_INTRO_STAR_WAVES=1
    -DCONFIG_LANTERN_INTRO_DEFAULT_STAR_WAVES=1 -DCONFIG_LANTERN_FRAMES=1 -DCONFIG_LANTERN_GEOMETRY=1)
  local both=(-DCONFIG_LANTERN_INTROS=1 -DCONFIG_LANTERN_INTRO_BANDS=1 -DCONFIG_LANTERN_INTRO_STAR_WAVES=1
    -DCONFIG_LANTERN_INTRO_DEFAULT_STAR_WAVES=1 -DCONFIG_LANTERN_FRAMES=1 -DCONFIG_LANTERN_GEOMETRY=1)
  local every=("${EFFECTS_ALL[@]}" -DCONFIG_LANTERN_HIT=1 -DCONFIG_LANTERN_EFFECT_DEFAULT_CROSS_RING=1)
  combo bare-noboot -DCONFIG_LANTERN_BANDS=1
  combo bands "${bands[@]}" -DCONFIG_LANTERN_BANDS=1
  combo bands-pick "${bands[@]}" -DCONFIG_LANTERN_INTRO=1 -DCONFIG_LANTERN_BANDS=1
  combo bands-countdown "${bands[@]}" -DCONFIG_LANTERN_BANDS=1 "${COUNTDOWN[@]}"
  combo solid "${bands[@]}" -DCONFIG_LANTERN_SOLID=1
  combo gradient "${bands[@]}" -DCONFIG_LANTERN_GRADIENT=1 -DCONFIG_LANTERN_GEOMETRY=1
  combo scatter "${bands[@]}" -DCONFIG_LANTERN_SCATTER=1 -DCONFIG_LANTERN_SCATTER_MS=10000
  combo nopic "${bands[@]}" -DCONFIG_LANTERN_NO_PICTURE=1
  combo nopic-noboot -DCONFIG_LANTERN_NO_PICTURE=1
  combo star "${star[@]}" -DCONFIG_LANTERN_BANDS=1
  combo both "${both[@]}" -DCONFIG_LANTERN_BANDS=1
  combo both-pick "${both[@]}" -DCONFIG_LANTERN_INTRO=1 -DCONFIG_LANTERN_BANDS=1
  combo nopic-star "${star[@]}" -DCONFIG_LANTERN_NO_PICTURE=1
  combo ring "${bands[@]}" -DCONFIG_LANTERN_BANDS=1 "${eff[@]}" -DCONFIG_LANTERN_THIN_RING=1 \
    -DCONFIG_LANTERN_EFFECT_DEFAULT_THIN_RING=1
  combo disc "${bands[@]}" -DCONFIG_LANTERN_BANDS=1 "${eff[@]}" -DCONFIG_LANTERN_DISC=1 \
    -DCONFIG_LANTERN_EFFECT_DEFAULT_DISC=1
  combo stain "${bands[@]}" -DCONFIG_LANTERN_BANDS=1 "${eff[@]}" -DCONFIG_LANTERN_THIN_RING=1 \
    -DCONFIG_LANTERN_STAIN=1 -DCONFIG_LANTERN_EFFECT_DEFAULT_STAIN=1
  combo cross "${bands[@]}" -DCONFIG_LANTERN_BANDS=1 "${eff[@]}" -DCONFIG_LANTERN_CROSS_RING=1 \
    -DCONFIG_LANTERN_HIT=1 -DCONFIG_LANTERN_EFFECT_DEFAULT_CROSS_RING=1
  # a keyboard that is not a split: the crossing ring without the hit
  combo cross-nohit "${bands[@]}" -DCONFIG_LANTERN_BANDS=1 "${eff[@]}" -DCONFIG_LANTERN_CROSS_RING=1 \
    -DCONFIG_LANTERN_EFFECT_DEFAULT_CROSS_RING=1
  combo beams "${bands[@]}" -DCONFIG_LANTERN_BANDS=1 "${eff[@]}" -DCONFIG_LANTERN_BEAMS=1 \
    -DCONFIG_LANTERN_EFFECT_DEFAULT_BEAMS=1
  combo water "${bands[@]}" -DCONFIG_LANTERN_BANDS=1 "${eff[@]}" -DCONFIG_LANTERN_WATER=1 \
    -DCONFIG_LANTERN_EFFECT_DEFAULT_WATER=1
  combo dart "${bands[@]}" -DCONFIG_LANTERN_BANDS=1 "${eff[@]}" -DCONFIG_LANTERN_DART=1 \
    -DCONFIG_LANTERN_EFFECT_DEFAULT_DART=1
  combo heatmap "${bands[@]}" -DCONFIG_LANTERN_BANDS=1 "${eff[@]}" -DCONFIG_LANTERN_HEATMAP=1 \
    -DCONFIG_LANTERN_EFFECT_DEFAULT_HEATMAP=1
  combo pinwheel "${bands[@]}" -DCONFIG_LANTERN_BANDS=1 "${eff[@]}" -DCONFIG_LANTERN_PINWHEEL=1 \
    -DCONFIG_LANTERN_EFFECT_DEFAULT_PINWHEEL=1
  combo bars "${bands[@]}" -DCONFIG_LANTERN_BANDS=1 "${eff[@]}" -DCONFIG_LANTERN_BARS=1 \
    -DCONFIG_LANTERN_EFFECT_DEFAULT_BARS=1
  combo heatmap-nopic-noboot -DCONFIG_LANTERN_NO_PICTURE=1 "${eff[@]}" -DCONFIG_LANTERN_HEATMAP=1 \
    -DCONFIG_LANTERN_EFFECT_DEFAULT_HEATMAP=1
  combo ring-noboot -DCONFIG_LANTERN_BANDS=1 "${eff[@]}" -DCONFIG_LANTERN_THIN_RING=1 \
    -DCONFIG_LANTERN_EFFECT_DEFAULT_THIN_RING=1
  combo disc-nohit-gradient "${bands[@]}" -DCONFIG_LANTERN_GRADIENT=1 "${eff[@]}" -DCONFIG_LANTERN_DISC=1 \
    -DCONFIG_LANTERN_EFFECT_DEFAULT_DISC=1
  # full brightness: an effect needs a picture below it, or none
  local ring=("${bands[@]}" "${eff[@]}" -DCONFIG_LANTERN_THIN_RING=1 -DCONFIG_LANTERN_EFFECT_DEFAULT_THIN_RING=1)
  local full=(-UCONFIG_LANTERN_BRIGHTNESS -DCONFIG_LANTERN_BRIGHTNESS=100)
  local full_picture=(-UCONFIG_LANTERN_PICTURE_BRIGHTNESS -DCONFIG_LANTERN_PICTURE_BRIGHTNESS=100)
  combo full-dim "${ring[@]}" -DCONFIG_LANTERN_BANDS=1 "${full[@]}"
  combo full-nopic "${ring[@]}" -DCONFIG_LANTERN_NO_PICTURE=1 "${full[@]}" "${full_picture[@]}"
  refused full-picture "CONFIG_LANTERN_PICTURE_BRIGHTNESS 100" "${ring[@]}" -DCONFIG_LANTERN_BANDS=1 \
    "${full[@]}" "${full_picture[@]}"
  combo all-nonodes -DCONFIG_LANTERN_NO_PICTURE=1 "${both[@]}" -DCONFIG_LANTERN_EFFECTS=1 \
    -DCONFIG_LANTERN_EFFECT_COLOUR=0x0 "${every[@]}"
  # canon's halves: every effect, both intros, the no picture, the tempo
  combo product -DCONFIG_LANTERN_NO_PICTURE=1 "${both[@]}" -DCONFIG_LANTERN_INTRO=1 "${eff[@]}" "${every[@]}" \
    -DCONFIG_LANTERN_LAYER_KEYS=1 -DCONFIG_LANTERN_LAYER=1 "${TEMPO[@]}"
}

step_central() {
  local name flags
  for name in canon canon-keys synth76 synth76-default half synth76-default-word1; do
    case "$name" in
      canon) flags=(-DCONFIG_ZMK_SPLIT_ROLE_CENTRAL=1) ;;
      canon-keys) flags=(-DCONFIG_ZMK_SPLIT_ROLE_CENTRAL=1 -DCONFIG_LANTERN_LAYER_KEYS=1) ;;
      synth76) flags=(-DCONFIG_ZMK_SPLIT_ROLE_CENTRAL=1 -DSYNTH76) ;;
      synth76-default) flags=(-DCONFIG_ZMK_SPLIT_ROLE_CENTRAL=1 -DSYNTH76 -DLIST_DEFAULT -DCONFIG_LANTERN_LAYER_KEYS=1) ;;
      half) flags=(-DCONFIG_LANTERN_LAYER_KEYS=1) ;;
      synth76-default-word1)
        flags=(-DCONFIG_ZMK_SPLIT_ROLE_CENTRAL=1 -DSYNTH76 -DLIST_DEFAULT -DCONFIG_LANTERN_LAYER_KEYS=1 -DINIT_WORD=1) ;;
    esac
    compile "hc_$name" -I "$HERE/stubinc" -I "$SRC" -include "$HERE/central/cstub_central.h" \
      -DCONFIG_ZMK_SPLIT=1 -DCONFIG_LANTERN_LAYER=1 "${flags[@]}" "$HERE/central/harness_central.c" &&
      run "hc_$name"
  done
}

# port: the same flags as the check builds' devices (a keyboard that is not
# a split: config/reviung41.conf; a split central without key LEDs: the
# Imprint Dongle's; a split half: a Corne right half's with the picks),
# each source compiled on its own.
step_port() {
  local picks=(-DCONFIG_SETTINGS=1 -DCONFIG_LANTERN_PALETTE=1 -DCONFIG_LANTERN_PICK=1
    -DCONFIG_LANTERN_EFFECT=1 -DCONFIG_LANTERN_INTRO=1 -DCONFIG_LANTERN_TEMPO_PICK=1
    -DCONFIG_LANTERN_EFFECT_COLOUR=0x0)
  local keys=(-DCONFIG_LANTERN_KEYS=1 -DCONFIG_LANTERN_EFFECTS=1 "${EFFECTS_ALL[@]}"
    -DCONFIG_LANTERN_EFFECT_DEFAULT_STAIN=1)
  local sends=(-DCONFIG_LANTERN_PORT=1 -DCONFIG_LANTERN_EFFECT_NEXT=1)
  local split=(-DCONFIG_ZMK_SPLIT=1 -DCONFIG_ZMK_SPLIT_BLE=1)
  local central=(-DCONFIG_ZMK_SPLIT_ROLE_CENTRAL=1
    -DCONFIG_ZMK_SPLIT_BLE_CENTRAL_BATTERY_LEVEL_FETCHING=1
    -DCONFIG_ZMK_SPLIT_BLE_CENTRAL_SPLIT_RUN_QUEUE_SIZE=12)
  local name flags files
  for name in unibody central half; do
    files=(palette.c pick.c effect.c intro.c tempo.c)
    case "$name" in
      unibody) flags=("${picks[@]}" "${keys[@]}" "${sends[@]}"); files+=(effect_next.c port.c) ;;
      central) flags=("${picks[@]}" "${sends[@]}" "${split[@]}" "${central[@]}"); files+=(effect_next.c port.c) ;;
      half) flags=("${picks[@]}" "${keys[@]}" "${split[@]}") ;;
    esac
    compile "hp_$name" -I "$HERE/stubinc" -I "$HERE/port" -I "$SRC" -include "$HERE/port/pstub_port.h" \
      "${flags[@]}" "${files[@]/#/$SRC/}" "$HERE/port/fake.c" "$HERE/port/harness_port.c" && run "hp_$name"
  done
}

# link: src/latency.c on a split half; src/hit.c on the split central, over
# src/relay.c, without key LEDs (a dongle) and with them (a stock half as the
# central), and on a half.
step_link() {
  local fl=(-I "$HERE/stubinc" -I "$SRC" -include "$HERE/link/lstub_link.h" -DCONFIG_ZMK_SPLIT=1)
  local keys=(-DCONFIG_LANTERN_KEYS=1 -DCONFIG_LANTERN_EFFECTS=1)
  local name flags
  compile hl_latency "${fl[@]}" -DCONFIG_BT_CONN_PARAM_UPDATE_TIMEOUT=5000 \
    -DCONFIG_ZMK_LOW_PRIORITY_THREAD_PRIORITY=10 "$HERE/link/harness_latency.c" && run hl_latency
  for name in central central-keys half; do
    case "$name" in
      central) flags=(-DCONFIG_ZMK_SPLIT_ROLE_CENTRAL=1) ;;
      central-keys) flags=(-DCONFIG_ZMK_SPLIT_ROLE_CENTRAL=1 "${keys[@]}") ;;
      half) flags=("${keys[@]}" -DCONFIG_LANTERN_WAKE_ON_HIT=1) ;;
    esac
    compile "hl_hit_$name" "${fl[@]}" "${flags[@]}" "$HERE/link/harness_hit.c" && run "hl_hit_$name"
  done
}

step_lk76() {
  build h_lk76 stubs.h harness_lk76.c -DHALF_LEFT -DCONFIG_LANTERN_KEYS=1 -DCONFIG_LANTERN_EFFECTS=1 \
    -DCONFIG_LANTERN_FRAMES=1 -DCONFIG_LANTERN_LAYER_KEYS=1 -DCONFIG_LANTERN_PALETTE=1 \
    -DCONFIG_LANTERN_BRIGHTNESS=16 -DCONFIG_LANTERN_PICTURE_BRIGHTNESS=16 && run h_lk76
}

# equiv_dump NAME TREE FLAGS...: compile harness_dump over the src/ TREE.
equiv_dump() {
  local name=$1 tree=$2
  shift 2
  compile "hdump_$name" -I "$HERE/stubinc" -I "$tree" -include "$HERE/stubs.h" "$@" "$HERE/harness_dump.c"
}

# equiv [REF]: REF's src/ (git archive) and this tree's under the same
# program, built with canon's halves' flags, the device a step brighter, and
# each picture in turn, the two trees side by side.
step_equiv() {
  local ref=$1 at
  at=$(git -C "$REPO" rev-parse --short "$ref^{commit}")
  local base="$OUT/equiv-base"
  rm -rf "$base"
  mkdir -p "$base"
  if ! git -C "$REPO" archive "$ref" src | tar -x -C "$base"; then
    fail "equiv: cannot read $ref's src"
    return
  fi
  # An effect or an intro REF has no file for is left out of both trees.
  local fl=() flag sym file dropped=" " pic half name pid ok
  while read -r sym file; do
    [ ! -f "$base/src/$file" ] || continue
    dropped+="-D$sym=1 "
    echo "     equiv: $at has no src/$file: left out of both trees"
  done <<<"$(awk -F'[()"]' '/^#if/ {sym = $2} /^#include "(effects|intros)\// {print sym, $2}' "$HERE/sources.inc")"
  for flag in "${PRODUCT[@]}" "${COLOURS_0[@]}"; do
    [[ "$dropped" == *" $flag "* ]] || fl+=("$flag")
  done
  fl+=("${BRIGHTER[@]}")
  for pic in "${PICTURES[@]}"; do
    picture_of "$pic"
    [ "$pic" != bands ] || PICTURE+=("${COUNTDOWN[@]}")
    for half in LEFT RIGHT; do
      name=${pic}_$half
      equiv_dump "base_$name" "$base/src" "-DHALF_$half" "${fl[@]}" "${PICTURE[@]}" || continue
      equiv_dump "this_$name" "$SRC" "-DHALF_$half" "${fl[@]}" "${PICTURE[@]}" || continue
      ok=1
      RAN=$((RAN + 2))
      "$OUT/hdump_base_$name" "$OUT/dump_base_$name.csv" 2>"$OUT/dump_base_$name.err" &
      pid=$!
      "$OUT/hdump_this_$name" "$OUT/dump_this_$name.csv" 2>"$OUT/dump_this_$name.err" || ok=this
      wait "$pid" || ok=base
      if [ "$ok" != 1 ]; then
        fail "equiv $ok $pic $half: run failed: $(tail -1 "$OUT/dump_${ok}_$name.err")"
        continue
      fi
      if cmp -s "$OUT/dump_base_$name.csv" "$OUT/dump_this_$name.csv"; then
        echo "ok   equiv $pic $half: $(tail -1 "$OUT/dump_this_$name.err") identical with $at"
        rm -f "$OUT/dump_base_$name.csv" "$OUT/dump_this_$name.csv"
      else
        fail "equiv $pic $half: frames differ from $at's from line $(cmp "$OUT/dump_base_$name.csv" \
          "$OUT/dump_this_$name.csv" | sed -n 's/.* line //p') of dump_this_$name.csv"
      fi
    done
  done
}

ALL=(effects colour colours intro layer tempo picture countdown policy combos central link lk76 port)
steps=()
while [ $# -gt 0 ]; do
  case "$1" in
    -h | --help) usage; exit 0 ;;
    equiv)
      if [ $# -gt 1 ] && [[ "$2" != -* ]] && ! declare -F "step_$2" >/dev/null; then
        git -C "$REPO" rev-parse -q --verify "$2^{commit}" >/dev/null ||
          { echo "run.sh: equiv: $2 names no commit" >&2; exit 2; }
        steps+=("equiv:$2")
        shift
      else
        ref=$(git -C "$REPO" merge-base HEAD origin/main 2>/dev/null) ||
          { echo "run.sh: equiv: no merge base with origin/main: name a REF" >&2; exit 2; }
        steps+=("equiv:$ref")
      fi
      ;;
    *)
      if [[ "$1" == -* ]] || ! declare -F "step_$1" >/dev/null; then
        echo "run.sh: unknown step $1 (see --help)" >&2
        exit 2
      fi
      steps+=("$1")
      ;;
  esac
  shift
done
[ ${#steps[@]} -gt 0 ] || steps=("${ALL[@]}")
command -v "$CC" >/dev/null || { echo "run.sh: $CC not found" >&2; exit 2; }
if ! mkdir -p "$OUT" 2>/dev/null || ! exec 9>>"$OUT/.lock"; then
  echo "run.sh: cannot write $OUT" >&2
  exit 2
fi
# One run at a time on these outputs: two would overwrite each other's
# programs and CSVs. The lock is on the descriptor, so it is held while the
# run or any program it started is alive. macOS has lockf, Linux flock, each
# with its own exit status for a lock that is held.
if command -v lockf >/dev/null; then
  held=75
  lockf -s -t 0 9
else
  held=1
  flock -n 9
fi
case $? in
  0) ;;
  "$held")
    exec 9>&- # this run has the file open too, and lsof would list it
    pids=$(lsof -t "$OUT/.lock" 2>/dev/null | tr '\n' ' ')
    echo "run.sh: another run uses $OUT${pids:+ (pids ${pids% })}" >&2
    exit 2
    ;;
  *) echo "run.sh: cannot lock $OUT/.lock" >&2; exit 2 ;;
esac

# A step that built a program and did not run it, or ran none and reported
# no failure, did not pass.
for s in "${steps[@]}"; do
  echo "== ${s%%:*}"
  ran=$RAN built=$BUILT failed=${#FAILED[@]}
  case "$s" in
    equiv:*) step_equiv "${s#equiv:}" ;;
    *) "step_$s" ;;
  esac
  [ $((RAN - ran)) -ge $((BUILT - built)) ] || fail "$s: a program was built and not run"
  [ "$RAN" -gt "$ran" ] || [ ${#FAILED[@]} -gt "$failed" ] || fail "$s: no program ran"
done

if [ ${#FAILED[@]} -gt 0 ]; then
  echo "harness: ${#FAILED[@]} failed (outputs in $OUT)"
  exit 1
fi
echo "harness: every program passed (outputs in $OUT)"
