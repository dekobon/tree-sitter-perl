"""Validate the assembled release before granting any job publishing rights."""

import hashlib
import json
import subprocess
import sys
import tarfile
import zipfile
from email.parser import BytesHeaderParser
from pathlib import Path

from validate import NAME, NPM, check, validate

MODULE = NAME.replace("-", "_")
QUERIES = {
    f"{name}.scm"
    for name in ("highlights", "tags", "locals", "injections", "folds", "indents")
}
PREBUILDS = {
    f"prebuilds/{platform}/tree-sitter-perl{'.glibc' if platform.startswith('linux') else ''}.node"
    for platform in (
        "linux-x64",
        "linux-arm64",
        "darwin-x64",
        "darwin-arm64",
        "win32-x64",
    )
}
PLATFORMS = {
    "manylinux": ("x86_64", "aarch64"),
    "macosx": ("x86_64", "arm64"),
    "win": ("amd64",),
}


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def check_wheels(paths, version):
    expected = {
        (f"cp3{minor}", os, arch)
        for minor in range(11, 16)
        for os, archs in PLATFORMS.items()
        for arch in archs
    }
    for path in paths:
        name, release, python, abi, platforms = path.stem.split("-")
        check((name, release, python) == (MODULE, version, abi), path.name)
        tags = platforms.split(".")
        targets = [
            (os, arch)
            for os, archs in PLATFORMS.items()
            for arch in archs
            if all(t.startswith(os) and t.endswith("_" + arch) for t in tags)
        ]
        check(len(targets) == 1, f"unexpected wheel platform: {path.name}")
        os, arch = targets[0]
        target = (python, os, arch)
        check(target in expected, f"unexpected or duplicate wheel: {path.name}")
        expected.remove(target)
        with zipfile.ZipFile(path) as wheel:
            names = wheel.namelist()
            info = f"{MODULE}-{version}.dist-info"
            headers = BytesHeaderParser()
            metadata = headers.parsebytes(wheel.read(f"{info}/METADATA"))
            check(
                (metadata["Name"], metadata["Version"]) == (NAME, version),
                f"wheel identity mismatch: {path.name}",
            )
            wheel_info = headers.parsebytes(wheel.read(f"{info}/WHEEL"))
            check(
                set(wheel_info.get_all("Tag", []))
                == {f"{python}-{abi}-{tag}" for tag in tags},
                f"wheel tag mismatch: {path.name}",
            )
            check(
                all(n.startswith((MODULE + "/", info + "/")) for n in names),
                path.name,
            )
            check(
                any(
                    n.startswith(MODULE + "/_binding.")
                    and n.endswith(".pyd" if os == "win" else ".so")
                    for n in names
                ),
                path.name,
            )
            for file in (
                "py.typed",
                "__init__.py",
                "__init__.pyi",
                "queries/__init__.py",
            ):
                check(f"{MODULE}/{file}" in names, file)
            for query in QUERIES:
                check(
                    wheel.read(f"{MODULE}/queries/{query}")
                    == Path("queries", query).read_bytes(),
                    f"query drift: {path.name}: {query}",
                )
    check(not expected, f"missing wheels: {sorted(expected)}")


def check_archive(path, prefix, extra, tracked):
    generated = (
        {".cargo_vcs_info.json", "Cargo.toml.orig"}
        if path.suffix == ".crate"
        else set()
    )
    if prefix == "package":
        generated = PREBUILDS | {f"{NAME}.wasm"}
    elif prefix.startswith(MODULE):
        generated = {"PKG-INFO", "setup.cfg"} | {
            f"bindings/python/{MODULE}.egg-info/{item}"
            for item in (
                "PKG-INFO",
                "SOURCES.txt",
                "dependency_links.txt",
                "requires.txt",
                "top_level.txt",
            )
        }
    with tarfile.open(path) as archive:
        names = set()
        folded = set()
        for entry in archive:
            if entry.isdir():
                continue
            name = entry.name.removeprefix(prefix + "/")
            check(
                name != entry.name and entry.isfile() and ".." not in Path(name).parts,
                entry.name,
            )
            check(name.casefold() not in folded, f"duplicate file: {name}")
            folded.add(name.casefold())
            names.add(name)
            check(
                name in tracked or name in generated,
                f"untracked archive member: {name}",
            )
            # Cargo normalizes the manifest and ships the original beside it.
            source = name
            if path.suffix == ".crate" and name == "Cargo.toml.orig":
                source = "Cargo.toml"
            if source in tracked and not (path.suffix == ".crate" and name == "Cargo.toml"):
                check(
                    archive.extractfile(entry).read() == Path(source).read_bytes(),
                    f"source drift: {name}",
                )
            check(not name.endswith((".o", ".obj", ".a", ".so", ".dll", ".pyc")), name)
        required = {
            "LICENSE",
            "src/parser.c",
            "src/scanner.c",
            "src/tree_sitter/parser.h",
            "bindings/c/native/language.c",
            "bindings/c/native/external.c",
            "bindings/c/native/namespace.h",
        }
        required.update(f"queries/{query}" for query in QUERIES)
        missing = (required | extra) - names
        check(not missing, f"{path}: missing {missing}")
        if prefix == "package":
            manifest = json.load(archive.extractfile("package/package.json"))
            check(
                manifest["name"] == NPM
                and path.name == f"{NAME}-{manifest['version']}.tgz",
                "npm identity",
            )
            check(
                {n for n in names if n.startswith("prebuilds/")} == PREBUILDS,
                "unexpected Node binary",
            )
            wasm = archive.extractfile(f"package/{NAME}.wasm").read()
            check(wasm == (path.parent / f"{NAME}.wasm").read_bytes(), "WASM mismatch")


def inventory(directory, version):
    tracked = set(
        subprocess.check_output(["git", "ls-files", "-z"], text=True)
        .rstrip("\0")
        .split("\0")
    )
    base = f"{NAME}-{version}"
    python = f"{MODULE}-{version}"
    files = {p.name for p in directory.iterdir()}
    wheels = list(directory.glob("*.whl"))
    check_wheels(wheels, version)
    check(
        files - {w.name for w in wheels}
        == {
            f"{base}.tgz",
            f"{base}.crate",
            f"{base}-c.tar.gz",
            f"{python}.tar.gz",
            f"{NAME}.wasm",
            "sbom.spdx.json",
            "release-notes.md",
        },
        f"unexpected release inventory: {files}",
    )
    check_archive(
        directory / f"{base}.tgz",
        "package",
        PREBUILDS
        | {
            "bindings/node/index.js",
            "bindings/node/bun.js",
            "bindings/node/node.js",
            "binding.gyp",
        },
        tracked,
    )
    check_archive(
        directory / f"{base}.crate",
        base,
        {"Cargo.lock", "Cargo.toml", "Cargo.toml.orig", "bindings/rust/lib.rs"},
        tracked,
    )
    check_archive(
        directory / f"{base}-c.tar.gz",
        base,
        {"Makefile", "CMakeLists.txt", "bindings/c/dekobon/tree-sitter-perl.h"},
        tracked,
    )
    check_archive(
        directory / f"{python}.tar.gz",
        python,
        {"setup.py", "pyproject.toml", f"bindings/python/{MODULE}/binding.c"},
        tracked,
    )
    check(
        (directory / f"{NAME}.wasm").read_bytes().startswith(b"\x00asm\x01\x00\x00\x00"),
        f"invalid wasm: {NAME}.wasm",
    )
    check(
        json.loads((directory / "sbom.spdx.json").read_text())["packages"], "empty SBOM"
    )
    check(
        (directory / "release-notes.md").read_text().strip() == validate(f"v{version}"),
        "release-notes.md mismatch",
    )
    lines = [f"{digest(directory / name)}  {name}\n" for name in sorted(files)]
    (directory / "SHA256SUMS").write_text("".join(lines))


if __name__ == "__main__":
    inventory(Path(sys.argv[1]), sys.argv[2])
