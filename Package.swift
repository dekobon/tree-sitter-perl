// swift-tools-version:5.8

import PackageDescription

let package = Package(
    name: "TreeSitterPerl",
    platforms: [.macOS(.v10_13), .iOS(.v11)],
    products: [
        .library(name: "TreeSitterPerl", targets: ["TreeSitterPerl"]),
    ],
    dependencies: [
        .package(url: "https://github.com/tree-sitter/tree-sitter", .upToNextMinor(from: "0.26.13")),
    ],
    targets: [
        .target(name: "TreeSitterPerl",
                path: ".",
                exclude: [
                    "binding.gyp",
                    "bindings/swift",
                    "bindings/go",
                    "bindings/node",
                    "bindings/python",
                    "bindings/rust",
                    "bindings/c/tree-sitter-perl.pc.in",
                    "test",
                    "tests",
                    "Cargo.toml",
                    "examples",
                    "grammar.js",
                    "LICENSE",
                    "package-lock.json",
                    "package.json",
                    "README.md",
                    "src/grammar.json",
                    "src/node-types.json",
                ],
                sources: [
                    "src/parser.c",
                    "src/scanner.c",
                ],
                publicHeadersPath: "bindings/c/tree_sitter",
                cSettings: [.headerSearchPath("src")]),
        .testTarget(
            name: "TreeSitterPerlTests",
            dependencies: ["TreeSitterPerl", .product(name: "TreeSitter", package: "tree-sitter")],
            path: "bindings/swift/TreeSitterPerlTests"
        ),
    ],
    cLanguageStandard: .c11
)
