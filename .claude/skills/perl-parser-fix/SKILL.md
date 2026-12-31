---
name: perl-parser-fix
description: >-
  Diagnose or fix tree-sitter-perl grammar ambiguities, incorrect trees, failing corpus cases,
  scanner defects and incremental parsing failures. Exclude binding-only and packaging issues.
---

# Perl parser fix

Use this workflow for a Perl grammar or scanner defect, including a full-parse
or incremental-parse failure. Do not use it for release reviews, binding-only
or documentation-only changes, or general feature planning. Follow
[CONTRIBUTING.md](../../../CONTRIBUTING.md) and the
[development instructions](../../../README.md#development). Run commands from
the repository root. Inspect the working tree and preserve unrelated changes.
Use the locked Tree-sitter CLI. For diagnosis alone, keep the checkout unchanged;
use a disposable copy if setup (`npm ci`) or a reproduction requires writes.

## Reproduce and define the result

1. Reduce the input to the smallest Perl example that still fails. Record the
   observed tree and errors with `node_modules/.bin/tree-sitter parse path/to/sample.pl`,
   replacing the example path with your sample. For an incremental failure,
   record the initial text and edit sequence; compare the incremental tree with
   a fresh full parse of the edited text.
2. Describe the expected tree, including relevant node types, fields and error
   behavior. Base it on the intended Perl syntax and existing tree conventions.
   If the expected result is unclear, report the ambiguity before editing. Include the closest
   valid alternative or counterexample.
3. For diagnosis alone, stop here. Report the reproduction, observed and expected trees,
   likely cause, supporting evidence and any uncertainty. Leave regression tests and fixes
   for an implementation request.

## Add a failing regression

Add the minimal input and expected tree to `test/corpus`, with the nearby
alternative. Add an incremental regression test when the defect requires
an edit sequence. Before changing the parser, run `npm test -- --include 'case name'`
with a regex matching the new case. Confirm the test ran. For an incremental
regression also run `cargo test --locked --test incremental`.
Record the failing regression; an incremental-only defect may already pass
the corpus test. If the relevant regression does not fail as expected,
resolve the reproduction before proceeding. Do not accept an automatically
updated failing tree as the expected result.

## Fix and validate

- Trace the first divergence to syntax rules in `grammar.js` or token recognition
  and saved state in `src/scanner.c`. Make the smallest appropriate change.
  If the grammar changes, run `npm run generate` with the locked CLI. The
  generated `src/parser.c`, JSON descriptors and runtime headers belong to the
  generator: do not hand-edit them. Review generated diffs and avoid unrelated
  formatting changes. Never run `tree-sitter init --update` in the working tree.
- Recheck the failing case, then run `npm test` and `npm run example`.
  For incremental failures verify the fresh-parse comparison with `cargo test --locked --test incremental`
  unless the full Rust suite below already covers it.
- For scanner changes, cover serialization and deserialization, partial edits
  and full parses. Compile and run `test/scanner.c` and run `cargo test --locked`
  as shown in [Development](../../../README.md#development).
- Follow the [validation guide](../../../docs/validation.md) for common checks,
  scaling and affected query captures against the installed Python package.
  Add or update highlight, tag or other query tests as appropriate.
- If the public tree, node types, fields or names change, read the
  [migration guide](../../../docs/migration.md), assess compatibility, update
  affected queries and consumers, and run relevant binding smoke tests. Keep
  native wrappers, all six bindings and release checks consistent with public
  changes. Use the [README](../../../README.md#development) for test commands.

## Delegation and report

Handle small fixes directly. If delegation is authorized and useful, follow the
[delegation guide](../../../docs/agent-delegation.md): give each delegate a
bounded question, explicit files and a stopping condition; keep one writer per
file. The primary agent owns integration and verification.

Report the reproduction, expected and actual behavior, fix, commands and
results. Include the upstream issue URL when available, and state any failures,
skipped checks, compatibility effects and remaining gaps.
