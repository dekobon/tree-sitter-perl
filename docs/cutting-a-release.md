# Cutting a release

The release workflow accepts stable `v2.MINOR.PATCH` tags only. A manual run
always rehearses the build, even if you select a tag. Do not create a GitHub
Release by hand. The workflow creates it after registry verification.

## One-time setup

1. Protect `master` and restrict creation, replacement and deletion of `v*`
   tags to release managers. Require signed, annotated tags from an authorized
   maintainer. The workflow checks GitHub verification and ancestry; repository
   rules and reviewers control who is allowed to sign and publish.
2. Create the `release` environment in `dekobon/tree-sitter-perl`. Restrict it
   to release tags and require a maintainer review. Enable Actions attestations
   and grant this repository access to the `@dekobon` GitHub Packages scope.
3. Confirm ownership and reserve the exact names in the table below. Check
   existing owners and normalized names before first use. A registry 404 is
   not a reservation. Configure trusted publishing for GitHub owner `dekobon`,
   repository `tree-sitter-perl`, workflow `release.yml`, environment `release`.
   Do not configure `artifacts.yml` or the retired `publish.yml`.

| Registry | Package | Authorization |
|---|---|---|
| npm | `@dekobon/tree-sitter-perl` | Trusted publisher with public access |
| GitHub Packages | `@dekobon/tree-sitter-perl` | Job-scoped `GITHUB_TOKEN`; verify package visibility |
| crates.io | `dekobon-tree-sitter-perl` | Trusted publisher after initial registration |
| PyPI | `dekobon-tree-sitter-perl` | Trusted publisher or pending publisher |

For a registry requiring an existing package, use the first **production**
run's verified `release-bundle`, not a rebuilt rehearsal. Pause at the release
environment. Download the bundle, verify `sha256sum --check SHA256SUMS`, and
obtain explicit approval for the one-time manual publication. For crates.io
use a clean checkout of that exact tag and the workflow's Rust version on
Linux. Run `cargo package --locked` and compare the `.crate` byte for byte with
the bundle before `cargo publish --locked`. For npm, publish the bundle's
`.tgz` directly with `npm publish ./dekobon-tree-sitter-perl-X.Y.Z.tgz --ignore-scripts --access public`.
Use short-lived credentials locally, revoke them, register the trusted publisher
and resume the original workflow. Matching files will be skipped.

## Prepare and rehearse

1. Start from a clean checkout. Set `metadata.version` in `tree-sitter.json`.
   Update `package.json`, `Cargo.toml`, `pyproject.toml`, `Makefile` and
   `CMakeLists.txt`. Refresh both locks and regenerate `src/parser.c` using
   the locked CLI. Add one nonempty `## [X.Y.Z]` section to `CHANGELOG.md`.
2. Run `python3 scripts/validate.py vX.Y.Z`, `npm test`, `npm run example`,
   `npm run build-wasm` and the [binding checks](../README.md#development).
   Review generated changes. Sign the preparation commit and merge it to `master`.
3. In Actions, select **Release → Run workflow** for the candidate. Require
   every check and inspect the `release-bundle` artifact. Publication and
   attestation must be skipped. Rehearse again if the commit changes.

## Required inventory

The bundle contains a versioned C source archive, npm tarball, Rust crate,
Python sdist, 25 CPython wheels, standalone WASM parser, SPDX SBOM, release
notes and `SHA256SUMS`. The npm tarball embeds the same WASM file and five
Node-API builds. Both native matrices cover glibc Linux and macOS on x64
and ARM64, plus Windows x64. Python covers 3.11–3.15. Keep interpreter-specific
wheels until a limited-API build passes the full consumer matrix. Other
platforms need a compiler. The SBOM describes the staged package inventory.

## Publish and verify

1. Check the candidate SHA and confirm the version is unused. **Only with
   release approval**, create `git tag -s vX.Y.Z -m 'Release vX.Y.Z' <commit>`
   and push just that tag with `git push origin refs/tags/vX.Y.Z`.
   This immediately exposes the revision to Go and Swift consumers.
2. Review the production bundle, tag signature and commit before approving
   the environment. Check attestation, registry digest comparisons and the
   final GitHub Release. Compare downloaded files with `SHA256SUMS` and use
   `gh attestation verify FILE --repo dekobon/tree-sitter-perl` for assets.
3. Verify the public package pages, install examples and release notes. Record
   the run URL and any platform gaps in the release issue.

## Recover a failed run

- Prefer **Re-run failed jobs** on the original tag push. A full rerun looks
  up the same run's `release-bundle` and rechecks its inventory instead of
  rebuilding published bytes. Preserve the bundle: a new run has a different
  ID and cannot recover it. Manual dispatch never publishes.
- For an authorization failure, check owner, workflow filename, environment
  and registry permissions. For a registry outage or stale index, wait for
  propagation before retrying. Existing bytes must match. Only absent files
  are staged, including individual wheels after a partial PyPI upload.
- A draft resumes missing uploads, but a same-named partial file blocks
  publication. Compare the draft asset against the original `SHA256SUMS`
  and confirm the tag and owner. Only after confirming an interrupted upload
  and obtaining approval, remove that one asset from the **draft** in GitHub
  and rerun the failed job. Investigate any unexplained mismatch, expired
  bundle or unexpected owner. Never replace published assets or move a tag.
- If a bad version escaped, notify consumers, deprecate npm or yank the
  affected crate and Python files as appropriate, mark the release notes,
  and publish a corrected version through the entire process. Go and Swift
  users should pin the corrected tag. A multi-registry release is not atomic.
