# Migrating from v1

The v1 tags predate the fork's distribution contract. Version 2 changes public
names to allow parallel installations. Use the [binding examples](../README.md#language-bindings).

- C: replace `tree-sitter-perl` with `dekobon-tree-sitter-perl` in pkg-config
  and linker flags. Include `<dekobon/tree-sitter-perl.h>` and call
  `dekobon_tree_sitter_perl()`. The native packages rename scanner symbols too.
  Generic loaders that compile `src/parser.c` and `src/scanner.c` directly
  still get `tree_sitter_perl()` and must load only one such grammar.
- Swift: import `DekobonTreeSitterPerl` and use the new C entry point.
  Use only one repository named `tree-sitter-perl` per Swift dependency graph;
  the module rename does not disambiguate repository identities.
- Go: use `github.com/dekobon/tree-sitter-perl/v2/bindings/go`. The module
  now lives at the repository root. Pin the root tag, not a bindings subtag.
- Node: import `@dekobon/tree-sitter-perl`. For Python and Rust install
  `dekobon-tree-sitter-perl` and import `dekobon_tree_sitter_perl`.
- Editor integrations: keep `perl` and `source.perl`. Select one grammar
  and its matching queries. The native install places queries under
  `share/dekobon-tree-sitter-perl/queries/perl` to avoid overwriting others.

## Syntax trees and queries

- Signed numbers now use `unary_expression` around the operand. A wildcard
  glob such as `<*.pl>` produces `glob_expression`.
- In double quotes, `qq`, `qx`, and interpolating heredocs, `$a[0]` and `$h{k}`
  now produce `array_access_in_interpolation` and `hash_access_in_interpolation`.
  In `${name}[0]`, the brackets remain literal text.

- For `$ref->$#*`, match `length_expression` with an `array_reference` field
  and an `array_last_index` child. The prefix form `$#array` keeps its existing tree.
- In strings, `${name}` spans the whole variable. Nested `qq` and `qx` groups
  can now contain `interpolation` nodes.
- For `m`, `qr`, and `s`, a nonempty search pattern is a `regex_pattern_content`
  node. Match interpolation and escape nodes inside that node. In `s`, the
  replacement still follows `separator_delimiter` directly. Empty patterns omit
  the content node. Queries that use child positions should account for this.
