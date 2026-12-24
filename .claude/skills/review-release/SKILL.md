---
name: review-release
description: Review a tree-sitter-perl release candidate without publishing.
---

Read `docs/cutting-a-release.md`. Compare the candidate revision with the
previous tag. Run `python3 scripts/validate.py` and the release unit tests.
Check the package names, C exports, platform matrix, query files, license and
registry destinations. Inspect the rehearsal bundle and verify its checksums.
Report missing consumer tests, differences from the expected inventory and
any unverified prerequisites. Do not create tags or upload packages.
