#!/usr/bin/env bash
#
# Decide whether a pull request or a push can change a check build's image, so
# that the build jobs of .github/workflows/zmk-build.yml and the consumer job
# of build.yml build only when it can. Writes `build=true` or `build=false` to
# $GITHUB_OUTPUT, with the reason in the log and the job summary.
#
#   build-scope.sh              decide, from the environment:
#                                 EVENT_NAME  github.event_name
#                                 BASE_REF    github.base_ref: the branch a
#                                             pull request goes to
#                                 REF         github.ref: the branch a push
#                                             moved
#                                 SHA         github.sha: a pull request's merge
#                                             commit, a push's newest commit
#                                 BEFORE      github.event.before: where the
#                                             branch was before a push
#   build-scope.sh unread       a filter: NUL-separated paths on stdin, those
#                               that the build does not read on stdout
#   build-scope.sh -h | --help  this header
#
# Deciding runs in a checkout that holds the commit under test and its parents
# (fetch-depth: 2): a pull request's merge commit and both its parents, a
# push's newest commit and the one before it.
#
# `false` needs proof: a pull request to main or a push to main whose every
# changed file is on the list in unread(). A file that the list lacks, another
# branch, any other event (the weekly run, a manual run), a commit that cannot
# be resolved (a push that creates the branch, or brings more commits than the
# checkout holds) and a command that fails all answer `true`: a needless build
# costs minutes, while a wrong `false` reports the required checks
# `build / Build (<board>, <shield>)` as passed for a change that nothing
# built.
#
# A push that skips says that the images are those of the commit before it, and
# nothing about whether they built. The run of the push that last changed them
# says that, and no later push cancels it: build.yml has no concurrency group.
#
# The list holds only what no step of those jobs reads. Measured on
# 2026-12-24 (t-g55r, run 51544116381): with the 102 of 194 tracked files that
# `unread` passes deleted after the checkout, each of the six images had the
# sha256 it has with them in place, at the same commits of ZMK, Zephyr and
# zmk-keyboards and the same digest of the Docker image. The consumer job's
# image had too (runs 51599079329 and 51599306559). A new entry takes the same
# measurement: on a throwaway branch, put
#   git ls-files -z | scripts/build-scope.sh unread | xargs -0 rm -f --
# after the checkout of each job, build with and without that step through
# workflow_dispatch, and compare the images' sha256.
set -uo pipefail

usage() {
  awk 'NR>1 && /^#/{sub(/^# ?/,""); print; next} NR>1{exit}' "${BASH_SOURCE[0]}"
}

# unread <path>: 0 when no step of the build job reads the file, 1 when the
# build reads it, 2 when the list does not know it. `*` in a case pattern
# crosses `/`.
unread() {
  case "$1" in
    # What the build reads, first, so that no pattern below takes one of them:
    # the targets, ZMK_CONFIG with the west manifest, the module
    # (zephyr/module.yml and what it names), the steps' scripts with the
    # expectations they compare, the workflows, and this rule.
    build.yaml | config/*) return 1 ;;
    zephyr/* | CMakeLists.txt | Kconfig | src/* | dts/*) return 1 ;;
    scripts/build-targets.sh | scripts/check-conf-taken.sh) return 1 ;;
    scripts/check-expect.sh | scripts/expect/* | scripts/build-scope.sh) return 1 ;;
    scripts/image_diff.py) return 1 ;;
    .github/workflows/build.yml | .github/workflows/zmk-build.yml) return 1 ;;

    # Documents.
    *.md | docs/* | LICENSE) return 0 ;;
    # The other workflows and the tools' settings. A workflow or an action
    # that zmk-build.yml comes to call joins the first group in the same pull
    # request.
    .github/* | .vscode/* | glyph.toml) return 0 ;;
    # The host's tool and its tests (tools-test.yml runs them), the host
    # harness (harness.yml runs it) and this script's table test.
    tools/* | scripts/harness/* | tests/build-scope.test.sh) return 0 ;;
    # The local build, by name: a new script stays the build's until it is
    # listed, and one that a step of the build job comes to call joins the
    # first group in the same pull request.
    scripts/build.sh) return 0 ;;

    *) return 2 ;;
  esac
}

case "${1:-}" in
  "") ;;
  unread)
    while IFS= read -r -d '' file; do
      if unread "$file"; then printf '%s\0' "$file"; fi
    done
    exit 0
    ;;
  -h | --help)
    usage
    exit 0
    ;;
  *)
    usage >&2
    exit 2
    ;;
esac

decide() { # decide <true|false> <reason>
  echo "build-scope: build=$1 ($2)"
  if [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then
    echo "build-scope: build=$1 ($2)" >> "$GITHUB_STEP_SUMMARY"
  fi
  if [ -n "${GITHUB_OUTPUT:-}" ]; then
    echo "build=$1" >> "$GITHUB_OUTPUT"
  fi
  exit 0
}

event="${EVENT_NAME:-}"
base_ref="${BASE_REF:-}"
ref="${REF:-}"
sha="${SHA:-}"
before="${BEFORE:-}"

case "$event" in
  pull_request)
    change="the pull request"
    # A new base starts no run of build.yml, and the checks stay on the head: a
    # skip against another branch would still pass once the pull request goes
    # to main, where its diff also holds that branch's changes (seen on
    # canon#370, 2026-12-24).
    [ "$base_ref" = main ] || decide true "only a pull request to main can skip the build, and the base is '$base_ref'"
    ;;
  push)
    change="the push"
    # build.yml runs for a push to main alone. A push to another ref comes
    # from a trigger that this rule was not written for.
    [ "$ref" = refs/heads/main ] || decide true "only a push to main can skip the build, and the ref is '$ref'"
    ;;
  *) decide true "only a pull request or a push can skip the build, and the event is '$event'" ;;
esac

# Each side is resolved to a commit before the comparison, so that the reason
# names the one that is missing.
commit() { git rev-parse --verify --quiet "$1^{commit}"; }

head="$(commit "$sha")" || decide true "cannot resolve the commit under test '$sha'"
if [ "$event" = pull_request ]; then
  # Against the merge commit's first parent, the diff is this pull request's
  # change and nothing else. A commit with one parent is not that merge.
  # BEFORE is not read: a pull request's `synchronize` event carries one too,
  # and the base is the first parent whatever it holds.
  commit "$head^2" > /dev/null || decide true "$head is not a merge commit, or its parents are not fetched"
  base="$(commit "$head^1")" || decide true "cannot resolve the first parent of $head"
else
  # From where the branch was to where it is, the diff is everything the push
  # brought. BEFORE is forty zeros when the push creates the branch (run
  # 51544116381, 2026-12-24).
  base="$(commit "$before")" || decide true "cannot resolve the commit before the push '$before'"
fi

changed="$(mktemp "${TMPDIR:-/tmp}/build-scope.XXXXXX")" || decide true "cannot create a temporary file"
trap 'rm -f "$changed"' EXIT

# -z keeps a name with special characters intact. diff-tree pairs no renames by
# default, so a moved file is listed under its old name too.
git diff-tree -r -z --name-only "$base" "$head" > "$changed" ||
  decide true "git cannot compare $base with $head"

[ -s "$changed" ] || decide true "$change changes no file"

while IFS= read -r -d '' file; do
  rc=0
  unread "$file" || rc=$?
  # %q: a name can hold a newline, and a log line that starts with `::` is a
  # command to the runner.
  case "$rc" in
    0) ;;
    1) decide true "$(printf '%q' "$file") changed, and the build reads it" ;;
    *) decide true "$(printf '%q' "$file") changed, and unread() in scripts/build-scope.sh does not list it" ;;
  esac
done < "$changed" || decide true "cannot read the list of changed files"

decide false "$change changes no file that the build reads"
