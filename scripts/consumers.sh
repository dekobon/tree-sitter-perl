#!/usr/bin/env bash
# Exercise the README clients from outside the checkout. Pass a verified tag
# on a release push; rehearsals resolve the checkout directly.
set -euo pipefail
root=$PWD
work=$(mktemp -d "${RUNNER_TEMP:-${TMPDIR:-/tmp}}/consumers.XXXXXXXX")
tag=${2:-}
repo=github.com/dekobon/tree-sitter-perl
snippet() {
  awk -v lang="$1" '$0 == "```" lang {capture=1; next} capture && $0 == "```" {exit} capture' "$root/README.md"
}
cd "$work"
case "$1" in
  go)
    go mod init example.org/consumer
    snippet go > main.go
    if [[ -z $tag ]]; then
      go mod edit -replace "$repo/v2=$root"
      tag=v2.0.0
    fi
    go get "$repo/v2/bindings/go@$tag" github.com/tree-sitter/go-tree-sitter@v0.25.0
    go run . | grep require_statement
    ;;
  swift)
    dependency=".package(name: \"tree-sitter-perl\", path: \"$root\")"
    if [[ -n $tag ]]; then
      dependency=".package(url: \"https://$repo\", exact: \"${tag#v}\")"
    fi
    cat > Package.swift <<EOF
// swift-tools-version:5.8
import PackageDescription
let package = Package(name: "Consumer", dependencies: [
    $dependency,
    .package(url: "https://github.com/tree-sitter/tree-sitter", .upToNextMinor(from: "0.26.13")),
], targets: [.executableTarget(name: "Consumer", dependencies: [
    .product(name: "DekobonTreeSitterPerl", package: "tree-sitter-perl"),
    .product(name: "TreeSitter", package: "tree-sitter"),
])])
EOF
    mkdir -p Sources/Consumer
    snippet swift > Sources/Consumer/main.swift
    swift run | grep -x false
    ;;
  rust)
    version=$(node -p "require('$root/package.json').version")
    tar -xf "$root/target/package/dekobon-tree-sitter-perl-$version.crate"
    cargo new --vcs none client
    cd client
    snippet toml | sed "1d;s@../tree-sitter-perl@../dekobon-tree-sitter-perl-$version@" >> Cargo.toml
    { echo 'fn main() {'; snippet rust; echo '}'; } > src/main.rs
    cargo run | grep require_statement
    ;;
  *) exit 2 ;;
esac
