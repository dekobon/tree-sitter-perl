# tree-sitter-perl

A [Tree-sitter](https://tree-sitter.github.io/tree-sitter/) grammar for
[Perl](https://www.perl.org/). Use it to inspect the syntax of Perl scripts
(`.pl`), modules (`.pm`), and tests (`.t`), or to update a syntax tree as
someone edits a file.

This is a fork of [ganezdragon/tree-sitter-perl](https://github.com/ganezdragon/tree-sitter-perl/).
We’re grateful to Ganesan and the upstream contributors for the original grammar.
We’d be more than happy to merge our changes back upstream or transfer this
project to an official maintainer or organization in the Perl or Tree-sitter
community.

## What’s different in this fork?

- **`require` in expressions.** The grammar handles assignments such as
  `$h{require} = require 'test.pm';` and respects operator precedence around
  `require` ([upstream PR #64](https://github.com/ganezdragon/tree-sitter-perl/pull/64)).
- **Heredocs.** Each queued heredoc keeps its own indentation and interpolation
  settings across edits ([upstream PR #66](https://github.com/ganezdragon/tree-sitter-perl/pull/66)).
  This fork also prefers a completed heredoc when `print <<EOF;` could otherwise
  be read as a left shift.
- **Nested delimiters.** The scanner counts nesting depth in quote-like
  operators such as `q{one {two}}` without making a recursive call for each
  level ([upstream PR #68](https://github.com/ganezdragon/tree-sitter-perl/pull/68)).

## Try the parser

You’ll need Git, Node.js with npm, and a C/C++ build toolchain. To try this
fork’s changes, build from the checkout below. The npm package name in
[`package.json`](package.json) still refers to upstream.

```sh
git clone https://github.com/dekobon/tree-sitter-perl.git
cd tree-sitter-perl
npm ci
npx tree-sitter parse examples/heredoc.pl
```

The [example](examples/heredoc.pl) starts with two heredocs in one call:

```perl
print (<<THIS, <<THAT);
this is the text
THIS
that that that hat
THAT
```

Look for two `heredoc_initializer` nodes inside the call. The two
`heredoc_body_statement` nodes follow the call in the same order. Replace
`examples/heredoc.pl` with your own file to inspect its syntax tree.

## Using the grammar in a tool

The repository includes bindings for [C](bindings/c/), [Node.js](bindings/node/),
and [Rust](bindings/rust/). The [Rust example](bindings/rust/lib.rs) shows how
to load the grammar and parse a string.

For queries and code analysis, use [the node types](src/node-types.json) to
look up node names and fields. The [test corpus](test/corpus/) pairs Perl
snippets with their expected trees, including [expressions](test/corpus/expression.txt),
[heredocs](test/corpus/heredoc.txt), and [quote-like operators](test/corpus/quote-like-operators.txt).

## Development

Edit [the grammar](grammar.js) for syntax rules or [the external scanner](src/scanner.c)
for context-sensitive tokens such as heredoc delimiters. Add a corpus case
that shows the expected tree, then run:

```sh
npm run generate  # Regenerate the parser after grammar changes
npm test          # Compare parse trees with the test corpus
npm run example   # Parse every file in examples/ and report statistics
```

If you switch branches and see unexpected results, run `npm test -- --rebuild`
to force a fresh build. For scanner changes, also run the C tests and the
incremental parsing tests (requires Rust and Cargo):

```sh
cc -std=c11 -Isrc test/scanner.c -o test-scanner
./test-scanner
cargo test --test incremental
```

### Other builds and maintenance

- **WebAssembly:** Run `npm run build-wasm` with Docker running.
- **Native Node.js binding:** Run `npm run build`. The separate
  `npm run pre-build` script targets Electron.
- **Tree-sitter CLI upgrades:** After updating `tree-sitter-cli`, run
  `npm run update-bindings` and `npm run generate`. Review the generated
  changes and rerun the tests.

## Related project

[dekobon/tree-sitter-groovy](https://github.com/dekobon/tree-sitter-groovy/)
is a Tree-sitter grammar for Apache Groovy, including Jenkins pipelines and
Gradle build scripts.

## License

[MIT](LICENSE)
