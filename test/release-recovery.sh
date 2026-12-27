#!/usr/bin/env bash
# Interrupt a draft upload, then resume with the same files. All GitHub
# operations use the local fixture below, including the final download.
set -euo pipefail
root=$PWD
export GITHUB_REF_NAME=v2.0.0 GITHUB_REPOSITORY=example/grammar
GITHUB_SHA=$(git rev-parse HEAD)
export GITHUB_SHA
export RUNNER_TEMP
RUNNER_TEMP=$(mktemp -d "${RUNNER_TEMP:-${TMPDIR:-/tmp}}/draft.XXXXXXXX")
trap 'rm -rf "$RUNNER_TEMP"' EXIT
export GIT_DIR
GIT_DIR=$(git rev-parse --absolute-git-dir)
cd "$RUNNER_TEMP"
mkdir bundle
echo first > bundle/a
echo second > bundle/b
echo notes > bundle/release-notes.md

gh() {
  case "$1 $2" in
    'api '*) if [[ -e moved ]]; then echo moved; else git rev-parse HEAD; fi ;;
    'release view')
      if [[ -e view_error ]]; then
        echo 'HTTP 502 Bad Gateway' >&2
        return 1
      fi
      if [[ ! -d assets ]]; then
        echo 'release not found' >&2
        return 1
      fi
      local draft=true
      if [[ -e published ]]; then draft=false; fi
      find assets -type f -printf '%f\n' | jq -Rn --argjson draft "$draft" \
        '{isDraft: $draft, assets: [inputs | {name: .}]}' ;;
    'release create')
      [[ " $* " == *' --draft '* ]] || return 1
      mkdir assets ;;
    'release upload')
      [[ ! -e assets/${4##*/} ]] || return 1
      [[ $4 != bundle/b || -e resume ]] || return 1
      cp "$4" assets/ ;;
    'release download')
      cp -r assets "${5:?}"
      if [[ -e move_on_download ]]; then touch moved; fi ;;
    'release edit') touch published ;;
    *) return 2 ;;
  esac
}
export -f gh
if GITHUB_SHA=wrong bash "$root/scripts/github-release.sh"; then exit 1; fi
test ! -d assets
if bash "$root/scripts/github-release.sh"; then exit 1; fi
test -e assets/a
test ! -e published
touch resume
# A transient API error must fail instead of trying to create a release.
touch view_error
if bash "$root/scripts/github-release.sh" > error.log 2>&1; then exit 1; fi
grep -q 'HTTP 502' error.log
rm -f view_error
# A partial, same-named upload must not be overwritten or published.
printf 'sec' > assets/b
if bash "$root/scripts/github-release.sh" > conflict.log 2>&1; then exit 1; fi
grep -q 'Release assets differ' conflict.log
test ! -e published
test "$(cat assets/b)" = sec
# Simulate the operator removing just the confirmed partial draft asset.
rm assets/b
mkdir downloaded
touch downloaded/unrelated move_on_download
if bash "$root/scripts/github-release.sh"; then exit 1; fi
test ! -e published
rm move_on_download moved
bash "$root/scripts/github-release.sh"
test -e downloaded/unrelated
test -e published
diff -qr bundle assets
