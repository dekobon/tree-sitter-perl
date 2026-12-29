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
  `func map { ... } @list;` parses as a declaration of `map`. A block keyword,
  or a quote operator touching its delimiter, is never the name:
  `func do { 1 }` and `func q{abc}` are calls, and `method y($v) { ... }` is a
  syntax error. The [subroutine cases](test/corpus/subroutine.txt) from "method
  declaration at end of input" on show both sides.
- To avoid repeatedly scanning the rest of a file, declaration lookahead
  stops after 4,096 characters, excluding the name. The same limit applies
  to blanks and comments before `=>` or `}` when recognizing autoquoted
  keywords. Longer gaps can change the parse.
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
