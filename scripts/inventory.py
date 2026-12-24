"""Validate the assembled release before granting any job publishing rights."""

import hashlib
import json
import subprocess
import sys
import tarfile
import zipfile
from pathlib import Path

from validate import NAME, NPM, check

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
        ((os, arch),) = targets
        expected.remove((python, os, arch))  # also rejects duplicates
        with zipfile.ZipFile(path) as wheel:
            names = wheel.namelist()
            check(
                all(
                    n.startswith((MODULE + "/", f"{MODULE}-{version}.dist-info/"))
                    for n in names
                ),
                path.name,
            )
            check(
                any(
                    n.startswith(MODULE + "/_binding.") and n.endswith((".so", ".pyd"))
                    for n in names
                ),
                path.name,
            )
            for file in QUERIES | {"py.typed", "__init__.py", "__init__.pyi"}:
                check(f"{MODULE}/{file}" in names, file)
    check(not expected, f"missing wheels: {sorted(expected)}")


def check_archive(path, prefix, extra):
    tracked = set(
        subprocess.check_output(["git", "ls-files", "-z"], text=True).split("\0")
    )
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
        for entry in archive:
            if entry.isdir():
                continue
            name = entry.name.removeprefix(prefix + "/")
            check(
                name != entry.name and entry.isfile() and ".." not in Path(name).parts,
                entry.name,
            )
            check(name.casefold() not in names, f"duplicate file: {name}")
            names.add(name.casefold())
            check(
                name in tracked or name in generated,
                f"untracked archive member: {name}",
            )
            if name.startswith(("src/", "bindings/c/native/", "queries/")):
                check(
                    archive.extractfile(entry).read() == Path(name).read_bytes(),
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
        missing = {
            n for n in required | extra if f"{prefix}/{n}" not in archive.getnames()
        }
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
        PREBUILDS | {"bindings/node/index.js", "binding.gyp"},
    )
    check_archive(
        directory / f"{base}.crate",
        base,
        {"Cargo.lock", "Cargo.toml", "bindings/rust/lib.rs"},
    )
    check_archive(
        directory / f"{base}-c.tar.gz",
        base,
        {"Makefile", "CMakeLists.txt", "bindings/c/dekobon/tree-sitter-perl.h"},
    )
    check_archive(
        directory / f"{python}.tar.gz",
        python,
        {"setup.py", "pyproject.toml", f"bindings/python/{MODULE}/binding.c"},
    )
    check(
        json.loads((directory / "sbom.spdx.json").read_text())["packages"], "empty SBOM"
    )
    check((directory / "release-notes.md").read_text().strip(), "missing notes")
    lines = [f"{digest(directory / name)}  {name}\n" for name in sorted(files)]
    (directory / "SHA256SUMS").write_text("".join(lines))


if __name__ == "__main__":
    inventory(Path(sys.argv[1]), sys.argv[2])
