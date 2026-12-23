#!/usr/bin/env bash
#
# Compare one build with scripts/expect/<shield>.txt: the Kconfig symbols its
# .config has and has not, and the module's sources in its zmk.map. A symbol
# that a node or a `default y` turns on goes off without a Kconfig warning
# when the node or a dependency goes, and the image still builds;
# scripts/check-conf-taken.sh sees the lines of a conf only.
#
#   ./scripts/check-expect.sh <shield> <west build directory>
#
# One expectation a line; empty lines and lines that start with # are skipped:
#   CONFIG_X=y        .config has this line (any value, written as there)
#   !CONFIG_X         .config gives X no value
#   obj port.c.obj    the app's library in zmk.map has this file
#   !obj layer.c.obj  it has not
# The app's library alone, because Zephyr has file names of the module's too
# (its Bluetooth host has a keys.c).
#
# Each file lists, on or off, every bool symbol of Kconfig (of a choice, the
# picked one alone) and every source of CMakeLists.txt, then the ZMK and Zephyr
# symbols they follow. A new symbol or source goes into every file, and a
# change of what a target builds changes its file.
#
# Exit 0 when every line holds, 1 when one does not (each is printed), 2 when
# there is nothing to compare: bad usage, a missing file, a line of another
# form, no expectation at all.
set -euo pipefail

die() {
  echo "check-expect.sh: $*" >&2
  exit 2
}

[ $# -eq 2 ] || die "usage: check-expect.sh <shield> <west build directory>"
shield="$1"
expect="$(dirname "${BASH_SOURCE[0]}")/expect/$shield.txt"
config="$2/zephyr/.config"
map="$2/zephyr/zmk.map"
for f in "$expect" "$config" "$map"; do
  [ -r "$f" ] || die "cannot read $f"
done
objs="$(grep -oE 'app/libapp\.a\([^)]+\)' "$map" | sort -u)" || die "no app/libapp.a in $map"

held=0
wrong=0
fail() {
  echo "check-expect.sh: $shield: $*" >&2
  wrong=$((wrong + 1))
}

while IFS= read -r line || [ -n "$line" ]; do
  case "$line" in
    '' | '#'*) continue ;;
    CONFIG_?*=?*)
      name="${line%%=*}"
      if ! grep -qxF -- "$line" "$config"; then
        got="$(grep -E "^(# )?${name}[= ]" "$config" || echo "no $name")"
        fail "expected $line, .config has: $got"
        continue
      fi
      ;;
    '!CONFIG_'?*)
      name="${line#!}"
      if got="$(grep -E "^$name=" "$config")"; then
        fail "expected no $name, .config has: $got"
        continue
      fi
      ;;
    'obj '?*.c.obj)
      if ! grep -qxF -- "app/libapp.a(${line#obj })" <<<"$objs"; then
        fail "expected ${line#obj } in zmk.map, not there"
        continue
      fi
      ;;
    '!obj '?*.c.obj)
      if grep -qxF -- "app/libapp.a(${line#!obj })" <<<"$objs"; then
        fail "expected no ${line#!obj } in zmk.map, it is there"
        continue
      fi
      ;;
    *) die "$expect: not an expectation: $line" ;;
  esac
  held=$((held + 1))
done <"$expect"

[ $((held + wrong)) -gt 0 ] || die "$expect: no expectation"
if [ "$wrong" -gt 0 ]; then
  echo "check-expect.sh: $shield: $wrong of $((held + wrong)) expectations of $expect do not hold" >&2
  exit 1
fi
echo "check-expect.sh: $shield: $held expectations hold"
