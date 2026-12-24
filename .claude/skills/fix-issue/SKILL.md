---
name: fix-issue
description: Reproduce and fix a Perl grammar or scanner regression.
---

Minimize the Perl sample and record the failing tree using the locked CLI.
Add it and a nearby counterexample to `test/corpus`. Fix the grammar or
scanner, regenerate, inspect the tree diff and run corpus and example tests.
For stateful changes compare fresh and incremental parses in `tests/incremental.rs`
and run `test/scanner.c`. Document the upstream issue URL and evidence.
