#!/usr/bin/env bash
#
# Fail when a line of a conf did not take. Kconfig only warns when a symbol's
# dependencies are unmet or another member of its choice wins, and the build
# goes on (8428682's Reviung41, its port off): every line of config/, and every
# --kconfig line of scripts/build.sh, must take, or the image is not the one
# the conf describes.
#
#   ./scripts/check-conf-taken.sh <build.log> <conf>...
#
# <build.log> is the output of a west build, the confs those whose lines must
# take. A warning about a symbol that none of them sets is not theirs: ZMK's
# and Cyboard's boards set ZMK_USB=y, which a split peripheral refuses.
#
# Exit 0 when every line took, 1 when one did not (its warning is printed), 2
# for bad usage or a file it cannot read. A symbol without a line in a conf
# never warns: scripts/check-expect.sh is for those.
set -euo pipefail

if [ $# -lt 2 ]; then
  echo "usage: check-conf-taken.sh <build.log> <conf>..." >&2
  exit 2
fi
log="$1"
shift
for f in "$log" "$@"; do
  if [ ! -r "$f" ]; then
    echo "check-conf-taken.sh: cannot read $f" >&2
    exit 2
  fi
done

# Zephyr's kconfig.py folds a warning at 100 columns, anywhere in it, and ends
# it with an empty line: unfold it before reading it.
lost="$(awk '
  function judge(  name) {
    name = msg
    if (sub(/^warning: The choice symbol /, "", name)) {
      if (name !~ /^[A-Za-z0-9_]+ \(defined at [^)]*\) was selected/) name = ""
    } else if (sub(/^warning: /, "", name)) {
      if (name !~ /^[A-Za-z0-9_]+ \(defined at [^)]*\) was assigned the value/) name = ""
    }
    sub(/ .*/, "", name)
    if (name in set) print msg
    msg = ""
  }
  FILENAME != ARGV[ARGC - 1] {
    if (/^CONFIG_[A-Za-z0-9_]+=/) {
      sub(/^CONFIG_/, "")
      sub(/=.*/, "")
      set[$0]
    }
    next
  }
  /^warning: / { judge(); msg = $0; next }
  msg != "" && NF == 0 { judge() }
  msg != "" { msg = msg " " $0 }
  END { judge() }
' "$@" "$log")"
if [ -n "$lost" ]; then
  printf '%s\n' "$lost"
  echo "check-conf-taken.sh: a line of a conf did not take (the warning above, from $log)" >&2
  exit 1
fi
