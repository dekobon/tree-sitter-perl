import unittest
from importlib.resources import files

from tree_sitter import Language, Parser, Query, QueryCursor

import dekobon_tree_sitter_perl as perl
from dekobon_tree_sitter_perl import queries


class TestPerl(unittest.TestCase):
    def test_queries(self):
        language = Language(perl.language())
        root = Parser(language).parse(
            b"sub hello { my $x = 10; return $x; }\nhello();\n=pod\ntext\n=cut\n"
        ).root_node
        self.assertFalse(root.has_error, str(root))
        for name, capture, text in [
            ("highlights", "number", b"10"),
            ("tags", "name", b"hello"),
            ("locals", "local.definition", b"$x"),
            ("injections", "injection.content", b"=pod"),
            ("folds", "fold", b"{"),
            ("indents", "indent.begin", b"{"),
        ]:
            with self.subTest(name=name):
                source = files(queries).joinpath(f"{name}.scm").read_text(encoding="utf-8")
                captures = QueryCursor(Query(language, source)).captures(root)
                self.assertTrue(any(n.text.startswith(text) for n in captures[capture]))

    def test_list_declarations(self):
        language = Language(perl.language())
        root = Parser(language).parse(
            b"my ($x, $y, @rest) = @_; state ($a, $b) = (1, 2); our ($pkg, $other);"
        ).root_node
        self.assertFalse(root.has_error, str(root))
        source = files(queries).joinpath("locals.scm").read_text(encoding="utf-8")
        captures = QueryCursor(Query(language, source)).captures(root)
        self.assertCountEqual(
            [node.text for node in captures["local.definition"]],
            [b"$x", b"$y", b"@rest", b"$a", b"$b"],
        )

    def test_heredoc(self):
        parser = Parser(Language(perl.language()))
        root = parser.parse(b"print <<EOF;\nhello\nEOF\n").root_node
        self.assertFalse(root.has_error, str(root))
        self.assertEqual(
            [child.type for child in root.named_children],
            ["call_expression_with_spaced_args", "heredoc_body_statement"],
        )


if __name__ == "__main__":
    unittest.main()
