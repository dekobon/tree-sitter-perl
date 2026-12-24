#!/usr/bin/env bash
# Interrupt a draft upload, then resume with the same files. All GitHub
# operations use the local fixture below, including the final download.
set -euo pipefail
root=$PWD
export GITHUB_REF_NAME=v2.0.0 GITHUB_REPOSITORY=example/grammar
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
    'api '*) git rev-parse HEAD ;;
    'release view')
      [[ -d assets ]] || return 1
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
    'release download') cp -r assets "$RUNNER_TEMP/downloaded" ;;
    'release edit') touch published ;;
    *) return 2 ;;
  esac
}
export -f gh
if bash "$root/scripts/github-release.sh"; then exit 1; fi
test -e assets/a
test ! -e published
touch resume
# A partial, same-named upload must not be overwritten or published.
printf 'sec' > assets/b
if bash "$root/scripts/github-release.sh" > conflict.log 2>&1; then exit 1; fi
grep -q 'Release assets differ' conflict.log
test ! -e published
test "$(cat assets/b)" = sec
# Simulate the operator removing just the confirmed partial draft asset.
rm assets/b
mv downloaded first-download
bash "$root/scripts/github-release.sh"
test -e published
diff -qr bundle assets
