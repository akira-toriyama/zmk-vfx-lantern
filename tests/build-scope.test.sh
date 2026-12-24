#!/usr/bin/env bash
# Table-test scripts/build-scope.sh, which decides whether the build jobs of a
# pull request or a push build. A wrong `false` is silent: the jobs pass
# without a build, and they are the required checks. So the table holds every
# way to a `false` next to the smallest change that must turn it into a `true`.
#
# Each case is a throwaway git repository with the commits GitHub would hand
# the workflow: a merge commit for a pull request, and for a push its commits
# with the one the branch was at before. Runs the REAL script;
# .github/workflows/build-scope-test.yml invokes this. Needs git only.
set -uo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
root="$(dirname "$here")"
script="$root/scripts/build-scope.sh"
fails=0

[ -f "$script" ] || { echo "FAIL - $script is missing"; exit 1; }

# zmk-build.yml runs the script directly, so a missing exec bit is a
# "Permission denied" that the cases below, run through `bash`, cannot see.
if [ -x "$script" ]; then
  echo "ok   - the script is executable"
else
  echo "FAIL - the script is not executable, and zmk-build.yml runs it directly"
  fails=$((fails + 1))
fi

work="$(mktemp -d "${TMPDIR:-/tmp}/build-scope-test.XXXXXX")" || exit 1
trap 'rm -rf "$work"' EXIT
# The runner sets these for the job that runs this table.
unset GITHUB_OUTPUT GITHUB_STEP_SUMMARY
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1

n=0
dir=""
g() { git -C "$dir" "$@"; }

put() { # put <path> [<line>]
  mkdir -p "$dir/$(dirname "$1")"
  printf '%s\n' "${2:-changed}" >> "$dir/$1"
}

commit() { g add -A && g commit -q --allow-empty -m "$1"; }

# The repository every case starts from: one file of each kind that the rule
# tells apart. Only the names matter, the script reads no file's content.
dir="$work/template"
mkdir -p "$dir"
g init -q -b main
g config user.name test
g config user.email test@example.invalid
for f in build.yaml config/west.yml config/imprint.conf config/imprint.overlay \
  zephyr/module.yml CMakeLists.txt Kconfig \
  src/keys.c src/effects/disc.c dts/bindings/lantern,keys.yaml \
  scripts/build-targets.sh scripts/check-conf-taken.sh scripts/check-expect.sh \
  scripts/expect/imprint_left.txt scripts/image_diff.py scripts/build-scope.sh \
  scripts/build.sh scripts/harness/run.sh scripts/harness/policy.c \
  tools/lantern_port.py tools/test_lantern_port.py \
  .github/workflows/build.yml .github/workflows/zmk-build.yml \
  .github/workflows/release.yml .github/dependabot.yml \
  tests/build-scope.test.sh \
  .vscode/settings.json .gitignore CLAUDE.md README.md LICENSE glyph.toml \
  docs/commit-convention.md docs/plain.md; do
  put "$f" 'first'
done
commit base

package() {
  n=$((n + 1))
  dir="$work/$n"
  cp -R "$work/template" "$dir"
}

# expect <name> <true|false> <reason, a fixed string> — runs the script with the
# EVENT_NAME, BASE_REF, REF, SHA and BEFORE in `event`, `base_ref`, `ref`, `sha`
# and `before`. The reason must be in the log and in the job summary.
expect() {
  local name="$1" want="$2" why="$3" out rc=0 got
  : > "$work/output"
  : > "$work/summary"
  out="$(cd "$dir" && EVENT_NAME="$event" BASE_REF="$base_ref" REF="$ref" SHA="$sha" BEFORE="$before" \
    GITHUB_OUTPUT="$work/output" GITHUB_STEP_SUMMARY="$work/summary" bash "$script" 2>&1)" || rc=$?
  got="$(cat "$work/output")"
  if [ "$rc" -eq 0 ] && [ "$got" = "build=$want" ] && grep -qF -e "$why" <<< "$out" &&
    grep -qF -e "build=$want" "$work/summary" && grep -qF -e "$why" "$work/summary"; then
    echo "ok   - $name"
  else
    echo "FAIL - $name (want build=$want because \"$why\")"
    echo "       rc=$rc output: $got"
    echo "       log: $out"
    echo "       summary: $(cat "$work/summary")"
    fails=$((fails + 1))
  fi
}

# start a pull request; its commits go on the branch `pr`
open_pr() { package; g switch -q -c pr; }

# merge it the way GitHub builds github.sha: base first, head second
merged() {
  g switch -q main
  g merge -q --no-ff -m merge pr
  event=pull_request base_ref=main ref=refs/pull/1/merge sha="$(g rev-parse HEAD)" before=""
}

# pr <name> <want> <reason> <path>... — a pull request that changes the paths
pr() {
  local name="$1" want="$2" why="$3" f
  shift 3
  open_pr
  for f in "$@"; do put "$f"; done
  commit change
  merged
  expect "pull request: $name" "$want" "$why"
}

none="the pull request changes no file that the build reads"
reads="changed, and the build reads it"
unlisted="changed, and unread() in scripts/build-scope.sh does not list it"

# --- pull_request: what may be skipped, and its nearest neighbour ------------
pr "CLAUDE.md alone skips" false "$none" CLAUDE.md
pr "a document under docs/ skips" false "$none" docs/plain.md
pr "a new document skips" false "$none" docs/new.md
pr "a document under config/ builds" true "config/NOTES.md $reads" config/NOTES.md
pr "a document under src/ builds" true "src/NOTES.md $reads" src/NOTES.md
pr "a document beside the expectations builds" true "scripts/expect/README.md $reads" scripts/expect/README.md
pr "a conf builds" true "config/imprint.conf $reads" config/imprint.conf
pr "an overlay builds" true "config/imprint.overlay $reads" config/imprint.overlay
pr "the west manifest builds" true "config/west.yml $reads" config/west.yml
pr "a new file below config/ builds" true "config/new.dtsi $reads" config/new.dtsi
pr "build.yaml builds" true "build.yaml $reads" build.yaml
pr "a source builds" true "src/keys.c $reads" src/keys.c
pr "an effect's source builds" true "src/effects/disc.c $reads" src/effects/disc.c
pr "a new source builds" true "src/effects/new.c $reads" src/effects/new.c
pr "a binding builds" true 'dts/bindings/lantern\,keys.yaml '"$reads" dts/bindings/lantern,keys.yaml
pr "the module's manifest builds" true "zephyr/module.yml $reads" zephyr/module.yml
pr "CMakeLists.txt builds" true "CMakeLists.txt $reads" CMakeLists.txt
pr "Kconfig builds" true "Kconfig $reads" Kconfig
pr "a document beside a source builds" true "src/keys.c $reads" CLAUDE.md src/keys.c
pr "LICENSE and glyph.toml skip" false "$none" LICENSE glyph.toml
pr "a LICENSE below the root builds" true "vendor/LICENSE $unlisted" vendor/LICENSE
pr "a file of no known kind builds" true ".gitignore $unlisted" .gitignore
pr "a new file at the root builds" true "west.yml $unlisted" west.yml
pr "a new directory builds" true "boards/shields/new/new.overlay $unlisted" boards/shields/new/new.overlay
pr "a devicetree include directory builds" true "include/dt-bindings/lantern.h $unlisted" include/dt-bindings/lantern.h
pr "the host's tool and its tests skip" false "$none" tools/lantern_port.py tools/test_lantern_port.py
pr "the host harness skips" false "$none" scripts/harness/run.sh scripts/harness/policy.c
pr "the editor's settings skip" false "$none" .vscode/settings.json
pr "another test directory builds" true "tests/other/prj.conf $unlisted" tests/other/prj.conf

# --- pull_request: workflows and scripts -------------------------------------
pr "a workflow that is not the build's skips" false "$none" .github/workflows/release.yml
pr "a new workflow and the other files of .github/ skip" false "$none" .github/workflows/new.yml .github/dependabot.yml
pr "build.yml builds" true ".github/workflows/build.yml $reads" .github/workflows/build.yml
pr "zmk-build.yml builds" true ".github/workflows/zmk-build.yml $reads" .github/workflows/zmk-build.yml
pr "the rule itself builds" true "scripts/build-scope.sh $reads" scripts/build-scope.sh
pr "the rule's table test skips" false "$none" tests/build-scope.test.sh
pr "build-targets.sh builds" true "scripts/build-targets.sh $reads" scripts/build-targets.sh
pr "check-conf-taken.sh builds" true "scripts/check-conf-taken.sh $reads" scripts/check-conf-taken.sh
pr "check-expect.sh builds" true "scripts/check-expect.sh $reads" scripts/check-expect.sh
pr "image_diff.py builds" true "scripts/image_diff.py $reads" scripts/image_diff.py
pr "an expectation builds" true "scripts/expect/imprint_left.txt $reads" scripts/expect/imprint_left.txt
pr "a new target's expectation builds" true "scripts/expect/new.txt $reads" scripts/expect/new.txt
pr "the local build skips" false "$none" scripts/build.sh
pr "a script that the list does not know builds" true "scripts/new.sh $unlisted" scripts/new.sh
pr "a script beside the local build builds when the list does not know it" true "scripts/build-new.sh $unlisted" scripts/build.sh scripts/build-new.sh

# --- pull_request: removals, moves and names ---------------------------------
open_pr
g rm -q config/imprint.conf
commit "remove a conf"
merged
expect "pull request: the removal of a conf builds" true "config/imprint.conf $reads"

open_pr
g rm -q docs/plain.md
commit "remove a document"
merged
expect "pull request: the removal of a document skips" false "$none"

open_pr
g mv src/keys.c docs/keys.md
commit "move a source"
merged
expect "pull request: a source moved to docs/ builds" true "src/keys.c $reads"

open_pr
g mv docs/plain.md config/plain.md
commit "move a document"
merged
expect "pull request: a document moved into config/ builds" true "config/plain.md $reads"

open_pr
put "docs/用語 集.md"
commit "a name with a space and Japanese"
merged
expect "pull request: a name with a space and Japanese skips" false "$none"

open_pr
put $'a\n::error::b.toml'
commit "a name that would be a runner command"
merged
expect "pull request: a newline in a name does not start a log line" true "\$'a\\n::error::b.toml' changed"

# --- pull_request: which commits are compared --------------------------------
open_pr
put CLAUDE.md
commit change
g switch -q main
put src/keys.c
commit "the base moves on"
merged
expect "pull request: a source the base changed meanwhile does not count" false "$none"

open_pr
put src/keys.c
commit "source first"
put CLAUDE.md
commit "document last"
merged
expect "pull request: a source in an earlier commit counts" true "src/keys.c $reads"

# A pull request's `synchronize` event carries a `before` too. Here it is the
# pull request's first commit: from there to the merge commit the diff is the
# document alone, so a rule that took it for the base would skip.
open_pr
put src/keys.c
commit "source first"
synced="$(g rev-parse HEAD)"
put CLAUDE.md
commit "document last"
merged
before="$synced"
expect "pull request: a BEFORE is not the base" true "src/keys.c $reads"

open_pr
put src/keys.c
commit "change a source"
g revert --no-edit HEAD > /dev/null
put CLAUDE.md
commit "document last"
merged
expect "pull request: a source changed and changed back does not count" false "$none"

open_pr
commit "empty"
merged
expect "pull request: one that changes nothing builds" true "the pull request changes no file"

open_pr
put CLAUDE.md
commit change
event=pull_request base_ref=main ref=refs/pull/1/merge sha="$(g rev-parse HEAD)" before=""
expect "pull request: a commit that is not the merge builds" true "is not a merge commit"

pr "the control for the cases below skips" false "$none" CLAUDE.md
base_ref=wo/other
expect "pull request: one to another branch builds" true "only a pull request to main can skip the build, and the base is 'wo/other'"
# REF is a push's branch, and no base.
base_ref="" ref=refs/heads/main
expect "pull request: one with no base named builds" true "only a pull request to main can skip the build, and the base is ''"
base_ref=main ref=refs/pull/1/merge
full="$dir" good="$sha"
git clone -q --depth 1 "file://$full" "$work/shallow"
dir="$work/shallow"
expect "pull request: a checkout without the parents builds" true "is not a merge commit, or its parents are not fetched"
git clone -q --depth 2 "file://$full" "$work/depth2"
dir="$work/depth2"
expect "pull request: a checkout of depth 2 holds what the rule compares" false "$none"
dir="$full" sha=""
expect "pull request: an empty SHA builds" true "cannot resolve the commit under test ''"
sha=1111111111111111111111111111111111111111
expect "pull request: a SHA that is not in the checkout builds" true "cannot resolve the commit under test"
mkdir -p "$work/empty"
dir="$work/empty" sha="$good"
expect "outside a repository builds" true "cannot resolve the commit under test"

# A git whose one subcommand fails, and a mktemp whose file cannot be read back,
# in front of the real ones.
real_git="$(command -v git)" real_mktemp="$(command -v mktemp)"
mkdir -p "$work/bin"
cat > "$work/bin/git" << STUB
#!/usr/bin/env bash
if [ "\$1" = "\${GIT_FAILS:-}" ]; then echo "fatal: stub" >&2; exit 128; fi
exec "$real_git" "\$@"
STUB
cat > "$work/bin/mktemp" << STUB
#!/usr/bin/env bash
file="\$("$real_mktemp" "\$@")" && chmod "\${MKTEMP_MODE:-600}" "\$file" && echo "\$file"
STUB
chmod +x "$work/bin/git" "$work/bin/mktemp"
dir="$full" sha="$good"
path="$PATH"
export PATH="$work/bin:$path"
expect "the stubs alone change nothing" false "$none"
export GIT_FAILS=diff-tree
expect "a diff that git cannot read builds" true "git cannot compare"
export GIT_FAILS=rev-parse
expect "a git that cannot resolve a commit builds" true "cannot resolve the commit under test"
unset GIT_FAILS
export MKTEMP_MODE=200
expect "a list of changed files that cannot be read back builds" true "cannot read the list of changed files"
unset MKTEMP_MODE
export PATH="$path"

# --- push: what may be skipped, and its nearest neighbour --------------------
# start a push: BEFORE is where the branch is now
open_push() { package; before="$(g rev-parse HEAD)"; }

# the commits since open_push are the push, to main
pushed() { event=push base_ref="" ref=refs/heads/main sha="$(g rev-parse HEAD)"; }

# push <name> <want> <reason> <path>... — a push of one commit that changes the paths
push() {
  local name="$1" want="$2" why="$3" f
  shift 3
  open_push
  for f in "$@"; do put "$f"; done
  commit change
  pushed
  expect "push: $name" "$want" "$why"
}

none_push="the push changes no file that the build reads"

push "CLAUDE.md alone skips" false "$none_push" CLAUDE.md
push "a source builds" true "src/keys.c $reads" src/keys.c
push "a document beside a source builds" true "src/keys.c $reads" CLAUDE.md src/keys.c
push "a workflow that is not the build's skips" false "$none_push" .github/workflows/release.yml
push "zmk-build.yml builds" true ".github/workflows/zmk-build.yml $reads" .github/workflows/zmk-build.yml
push "the host harness skips" false "$none_push" scripts/harness/run.sh
push "a file of no known kind builds" true ".gitignore $unlisted" .gitignore

# --- push: which commits are compared ----------------------------------------
# A pull request merged with a merge commit: BEFORE is its first parent.
open_push
g switch -q -c pr
put CLAUDE.md
commit "one document"
put docs/plain.md
commit "another"
g switch -q main
g merge -q --no-ff -m merge pr
pushed
expect "push: a merge commit of documents skips" false "$none_push"

open_push
g switch -q -c pr
put src/keys.c
commit "source first"
put CLAUDE.md
commit "document last"
g switch -q main
g merge -q --no-ff -m merge pr
pushed
expect "push: a merge commit with a source in an earlier commit builds" true "src/keys.c $reads"

open_push
put src/keys.c
commit "source first"
put CLAUDE.md
commit "document last"
pushed
expect "push: a source in an earlier commit of the push counts" true "src/keys.c $reads"

package
put src/keys.c
commit "the push before"
before="$(g rev-parse HEAD)"
put CLAUDE.md
commit "document"
pushed
expect "push: a source that the push before changed does not count" false "$none_push"

open_push
put src/keys.c
commit "change a source"
g revert --no-edit HEAD > /dev/null
put CLAUDE.md
commit "document last"
pushed
expect "push: a source changed and changed back does not count" false "$none_push"

open_push
commit "empty"
pushed
expect "push: one that changes nothing builds" true "the push changes no file"

push "the control for the cases below skips" false "$none_push" CLAUDE.md
pfull="$dir" pgood="$sha" pwas="$before"
# BASE_REF is a pull request's base, and no pushed branch.
ref=refs/heads/wo/other base_ref=main
expect "push: one to another branch builds" true "only a push to main can skip the build, and the ref is 'refs/heads/wo/other'"
ref=refs/tags/main base_ref=""
expect "push: one of a tag named main builds" true "only a push to main can skip the build, and the ref is 'refs/tags/main'"
ref=""
expect "push: one with no ref named builds" true "only a push to main can skip the build, and the ref is ''"
ref=refs/heads/main
before=0000000000000000000000000000000000000000
expect "push: one that creates the branch builds" true "cannot resolve the commit before the push '0000000000000000000000000000000000000000'"
before=""
expect "push: an empty BEFORE builds" true "cannot resolve the commit before the push ''"
before=1111111111111111111111111111111111111111
expect "push: a BEFORE that is not in the checkout builds" true "cannot resolve the commit before the push"
before="$pgood"
expect "push: a BEFORE that is the commit under test builds" true "the push changes no file"
before="$pwas" sha=""
expect "push: an empty SHA builds" true "cannot resolve the commit under test ''"
sha="$pgood"
git clone -q --depth 1 "file://$pfull" "$work/push-shallow"
dir="$work/push-shallow"
expect "push: a checkout without the commit before builds" true "cannot resolve the commit before the push"
git clone -q --depth 2 "file://$pfull" "$work/push-depth2"
dir="$work/push-depth2"
expect "push: a checkout of depth 2 holds what the rule compares" false "$none_push"

# Two commits in a line: zmk-build.yml's checkout of depth 2 holds the newest
# and the one below it, and BEFORE is the third.
open_push
put CLAUDE.md
commit "one document"
put docs/plain.md
commit "another"
pushed
expect "push: two commits of documents skip where the checkout holds BEFORE" false "$none_push"
git clone -q --depth 2 "file://$dir" "$work/push-two"
dir="$work/push-two"
expect "push: two commits of documents build in a checkout of depth 2" true "cannot resolve the commit before the push"

dir="$pfull" sha="$pgood" before="$pwas"
export PATH="$work/bin:$path"
expect "push: the stubs alone change nothing" false "$none_push"
export GIT_FAILS=diff-tree
expect "push: a diff that git cannot read builds" true "git cannot compare"
unset GIT_FAILS
export MKTEMP_MODE=200
expect "push: a list of changed files that cannot be read back builds" true "cannot read the list of changed files"
unset MKTEMP_MODE
export PATH="$path"

# --- other events ------------------------------------------------------------
# The commits are the pull request control's merge commit and its first parent,
# and both branches are main: a skip for a pull request and for a push, so each
# `true` below comes from the event alone.
dir="$full" sha="$good" before="$(g rev-parse "$good^1")" base_ref=main ref=refs/heads/main
event=pull_request
expect "the control for the events below skips as a pull request" false "$none"
event=push
expect "the control for the events below skips as a push" false "$none_push"
for event in schedule workflow_dispatch pull_request_target merge_group ""; do
  expect "the event '$event' builds" true "only a pull request or a push can skip the build, and the event is '$event'"
done

# --- the filter and the usage ------------------------------------------------
got="$(printf '%s\0' CLAUDE.md config/imprint.conf 'docs/a b.md' .gitignore scripts/build.sh scripts/check-expect.sh |
  bash "$script" unread | tr '\0' '\n')"
want=$'CLAUDE.md\ndocs/a b.md\nscripts/build.sh'
if [ "$got" = "$want" ]; then
  echo "ok   - unread passes the paths that the build does not read, and no other"
else
  echo "FAIL - unread passes the paths that the build does not read, and no other"
  echo "       got: $got"
  fails=$((fails + 1))
fi

: > "$work/output"
rc=0
GITHUB_OUTPUT="$work/output" bash "$script" unknown > /dev/null 2>&1 || rc=$?
if [ "$rc" -eq 2 ] && [ ! -s "$work/output" ]; then
  echo "ok   - an unknown argument is a usage error that decides nothing"
else
  echo "FAIL - an unknown argument is a usage error that decides nothing (rc=$rc, output: $(cat "$work/output"))"
  fails=$((fails + 1))
fi

echo
if [ "$fails" -eq 0 ]; then echo "all build-scope cases passed"; else echo "$fails case(s) failed"; exit 1; fi
