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

You’ll need Git, Node.js with npm, Python, and a C/C++ build toolchain.
For development, use Node.js 22 (22.22.2 or later), 24 (24.15.0 or later),
or 26+. The following commands use the grammar in this checkout:

```sh
git clone https://github.com/dekobon/tree-sitter-perl.git
cd tree-sitter-perl
npm ci
npx tree-sitter parse examples/heredoc.pl
```

If the Linux CLI binary reports a missing `GLIBC` version, use Cargo to build
the locked CLI version locally. Run these commands after `npm ci` so both
`npx` and the npm scripts use the local build:

```sh
version=$(node -p 'require("./node_modules/tree-sitter-cli/package.json").version')
cargo install tree-sitter-cli --version "$version" --locked --root node_modules/.local
ln -sf ../.local/bin/tree-sitter node_modules/.bin/tree-sitter
npm test
```

Run `npm run test:scaling` after `npm ci` to check full-parse scaling for
repeated dash-prefixed keys. The check compares median times at 100, 200, and
400 keys with ordinary keys, quoted keys, and logical `and` as controls.
It checks that the parser retains every dash key and fat comma and confines
errors to malformed endings. A 400/100 growth ratio over 9 is retried once to tolerate
noise. Run on an otherwise idle machine for the most reliable results.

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

## Language bindings

All six bindings use the same generated parser and external scanner. The
examples below use a local checkout so you can try them before a release.
The grammar keeps the name `perl`. All six packages use fork-specific names.
See the [v2 migration guide](docs/migration.md) for changes from v1.

| Binding | Package or library | Working example |
|---|---|---|
| C | `libdekobon-tree-sitter-perl` | [Parse a heredoc](bindings/c/test.c) |
| Go | `github.com/dekobon/tree-sitter-perl/v2/bindings/go` | [Parse a heredoc](bindings/go/binding_test.go) |
| Node.js | `@dekobon/tree-sitter-perl` | [Parse a require expression](bindings/node/binding_test.js) |
| Python | `dekobon-tree-sitter-perl` | [Parse a heredoc](bindings/python/tests/test_binding.py) |
| Rust | `dekobon-tree-sitter-perl` | [Reparse after an edit](tests/incremental.rs) |
| Swift | `DekobonTreeSitterPerl` | [Parse a heredoc](bindings/swift/TreeSitterPerlTests/TreeSitterPerlTests.swift) |

### Python

In a Python 3.11+ virtual environment, run `python -m pip install '.[core]'`
from this checkout. The `core` extra installs the Tree-sitter runtime.

```python
from tree_sitter import Language, Parser
import dekobon_tree_sitter_perl as perl

parser = Parser(Language(perl.language()))
print(parser.parse(b"require Foo;").root_node)
```

### Node.js

After running `npm ci` in this checkout, run
`npm install tree-sitter@0.25 ../tree-sitter-perl` in a neighboring Node.js
project. In an ES module:

```js
import Parser from "tree-sitter";
import perl from "@dekobon/tree-sitter-perl";

const parser = new Parser();
parser.setLanguage(perl);
console.log(parser.parse("require Foo;").rootNode.toString());
```

### Rust

Add the following to your application's `Cargo.toml`:

```toml
[dependencies]
tree-sitter = "0.27.3"
dekobon-tree-sitter-perl = { path = "../tree-sitter-perl" }
```

```rust
let mut parser = tree_sitter::Parser::new();
parser.set_language(&dekobon_tree_sitter_perl::LANGUAGE.into()).unwrap();
let tree = parser.parse("require Foo;", None).unwrap();
println!("{}", tree.root_node().to_sexp());
```

### Go

Use Go 1.23+ with cgo enabled and a C compiler. From a neighboring Go module,
run `go mod edit -replace github.com/dekobon/tree-sitter-perl/v2=../tree-sitter-perl`
and `go get github.com/dekobon/tree-sitter-perl/v2/bindings/go github.com/tree-sitter/go-tree-sitter@v0.25.0`.
Use module mode (`go build -mod=mod` if your project has a `vendor/` directory).
`go mod vendor` omits C sources and headers used by both the grammar and runtime.

```go
package main

import (
    "fmt"
    perl "github.com/dekobon/tree-sitter-perl/v2/bindings/go"
    sitter "github.com/tree-sitter/go-tree-sitter"
)

func main() {
    parser := sitter.NewParser()
    defer parser.Close()
    if err := parser.SetLanguage(sitter.NewLanguage(perl.Language())); err != nil {
        panic(err)
    }
    tree := parser.Parse([]byte("require Foo;"), nil)
    defer tree.Close()
    fmt.Println(tree.RootNode().ToSexp())
}
```

### C

Install the Tree-sitter runtime and development headers (0.25 or later).
Run `make` to build the grammar. To install locally and compile the C example:

```sh
make install PREFIX="$HOME/.local"
export PKG_CONFIG_PATH="$HOME/.local/lib/pkgconfig:${PKG_CONFIG_PATH:-}"
cc bindings/c/test.c -o test-c $(pkg-config --cflags --libs dekobon-tree-sitter-perl tree-sitter)
```

Include `<dekobon/tree-sitter-perl.h>` and pass `dekobon_tree_sitter_perl()` to
`ts_parser_set_language`. CMake exports `dekobon::tree-sitter-perl` via
`find_package(dekobon-tree-sitter-perl CONFIG REQUIRED)`.

### Swift

In `Package.swift`, add `.package(path: "../tree-sitter-perl")` and
`.package(url: "https://github.com/tree-sitter/tree-sitter", .upToNextMinor(from: "0.26.13"))`.
Add the `DekobonTreeSitterPerl` and `TreeSitter` products to your target.

```swift
import TreeSitter
import DekobonTreeSitterPerl

let parser = ts_parser_new()!
defer { ts_parser_delete(parser) }
precondition(ts_parser_set_language(parser, dekobon_tree_sitter_perl()))
let code = "require Foo;"
let tree = ts_parser_parse_string(parser, nil, code, UInt32(code.utf8.count))!
defer { ts_tree_delete(tree) }
print(ts_node_has_error(ts_tree_root_node(tree))) // false
```

## Exploring syntax trees

For queries and code analysis, use [the node types](src/node-types.json) to
look up node names and fields. The [test corpus](test/corpus/) pairs Perl
snippets with their expected trees, including [expressions](test/corpus/expression.txt),
[heredocs](test/corpus/heredoc.txt), and [quote-like operators](test/corpus/quote-like-operators.txt).

The [editor queries](queries/) cover highlighting, tags, lexical variables,
POD injections, folding, and indentation. Use them with the matching parser
version. Rust and Node expose constants such as `HIGHLIGHTS_QUERY`; Python
ships the same files in `dekobon_tree_sitter_perl.queries`. For example,
`importlib.resources.files("dekobon_tree_sitter_perl.queries").joinpath("tags.scm")`
locates the tags query. See [grammar coverage](SPECIFICATION.md).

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
to force a fresh build. To run the binding tests, use the commands below
from the repository root after installing the relevant prerequisites:

```sh
cc -std=c11 -Isrc test/scanner.c -o test-scanner
./test-scanner
make test-c                         # Requires pkg-config and the Tree-sitter runtime
go test ./...
node --test bindings/node/binding_test.js
python bindings/python/tests/test_binding.py
cargo test --locked                 # Includes incremental parsing tests
swift test
```

### Other builds and maintenance

- **WebAssembly:** Run `npm run build-wasm` to build and test
  `dekobon-tree-sitter-perl.wasm` with `web-tree-sitter`.
- **Native Node.js binding:** Run `npm run build`. To create a Node-API
  binary for the current platform in `prebuilds/`, run `npm run pre-build`.
- **Tree-sitter CLI upgrades:** Run `tree-sitter init --update` only in a
  disposable checkout. It overwrites the fork’s Python packaging, Node.js
  loader, and tests. Port relevant template changes manually, then run
  `npm run generate`, `npm test`, and `node --test bindings/node/binding_test.js`.

## Releases

Review the [changelog](CHANGELOG.md) and [release guide](docs/cutting-a-release.md).
Run the [Release workflow](.github/workflows/release.yml) manually for a
build-only rehearsal. A verified, signed release tag starts publication.
Go and Swift use the same tag. Download the C archive, WASM parser and
package files from [GitHub Releases](https://github.com/dekobon/tree-sitter-perl/releases).

## Related project

[dekobon/tree-sitter-groovy](https://github.com/dekobon/tree-sitter-groovy/)
is a Tree-sitter grammar for Apache Groovy, including Jenkins pipelines and
Gradle build scripts.

## License

[MIT](LICENSE)
