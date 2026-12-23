// swift-tools-version:5.8

import PackageDescription

let package = Package(
    name: "DekobonTreeSitterPerl",
    platforms: [.macOS(.v10_13), .iOS(.v11)],
    products: [
        .library(name: "DekobonTreeSitterPerl", targets: ["DekobonTreeSitterPerl"]),
    ],
    dependencies: [
        .package(url: "https://github.com/tree-sitter/tree-sitter", .upToNextMinor(from: "0.26.13")),
    ],
    targets: [
        .target(name: "DekobonTreeSitterPerl",
                path: ".",
                exclude: [
                    "binding.gyp",
                    "bindings/swift",
                    "bindings/go",
                    "bindings/node",
                    "bindings/python",
                    "bindings/rust",
                    "bindings/c/dekobon-tree-sitter-perl.pc.in",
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
                    "bindings/c/native/language.c",
                    "bindings/c/native/external.c",
                ],
                publicHeadersPath: "bindings/c/dekobon",
                cSettings: [.headerSearchPath("src")]),
        .testTarget(
            name: "TreeSitterPerlTests",
            dependencies: ["DekobonTreeSitterPerl", .product(name: "TreeSitter", package: "tree-sitter")],
            path: "bindings/swift/TreeSitterPerlTests"
        ),
    ],
    cLanguageStandard: .c11
)
