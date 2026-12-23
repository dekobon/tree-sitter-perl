import sys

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
            include_dirs=["src", "bindings/c"],
            define_macros=[("TREE_SITTER_HIDE_SYMBOLS", None)],
            extra_compile_args=(
                ["/std:c11", "/utf-8"] if sys.platform == "win32"
                else ["-std=c11", "-fvisibility=hidden"]
            ),
        )
    ]
)
