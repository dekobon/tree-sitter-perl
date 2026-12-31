---
name: perl-release-review
description: >-
  Assess a tree-sitter-perl release candidate, rehearsal run or bundle for readiness.
  Verify provenance, checksums, inventory and consumer coverage without publishing.
  Exclude release preparation and general workflow edits.
---

# Review a release candidate

Review only; do not change the candidate, tag, push, approve an environment, publish, or trigger a release workflow.
Follow the [release guide](../../../docs/cutting-a-release.md),
[release workflow](../../../.github/workflows/release.yml), and
[validation guide](../../../docs/validation.md). Run commands from the repository root.

## Bind the evidence

- Record the full candidate commit SHA and intended stable `v2.MINOR.PATCH` version. Check that the checkout
  is at that SHA. Compare with the previous stable tag on its history, recording any missing baseline.
  Review generated changes, version metadata, locks, changelog, license, C exports, packaged queries,
  package identities and registry destinations against the guide and workflows. Exclude uncommitted
  changes and other revisions from the assessment.
- Record the manual **Release → Run workflow** run ID, selected ref, run SHA and conclusion. Confirm the run
  SHA equals the candidate SHA and all rehearsal jobs and checks passed. A manual dispatch is a rehearsal
  even when its selected ref is a tag; attestation and publication must be skipped. If the candidate SHA
  changes, require a new rehearsal for that SHA. Do not substitute a bundle from another run.
- Check the platform matrix and consumer logs, including Go and Swift. Distinguish cross-compilation
  from execution and record missing platform tests separately from expected skips.
- Identify the downloaded `release-bundle` from that run and retain its original `SHA256SUMS` and asset
  checksums as evidence. Note any missing, expired, ambiguous or unbound artifact. A rehearsal bundle is
  not the production bundle used for publication.

## Check locally

- Use a clean disposable checkout for builds. Run the [release tooling tests](../../../docs/validation.md#release-tooling),
  `python3 scripts/validate.py vX.Y.Z`, `npm test`,
  `npm run example`, `npm run build-wasm` and the applicable [binding checks](../../../README.md#development).
  Use `npm ci` for locked dependencies if needed. Run `git diff --check` and report any generated changes.
  Record each command, result and skipped check; do not alter tracked candidate files to make a check pass.
- Verify the downloaded bundle's original checksums with `sha256sum --check SHA256SUMS` from the bundle
  directory. Keep an unchanged copy of the original checksum file and record its checksum before further
  inspection. Do not run `scripts/inventory.py` on the original bundle: it rewrites `SHA256SUMS`.
- Copy the full bundle into a fresh disposable directory. Move **only the copy** of `SHA256SUMS`
  outside that directory before checking inventory. The script rejects extra files, including the manifest.
  With `copy` set to the disposable bundle directory and `original` to the untouched bundle, run
  `python3 scripts/inventory.py "$copy" X.Y.Z` from the candidate root, then
  `cmp "$original/SHA256SUMS" "$copy/SHA256SUMS"`, following the
  [artifact workflow](../../../.github/workflows/artifacts.yml). Report any inventory mismatch or changed checksum
  as a failure, not as a repair. Inspect the required archive, wheel, prebuild, WASM, SBOM and notes coverage
  against the [required inventory](../../../docs/cutting-a-release.md#required-inventory).

## Decide and report

- **Ready**: candidate SHA and version, matching successful rehearsal, required local checks, original
  checksums and disposable inventory comparison all pass, with no unexplained gaps. This means ready for
  maintainer consideration, **not** approval to tag or publish.
- **Blocked**: a failed check, mismatch, unsafe artifact provenance, unexpected content or confirmed release
  defect. State the evidence and what must be corrected and rehearsed again.
- **Incomplete**: required evidence or a check is unavailable or was skipped without a known failure. List
  the missing items and do not claim readiness.

Report the status, candidate SHA/version, run ID and SHA, artifact identity, original checksum result,
disposable comparison, local commands/results and skipped checks. Follow the
[delegation guide](../../../docs/agent-delegation.md) only if a distinct, independently checkable review
would help: give one bounded, read-only question with explicit files, evidence and stopping point; otherwise
review directly. Never delegate publication or treat a reviewer response as approval.
