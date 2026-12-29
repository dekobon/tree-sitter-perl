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
    check_replacement("my %h = (foreach => 1);", "foreach", "foreach::test()");
    check_replacement("my %h = (foreach::test() => 1);", "::test()", "");
    check_replacement("my %h = (for => 1);", "for", "foreach");
    check_replacement("$h{foreach};", "foreach", "for");
    // Appending x turns a keyword into an ordinary key, or a single-letter
    // file-test spelling into a longer dash key.
    check_edit("my $v = $h{and};\n", "{and");
    check_edit("my $v = $r->{-x};\n", "{-x");
    check_edit("my %h = (not => 1, -and => 2);\n", "-and");
    check_edit("my %h = (not => 1, -and => 2);\n", "(not");
    // Editing outside the token must invalidate its lookahead or left context.
    check_replacement("$h{-foo};", "{-foo", "{1-foo");
    check_replacement("$h{1-foo};", "1-foo", "-foo");
    check_replacement("$h{-x};", "}", " $file}");
    check_replacement("$h{-x $file};", " $file", "");
    check_replacement("(not => 1);", "=>", "");
    check_replacement("(not 1);", " 1", " => 1");
    check_replacement("my %h = (y => 1);", "=> 1", "/a/b/");
    check_replacement("my %h = (y/a/b/);", "/a/b/", " => 1");
    check_replacement("$h{q};", "}", "{foo}}");
    check_replacement("$h{q{foo}};", "{foo}", "");
    // A spaced minus is part of the key only while the keyword stands alone.
    check_replacement("$h{- and};", "- and", "-and");
    check_replacement("$h{- sub};", "}", " { 1 }}");
    check_replacement("$h{- sub { 1 }};", " { 1 }", "");
    check_replacement("$h{- state};", "state", "state $x");
    check_replacement("$h{- not $x};", " $x", "");
    check_replacement("my $s = \"$h{- and}\";", "- and", "- foo()");
    check_edit("my $v = $h{- and};\n", "{- and");
    check_replacement("my %h = (- sub => 1);", " => 1", " { 1 }");
    check_replacement("my %h = (- sub { 1 });", " { 1 }", " => 1");
    check_replacement("my %h = (- state => 1);", "=> 1", "$x");
    check_replacement("@h{- require};", "}", ", 1}");
    // A keyword or a dash key before a fat comma is a key in a slice as well.
    check_replacement("@h{sub => 1};", " => 1", "");
    check_replacement("@h{sub};", "}", " => 1}");
    check_replacement("@h{state => 1, require => 2};", "require", "required");
    check_replacement("@h{-foo => 1};", " => 1", "");
    check_replacement("$r->{for};", "}", " => 1}");
    check_replacement("$r->{- sub => 1};", " => 1", " { 1 }");
    check_replacement("\"$h{sub => 1}\";", " => 1", "");
    check_replacement("\"${h{state}}\";", "state", "state => 2");
    check_replacement("qq{$r->{-sep => ','}};", " => ','", "");
    // A qualified name that starts with a loop keyword is a call.
    check_replacement("$h{- for};", "for", "for::bar()");
    check_replacement("$h{- for::bar()};", "::bar()", "");
    check_replacement("$h{foreach};", "}", "::test()}");
    // An empty element after a fat comma keeps the keyword and both separators.
    check_replacement("(sub => 1);", "1", ", 1");
    check_replacement("(sub => , 1);", ", ", "");
    check_replacement("(- sub => 1);", "1", ", 1");
    check_replacement("@h{- state => => 2};", "=> =>", "=>");
}

#[test]
fn signed_keyword_key_keeps_its_fields() {
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    // The subscript must not answer for the fields of the key inside it.
    for source in ["$h{- and};", "$r->{- sub};"] {
        let tree = parser.parse(source, None).unwrap();
        assert!(!tree.root_node().has_error(), "{}", source);
        let access = tree.root_node().named_child(0).unwrap();
        for field in ["operator", "variable"] {
            assert!(access.child_by_field_name(field).is_none(), "{}", source);
        }
        let key = access.child_by_field_name("key").unwrap();
        assert_eq!(key.kind(), "unary_expression");
        assert_eq!(key.child_by_field_name("operator").unwrap().kind(), "-");
        let word = key.child_by_field_name("variable").unwrap();
        assert_eq!(word.kind(), "keywords_in_hash_key");
    }
}

#[test]
fn edit_method_and_func_declarations() {
    // The declarator token depends on text after it, up to the block.
    check_replacement("method foo { 1 }", "foo {", "foo, {");
    check_replacement("method foo, { 1 }", "foo,", "foo");
    check_replacement("func foo($x) { 1 }", " { 1 }", ";");
    check_replacement("func foo($x);", ";", " { 1 }");
    check_replacement("method foo { 1 }\nsub g;\n", "method", "methods");
    check_replacement("methods foo { 1 }\nsub g;\n", "methods", "method");
    check_replacement("method m { 1 }\nsub g;\n", "m {", "foo {");
    check_edit("func foo { 1 }\n", "func");
    check_edit("method foo :lvalue { 1 }\n", "foo :");
    // Comments and quote variables in a signature are part of the lookahead.
    check_replacement("method foo(# it's (\n  $x) { 1 }\n", "# it's (", "");
    check_replacement("method foo(\n  $x) { 1 }\n", "(", "(# it's (");
    check_replacement("method foo($x = $') { 1 }\n", "$'", "')'");
    check_replacement("method foo(#) {\n1);\n", "#) {", "#");
    check_replacement("method foo(q!) {!);", ") {", "text");
    check_replacement("method foo($x = q{)}) { 1 }", "q{)}", "qq{(}");
}

#[test]
fn bounded_scanner_lookahead() {
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    // The scanner sees a comment where the parser sees a quote delimiter or
    // the text of a string, so every statement on the line looks ahead.
    for statement in ["func a(/ #/); ", r"func a(/\) #/); ", "$x = q #a#; "] {
        let source = statement.repeat(20_000) + "\n";
        let started = std::time::Instant::now();
        let tree = parser.parse(&source, None).unwrap();
        assert!(!tree.root_node().has_error(), "{}", statement);
        assert!(
            started.elapsed().as_secs() < 10,
            "lookahead regression: {}",
            statement
        );
    }
}

#[test]
fn edit_pod_and_terms() {
    check_replacement("=pod\n=cutlery\nmy $x = 1;\n", "lery", "");
    check_replacement("=pod\n=cut\nmy $x = 1;\n", "=cut", "=cutlery");
    check_replacement("1.;", ".", "..2");
    check_replacement("1..2;", "..2", ".");
    check_replacement("<FH>;", "FH", "*.pl");
    check_replacement("qq{ $h{k} };", "{k}", "[0]");
    check_replacement(r#""$a [0]";"#, " [", "[");
}

#[test]
fn edit_postfix_last_index() {
    check_replacement("$r->$#*->[0];", "[0]", "@*");
    check_replacement("$r->size; print 1;", "size", "$#*");
    check_replacement("$r->$#*; # real", "$#*", "size");
}

#[test]
fn edit_scalar_dereference() {
    check_replacement(r#"print "${foo}";"#, "foo", "foo()");
    check_replacement("${$_[0]} = 1;", "$_[0]", "$ref");
    check_replacement("${$ref} = 1;", "$ref", "$_[0]");
}

#[test]
fn edit_braced_interpolation() {
    check_replacement(r#"print "${h{key}}";"#, "key", r#"\"key\""#);
    check_replacement(r#"print "${foo[0]}";"#, "foo[0]", "foo()");
    check_replacement(r#"print "${foo()}";"#, "foo()", "::foo{key}");
    check_replacement(r#"print "$var1!";"#, "$var1", "${var1}");
    check_replacement("qq{${var1}suffix};", "${var1}", "$var1");
    check_replacement(r#"print "${foo}";"#, "foo", "foo[0]");
    check_replacement(r#"print "${foo[0]}";"#, "foo[0]", "pkg::foo{key}");
}

#[test]
fn edit_escaped_quote_subscripts() {
    let source = r#"my $x = "$h{key}"; my $y = 1;"#;
    check_replacement(source, "key", r#"\"key\""#);
    let source = r#"my $x = "$h{\"a\"}{b}[0] $r->{\"k\"}"; my $y = 1;"#;
    check_edit(source, r#"\"a"#);
    check_replacement(source, "{b}", r#"{\"b\" . \"c\"}"#);
    check_replacement(source, "[0]", r#"[\"0\"]"#);
    check_replacement(source, r#"\"k\""#, "'k'");
    check_replacement(source, r#"$h{\"a\"}"#, r#"${h{\"a\"}}"#);
    // Only a string delimited by " writes a quote as \"; elsewhere \"a" is a
    // reference to a string.
    let source = r#"my $x = qq{$h{\"a"}[0]}; my $y = 1;"#;
    check_edit(source, r#"\"a"#);
    check_replacement(source, r#"\"a""#, "'a'");
    check_replacement(r#"my $x = qq"$h{\"a\"}"; my $y = 1;"#, r#"\"a\""#, "a");
    // A lone # in the key is text, not a comment that hides the closing quote.
    check_replacement(r#"my $x = "$h{\"a\"}"; my $y = 1;"#, "a", "#");
    check_edit(r##"my $x = "$h{\"#\"}"; my $y = 1;"##, "#");
}

#[test]
fn edit_nested_interpolation() {
    check_replacement("qq{ {${h{q{key}}}} }; print 1;", "q{key}", "qq!key!");
    check_replacement("qq( (x $) z ); print 1;", "$)", "$y)");
    check_replacement("qq[ a [x $y] z ];", "$y]", "$]");
    let source = "print qq{before {inner $x} after}; print 1;";
    check_edit(source, "$x");
    check_replacement(source, "{inner $x}", "inner $x");
    check_replacement(source, "$x", "{${name}}");
    check_replacement(source, "{inner $x}", "{literal}");
}

#[test]
fn recover_quotes_after_abandoned_substitutions() {
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    let source = "s{a};\n".repeat(300) + "my $v = q{z}; print qq{ok}; print 1;";
    let tree = parser.parse(&source, None).unwrap();
    let root = tree.root_node();
    assert!(root.has_error());
    let start = source.find("qq{ok}").unwrap();
    let quote = root
        .named_descendant_for_byte_range(start, start + 6)
        .unwrap();
    assert_eq!(quote.kind(), "string_qq_quoted");
    assert_eq!(quote.byte_range(), start..start + 6);
}

#[test]
fn deeply_nested_interpolation() {
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    let prefix = format!("print qq{}$x", "{".repeat(100_000));
    let source = format!("{}{}; 1;", prefix, "}".repeat(100_000));
    let tree = parser.parse(&source, None).unwrap();
    let root = tree.root_node();
    assert!(!root.has_error());
    assert_eq!(root.named_child(1).unwrap().kind(), "integer");
    let start = prefix.len() - 2;
    let var = root
        .named_descendant_for_byte_range(start, start + 2)
        .unwrap();
    assert_eq!(var.kind(), "scalar_variable");
    assert!(parser.parse(&prefix, None).unwrap().root_node().has_error());
}

#[test]
fn edit_regex_pattern() {
    check_replacement("$x =~ s{a$pat}{b$rep}g;", "$pat", "hello");
    check_replacement("my $r = qr/hello/i;", "hello", "");
}

#[test]
fn edit_second_heredoc() {
    check_edit("print(<<A, <<B);\nfirst\nA\nsecond\nB\n1;\n", "sec");
}

#[test]
fn blanks_after_heredoc_opener() {
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    for blanks in [" ", "\t", " \t ", "\x0c", "\u{a0}"] {
        for newline in ["\n", "\r\n"] {
            let source = format!("print <<EOF;{blanks}\nbody\nEOF\n1;\n").replace('\n', newline);
            let tree = parser.parse(&source, None).unwrap();
            let root = tree.root_node();
            assert!(!root.has_error(), "{:?}", source);
            let kind = |row| root.named_child(row).unwrap().kind();
            assert_eq!(kind(1), "heredoc_body_statement", "{source:?}");
            assert_eq!(kind(2), "integer", "{source:?}");
        }
    }
    check_replacement("my $t = <<EOF;\nbody\nEOF\n1;\n", ";", "; \t");
    check_replacement("my $t = <<EOF; \t\nbody\nEOF\n1;\n", " \t", "");
}

#[test]
fn code_after_heredoc_opener() {
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    // The scanner reads the rest of the line as it reads any other code.
    for code in ["method x { 1 }", "my %h = (and => 1, -x => 2);", "1.;"] {
        let source = format!("print <<EOF; {code}\nbody\nEOF\n");
        let tree = parser.parse(&source, None).unwrap();
        let root = tree.root_node();
        assert!(!root.has_error(), "{:?}", source);
        let body = root.named_child(2).unwrap();
        assert_eq!(body.kind(), "heredoc_body_statement", "{source:?}");
    }
    check_replacement("print <<EOF; method x { 1 }\nbody\nEOF\n", "x {", "foo {");
    check_replacement("print <<EOF; method foo { 1 }\nbody\nEOF\n", " { 1 }", ";");
    check_replacement("print <<EOF; print 1;\nbody\nEOF\n", "; print", ";  print");
}

#[test]
fn indented_heredoc_end_range() {
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    for newline in ["\n", "\r\n"] {
        for body in [
            "lit\n\n",
            "\n \t\n\n",
            "\x0cEOT\n",
            "\x0bEOT\n",
            "EOT\t\nEOT \n",
        ] {
            let prefix = format!("<<~EOT;\n{body}").replace('\n', newline);
            let source = format!("{prefix}EOT{newline}");
            let tree = parser.parse(&source, None).unwrap();
            let root = tree.root_node();
            assert!(!root.has_error(), "{:?}", source);
            let end = root.named_child(1).unwrap().named_child(0).unwrap();
            assert_eq!(end.kind(), "heredoc_end_identifier");
            let start = prefix.len();
            assert_eq!(end.byte_range(), start..start + 3, "{source:?}");
        }
    }
}

#[test]
fn edit_indented_heredoc_terminator() {
    for prefix in ["\x0c", "\x0b"] {
        check_replacement("<<~EOT;\n\tEOT\nEOT\n", "\t", prefix);
        check_replacement(&format!("<<~EOT;\n{prefix}EOT\nEOT\n"), prefix, "\t");
    }
}

#[test]
fn edit_embedded_nul() {
    check_replacement("print <<'EOF\0X';\nbody\nEOF\0X\n", "body", "a\0b");
    check_replacement("print <<'A\0B';\r\nbody\r\nA\0B\r\n", "body", "A\0B more");
    check_replacement("print <<EOF;\nEOF\0text\nEOF\n", "\0", "Y");
    check_replacement("# comment\nmy $x = 1;", "comment", "\0tail");
    check_replacement("qq{a{\0}b};", "\0", "");
    check_replacement("s/a/b/;", "b", "b\0c");
}

#[test]
fn edit_substitution_replacement() {
    // The runtime may reparse the whole substitution. test/scanner.c forces separator replay.
    check_edit("$y =~ s{a}{b}g;\n$z = 2;\n", "b");
}

#[test]
fn edit_comparison_operands() {
    let source = "my $m = $a > $b ? $a : $b;\nif ($a eq $b && $c) { }\n";
    check_edit(source, "$a > $b");
    check_edit(source, "$a eq $b");
    check_replacement(source, "$b ? $a : $b", "($b ? $a : $b)");
    check_replacement("$a eq ($b && $c);", "($b && $c)", "$b && $c");
}

#[test]
fn long_comparison_chains() {
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    for op in ["<", "=="] {
        let source = format!("{}$z ? 1 : 2;", format!("$a {op} ").repeat(4096));
        let tree = parser.parse(&source, None).unwrap();
        assert!(!tree.root_node().has_error());
        let ternary = tree.root_node().named_child(0).unwrap();
        assert_eq!(ternary.kind(), "ternary_expression");
        let mut rhs = ternary.child_by_field_name("condition").unwrap();
        for _ in 0..4096 {
            assert_eq!(rhs.kind(), "binary_expression");
            assert_eq!(rhs.named_child(0).unwrap().kind(), "scalar_variable");
            rhs = rhs.named_child(1).unwrap();
        }
        assert_eq!(rhs.kind(), "scalar_variable");
    }
}

#[test]
fn long_logical_chains_of_comparisons() {
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    let chain = |op: &str| {
        (0..4096)
            .map(|i| format!("$v{} {} $w{}", i, op, i))
            .collect::<Vec<_>>()
            .join(" && ")
    };
    let source = format!(
        "$r = {} ? 1 : 2;\n$s = {} || $z;\n",
        chain("<"),
        chain("=="),
    );
    let started = std::time::Instant::now();
    let tree = parser.parse(&source, None).unwrap();
    let root = tree.root_node();
    assert!(!root.has_error());
    // Allow slow debug builds while catching runaway parses of long expressions.
    assert!(
        started.elapsed().as_secs() < 10,
        "comparison chain regression"
    );
    let value = |row| root.named_child(row).unwrap().named_child(1).unwrap();
    assert_eq!(value(0).kind(), "ternary_expression");
    let or = value(1);
    assert_eq!(or.kind(), "binary_expression");
    assert_eq!(or.named_child(1).unwrap().kind(), "scalar_variable");
}

fn check_edit(source: &str, before_edit: &str) {
    let offset = source.find(before_edit).unwrap() + before_edit.len();
    check_single_line_edit(source, offset, 0, "x");
}

fn check_replacement(source: &str, old: &str, new: &str) {
    check_single_line_edit(source, source.find(old).unwrap(), old.len(), new);
}

fn check_single_line_edit(source: &str, offset: usize, removed: usize, inserted: &str) {
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    let mut old = parser.parse(source, None).unwrap();
    assert!(!old.root_node().has_error(), "{}", source);
    let prefix = &source[..offset];
    let point = Point::new(
        prefix.matches('\n').count(),
        prefix.rsplit('\n').next().unwrap().len(),
    );
    old.edit(&InputEdit {
        start_byte: offset,
        old_end_byte: offset + removed,
        new_end_byte: offset + inserted.len(),
        start_position: point,
        old_end_position: Point::new(point.row, point.column + removed),
        new_end_position: Point::new(point.row, point.column + inserted.len()),
    });
    let mut edited = source.to_owned();
    edited.replace_range(offset..offset + removed, inserted);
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
