"""Check the release contract before building anything. Requires Python 3.11+."""

import json
import re
import sys
import tomllib
from pathlib import Path

NAME = "dekobon-tree-sitter-perl"
NPM = "@dekobon/tree-sitter-perl"
REPO = "github.com/dekobon/tree-sitter-perl"


def check(condition, message):
    if not condition:
        raise ValueError(message)


def validate(tag=None):
    config = json.loads(Path("tree-sitter.json").read_text())
    meta = config["metadata"]
    version = meta["version"]
    check(
        re.fullmatch(r"2\.(0|[1-9]\d*)\.(0|[1-9]\d*)", version),
        "expected stable v2 version",
    )
    check(tag is None or tag == f"v{version}", "tag does not match tree-sitter.json")
    check(
        meta["namespace"] == "io.github.dekobon.tree-sitter-perl", "grammar namespace"
    )
    check(meta["links"]["repository"] == f"https://{REPO}", "grammar repository")
    (grammar,) = config["grammars"]
    check(
        grammar["name"] == "perl" and grammar["scope"] == "source.perl",
        "grammar identity",
    )
    lock = json.loads(Path("package-lock.json").read_text())
    npm = json.loads(Path("package.json").read_text())
    check(npm["repository"] == "github:dekobon/tree-sitter-perl", "npm repository")
    check(
        "publishConfig" not in npm, "publication targets belong to the release workflow"
    )
    crates = tomllib.loads(Path("Cargo.lock").read_text())["package"]
    (root,) = (crate for crate in crates if "source" not in crate)
    for path, package, expected in [
        ("package.json", npm, NPM),
        ("package-lock.json", lock, NPM),
        ("npm root", lock["packages"][""], NPM),
        ("Cargo.toml", tomllib.loads(Path("Cargo.toml").read_text())["package"], NAME),
        ("Cargo.lock", root, NAME),
        (
            "pyproject.toml",
            tomllib.loads(Path("pyproject.toml").read_text())["project"],
            NAME,
        ),
    ]:
        check(
            (package["name"], package["version"]) == (expected, version),
            f"{path}: expected {expected} {version}",
        )
    for path, fragments in {
        "Makefile": [f"VERSION := {version}\n", f"LANGUAGE_NAME := {NAME}\n"],
        "CMakeLists.txt": [
            f'VERSION "{version}"',
            f"project({NAME}\n",
            "NAMESPACE dekobon::",
        ],
        "go.mod": [f"module {REPO}/v2\n"],
        "Package.swift": [
            '.library(name: "DekobonTreeSitterPerl", targets: ["DekobonTreeSitterPerl"])'
        ],
        "bindings/c/dekobon/tree-sitter-perl.h": ["*dekobon_tree_sitter_perl(void);"],
        f"bindings/c/{NAME}.pc.in": [f"Name: {NAME}\n", f"-l{NAME}\n"],
        "src/parser.c": [
            f".{part}_version = {number},"
            for part, number in zip(("major", "minor", "patch"), version.split("."))
        ],
    }.items():
        text = Path(path).read_text()
        for fragment in fragments:
            check(fragment in text, f"{path}: expected {fragment!r}")
    return release_notes(Path("CHANGELOG.md").read_text(), version)


def release_notes(text, version):
    sections = re.split(r"^## ", text, flags=re.M)[1:]
    matches = [
        s.split("\n", 1)[1].strip() for s in sections if s.startswith(f"[{version}]\n")
    ]
    check(len(matches) == 1, f"CHANGELOG.md: expected one ## [{version}] section")
    (notes,) = matches
    check(notes, f"CHANGELOG.md: empty release notes for {version}")
    return notes


if __name__ == "__main__":
    print(validate(*sys.argv[1:]))
