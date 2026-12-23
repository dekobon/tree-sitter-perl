package tree_sitter_perl_test

import (
	"testing"

	perl "github.com/dekobon/tree-sitter-perl/v2/bindings/go"
	sitter "github.com/tree-sitter/go-tree-sitter"
)

func TestParseHeredoc(t *testing.T) {
	parser := sitter.NewParser()
	defer parser.Close()
	if err := parser.SetLanguage(sitter.NewLanguage(perl.Language())); err != nil {
		t.Fatal(err)
	}
	tree := parser.Parse([]byte("print <<EOF;\nhello\nEOF\n"), nil)
	if tree == nil {
		t.Fatal("parse returned no tree")
	}
	defer tree.Close()
	root := tree.RootNode()
	if root.HasError() || root.NamedChildCount() != 2 || root.NamedChild(1).Kind() != "heredoc_body_statement" {
		t.Fatalf("unexpected tree: %s", root.ToSexp())
	}
}
