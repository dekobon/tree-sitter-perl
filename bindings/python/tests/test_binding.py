import unittest

from tree_sitter import Language, Parser

import dekobon_tree_sitter_perl as perl


class TestPerl(unittest.TestCase):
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
