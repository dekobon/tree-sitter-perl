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
- `++` and `--` take the result of a call as their operand, before or after
  it, as in `pos($text)--`, `$o->count++`, `++$f->($x)` and `&$code++`. The
  call has its arguments in parentheses, goes through a reference or
  `__SUB__`, or is a method call. Prefix operators also accept `++foo;` and
  `++foo $x;`. The grammar accepts `&foo++;` but reads `++` after a plain
  name as the start of an argument, as in `print ++$i;`. Thus `foo++;` holds
  an error even though Perl accepts it for an lvalue sub declared to take no
  arguments. An arrow can follow an incremented method result, as in
  `$o->m++->n`. Other receivers such as `$x++->n` and `pos($text)++->n`
  still require parentheses around the increment in this grammar. See the
  [expression cases](test/corpus/expression.txt) from "increment and decrement
  of a call result" on.
- Some statements read both as a comma list and as a single expression. A bare
  name before `+`, `-`, `*`, `&` or `[` can be an operand or the name of a
  call with arguments, so `map +($_ => 1), @list` is one call or a sum
  followed by a list. In a call without parentheses around its arguments, an
  argument in parentheses before a binary operator or `?` is the last argument
  or the first operand, so `push @a, (0) x ($m - 1), $g` is one call with
  three arguments or a repetition of the call's result followed by a list.
  Where a statement, or the list of a `return` that starts one, is a single
  expression in one reading and a comma list in the other, the grammar favors
  the single expression: `has [qw(a b)] => (is => 'rw');`,
  `my %h = map +($_ => 1), @list;` and `return map [$_, 1], @list;` are calls.
  A comma list with no other reading stays a list, as in `$a = 1, $b = 2;`.
  Perl's grouping depends on the operator or subroutine prototype. The grammar
  treats `length` and `abs` before a unary `+` or `-` as taking one argument,
  so `length +$a, $b` leaves `$b` outside the call. It can still include both
  arguments in `length $a, $b`. It recognizes unqualified `time`
  before `+`, `-`, `*`, `/` or `%` as a zero-argument builtin, without checking for a
  local override. It prefers a binary `and` even if the left operand could
  take arguments. In `$t = time * 2, 3;` and `$x = elapsed and 1, 3;` the
  comma belongs to the statement. Perl groups `1, 3` on the right of `and`;
  the grammar still places the comma outside the logical expression.
  The preference for a single expression
  does not resolve all ties, so some trees can change with the grammar. That
  holds for a list that is a list in both readings, for a list inside
  parentheses, brackets or the arguments of another call, for the list of a
  statement modifier and for the list of a `return` that follows an operator
  such as `or`. At present `return $x, map [$_, 1], @list;` and
  `my @r = (map [$_, 1], @list);` hold an element of `map`,
  `print map +($_ => 1), @list;` holds a sum, and
  `print $_ for map [$_, 1], @list;` holds a call at file level and an element
  in a block. See the [statement cases](test/corpus/statement.txt) from "calls
  with a list of arguments after a bare name" on.
- Applying several edits before reparsing a malformed comma list can give a
  different recovery tree from a fresh parse. In the two examples in
  [#48](https://github.com/dekobon/tree-sitter-perl/issues/48), both trees
  report errors. Undoing the edits restores the original clean tree.
- A comma list before a statement modifier can end with a variable, an
  arithmetic expression or a completed call, as in `time + 1, f() if $ok;`.
  A final call with unparenthesized arguments can still require parentheses:
  write `time + 1, print(1) if $ok;` instead of `time + 1, print 1 if $ok;`.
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
  `{`, and before the operator after `time`, `length` or `abs`. Longer gaps can
  change the parse.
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
- A hash key can contain a call with a single unparenthesized scalar variable
  as its argument, as in `$h{chr $k}`. Signed arguments to `abs` and `length`
  also work in keys and slices, as in `@h{abs -$x, $y}`. These rules do not
  cover arbitrary arguments: `$h{chr 1}` still requires parentheses around
  `1`. A bare key such as `$h{chr}` stays an identifier.
- A parenthesized argument list after an array or hash subscript can omit
  `->`, as in `$h{k}($y)`. The grammar uses the same subscript rules for
  slices, so it also accepts `@h{k}()`, which Perl rejects.
- [Queries](queries/) recognize named subroutine, `method`, `func` and package
  declarations, bareword calls, common literals and variables. Lexical
  definitions cover scalar and list forms of `my` and `state`; they do not
  resolve package aliases. POD injection requires an editor with a POD parser.
  Folding and indentation depend on the editor's capture conventions.

When extending coverage, include a nearby ambiguous or malformed case and
an incremental edit if the scanner state changes. Record intentional
differences from Perl here and link the corresponding test.
