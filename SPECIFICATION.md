# Perl grammar coverage

This grammar targets editor syntax trees for `.pl`, `.pm` and `.t` files.
The [Perl language documentation](https://perldoc.perl.org/perlsyn) describes
the language. [Corpus cases](test/corpus/) specify the trees expected here;
[node-types.json](src/node-types.json) lists public node names and fields.

- The scanner tracks quoting, nested delimiters and queued heredocs. A
  completed heredoc body wins an ambiguous parse against left shift. A shift
  without a body should remain a binary expression.
- The grammar does not execute `BEGIN` blocks, resolve imports or apply source
  filters. Syntax that depends on runtime declarations can be ambiguous.
- `method` and `func` start a declaration when a name and a block follow them
  at the start of a statement, with a signature or attributes in between. The
  scanner decides from this shape alone, so a call such as
  `func map { ... } @list;` parses as a declaration of `map`. A block keyword
  cannot be the name. `func do { 1 }` and `func q{abc}` are calls. When a
  quote operator touches an opening parenthesis, the scanner looks for a
  block after the matching `)` to identify a signature, as in
  `method m($x) { ... }`. An escaped `)` in `func q($\) {b});` or
  `func qq(a\) {b});` leaves the braces inside the string.
  `s`, `tr` and `y` take a second part, so `method y($x) { ... }` is a
  declaration only with a blank before the block; `method y($x){ ... }`
  is a syntax error. See the [subroutine cases](test/corpus/subroutine.txt)
  for examples of both forms.
- `given`, `when` and `default` start a statement of the
  [switch feature](https://perldoc.perl.org/perlsyn#Switch-Statements):
  `given (EXPR) { ... }`, `when (EXPR) { ... }` and `default { ... }`. The
  grammar does not track whether the feature is enabled. At the start of a
  statement it reads `given` or `when` before `(` both as a statement and as a
  call, and the block after the matching `)` decides. With that block the word
  starts a statement. Braces after the list are not read as its subscript
  here, as they are in `foo (1) {a}`, so `when (1) {a}->[0];` holds an error,
  as it does for Perl. Without that block the word names a call, as in
  `given($x);`, `when(1) or die;` and a call whose arguments hold a
  `sub { ... }` with blocks of its own. Its arguments are read as those of the
  same call under another name, with these exceptions. A comment between the
  `)` and the rest of the statement can change the reading of arguments that
  read two ways, as in `when($x * SIZE - 1, 2) # c` before `or die;`. Error
  recovery can differ from that of a call under another name. A list that is
  not closed is recovered as it is after `if`, and the error can take in the
  statements that follow. Where the list is closed and neither a block nor the
  rest of a call follows it, as in `given ($x)` before `print 2;`, the error
  covers the word and the list instead of the list alone. The words remain
  identifiers in `default(1)`, `default => 1`, `$h{default}`, `default: { ... }`,
  `sub default { ... }` and `my $x = when(1);`. The grammar reads `when` as
  a modifier in both `print 1 when ($x);` and `return when(1);`, even when
  the latter calls a sub named `when` with the switch feature disabled.
  Like Perl, the grammar accepts
  `when` and `default` in any block and at file scope. Unlike Perl, it reads a
  call that passes a block or a hash to a sub named `default`, as in
  `default { a => 1 };`, as a `default_statement` at the start of a statement,
  and it does not recognize `CORE::given` and its siblings. Lines of these
  forms in the body of a heredoc stay in the body. A body that parses as Perl
  and holds a pattern was read as code before, as with a line
  `if (/a/) { 1 }`, and a line `when (/a/) { 1 }` no longer prevents that. See
  the [control cases](test/corpus/control.txt) from "given with when arms and
  a default" on.
- Between the statements of a file, `sub` at the start of a line, followed by
  an unqualified name and `{`, `(`, `:` or `;`, starts a declaration even when
  the preceding expression, `return` or `package` lacks a semicolon. This
  includes statements with `if`, `unless`, `while`, `until`, `for`, `foreach`
  or `when` modifiers. The parser accepts the missing semicolon to preserve
  the declaration for editors. Perl can still reject the same input.
  `sub BEGIN` and the other special blocks are excluded. Inside a block the
  missing semicolon remains an error. The gaps around the name share the
  lookahead limit below.
- A comma (`,`) or fat comma (`=>`) immediately before such a declaration is
  an error. The gap between the separator and `sub` shares the 4,096-character
  budget with the gaps around the name. Beyond that limit the separator can
  remain in the list. Trailing commas inside parentheses and before `;` are
  still valid.
- A block accepts one leading empty statement, as in `map {; $_ => 1 } @keys`.
  This keeps recovery from closing the surrounding subroutine at the end of
  the `map` block.
- To avoid repeatedly scanning the rest of a file, declaration lookahead
  stops after 4,096 characters, excluding the name. The same limit applies
  to blanks and comments before `=>` or `}` when recognizing autoquoted
  keywords, and between `given` or `when` and its `(` or `default` and its
  `{`. Longer gaps can change the parse.
- A keyword after a minus sign and blanks that is the whole hash subscript,
  as in `$h{- and}`, is a `unary_expression` holding `keywords_in_hash_key`.
  Perl quotes the word only when spaces and tabs alone surround it. The
  grammar also accepts newlines and comments there, and such a key as the
  last of a list, as in `@h{'a', - and}`. Perl rejects most of those forms.
  It reads `require`, `goto` and the quote-like operators there as operators
  under the minus, so `@h{1, - m}}}`, where `}` delimits a pattern, is a
  syntax error here. Any other word, as in `$h{- foo}` or
  `$h{- __PACKAGE__}`, stays a call or a literal under the minus although
  Perl quotes it too. The [autoquote cases](test/corpus/autoquote.txt) show
  both sides.
- In a string that `"` delimits, an unbraced interpolated subscript can hold
  a string written with escaped quotes, alone or joined with `.`, as in
  `"$h{\"k\"}"` and `"$a[\"0\" . $i]"`. An escaped quote anywhere else in
  the subscript, as in `"$h{lc(\"A\")}"`, is a syntax error although Perl
  accepts it. With any other delimiter `\"k"` there is a reference to a
  string, as in Perl. The [interpolation cases](test/corpus/interpolation.txt)
  from "Escaped double-quoted key in an unbraced interpolated subscript" on
  show both sides.
- [Queries](queries/) recognize named subroutine, `method`, `func` and package
  declarations, bareword calls, common literals and variables. Lexical
  definitions cover scalar and list forms of `my` and `state`; they do not
  resolve package aliases. POD injection requires an editor with a POD parser.
  Folding and indentation depend on the editor's capture conventions.

When extending coverage, include a nearby ambiguous or malformed case and
an incremental edit if the scanner state changes. Record intentional
differences from Perl here and link the corresponding test.
