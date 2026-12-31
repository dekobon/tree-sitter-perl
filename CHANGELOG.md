# Changelog

## [Unreleased]

- Allow `++` and `--` between method calls in a chain, as in `$o->m++->n`
  ([#46](https://github.com/dekobon/tree-sitter-perl/issues/46)).
- Parse calls through elements such as `$x->[0]($y)` and `$h{k}($y)` as
  `method_invocation`, with the same receiver and argument list as a call
  with an explicit arrow ([#45](https://github.com/dekobon/tree-sitter-perl/issues/45)).
- Accept a spaced call with a scalar variable as a hash key, as in
  `$h{chr $k}`. Keep `$h{chr}` as a bare key
  ([#43](https://github.com/dekobon/tree-sitter-perl/issues/43)).
- Accept omitted clauses and comma-separated expressions in C-style `for`
  loops. Each clause field includes its expressions and separators, as in
  `for (;; $i++, $j++) { ... }`
  ([#44](https://github.com/dekobon/tree-sitter-perl/issues/44)).
- Keep the comma outside `length +$a, $b` and `abs -$a, $b`, including in
  hash slices such as `@h{abs -$a, $b}`. Previously the grammar could pass
  both values to the builtin
  ([#49](https://github.com/dekobon/tree-sitter-perl/issues/49)).
- Keep spaces and tabs outside a comment after an ambiguous division such as
  `foo / bar` followed by `sub # c` on the next line. Previously, edits to
  the division could move the comment outside the reported changed ranges
  ([#42](https://github.com/dekobon/tree-sitter-perl/issues/42)).
- Recognize `given (EXPR) { ... }`, `when (EXPR) { ... }` and
  `default { ... }` from the switch feature as `given_statement`,
  `when_statement` and `default_statement`. The topic is the `value` field of
  a `given`, the test is the `condition` field of a `when`, and each block is
  the `body` field. Each word was an identifier before: a `given` or `when`
  was a call whose argument list the block subscripted, or an `ERROR` where
  the block did not read as a subscript, and `default { ... }` was a call that
  took the block. At the start of a statement, `given($x);` and `when(1);`
  remain calls. Other unchanged forms include `default(1)`,
  `default => 1`, `$h{default}`, `$o->default` and `sub default { ... }`.
  Both `print 1 when $x;` and `return when(1);` keep their
  `when_simple_statement`. A call such as
  `default { a => 1 };` at the start of a statement is now a
  `default_statement`, and a call of a sub named `given` or `when` whose list
  is subscripted with braces, such as `when (1) {a}->[0];`, now holds a
  statement and an `ERROR`. A comment after the `)` of such a call, and a list
  that is not closed, can also change its tree, as
  [SPECIFICATION.md](SPECIFICATION.md) describes
  ([#38](https://github.com/dekobon/tree-sitter-perl/issues/38)).
- Highlight `given`, `when` and `default` as keywords in these statements,
  and `when` as a statement modifier.
- Read the result of a call as the operand of `++` and `--`, as in
  `pos($text)--`, `$o->count++` and `++$f->($x)`. `$o->count++;` and
  `++$o->count;` held an error before, and inside a larger expression the
  operator could apply to more than the call, so `$n = $o->count++;` was
  `($n = $o->count)++`. `foo($x)++;` was a call of `foo` with `($x)++` as its
  argument and is now a `unary_expression` around the call
  ([#40](https://github.com/dekobon/tree-sitter-perl/issues/40)).
- Accept prefix increments of bare calls such as `++foo;` and `++foo $x;`,
  and postfix increments with an explicit ampersand, as in `&foo++;`.
  `print ++$i;` still increments the argument
  ([#47](https://github.com/dekobon/tree-sitter-perl/issues/47)).
- Prefer a call over a competing comma list in expression statements,
  including those before a named sub, and in a `return` that starts a
  statement. Previously, a following statement could turn `has [qw(a b)] =>
  (is => 'rw');` into an array access followed by a list. In a block,
  `my %h = map +($_ => 1), 2;` could become a sum followed by a list, and
  `push @a, (0) x ($m - 1), $g;` a repetition followed by a list. These
  examples now keep their call arguments together. Read `time` before `+`,
  `-`, `*`, `/` and `%` as a zero-argument builtin and prefer a left operand for `and`.
  This keeps the comma outside the assignment in `$t = time * 2, 3;` and
  outside the logical expression in `$x = elapsed and 1, 3;`. See
  [SPECIFICATION.md](SPECIFICATION.md) for limits on nested lists and operator
  arity ([#41](https://github.com/dekobon/tree-sitter-perl/issues/41)).
- Preserve an outer comma after builtin expressions in constant values,
  scalar and array-length dereferences, interpolated array indices and
  statements such as `$x = time + 1, $y = 2 if $ok;`. The `value` and
  `index` fields can include multiple expressions and their separators.
- Recognize `method m($x) { ... }` and `func qw($x) { ... }` as declarations
  and preserve the following statement. For `s`, `tr` and `y`, a space or
  newline before the block distinguishes a declaration such as
  `method y($x) { ... }` from a call such as `func s(a){b}`. Calls such as
  `func q{abc}`, `func m($x);`, `func qq(a\) {b});` and `func tr(a)(b);`
  keep their quote operators
  ([#37](https://github.com/dekobon/tree-sitter-perl/issues/37)).
- Preserve a named `sub` as a separate `function_definition` when it starts
  a new line after a top-level expression, `return`, `package` or statement
  with a modifier. For example, both `foo { 1 }` and `$x = 1 if $y` can now
  precede `sub bar { 2 }` without a semicolon. This recovery accepts the
  missing semicolon. Inside a block or on the same line it remains an error.
  Anonymous subs, `sub => 1`, qualified names and special blocks are excluded.
- Report a trailing `,` or `=>` before a named `sub` on the next line.
  The declaration remains a separate definition. Both separators can still
  introduce an anonymous `sub` argument.
- Allow a leading empty statement in a block. Consecutive `map {; ... }`
  calls no longer cause recovery to close the enclosing subroutine early.

## [2.0.2]

- Only spaces and tabs may indent a `<<~` heredoc terminator. Form feeds
  and vertical tabs stay in the body, and the terminator's range excludes
  preceding blank lines ([#28](https://github.com/dekobon/tree-sitter-perl/issues/28)).
- Keep named `method` and `func` declarations as `call_expression_with_sub`
  whatever follows them, including at the end of input, with a signature
  or with a name such as `m`. `method(1)` and `func(2)` remain calls. A call
  shaped like a declaration, such as `func map { ... } @list;`, now parses as
  one. A name that is a block keyword, or a quote operator touching its
  delimiter as in `method y($v) { ... }`, is still not declared
  ([#29](https://github.com/dekobon/tree-sitter-perl/issues/29)).
- Highlight and tag the names that `method` and `func` declare, and scope
  their signature parameters.
- Keep a heredoc body when blanks, or code such as `method x { 1 }` or `1.;`,
  follow the statement that names it on the same line.
- Skip the same blanks as the grammar, in every locale, around an autoquoted
  key such as `and => 1`, and bound the search for its `=>` or `}`. A line of
  `y #a#b#` operators no longer parses in quadratic time.
- Accept an escaped double-quoted key in an unbraced interpolated subscript
  of a string that `"` delimits, such as `"$h{\"k\"}"`, `"$r->{\"k\"}"` and
  `"$a[\"0\"]"`, alone or joined with `.` as in the braced form. The
  statements after such a string are no longer lost. An escaped quote
  elsewhere in a subscript, as in `"$h{lc(\"A\")}"`, remains a syntax error
  ([#31](https://github.com/dekobon/tree-sitter-perl/issues/31)).
- An escaped key such as `"${h{\"#\"}}"` or `"${h{\"${p}::$n\"}}"`, where
  `#`, `*`, `@` or `::` stands next to a quote or a variable, is no longer
  a syntax error.
- Quote a keyword that follows a minus sign and blanks as the whole hash
  subscript, as in `$h{- and}`, `$h{- state}` and `"$h{- sub}"`. The key is a
  `unary_expression` holding `keywords_in_hash_key`, the shape of
  `- and => 1`, in place of a zero-width call, a declaration or a syntax
  error. `$h{- sub { 1 }}`, `$h{- foo()}` and `$h{-1}` remain expressions
  ([#30](https://github.com/dekobon/tree-sitter-perl/issues/30)).
- Quote `sub`, `state` and `require` before `=>` wherever an expression can
  start, as `and` and `not` already are. `- sub => 1` has the shape of
  `- and => 1`, `$x = require => 1` no longer holds a `require_statement`,
  and `my $s = sub => 1` and `1 + state => 2` are no longer syntax errors.
  A single parenthesised value after such a key has the shape it has after
  any other key: `f(1, sub => (2))` holds the bare value. An empty element
  after `=>` keeps both separators, as in `(- sub => , 1)`.
- Accept a keyword or a dash bareword before `=>` in a hash subscript or
  slice, as in `@h{and => 1}`, `@h{for => 1}` and `$h{-sep => ','}`, and a
  call to a package named `for` or `foreach` there, as in `$h{for::bar()}`.
  Dereferenced and interpolated subscripts such as `$r->{for => 1}` and
  `"$h{sub => 1}"` also accept lists. Their `key` and `hash_key` fields
  include each element and separator.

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
