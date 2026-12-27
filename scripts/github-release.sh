#!/usr/bin/env bash
set -euo pipefail
tag=${GITHUB_REF_NAME:?}
test "$(git rev-parse HEAD)" = "${GITHUB_SHA:?}"
verify_tag() {
  test "$GITHUB_SHA" = "$(gh api "repos/$GITHUB_REPOSITORY/commits/$tag" --jq .sha)"
}
verify_tag
work=$(mktemp -d "${RUNNER_TEMP:?}/release.XXXXXXXX")
trap 'rm -rf -- "$work"' EXIT
view_err=$work/view.err
if ! gh release view "$tag" >/dev/null 2>"$view_err"; then
  if ! grep -qix 'release not found' "$view_err"; then
    cat "$view_err" >&2
    exit 1
  fi
  gh release create "$tag" --verify-tag --draft --title "$tag" --notes-file bundle/release-notes.md
fi
gh release view "$tag" --json assets,isDraft > release.json
for file in bundle/*; do
  name=${file##*/}
  if jq -e --arg name "$name" '.assets[] | select(.name == $name)' release.json >/dev/null; then
    continue
  fi
  jq -e '.isDraft' release.json >/dev/null
  gh release upload "$tag" "$file"
done
gh release download "$tag" --dir "$work/downloaded"
if ! diff -qr bundle "$work/downloaded"; then
  echo 'Release assets differ from the verified bundle. See docs/cutting-a-release.md before retrying.' >&2
  exit 1
fi
if jq -e '.isDraft' release.json >/dev/null; then
  verify_tag
  gh release edit "$tag" --draft=false
fi
