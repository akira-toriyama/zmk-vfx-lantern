#!/usr/bin/env bash
#
# Fail when a line of a conf did not take. Kconfig only warns when a symbol's
# dependencies are unmet, and the build goes on (8428682's Reviung41, its port
# off): every line of config/, and every --kconfig line of scripts/build.sh,
# must take, or the image is not the one the conf describes.
#
#   ./scripts/check-conf-taken.sh <build.log>     # the output of a west build
#
# Exit 0 when every line took, 1 when one did not (its warning is printed), 2
# when the log cannot be read. A symbol without a line in a conf never warns:
# scripts/check-expect.sh is for those.
set -euo pipefail

if [ $# -ne 1 ]; then
  echo "usage: check-conf-taken.sh <build.log>" >&2
  exit 2
fi

rc=0
grep -E '^warning: [A-Z0-9_]+ \(defined at [^)]*\) was assigned the value' -- "$1" || rc=$?
case "$rc" in
  0)
    echo "check-conf-taken.sh: a Kconfig line did not take (the warning above, from $1)" >&2
    exit 1
    ;;
  1) ;;
  *) exit 2 ;;
esac
