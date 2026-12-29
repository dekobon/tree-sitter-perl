use tree_sitter::{Node, Parser, Tree};

fn parse(source: &str) -> Tree {
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    parser.parse(source, None).unwrap()
}

fn texts<'a>(node: Node, source: &'a str, kind: &str) -> Vec<&'a str> {
    let mut result = Vec::new();
    if node.kind() == kind {
        result.push(&source[node.byte_range()]);
    }
    for i in 0..node.child_count() {
        result.extend(texts(node.child(i).unwrap(), source, kind));
    }
    result
}

fn check(source: &str, expected: &[(&str, &[&str])]) {
    let tree = parse(source);
    let root = tree.root_node();
    assert!(!root.has_error(), "{:?}: {}", source, root.to_sexp());
    assert_eq!(root.end_byte(), source.len());
    for &(kind, want) in expected {
        assert_eq!(texts(root, source, kind), want, "{} in {:?}", kind, source);
    }
}

#[test]
fn comments_and_pod_stop_before_the_next_statement() {
    for (kind, block) in [
        ("comments", "# c\0"),
        ("comments", "#\0"),
        ("comments", "# c\0tail"),
        ("pod_statement", "=pod\n\ndoc\0 =StillPod + ;\n\n=cut"),
        ("pod_statement", "=pod\n\nx\n\n=cut\0foo"),
    ] {
        check(
            &format!("{}\nmy $x = 1;\n", block),
            &[(kind, &[block]), ("binary_expression", &["my $x = 1"])],
        );
    }
    check("#\0", &[("comments", &["#\0"])]);
    for source in [
        "s{a} # comment\0 still comment\n{b};",
        "tr{a} # comment\0 still comment\n{b};",
        "(foo # comment\0\n => 1);",
        "(for # comment\0\n => 1);",
    ] {
        check(source, &[]);
    }
}

#[test]
fn data_runs_to_eof() {
    for marker in ["__DATA__", "__END__"] {
        let data = format!("{}\nnot code \0 @@@ still data (\n\0", marker);
        check(
            &format!("my $x = 3;\n{}", data),
            &[("special_literal", &[&data])],
        );
    }
}

#[test]
fn heredocs_require_the_complete_identifier() {
    for (label, body, end, interpolated) in [
        ("'EOF'", "hello\0world", "EOF", false),
        ("EOF", "hello\0$x", "EOF", true),
        ("EOF", "EOF\0foo\nmore", "EOF", false),
        ("EOF", "EOF\t\0text", "EOF", false),
        ("'A\0B'", "A\nA\0C", "A\0B", false),
        ("'A\0B'", "A\0B more", "A\0B", false),
        ("'A\0B'", "A\0B\rprint 1;", "A\0B", false),
    ] {
        let source = format!("my $x = <<{};\n{}\n{}\nmy $y = 1;\n", label, body, end);
        let tree = parse(&source);
        let root = tree.root_node();
        assert!(!root.has_error(), "{:?}: {}", source, root.to_sexp());
        let bodies = texts(root, &source, "heredoc_body_statement");
        assert_eq!(bodies.len(), 1);
        assert!(bodies[0].ends_with(&format!("{}\n{}", body, end)));
        assert_eq!(texts(root, &source, "heredoc_end_identifier"), [end]);
        assert_eq!(
            texts(root, &source, "interpolation").len(),
            usize::from(interpolated)
        );
        assert_eq!(
            texts(root, &source, "binary_expression").last(),
            Some(&"my $y = 1")
        );
    }
    check(
        "my $x = <<'A\0B';\r\nbody\r\nA\0B\r\nmy $y = 1;\r\n",
        &[("heredoc_end_identifier", &["A\0B"])],
    );
    let source = "my $x = <<'A\0B';\nbody\nA\0B";
    check(source, &[("heredoc_end_identifier", &["A\0B"])]);
    assert!(parse(&format!("{}\r", source)).root_node().has_error());
}

#[test]
fn quote_like_content() {
    for expression in [
        "'a\0b'",
        "q(a\0b)",
        "q{a{\0}b}",
        "\"a\0b\"",
        "qq(a\0b)",
        "qq{a{\0}b}",
        "`a\0b`",
        "qx(a\0b)",
        "/a\0b/",
        "/[a\0b]/",
        "/a\\\0b/",
        "/[a\\\0b]/",
        "m(a\0b)",
        "qr{a\0b}",
        "s/a\0b/c\0d/",
        "tr/a\0b/c\0d/",
        "y/\0/b/",
        "\"${hash{\\\"a\0b\\\"}}\"",
        "\"$hash{\\\"a\0b\\\"}\"",
    ] {
        check(
            &format!("{};\nmy $y = 1;", expression),
            &[("binary_expression", &["my $y = 1"])],
        );
    }
    check("qw(a\0b c);", &[("list_item", &["a\0b", "c"])]);
    check("qw(\0 a\0 \0b);", &[("list_item", &["\0", "a\0", "\0b"])]);
}

#[test]
fn generated_lexer_range_limit() {
    // Revisit this workaround when the generator can include both endpoints.
    check("#\0\u{10fffe}", &[("comments", &["#\0\u{10fffe}"])]);
    assert!(parse("#\u{10ffff}").root_node().has_error());
}

#[test]
fn bare_nul_is_an_error() {
    for source in ["my $x = 1;\0\n", "\0", "my $x = 1;\n\0\nmy $y = 2;"] {
        let tree = parse(source);
        assert!(texts(tree.root_node(), source, "ERROR").contains(&"\0"));
    }
}
