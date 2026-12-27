#!/usr/bin/env bash
#
# Build this repository's check images in Docker (zmkfirmware/zmk-build-arm:stable,
# the image ZMK's own CI uses) and copy them to ./firmware/: every target of
# build.yaml (both halves of the Cyboard Imprint and its dongle, from Cyboard's
# stock shields, both halves of ZMK's Corne and ZMK's Reviung41, a keyboard
# that is not a split, on the nice!nano, each plus the consumer-side lines in
# config/). They prove the module builds; they
# are not a keyboard's firmware (a consumer's keymap and roles are its own).
#
#   ./scripts/build.sh                    # every target in build.yaml
#   ./scripts/build.sh imprint_right      # one shield; its board comes from build.yaml
#   ./scripts/build.sh <board>:<shield>   # a pair that build.yaml does not list
#   ./scripts/build.sh --logging
#   ./scripts/build.sh --kconfig CONFIG_LANTERN_INTRO_STAR_WAVES=y --tag star
#   ./scripts/build.sh --update           # west update first
#   ./scripts/build.sh --clean            # delete what it made in the workspace and exit
#
# Options:
#   --logging         USB CDC logging: ZMK's zmk-usb-logging snippet, which gives
#                     every board a port of its own to log to, a 4 KiB CDC ring
#                     buffer that holds the boot log until the host opens the
#                     port (ZMK's 1 KiB default keeps about 1 KB of it), and ZMK
#                     at INFO level (CONFIG_ZMK_LOGGING_MINIMAL=y; this module's
#                     own lines are INFO either way). For ZMK's DEBUG add
#                     --kconfig CONFIG_ZMK_LOGGING_MINIMAL=n.
#   --kconfig CONFIG_NAME=VALUE
#                     one more Kconfig line, merged after the logging lines.
#                     Repeatable; the images carry -kconfig.
#   --tag <name>      appended to the build directory and the image name.
#   --update          west update before building: moves zmk@main and
#                     zmk-keyboards@zephyr-4.1 with their modules.
#   --clean           delete ws/, module/, kconfig/ and output/ of the workspace
#                     and exit; anything else in it stays.
#
# Images: firmware/<shield>[-logging][-kconfig][-<tag>].uf2 (git-ignored),
# copied once every target of the run has built and passed its checks. The run
# ends with one line per image (sha256 prefix, FLASH and RAM use) and the
# revisions it built from.
#
# Checks, the ones CI makes: every line of the confs took
# (scripts/check-conf-taken.sh), and the image of a build.yaml target is the one
# scripts/expect/ describes (scripts/check-expect.sh; not with --logging or
# --kconfig, whose images differ from it).
#
# Turns: one local build at a time on this host, zmk-vfx-beacon's build.sh and
# akira-toriyama/canon's build-zmk.sh included and whatever their ZMK_WS
# (~/.cache/zmk-docker-build.lock). A run that finds another one building says
# which on stderr, waits for it to end and then reads its inputs anew.
#
# Workspace under $ZMK_WS, an absolute path outside this repository (default
# ~/.cache/zmk-vfx-lantern), one for every checkout (.lock: a run stops at once
# while a --clean uses it), kept between runs so that west update runs once per
# config/west.yml:
#   ws/       west topdir: ws/config (a copy of this repository's config/),
#             .west/ (.west/lantern-updated: the config/west.yml of the last
#             west update that ended well), zmk/, zephyr/, zmk-keyboards/,
#             modules/, and build/<image name>/ with build.log,
#             zephyr/.config, zephyr/zephyr.dts and zephyr/zmk.map
#   module/   this repository's working tree without what its .gitignore files
#             name, the Zephyr module root
#   kconfig/  this run's logging.conf (--logging) and extra.conf (--kconfig)
#   output/   the images of the last run and the revisions of its projects,
#             emptied at its start
# The topdir stays outside the module root on purpose (config/west.yml). CI runs
# the same west build (.github/workflows/zmk-build.yml); keep the arguments they
# share identical.
#
# Environment: ZMK_WS (workspace), ZMK_IMAGE (build image).
set -euo pipefail

ARGV=("$@")
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$REPO"

WS="${ZMK_WS:-$HOME/.cache/zmk-vfx-lantern}"
IMAGE="${ZMK_IMAGE:-zmkfirmware/zmk-build-arm:stable}"
TOP="$WS/ws"
MOD="$WS/module"
# The workspace's directories in the order --clean deletes them: ws/, the slow
# one, while module/ is still there, so that check_ws knows an interrupted one.
WS_DIRS=(kconfig output ws module)
CLEAN=0
FORCE_UPDATE=0
LOGGING=0
TAG=""
KCONFIG=()
SHIELDS=()

# Under CONFIG_ZMK_USB_LOGGING ZMK defaults to a 1 KiB CDC ring and ZMK at DEBUG
# (zmk app/Kconfig). With 4 KiB a port opened 70 s after boot still returned the
# whole boot log (zmk-vfx-beacon, hardware 2026-09-29). The ring is allocated twice
# (RX and TX, Zephyr cdc_acm.c), so 6 KiB more RAM for each port of the image.
LOGGING_CONF=(
  CONFIG_USB_CDC_ACM_RINGBUF_SIZE=4096
  CONFIG_ZMK_LOGGING_MINIMAL=y
)

die() {
  local rc=$1
  shift
  echo "build.sh: $*" >&2
  exit "$rc"
}

# Whether directory $1 is $2 or lies below it. -ef compares the directories
# themselves, so a symbolic link or another spelling of a path hides nothing.
within() {
  local dir
  dir="$(cd "$1" 2>/dev/null && pwd -P)" || return 1
  until [ "$dir" -ef "$2" ]; do
    if [ "$dir" = / ]; then return 1; fi
    dir="$(dirname "$dir")"
  done
}

ws_has_dirs() {
  local d
  for d in "${WS_DIRS[@]}"; do
    if [ -e "$WS/$d" ]; then return 0; fi
  done
  return 1
}

# A run and --clean both delete in $WS, and ZMK_WS may name any directory. A
# relative one would be read from the repository root (the cd above), and a
# workspace in the repository would be copied into its own module/ and put
# west's clones in the module root.
check_ws() {
  local dir="$WS" d
  case "$WS" in /*) ;; *) die 2 "ZMK_WS takes an absolute path" ;; esac
  case "$WS/" in */./* | */../*) die 2 "ZMK_WS takes a path without . or .. in it" ;; esac
  while [ ! -d "$dir" ]; do dir="$(dirname "$dir")"; done
  if within "$dir" "$REPO"; then die 2 "ZMK_WS lies inside this repository: the workspace stays outside it"; fi
  for d in "${WS_DIRS[@]}"; do
    if within "$REPO" "$WS/$d"; then die 2 "this repository lies inside the workspace's $d/, which a run rewrites: set another ZMK_WS"; fi
  done
  if ws_has_dirs && { [ ! -d "$WS/ws" ] || [ ! -d "$WS/module" ]; }; then
    die 2 "$WS holds one of ${WS_DIRS[*]} but not both ws and module: no workspace of this script, which deletes those. Move them away or set another ZMK_WS"
  fi
}

# One run at a time on the workspace, whichever checkout it is started from: a
# second run would put its own tree into the first one's images. The lock is on
# the descriptor, so it is held while this script or its docker client is alive.
lock_workspace() {
  local rc=0
  if ! mkdir -p "$WS" 2>/dev/null || ! exec 9>>"$WS/.lock"; then die 1 "cannot write $WS"; fi
  if command -v lockf >/dev/null; then
    lockf -s -t 0 9 || rc=$?
    if [ "$rc" -eq 75 ]; then die 1 "another build.sh uses $WS"; fi
  else
    flock -n 9 || rc=$?
    if [ "$rc" -eq 1 ]; then die 1 "another build.sh uses $WS"; fi
  fi
  [ "$rc" -eq 0 ] || die 1 "cannot lock $WS/.lock"
}

# Only what this script made: $ZMK_WS may be a directory with other things in
# it, and the default one holds the harness's outputs (scripts/harness/run.sh).
clean_workspace() {
  local d
  if ! ws_has_dirs; then
    echo "no workspace at $WS"
    return
  fi
  lock_workspace
  echo "removing ${WS_DIRS[*]} in the workspace $WS"
  # On Linux the container's files belong to root, and only a container (or
  # sudo) can delete them. The first directory that stays ends the loop, so that
  # module/ goes last here too. --init as in the build below: Ctrl-C stops the
  # container, which would else go on deleting after the lock is gone.
  for d in "${WS_DIRS[@]}"; do
    if ! rm -rf "${WS:?}/$d" 2>/dev/null; then
      docker run --rm --init -v "$WS:/workspace" -w /workspace "$IMAGE" rm -rf "${WS_DIRS[@]}" ||
        die 1 "cannot delete ${WS_DIRS[*]} in $WS (on Linux root owns the container's files: use sudo)"
      break
    fi
  done
  # .lock stays: a run that has opened a deleted one locks it beside the next
  # run, which makes and locks its own.
}

# One local build at a time on this host: zmk-vfx-beacon's build.sh and
# build-zmk.sh of akira-toriyama/canon, a keyboard configuration that uses both
# modules, lock the same file, so its path changes in the three together. The
# lock is on the descriptor: a killed run gives up its turn by itself, once its
# docker client has ended too. A host where the file cannot be locked builds
# without turns.
TURN="${HOME:-}/.cache/zmk-docker-build.lock"
take_turn() {
  local rc ahead shown="" waited=0
  if [ -n "${ZMK_BUILD_HAS_TURN:-}" ]; then
    unset ZMK_BUILD_HAS_TURN
    return
  fi
  if ! mkdir -p "${TURN%/*}" 2>/dev/null || ! { exec 8>>"$TURN"; } 2>/dev/null; then
    echo "build.sh: cannot write $TURN: not waiting for other builds" >&2
    return
  fi
  while :; do
    rc=0
    if command -v lockf >/dev/null; then lockf -s -t 2 8 || rc=$?; else flock -E 75 -w 2 8 || rc=$?; fi
    [ "$rc" -eq 75 ] || break
    waited=1
    # Read each time: the turn can go to another run that waits.
    ahead="$(cat "$TURN")"
    if [ "$ahead" != "$shown" ]; then echo "build.sh: waiting for the build of $ahead" >&2; fi
    shown="$ahead"
  done
  if [ "$rc" -ne 0 ]; then
    echo "build.sh: cannot lock $TURN: not waiting for other builds" >&2
    return
  fi
  echo "$REPO (pid $$, since $(date +%H:%M:%S))" >"$TURN"
  # build.yaml was read before the wait: start over, with the lock on the
  # descriptor.
  if [ "$waited" -eq 1 ]; then
    ZMK_BUILD_HAS_TURN=1 exec "$REPO/scripts/build.sh" ${ARGV[@]+"${ARGV[@]}"}
  fi
}

while [ $# -gt 0 ]; do
  arg="$1"
  shift
  case "$arg" in
    --clean) CLEAN=1 ;;
    --update) FORCE_UPDATE=1 ;;
    --logging) LOGGING=1 ;;
    --kconfig | --tag)
      if [ $# -eq 0 ] || [ -z "$1" ]; then die 2 "$arg needs a value"; fi
      case "$arg" in
        --kconfig) KCONFIG+=("$1") ;;
        --tag) TAG="$1" ;;
      esac
      shift
      ;;
    -h | --help)
      awk 'NR>1 && /^#/{sub(/^# ?/,""); print; next} NR>1{exit}' "${BASH_SOURCE[0]}"
      exit 0
      ;;
    -*) die 2 "unknown option $arg (see --help)" ;;
    *:*)
      case "$arg" in
        :* | *: | *[!A-Za-z0-9_/:-]* | *:*:* | *:*/*) die 2 "a <board>:<shield> argument needs both parts, letters, digits, '_' and '-', with '/' in the board only: $arg" ;;
      esac
      SHIELDS+=("$arg")
      ;;
    *[!A-Za-z0-9_-]*) die 2 "not a shield name: $arg" ;;
    *) SHIELDS+=("$arg") ;;
  esac
done

check_ws
if [ "$CLEAN" -eq 1 ]; then
  clean_workspace
  exit 0
fi

for kv in ${KCONFIG[@]+"${KCONFIG[@]}"}; do
  case "$kv" in
    *$'\n'*) die 2 "--kconfig takes one line" ;;
    CONFIG_?*=?*) ;;
    *) die 2 "--kconfig takes CONFIG_NAME=VALUE, not $kv" ;;
  esac
  case "${kv%%=*}" in *[!A-Za-z0-9_]*) die 2 "--kconfig: not a Kconfig symbol: ${kv%%=*}" ;; esac
done
case "$TAG" in *[!A-Za-z0-9._-]*) die 2 "--tag takes letters, digits, '.', '_' and '-'" ;; esac

TARGETS=()
if [ ${#SHIELDS[@]} -eq 0 ]; then
  while IFS= read -r line; do TARGETS+=("$line"); done < <(./scripts/build-targets.sh)
else
  for arg in "${SHIELDS[@]}"; do
    if [[ "$arg" == *:* ]]; then
      TARGETS+=("${arg%%:*}	${arg##*:}")
      continue
    fi
    board=""
    while IFS="$(printf '\t')" read -r b s; do
      if [ "$s" = "$arg" ]; then board="$b"; break; fi
    done < <(./scripts/build-targets.sh)
    [ -n "$board" ] || die 1 "$arg is not a shield in build.yaml (pass <board>:<shield> to build it anyway)"
    TARGETS+=("$board	$arg")
  done
fi
[ ${#TARGETS[@]} -gt 0 ] || die 1 "no build targets (check build.yaml)"
# The container empties build/<shield>$SUFFIX before each build, and without a
# shield that is build/ itself, with every other build in it. It also splits the
# targets at blanks, so an item with two shields, quotes or a comment after a
# value names others than it says. The arguments passed their own check above.
for row in "${TARGETS[@]}"; do
  case "${row##*	}" in
    "") die 1 "build.yaml: the item with board ${row%%	*} has no shield" ;;
    *[!A-Za-z0-9_-]*) die 1 "build.yaml: the item with board ${row%%	*} needs one shield, unquoted and with nothing after it" ;;
  esac
  case "${row%%	*}" in
    *[!A-Za-z0-9_/@.-]*) die 1 "build.yaml: the item with shield ${row##*	} needs one board, unquoted and with nothing after it" ;;
  esac
done
# The images are named by the shield alone (below).
twice="$(printf '%s\n' "${TARGETS[@]}" | sort -u | cut -f2 | sort | uniq -d)"
[ -z "$twice" ] || die 2 "two boards for the shield ${twice%%$'\n'*}: run them one at a time with --tag"

# The one place that names the images: <shield>$SUFFIX is the build directory
# and the image, in the container and here. Kconfig fragments merge in list
# order after the shield conf and config/<shield>.conf, and -DCONFIG_* would
# merge after every fragment: --logging is a fragment so that --kconfig can
# still override it. Container paths: $WS is /workspace there.
SUFFIX=""
FRAGMENTS=()
# The snippet, not CONFIG_ZMK_USB_LOGGING=y alone: the line needs a CDC ACM node
# chosen as the console, which only the Imprint Dongle's board has.
LOG_SNIPPET=""
if [ "$LOGGING" -eq 1 ]; then
  LOG_SNIPPET=zmk-usb-logging
  SUFFIX="$SUFFIX-logging"
  FRAGMENTS+=(/workspace/kconfig/logging.conf)
fi
if [ ${#KCONFIG[@]} -gt 0 ]; then
  SUFFIX="$SUFFIX-kconfig"
  FRAGMENTS+=(/workspace/kconfig/extra.conf)
fi
if [ -n "$TAG" ]; then SUFFIX="$SUFFIX-$TAG"; fi
FRAGMENT_LIST=""
if [ ${#FRAGMENTS[@]} -gt 0 ]; then FRAGMENT_LIST="$(IFS=';' && echo "${FRAGMENTS[*]}")"; fi

for cmd in docker rsync; do
  command -v "$cmd" >/dev/null || die 1 "$cmd is not installed (or not in PATH)"
done
if ! docker info >/dev/null 2>&1; then
  hint=""
  if [ "$(uname)" = Darwin ]; then hint=" Start it: open -a Docker"; fi
  die 1 "the Docker daemon does not answer (docker info says why).$hint"
fi

take_turn
lock_workspace

# Taken with the snapshot below, not after the build: a commit or an edit
# during a long build must not name a tree the image was not built from.
lantern_rev="$(git -C "$REPO" describe --always --dirty 2>/dev/null || true)"
mkdir -p "$TOP/config" "$MOD"
# `/.git` without a trailing slash: in a git worktree .git is a file. What the
# .gitignore files name is no module source (the images, .claude/);
# --delete-excluded also drops the copies of it that --delete alone keeps.
# config/ comes from the copy, which has been through that filter.
rsync -a --delete --delete-excluded --exclude '/.git' --filter ':- .gitignore' "$REPO"/ "$MOD"/
rsync -a --delete "$MOD"/config/ "$TOP"/config/

rm -rf "$WS/kconfig"
if [ "$LOGGING" -eq 1 ]; then
  mkdir -p "$WS/kconfig"
  printf '%s\n' "${LOGGING_CONF[@]}" >"$WS/kconfig/logging.conf"
fi
if [ ${#KCONFIG[@]} -gt 0 ]; then
  mkdir -p "$WS/kconfig"
  printf '%s\n' "${KCONFIG[@]}" >"$WS/kconfig/extra.conf"
fi

# The directories alone do not say that an update ended: west fetches zmk first,
# for its manifest, and the rest after it.
NEED_UPDATE=0
if [ "$FORCE_UPDATE" -eq 1 ] || ! cmp -s "$TOP/config/west.yml" "$TOP/.west/lantern-updated"; then
  NEED_UPDATE=1
fi

TARGET_LIST=""
for row in "${TARGETS[@]}"; do TARGET_LIST+="${row%%	*}:${row##*	} "; done

echo "workspace   : $WS"
echo "image       : $IMAGE"
echo "west update : $([ "$NEED_UPDATE" -eq 1 ] && echo yes || echo 'no (cached; --update forces it)')"
if [ "$LOGGING" -eq 1 ]; then echo "logging     : snippet $LOG_SNIPPET, ${LOGGING_CONF[*]}"; fi
if [ ${#KCONFIG[@]} -gt 0 ]; then echo "kconfig     : ${KCONFIG[*]}"; fi
echo "targets     :"
for row in "${TARGETS[@]}"; do echo "  ${row%%	*} / ${row##*	} -> firmware/${row##*	}$SUFFIX.uf2"; done

# --init and the process group: without them bash, as process 1, ignores Ctrl-C,
# and a third one ends the docker client (and the lock) but not the container.
docker run --rm \
  --init -e TINI_KILL_PROCESS_GROUP=1 \
  -v "$WS:/workspace" \
  -w /workspace/ws \
  -e ZEPHYR_BASE=/workspace/ws/zephyr \
  -e NEED_UPDATE="$NEED_UPDATE" \
  -e TARGETS="$TARGET_LIST" \
  -e SUFFIX="$SUFFIX" \
  -e FRAGMENTS="$FRAGMENT_LIST" \
  -e LOG_SNIPPET="$LOG_SNIPPET" \
  "$IMAGE" bash -c '
set -euo pipefail
git config --global --add safe.directory "*"
if [ "$NEED_UPDATE" -eq 1 ]; then
  echo "=== west init/update ==="
  rm -f .west/lantern-updated
  [ -d .west ] || west init -l config
  west update
  cp config/west.yml .west/lantern-updated
fi
west zephyr-export
rm -rf /workspace/output
mkdir -p /workspace/output
# FRAGMENTS, not EXTRA_CONF_FILE, by name: Zephyr also reads that one from the
# environment (zephyr_get()).
EXTRA=()
if [ -n "$FRAGMENTS" ]; then EXTRA+=("-DEXTRA_CONF_FILE=$FRAGMENTS"); fi
WITH=()
if [ -n "$LOG_SNIPPET" ]; then WITH+=(-S "$LOG_SNIPPET"); fi
SCRIPTS=/workspace/module/scripts
LISTED="$("$SCRIPTS/build-targets.sh")"
for t in $TARGETS; do
  BOARD="${t%%:*}"; SH="${t##*:}"; DIR="build/$SH$SUFFIX"
  echo "=== BUILD $BOARD / $SH$SUFFIX ==="
  # Emptied first: the pristine step (-p) of an existing build would delete
  # build.log under tee. An empty directory is no build to clean.
  rm -rf "$DIR"
  mkdir -p "$DIR"
  west build -p -s zmk/app -d "$DIR" -b "$BOARD" "${WITH[@]}" -- \
    -DSHIELD="$SH" -DZMK_CONFIG=/workspace/ws/config -DZMK_EXTRA_MODULES=/workspace/module \
    "${EXTRA[@]}" 2>&1 | tee "$DIR/build.log"
  "$SCRIPTS/check-conf-taken.sh" "$DIR/build.log" config/*.conf ${FRAGMENTS//;/ }
  # FRAGMENTS holds what --logging and --kconfig add. A <board>:<shield> that
  # build.yaml does not list has no expectations.
  if [ -z "$FRAGMENTS" ] && grep -qxF "$(printf "%s\t%s" "$BOARD" "$SH")" <<<"$LISTED"; then
    "$SCRIPTS/check-expect.sh" "$SH" "$DIR"
  fi
  cp "$DIR/zephyr/zmk.uf2" "/workspace/output/$SH$SUFFIX.uf2"
done
# Read here: on Linux root owns the clones, and git on the host refuses them.
for p in zmk zmk-keyboards; do git -C "$p" log -1 --format="$p %h %cs"; done >/workspace/output/revisions
'

mkdir -p "$REPO/firmware"
for row in "${TARGETS[@]}"; do
  name="${row##*	}$SUFFIX"
  cp "$WS/output/$name.uf2" "$REPO/firmware/$name.uf2"
done

# FLASH and RAM from the linker's memory table in build.log; left out rather
# than failing the run when the table is missing.
echo
echo "images:"
for row in "${TARGETS[@]}"; do
  name="${row##*	}$SUFFIX"
  # shasum comes with a full perl, which a Linux may lack.
  sha="$({ shasum -a 256 2>/dev/null || sha256sum; } <"$REPO/firmware/$name.uf2" | cut -c1-12)"
  mem="$(awk '
    $1 == "FLASH:" { f = "FLASH " $2 " " $3 " / " $4 " " $5 " " $6 }
    $1 == "RAM:"   { r = "RAM " $2 " " $3 " / " $4 " " $5 " " $6 }
    END { print f (f != "" && r != "" ? "  " : "") r }
  ' "$TOP/build/$name/build.log" 2>/dev/null || true)"
  echo "  firmware/$name.uf2  $sha  $mem"
done
echo "revisions: $(paste -sd, "$WS/output/revisions" | sed 's/,/, /g'), zmk-vfx-lantern ${lantern_rev:-?}"
