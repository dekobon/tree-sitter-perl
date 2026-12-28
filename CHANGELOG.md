# Changelog

## [Unreleased]

- Only spaces and tabs may indent a `<<~` heredoc terminator. Form feeds
  and vertical tabs stay in the body, and the terminator's range excludes
  preceding blank lines ([#28](https://github.com/dekobon/tree-sitter-perl/issues/28)).

## [2.0.1]

- Parse wildcard globs, trailing-dot floats, `x=`, file-level `return`,
  `__PACKAGE__` method calls, named captures, slices, and calls named `method`
  or `func`. Apply exponentiation before unary minus.
- Recognize adjacent array and hash subscripts in interpolated strings and
  quote-like operators as hash keys. Keep `=cutlery` inside POD.
- Correct the Node.js types for leaf nodes and child descriptors.
- Preserve embedded NUL bytes in comments, POD, data sections, heredocs,
  quoted strings, word lists, regular expressions, substitutions, and
  transliterations. Bare NUL bytes between statements remain syntax errors.
  The lexer workaround excludes the Unicode noncharacter U+10FFFF from
  comments, backticks, bare regexes, and escaped subscript strings.
- Update development dependencies and CI actions.

## [2.0.0]

- **Breaking:** namespace native symbols, headers and libraries, rename the
  Swift module to `DekobonTreeSitterPerl`, and move Go imports to
  `github.com/dekobon/tree-sitter-perl/v2/bindings/go`.
  See the [migration guide](https://github.com/dekobon/tree-sitter-perl/blob/v2.0.0/docs/migration.md).
- Parse `$#$ref`, braced caret variables like `${^TAINT}`, and comments
  between the parts of `s{...}{...}` and `tr{...}{...}`.
- Highlight auto-quoted `sub` and `require` as strings. Define `for`
  loop variables and signature parameters in `locals.scm`.
- Highlight auto-quoted `for` and `foreach` as strings while preserving loop
  keyword highlighting ([#14](https://github.com/dekobon/tree-sitter-perl/issues/14)).
- Recognize the postfix last-index operator `->$#*` without hiding trailing code
  ([#9](https://github.com/dekobon/tree-sitter-perl/issues/9)).
- Parse braced scalar dereferences such as `${$_[0]}` without inserting an arrow
  ([#12](https://github.com/dekobon/tree-sitter-perl/issues/12)).
- Highlight the full variable in braced string interpolation
  ([#11](https://github.com/dekobon/tree-sitter-perl/issues/11)).
- Preserve interpolation inside nested paired `qq` delimiters
  ([#13](https://github.com/dekobon/tree-sitter-perl/issues/13)).
- Expose the search pattern in `m`, `qr`, and `s` as `regex_pattern_content`
  ([#10](https://github.com/dekobon/tree-sitter-perl/issues/10)).
- Recognize `and`, `not`, and dash-prefixed keys in hash subscripts and
  before `=>`. Avoid quadratic parsing of repeated `-and =>` and `-not =>`.
- Ship Python, Rust and Node packages under fork-specific names, with a
  WebAssembly parser, native Node binaries and six editor queries.
- Avoid a scanner crash when a special variable starts with a non-ASCII
  code point. Only ASCII digits identify numeric special variables.
- Support `require` expressions, preserve queued heredocs across edits,
  distinguish completed heredocs from shifts, and scan nested delimiters
  iteratively. Thanks to the upstream maintainers and contributors.
- Parse comparisons before lower-precedence operators, so `$a > $b ? 1 : 2`
  is `($a > $b) ? 1 : 2`. `isa` now binds tighter than comparisons
  ([#2](https://github.com/dekobon/tree-sitter-perl/issues/2)).
