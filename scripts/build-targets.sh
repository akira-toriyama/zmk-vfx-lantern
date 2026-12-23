#!/usr/bin/env bash
#
# Print the build targets, "board<TAB>shield" per build.yaml include: entry
# (board/shield in either order, comment lines skipped). scripts/build.sh and
# the CI matrix (.github/workflows/zmk-build.yml) read build.yaml through this.
set -euo pipefail

awk '
  /^[[:space:]]*#/ { next }
  /^[[:space:]]*-[[:space:]]/ { if (b != "") print b "\t" s; b=""; s="" }
  /^[[:space:]]*(-[[:space:]]*)?board:[[:space:]]/  { t=$0; sub(/.*board:[[:space:]]*/,  "", t); b=t }
  /^[[:space:]]*(-[[:space:]]*)?shield:[[:space:]]/ { t=$0; sub(/.*shield:[[:space:]]*/, "", t); s=t }
  END { if (b != "") print b "\t" s }
' "$(dirname "${BASH_SOURCE[0]}")/../build.yaml"
