import unittest
from importlib.resources import files

import dekobon_tree_sitter_perl as perl
from dekobon_tree_sitter_perl import queries

from tree_sitter import Language, Parser, Query, QueryCursor


class TestPerl(unittest.TestCase):
    def assert_highlights(
        self, source: bytes, expected: dict[str, list[tuple[int, int]]]
    ) -> None:
        language = Language(perl.language())
        root = Parser(language).parse(source).root_node
        self.assertFalse(root.has_error, str(root))
        query = files(queries).joinpath("highlights.scm").read_text(encoding="utf-8")
        # Keep every match so conflicting captures on the same span are visible.
        matches = QueryCursor(Query(language, query)).matches(root)
        self.assertCountEqual(
            [
                (name, node.byte_range)
                for _, groups in matches
                for name, nodes in groups.items()
                if name in expected
                for node in nodes
            ],
            [(name, span) for name, spans in expected.items() for span in spans],
        )

    def test_loop_keywords_as_keys(self) -> None:
        self.assert_highlights(
            b"%h = (foreach::test() => 1);",
            {"function.call": [(15, 19)], "string": [], "keyword": []},
        )
        self.assert_highlights(
            b"%h = (for => 1, foreach => 2); $h{for}; $h{foreach};",
            {
                "string": [(6, 9), (16, 23), (34, 37), (43, 50)],
                "keyword": [],
                "function.call": [],
            },
        )
        self.assert_highlights(
            b"for (@a) {} foreach (@a) {} 1 for @a; 1 foreach @a;",
            {"keyword": [(0, 3), (12, 19), (30, 33), (40, 47)], "string": []},
        )

    def test_switch_keywords(self) -> None:
        self.assert_highlights(
            b"given ($x) { when (1) { 1 } default { 2 } } 1 when $x;",
            {"keyword": [(0, 5), (13, 17), (28, 35), (46, 50)], "function.call": []},
        )
        self.assert_highlights(
            b"default(1); when(2); $h{default} = { when => 3 }; $o->given;",
            {"keyword": []},
        )
        self.assert_highlights(
            b"default(1); when(2); given(3);",
            {"keyword": [], "function.call": [(0, 7), (12, 16), (21, 26)]},
        )
        self.assert_highlights(
            b"my $x = when(1); return when(1);",
            {"function.call": [(8, 12)], "keyword": [(0, 2), (17, 23), (24, 28)]},
        )

    def test_autoquoted_keys_before_fat_commas(self) -> None:
        self.assert_highlights(
            b"$r->{for => 1};", {"string": [(5, 8)], "keyword": []}
        )
        self.assert_highlights(
            b'"$h{sub => 1}";', {"string": [(0, 14), (4, 7)], "keyword": []}
        )
        self.assert_highlights(
            b"(- sub => , 1);", {"string": [(3, 6)], "keyword": []}
        )
        self.assert_highlights(
            b"$r->{- sub { 1 }};", {"string": [], "keyword": [(7, 10)]}
        )

    def test_postfix_last_index(self) -> None:
        self.assert_highlights(
            b"my $n = $arrayref->$#*; print 1;",
            {"comment": [], "function.call": [(24, 29)], "number": [(30, 31)]},
        )
        self.assert_highlights(b"$r->$#*; # real", {"comment": [(9, 15)]})

    def test_braced_scalar_references(self) -> None:
        self.assert_highlights(
            b'print "$^ $~ $^W";', {"variable": [(7, 9), (10, 12), (13, 16)]},
        )
        self.assert_highlights(
            b"${$_[0]} = 1; ${$ref} = 1;",
            {"variable": [(2, 4), (16, 20)]},
        )

    def test_braced_interpolation(self) -> None:
        self.assert_highlights(
            b'my $x = "${var1}!"; print 1;',
            {"variable": [(3, 5), (9, 16)], "function.call": [(20, 25)]},
        )
        self.assert_highlights(
            b'qq{${var1}suffix};', {"variable": [(3, 10)]},
        )
        self.assert_highlights(
            b'"${main::values[0]} ${pkg::map{key}} ${^UTF8CACHE}";',
            {"variable": [(3, 15), (22, 30), (37, 50)]},
        )

    def test_nested_interpolation(self) -> None:
        self.assert_highlights(
            b'print "{ $x }", qq{ { $x } }, qq!{ $x }!;',
            {"variable": [(9, 11), (22, 24), (35, 37)]},
        )

    def test_regex_patterns(self) -> None:
        self.assert_highlights(
            b"$x =~ m!hello!; my $r = qr/hello/; $x =~ s/hello/bye/; $x =~ /hello/;",
            {"string.regexp": [(8, 13), (27, 32), (43, 48), (62, 67)]},
        )
        self.assert_highlights(
            b"$x =~ s{a$pat}{b$rep}g;",
            {"string.regexp": [(8, 13)], "variable": [(0, 2), (9, 13), (16, 20)]},
        )

    def test_queries(self) -> None:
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
                self.assertTrue(any((n.text or b"").startswith(text) for n in captures[capture]))

    def test_list_declarations(self) -> None:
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

    def test_declaration_parameters(self) -> None:
        language = Language(perl.language())
        source = files(queries).joinpath("locals.scm").read_text(encoding="utf-8")
        query = Query(language, source)
        for keyword in (b"method", b"func"):
            root = Parser(language).parse(
                keyword + b" greet($x, $name = $default) { return $name; }"
            ).root_node
            self.assertFalse(root.has_error, str(root))
            captures = QueryCursor(query).captures(root)
            self.assertIn(
                "function_definition_without_sub", [n.type for n in captures["local.scope"]]
            )
            self.assertCountEqual(
                [n.text for n in captures["local.definition"]], [b"$x", b"$name"]
            )

    def test_heredoc(self) -> None:
        parser = Parser(Language(perl.language()))
        root = parser.parse(b"print <<EOF;\nhello\nEOF\n").root_node
        self.assertFalse(root.has_error, str(root))
        self.assertEqual(
            [child.type for child in root.named_children],
            ["call_expression_with_spaced_args", "heredoc_body_statement"],
        )


if __name__ == "__main__":
    unittest.main()
