use tree_sitter::{InputEdit, Parser, Point};

#[test]
fn edit_unicode_heredoc() {
    check_edit("print <<EOF;\nλ🐪\nEOF\n", "λ");
}

#[test]
fn nested_quotes_and_recovery() {
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    let nested = format!("my $x = q{}text{};\n", "{".repeat(4096), "}".repeat(4096));
    let source = nested.repeat(32);
    let started = std::time::Instant::now();
    let tree = parser.parse(&source, None).unwrap();
    assert!(!tree.root_node().has_error());
    assert_eq!(tree.root_node().end_byte(), source.len());
    assert!(
        started.elapsed().as_secs() < 10,
        "nested delimiter regression"
    );
    let broken = parser.parse("sub broken { my $x = ;", None).unwrap();
    assert!(broken.root_node().has_error());
    assert!(!parser
        .parse("my $x = 1;", None)
        .unwrap()
        .root_node()
        .has_error());
}

#[test]
fn edit_autoquoted_keys() {
    // Appending x turns a keyword into an ordinary key, or a single-letter
    // file-test spelling into a longer dash key.
    check_edit("my $v = $h{and};\n", "{and");
    check_edit("my $v = $r->{-x};\n", "{-x");
    check_edit("my %h = (not => 1, -and => 2);\n", "-and");
    check_edit("my %h = (not => 1, -and => 2);\n", "(not");
}

#[test]
fn edit_second_heredoc() {
    check_edit("print(<<A, <<B);\nfirst\nA\nsecond\nB\n1;\n", "sec");
}

#[test]
fn edit_substitution_replacement() {
    // The runtime may reparse the whole substitution. test/scanner.c forces separator replay.
    check_edit("$y =~ s{a}{b}g;\n$z = 2;\n", "b");
}

fn check_edit(source: &str, before_edit: &str) {
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    let mut old = parser.parse(source, None).unwrap();
    assert!(!old.root_node().has_error(), "{}", source);
    let offset = source.find(before_edit).unwrap() + before_edit.len();
    let prefix = &source[..offset];
    let point = Point::new(
        prefix.matches('\n').count(),
        prefix.rsplit('\n').next().unwrap().len(),
    );
    old.edit(&InputEdit {
        start_byte: offset,
        old_end_byte: offset,
        new_end_byte: offset + 1,
        start_position: point,
        old_end_position: point,
        new_end_position: Point::new(point.row, point.column + 1),
    });
    let mut edited = source.to_owned();
    edited.insert(offset, 'x');
    let incremental = parser.parse(&edited, Some(&old)).unwrap();
    let fresh = parser.parse(&edited, None).unwrap();
    assert!(!fresh.root_node().has_error());
    compare(incremental.root_node(), fresh.root_node());
}

fn compare(actual: tree_sitter::Node, expected: tree_sitter::Node) {
    assert_eq!(actual.kind(), expected.kind());
    assert_eq!(actual.range(), expected.range());
    assert_eq!(actual.is_missing(), expected.is_missing());
    assert_eq!(actual.child_count(), expected.child_count());
    for i in 0..actual.child_count() {
        compare(actual.child(i).unwrap(), expected.child(i).unwrap());
    }
}
