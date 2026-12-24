import sys
from pathlib import Path

from setuptools import Extension, setup

setup(
    ext_modules=[
        Extension(
            "dekobon_tree_sitter_perl._binding",
            sources=[
                "bindings/python/dekobon_tree_sitter_perl/binding.c",
                "bindings/c/native/language.c",
                "bindings/c/native/external.c",
            ],
            # The native wrappers include the generated parser and scanner.
            depends=[
                "src/parser.c",
                "src/scanner.c",
                "bindings/c/native/namespace.h",
                "bindings/c/dekobon/tree-sitter-perl.h",
                *sorted(path.as_posix() for path in Path("src/tree_sitter").glob("*.h")),
            ],
            include_dirs=["src", "bindings/c"],
            define_macros=[("TREE_SITTER_HIDE_SYMBOLS", None)],
            extra_compile_args=(
                ["/std:c11", "/utf-8"] if sys.platform == "win32"
                else ["-std=c11", "-fvisibility=hidden"]
            ),
        )
    ]
)
