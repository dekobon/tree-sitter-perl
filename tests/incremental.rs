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
fn scalar_argument_in_hash_key() {
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    for (source, kind) in [
        ("$h{chr $k};", "call_expression_with_spaced_args"),
        ("$r->{lc $k};", "call_expression_with_spaced_args"),
        ("$h{chr};", "identifier"),
        ("$h{chr($k)};", "call_expression_with_args_with_brackets"),
        ("$h{foo + 1};", "binary_expression"),
    ] {
        let tree = parser.parse(source, None).unwrap();
        let root = tree.root_node();
        assert!(!root.has_error(), "{}", source);
        let key = root
            .named_child(0)
            .unwrap()
            .child_by_field_name("key")
            .unwrap();
        assert_eq!(key.kind(), kind, "{}", source);
        if kind == "call_expression_with_spaced_args" {
            let args = key.child_by_field_name("args").unwrap();
            assert_eq!(args.kind(), "arguments");
            assert_eq!(args.named_child(0).unwrap().kind(), "scalar_variable");
        }
    }
    check_replacement("$h{chr $k};\n", " $k", "");
}

#[test]
fn signed_builtin_in_hash_key() {
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    for (source, call) in [
        ("$h{abs -$x};", "abs -$x"),
        ("$r->{length +$x};", "length +$x"),
        ("@h{abs -$x, $y};", "abs -$x"),
        (r#""$h{length +$x}";"#, "length +$x"),
    ] {
        let tree = parser.parse(source, None).unwrap();
        let root = tree.root_node();
        assert!(!root.has_error(), "{}: {}", source, root.to_sexp());
        let start = source.find(call).unwrap();
        let key = root
            .named_descendant_for_byte_range(start, start + call.len())
            .unwrap();
        assert_eq!(key.kind(), "call_expression_with_spaced_args", "{source}");
        assert_eq!(&source[key.byte_range()], call);
    }
    check_replacement("$h{abs -$x};\n", "abs", "foo");
    check_replacement("$h{length +$x};\n", " +$x", "");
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
fn comment_after_division_starts_at_the_hash() {
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    for prefix in ["bar;", "foo / bar;", "foo / bar", "foo / \"[\""] {
        let source = format!("{prefix}\nsub \t# c\n  baz {{ 3 }}\n");
        let tree = parser.parse(&source, None).unwrap();
        let root = tree.root_node();
        assert!(!root.has_error(), "{}", source);
        let comment = root.named_child(1).unwrap().named_child(0).unwrap();
        assert_eq!(comment.kind(), "comments");
        assert_eq!(&source[comment.byte_range()], "# c");
    }
    check_replacement("bar\nsub # c\n  baz { 3 }\n", "bar", "foo / bar");
    let tree = parser.parse("foo /bar # baz/;", None).unwrap();
    assert!(!tree.root_node().has_error());
    let sexp = tree.root_node().to_sexp();
    assert!(sexp.contains("(regex_pattern_content)"));
    assert!(!sexp.contains("(comments)"));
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
    // A quote operator is the name when a signature touches it.
    check_replacement("method m($x) { 1 }\nsub after { 2 }\n", "m(", "m (");
    check_replacement("method m ($x) { 1 }\nsub after { 2 }\n", "m (", "m(");
    check_replacement("method m($x) { 1 }\nsub after { 2 }\n", ") { 1 }", ");");
    check_replacement("method m($x);\nsub after { 2 }\n", ");", ") { 1 }");
    check_replacement("method y($x) { 1 }\nsub after { 2 }\n", "y", "yy");
    check_replacement("method yy($x) { 1 }\nsub after { 2 }\n", "yy", "y");
    for op in ["q", "qq", "m", "qr"] {
        let call = format!("func {op}(a\\) {{b}});\nsub after {{ 2 }}");
        let declaration = format!("func {op}($x) {{ 1 }};\nsub after {{ 2 }}");
        check_replacement(&call, r"a\) {b})", "$x) { 1 }");
        check_replacement(&declaration, "$x) { 1 }", r"a\) {b})");
    }
    check_replacement(r"method m($x = $\) { 1 }", r"$\", "$y");
    check_replacement(r"func q($\) {b});", r"$\) {b})", r"$x = $\) { 1 }");
    check_replacement(r"func q($x = $\) { 1 };", r"$x = $\) { 1 }", r"$\) {b})");
    check_replacement("func q{abc};\nsub after { 2 }\n", "q{abc}", "q($x) { 1 }");
    check_replacement(
        "func q($x) { 1 };\nsub after { 2 }\n",
        "q($x) { 1 }",
        "q{abc}",
    );
    // `sub` ends an expression only before a name and a declaration.
    check_replacement("foo { 1 }\nsub after { 2 }\n", "after ", "");
    check_replacement("foo { 1 }\nsub { 2 }\n", "sub ", "sub after ");
    check_replacement("foo { 1 } \nsub after { 2 }\n", "} ", "};");
    check_replacement("foo 1;\nsub after { 2 }\n", ";", "");
    check_any_replacement("return 1\nsub after { 2 }\n", "after", "BEGIN");
    check_replacement("package Foo\nsub after { 2 }\n", "Foo", "Foo;");
    // The token needs the newline before it, and a file around it.
    check_any_replacement("foo { 1 }\nsub after { 2 }\n", "\n", " ");
    check_any_replacement("foo { 1 } sub after { 2 }\n", " sub", "\nsub");
    check_any_replacement("foo { 1 }\n\n  sub after { 2 }\n", "\n\n  ", " # c\n");
    check_any_replacement("foo { 1 }\nsub after { 2 }\n", "foo", "{\nfoo");
    check_any_replacement("{\nfoo { 1 }\nsub after { 2 }\n}\n", "{\n", "");
    check_edit("$x = 1\nsub after { 2 }\n", "after");
}

#[test]
fn c_style_for_clauses() {
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    for (source, counts) in [
        ("for (;;) {}", [0, 0, 0]),
        ("for (my $i = 0;;) {}", [1, 0, 0]),
        ("for (; $i < 3;) {}", [0, 1, 0]),
        ("for (;; $i++) {}", [0, 0, 1]),
        ("for ($i = 0; $i < 3; $i++, $j++) {}", [1, 1, 3]),
        ("for ($i = 0, $j = 0; $i++, $j < 3;) {}", [3, 3, 0]),
    ] {
        let tree = parser.parse(source, None).unwrap();
        let root = tree.root_node();
        assert!(!root.has_error(), "{}", source);
        let node = root.named_child(0).unwrap();
        assert_eq!(node.kind(), "for_statement_1");
        for (name, expected) in ["initializer", "condition", "incrementor"]
            .iter()
            .zip(counts)
        {
            let mut cursor = node.walk();
            let clause = node.children_by_field_name(name, &mut cursor);
            assert_eq!(clause.count(), expected, "{}: {}", source, name);
        }
    }
    let tree = parser.parse("for ($a, $b) {}", None).unwrap();
    assert!(!tree.root_node().has_error());
    assert_eq!(
        tree.root_node().named_child(0).unwrap().kind(),
        "for_statement_2"
    );
    check_replacement("for (;; $i++, $j++) {}\n", ";; ", "");
}

#[test]
fn edit_switch_statements() {
    // `given` and `when` start a statement or a call, and the block after
    // the `)` decides which.
    check_replacement("when (1) { 1 }\n", " { 1 }", ";");
    check_replacement("when (1);\n", ";", " { 1 }");
    check_replacement("given ($x) { 1 }\n", " { 1 }", ";");
    check_replacement("given ($x);\n", ";", " { 1 }");
    check_replacement("default { 1 }\n", "default", "defaults");
    check_replacement("defaults { 1 }\n", "defaults", "default");
    check_any_replacement("default { 1 }\n", " {", "({ a => 1 });\n{");
    check_replacement("print 1 when ($x);\n", "print 1 ", "");
    check_replacement("when ($x);\n", "when", "print 1 when");
    // A pattern, a string and a comment in the condition are part of it.
    check_replacement("when (/a/) { 1 }\n", "a", r"\)");
    check_replacement("when (/\\)/) { 1 }\n", r"\)", "don't");
    check_replacement("when (\"a\") { 1 }\n", "a", ")");
    check_replacement("when ($y =~ s/a//) { 1 }\n", "a", r"\(");
    check_replacement("when (split /,/, $y) { 1 }\n", "split", "splits");
    check_replacement("when ($( == 0) { 1 }\n", "$(", "$x");
    check_any_replacement(
        "when(split /,/, $x);\nif ($y =~ /a/) { 1 }\n",
        "split",
        "foo",
    );
    check_any_replacement("when (/a/) { 1 }\n", "a", "a\nb");
    check_replacement("when ($a / 2) { 1 }\n", "$a / 2", "$a =~ /) /");
    check_any_replacement("when ($a / 2) { 1 }\n", "$a ", "");
    check_replacement("given ($x) # c\n{ 1 }\n", "# c", "# c {");
    // The parser matches the parentheses, whatever stands between them.
    check_any_replacement("when (SIZE() / 2 > $x) { 1 }\n", "()", "");
    check_any_replacement("when (SIZE / 2 > $x) { 1 }\n", "SIZE", "SIZE()");
    check_any_replacement("when (shift // 0) { 1 }\n", "//", "/");
    check_any_replacement("when ($o->s (1) ) { 1 }\n", "->", "-> ");
    check_any_replacement("when ($o->s (1) ) { 1 }\n", "$o->", "");
    check_any_replacement("when (re=>qr/a/) { 1 }\n", "a", r"\(");
    check_any_replacement("when ($y&&m/a/) { 1 }\n", "&&m", "&m");
    check_any_replacement("when (/\\)/) { 1 }\n", r"\)", r"\);");
    check_any_replacement("when (/\\);/) { 1 }\n", ";", "");
    check_any_replacement(
        "when($o-> s (1) ) ; if (foo($x) and bar($y)) { 1 }\n",
        "-> ",
        "",
    );
    check_any_replacement("when(a=>q<) {>);\nif ($y) { 1 }\n", "=>q", "=>$q");
    let source = "given ($x) {\n    when (1) { 1 }\n    default { 2 }\n}\n";
    check_replacement(source, "(1)", "(12)");
    check_edit(source, "given ($x");
    check_any_replacement(source, "(1)", "(1");
    check_any_replacement(source, "(1)", "1");
    check_any_replacement(source, "when (1) {", "when (1)\n# c\n{");
    check_any_replacement(source, "when (1) {", "when (1);\n{");
    check_any_replacement(source, "default {", "default => {");
    check_any_replacement(source, "default {", "default\n\n{");
    check_any_replacement(source, "given ($x) {", "given ($x);\n{");
    check_any_replacement(source, "given", "givens");
    check_any_replacement(source, "    when", "    print 1 when");
    check_any_replacement(source, "\n    when (1) { 1 }", "");
}

#[test]
fn switch_words_without_a_block_read_as_other_names() {
    // No block follows the `)`, so each `given` and `when` names a call. The
    // tree is that of the same text under another name: where the arguments
    // read two ways, where they do not parse, before `++` or `--`, and in the
    // body of a heredoc.
    // The same nodes answer for the fields of a call, which a hidden
    // `switch_word` would pass on to the node around it.
    fn compare_fields(actual: tree_sitter::Node, expected: tree_sitter::Node) {
        for field in ["function_name", "args"] {
            let named = |node: tree_sitter::Node| {
                let child = node.child_by_field_name(field);
                child.map(|child| child.range())
            };
            assert_eq!(named(actual), named(expected), "{}", actual.kind());
        }
        for i in 0..actual.child_count() {
            compare_fields(actual.child(i).unwrap(), expected.child(i).unwrap());
        }
    }
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    for source in [
        "when($x * SIZE - 1, 2);\n",
        "when($x * SIZE - 1, -$y);\n",
        "given($x * SIZE - 1, 2) or die;\n",
        "when($::debug);\nprint \"next\\n\";\nif ($x) { print 1 }\n",
        "when($::debug) or return { ok => 0 };\nprint 1;\n",
        "given($::s) foreach (@l);\nprint \"next\\n\";\nunless (bar $x, $y) { print 1 }\n",
        "when(*$fh, 1);\nprint \"a\";\nsub later { 1 }\n",
        "when($x)++;\n",
        "given ($x)--;\nprint 1;\n",
        "$n = when($x)++ + 1;\n",
        "print <<A;\nwhen ($x) { 1 }\nwhen ($y) { 2 }\nA\nprint 1;\n",
        "my $ok = eval <<'A';\ngiven ($x) {\n    when (1) { print 1; }\n}\nA\n",
    ] {
        let other = source.replace("when", "whom").replace("given", "gives");
        assert_ne!(source, other);
        let tree = parser.parse(source, None).unwrap();
        let expected = parser.parse(&other, None).unwrap();
        compare(tree.root_node(), expected.root_node());
        compare_fields(tree.root_node(), expected.root_node());
    }
}

#[test]
fn switch_words_read_unlike_other_names() {
    // SPECIFICATION.md names the places where `given` or `when` before a
    // list is not read as a call under another name is.
    fn parse(source: &str) -> tree_sitter::Tree {
        let mut parser = Parser::new();
        parser
            .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
            .unwrap();
        parser.parse(source, None).unwrap()
    }
    fn errors(node: tree_sitter::Node, ranges: &mut Vec<(usize, usize)>) {
        if node.kind() == "ERROR" {
            ranges.push((node.start_byte(), node.end_byte()));
        }
        for i in 0..node.child_count() {
            errors(node.child(i).unwrap(), ranges);
        }
    }
    fn error_ranges(source: &str) -> Vec<(usize, usize)> {
        let mut ranges = Vec::new();
        errors(parse(source).root_node(), &mut ranges);
        ranges
    }

    // Braces after the list are the block of a statement, not a subscript.
    let tree = parse("when (1) {a}->[0];\n");
    assert_eq!(tree.root_node().child(0).unwrap().kind(), "when_statement");
    assert_eq!(error_ranges("when (1) {a}->[0];\n"), [(12, 14)]);
    assert_eq!(error_ranges("whom (1) {a}->[0];\n"), []);

    // Arguments that read two ways are two arguments, and one argument
    // where a comment stands between the `)` and the rest of the statement.
    for (source, separated) in [
        ("when($x * SIZE - 1, 2)\n  or die;\n", true),
        ("when($x * SIZE - 1, 2) # c\n  or die;\n", false),
    ] {
        let tree = parse(source);
        assert!(!tree.root_node().has_error(), "{}", source);
        let call = tree.root_node().child(0).unwrap().child(0).unwrap();
        let list = call.child_by_field_name("args").unwrap();
        let mut kinds = (0..list.child_count()).map(|i| list.child(i).unwrap().kind());
        assert_eq!(
            kinds.any(|kind| kind == "normal_comma"),
            separated,
            "{}",
            source
        );
    }

    // A list that is not closed is recovered as it is after `while`, a word
    // of the length of `given`, and not as in a call under another name.
    for rest in [" (1;\nprint 2;\n", "($x, 2\nprint 2;\nprint 3;\n"] {
        let ranges = error_ranges(&format!("given{rest}"));
        assert_eq!(ranges, error_ranges(&format!("while{rest}")), "{}", rest);
        assert_ne!(ranges, error_ranges(&format!("gives{rest}")), "{}", rest);
        assert_eq!(ranges[0].0, 0, "{}", rest);
    }

    // The list is closed, and neither a block nor the rest of a call
    // follows it. The error covers the word and the list, and the next
    // statement stays out of it.
    for source in ["given ($x)\nprint 2;\n", "when ($x))\nprint 2;\n"] {
        let ranges = error_ranges(source);
        assert_eq!(ranges.len(), 1, "{}", source);
        assert_eq!(ranges[0].0, 0, "{}", source);
        assert!(ranges[0].1 <= source.find('\n').unwrap(), "{}", source);
    }
}

#[test]
fn edit_sequences_around_switch_words() {
    // Parts of an old tree come back when edits are undone. Both readings of
    // `given (` and `when (` must reuse the same parts, or arguments that
    // read two ways come out differently from a fresh parse. The first five
    // sequences guard what makes that hold: `_switch_list_end` after the
    // list in both readings, and `switch_word` in no other kind of call.
    let call = "given($x * SIZE - 1, 2);\n";
    check_edit_sequence(call, &[(2, 0, "z"), (8, 9, "TV"), (15, 0, "")]);
    check_edit_sequence(call, &[(24, 0, "|"), (7, 0, ""), (6, 1, ">"), (21, 1, "")]);
    check_edit_sequence(call, &[(19, 0, "}"), (23, 0, "")]);
    check_edit_sequence(call, &[(22, 0, ","), (8, 9, "@")]);
    check_edit_sequence(call, &[(21, 1, ""), (14, 1, "}")]);
    // The word becomes another keyword, and the same edits on a statement.
    check_edit_sequence(call, &[(0, 5, "if"), (17, 0, "")]);
    let statement = "when ($x * SIZE - 1, 2) { 1 }\n";
    check_edit_sequence(statement, &[(2, 0, "z"), (8, 9, "TV"), (15, 0, "")]);
    check_edit_sequence(statement, &[(0, 4, "unless"), (20, 0, "")]);
    check_edit_sequence(statement, &[(23, 6, ";"), (19, 0, "")]);
}

#[test]
fn edit_increments_of_call_results() {
    // `++` and `--` take the result of a call as their operand. A bare name
    // before `++` stays the name of a call with an argument.
    check_replacement("pos($text)--;\n", "--", "");
    check_replacement("pos($text);\n", ";", "--;");
    check_replacement("$o->count++;\n", "++", "");
    check_replacement("$o->count;\n", ";", "++;");
    check_replacement("++$o->count;\n", "++", "");
    check_replacement("$total = $f->($x)++ + 1;\n", "++ ", "");
    check_replacement("$total = $f->($x) + 1;\n", ") ", ")-- ");
    check_replacement("print ++$i;\n", "print ", "");
    check_replacement("++$i;\n", "++", "print ++");
    check_edit("$o->count++;\n", "count");
    check_edit("when($x)++;\n", "when");
    check_replacement("when($x)++;\n", "++;", " { 1 }");
    check_replacement("when($x) { 1 }\n", " { 1 }", "++;");
    let source = "$n = given($x * SIZE - 1, 2)++;\n";
    check_edit_sequence(source, &[(28, 2, ""), (5, 5, "gives")]);
    check_edit_sequence(source, &[(14, 1, "/"), (28, 2, "--")]);
    check_edit_sequence(source, &[(27, 0, ")"), (11, 0, "(")]);

    // Each kind of call is an operand on either side of the operator.
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    for (call, kind) in [
        ("pos($text)", "call_expression_with_args_with_brackets"),
        ("&$code", "call_expression_with_variable"),
        ("__SUB__->($n - 1)", "call_expression_recursive"),
        ("$o->count", "method_invocation"),
        ("$o->count(1)", "method_invocation"),
    ] {
        for (op, prefix) in [("++", false), ("--", false), ("++", true), ("--", true)] {
            let (source, start) = if prefix {
                (format!("{op}{call};\n"), 0)
            } else {
                (format!("{call}{op};\n"), call.len())
            };
            let tree = parser.parse(&source, None).unwrap();
            let root = tree.root_node();
            assert!(!root.has_error(), "{}", source);
            assert_eq!(root.named_child_count(), 1, "{}", source);
            let unary = root.named_child(0).unwrap();
            assert_eq!(unary.kind(), "unary_expression", "{}", source);
            let operand = unary.child_by_field_name("variable").unwrap();
            assert_eq!(operand.kind(), kind, "{}", source);
            assert_eq!(&source[operand.byte_range()], call);
            let operator = unary.child_by_field_name("operator").unwrap();
            assert_eq!(operator.kind(), op, "{}", source);
            assert_eq!(operator.byte_range(), start..start + op.len(), "{}", source);
        }
    }
    for (source, kind) in [
        ("&foo++;", "call_expression_with_bareword"),
        ("&Foo::bar--;", "call_expression_with_bareword"),
        ("&foo($x)++;", "call_expression_with_args_with_brackets"),
        ("++foo;", "call_expression_with_bareword"),
        ("--&foo;", "call_expression_with_bareword"),
        ("++foo $x;", "call_expression_with_spaced_args"),
    ] {
        let tree = parser.parse(source, None).unwrap();
        let root = tree.root_node();
        assert!(!root.has_error(), "{}", source);
        let unary = root.named_child(0).unwrap();
        assert_eq!(unary.kind(), "unary_expression");
        let operand = unary.child_by_field_name("variable").unwrap();
        assert_eq!(operand.kind(), kind, "{}", source);
        if kind == "call_expression_with_bareword" {
            assert!(operand.child_by_field_name("function_name").is_some());
        }
    }
    check_replacement("&foo++;\n", "&foo", "foo()");
    check_replacement("++foo $x;\n", " $x", "($x)");
    // After a plain name the operator still starts an argument.
    for source in ["foo ++$x;", "foo --$x;"] {
        let tree = parser.parse(source, None).unwrap();
        let root = tree.root_node();
        assert!(!root.has_error(), "{}", source);
        let call = root.named_child(0).unwrap();
        assert_eq!(call.kind(), "call_expression_with_spaced_args");
        let args = call.child_by_field_name("args").unwrap();
        assert_eq!(args.named_child(0).unwrap().kind(), "unary_expression");
    }
    for source in ["foo++;\n", "foo--;\n", "foo { 1 }++;\n"] {
        let tree = parser.parse(source, None).unwrap();
        assert!(tree.root_node().has_error(), "{}", source);
    }
    // Neither is a declaration: `++` after one starts the next statement.
    for source in ["method foo { 1 }\n++$i;\n", "func bar { 1 }\n--$i;\n"] {
        let tree = parser.parse(source, None).unwrap();
        let root = tree.root_node();
        assert!(!root.has_error(), "{}", source);
        assert_eq!(root.named_child_count(), 2, "{}", source);
        let declaration = root.named_child(0).unwrap();
        assert_eq!(declaration.kind(), "call_expression_with_sub", "{}", source);
        let increment = root.named_child(1).unwrap();
        assert_eq!(increment.kind(), "unary_expression", "{}", source);
    }
}

#[test]
fn signed_arguments_of_named_unary_operators() {
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    for call in ["length +$a", "abs -$a", "length -1", "abs($a)"] {
        let source = format!("$n = {call}, $b;");
        let tree = parser.parse(&source, None).unwrap();
        let root = tree.root_node();
        assert!(!root.has_error(), "{}", source);
        assert_eq!(root.named_child_count(), 3, "{}", source);
        let assignment = root.named_child(0).unwrap();
        let operand = assignment.named_child(1).unwrap();
        assert_eq!(&source[operand.byte_range()], call);
        let args = operand.child_by_field_name("args").unwrap();
        assert_eq!(args.named_child_count(), 1, "{}", source);
        assert_eq!(root.named_child(1).unwrap().kind(), "normal_comma");
    }
    check_replacement("$n = length +$a, $b;\n", "length", "map");
    check_replacement("$n = abs -$a, $b;\n", " -$a", "($a)");
}

#[test]
fn comma_after_builtin_in_expression_lists() {
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    for source in [
        "$x = time + 1, $y = 2 if $c;",
        "time + 1, f() if $ok;",
        "sub f { abs -$x, $y if $c; }",
        "use constant C => length +1, 2;",
        "${time + 1, $ref};",
        "$#{abs -$x, $ref};",
        r#""$a[time + 1, $i]";"#,
        r#""${a[length +$x, $i]}";"#,
    ] {
        let tree = parser.parse(source, None).unwrap();
        let root = tree.root_node();
        assert!(!root.has_error(), "{}: {}", source, root.to_sexp());
        let offset = source.find(',').unwrap();
        let comma = root
            .named_descendant_for_byte_range(offset, offset + 1)
            .unwrap();
        assert_eq!(comma.kind(), "normal_comma", "{source}");
        assert_ne!(comma.parent().unwrap().kind(), "arguments", "{source}");
    }
    let tree = parser.parse("print 1, 2 if $ok;", None).unwrap();
    let root = tree.root_node();
    assert!(!root.has_error());
    let statement = root.named_child(0).unwrap();
    let call = statement.named_child(0).unwrap();
    let args = call.child_by_field_name("args").unwrap();
    assert_eq!(args.named_child(1).unwrap().kind(), "normal_comma");
    check_replacement("$x = time + 1, $y = 2 if $c;\n", " if $c", "");
}

#[test]
fn operators_after_a_bare_name_keep_the_outer_comma() {
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    for (expr, kind) in [
        ("time * 2", "binary_expression"),
        ("time + 1", "binary_expression"),
        ("time - $start", "binary_expression"),
        ("time / 2", "binary_expression"),
        ("time % 2", "binary_expression"),
        ("elapsed and 1", "unary_expression"),
    ] {
        for (prefix, suffix) in [
            ("", ";"),
            ("", "; 1;"),
            ("sub f { ", "; }"),
            ("", "\nsub g { 1 }"),
            ("sub f { return ", "; }"),
        ] {
            let source = format!("{prefix}$x = {expr}, 3{suffix}");
            let tree = parser.parse(&source, None).unwrap();
            let root = tree.root_node();
            assert!(!root.has_error(), "{}", source);
            let block = root.named_child(0).unwrap().child_by_field_name("body");
            let mut list = block.unwrap_or(root);
            if prefix.ends_with("return ") {
                list = list.named_child(0).unwrap();
                assert_eq!(list.kind(), "return_expression", "{source}");
            }
            let first = list.named_child(0).unwrap();
            assert_eq!(first.kind(), kind, "{source}");
            assert!(
                first
                    .to_sexp()
                    .contains("(call_expression_with_bareword function_name: (identifier))"),
                "{}",
                source
            );
            assert_eq!(first.end_byte(), source.find(',').unwrap(), "{source}");
            assert_eq!(
                list.named_child(1).unwrap().kind(),
                "normal_comma",
                "{source}"
            );
            assert_eq!(list.named_child(2).unwrap().kind(), "integer", "{source}");
        }
    }
    check_replacement("$t = time * 2, 3;\n", "time", "elapsed");
    check_replacement("$t = time - 1;\n", " - 1", "->now");
    check_replacement("$x = elapsed and 1, 3;\n", "and", "*");
    let tree = parser
        .parse("print <<A;\nfoo and 1;\nA\nprint 1;\n", None)
        .unwrap();
    assert!(!tree.root_node().has_error());
    assert_eq!(
        tree.root_node().named_child(1).unwrap().kind(),
        "heredoc_body_statement"
    );
}

#[test]
fn bare_name_before_a_list_is_a_call() {
    // A bare name before `+`, `-`, `*`, `&` or `[` is an operand or the name
    // of a call with arguments, and a comma after it lets both readings
    // parse. The call is read whatever stands around the statement: nothing,
    // another statement, a block, a named sub with the semicolon missing, or
    // a `return` before it. A comma list with no other reading stays one.
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    fn statements(node: tree_sitter::Node) -> Vec<String> {
        let mut cursor = node.walk();
        let children = node.named_children(&mut cursor);
        children.map(|child| child.to_sexp()).collect()
    }
    for (statement, call) in [
        ("my %seen = map +($_ => 1), @names;", true),
        ("my %seen = map +($_ => 1), 2;", true),
        ("my %seen = map +($_ => 1), shift->names;", true),
        ("has [qw(key value)] => (is => 'rw');", true),
        ("$x = pair [1], 2;", true),
        ("$t = elapsed - 1, 2;", true),
        ("$t = elapsed * 2, 3;", true),
        ("$t = pair &$f, 2;", true),
        ("push @a, (0) x ($m - 1), $g;", true),
        ("has [qw(key value)] => (is => 'rw'),;", true),
        ("has [qw(a b)],;", true),
        ("$a = 1, $b = 2;", false),
        ("$x[0], $y;", false),
        ("$x[0],;", false),
        ("pair(1), 2;", false),
    ] {
        let alone = parser.parse(statement, None).unwrap();
        assert!(!alone.root_node().has_error(), "{}", statement);
        let read = statements(alone.root_node());
        assert_eq!(read.len() == 1, call, "{}", statement);
        let spaced = read[0].contains("call_expression_with_spaced_args");
        assert_eq!(spaced, call, "{}", statement);

        let followed = parser.parse(format!("{statement}\n1;\n"), None).unwrap();
        assert!(!followed.root_node().has_error(), "{}", statement);
        let mut before_next = statements(followed.root_node());
        assert_eq!(before_next.pop().unwrap(), "(integer)", "{}", statement);
        assert_eq!(read, before_next, "{}", statement);

        let nested = parser
            .parse(format!("sub f {{ {statement} }}"), None)
            .unwrap();
        assert!(!nested.root_node().has_error(), "{}", statement);
        let definition = nested.root_node().child(0).unwrap();
        let block = definition.child_by_field_name("body").unwrap();
        assert_eq!(read, statements(block), "{}", statement);

        // A comma right before the named sub is an error of its own; see
        // `edit_comma_before_named_sub`.
        let open = statement.trim_end_matches(';');
        if !open.ends_with(',') {
            let before_sub = parser
                .parse(format!("{open}\nsub g {{ 1 }}\n1;\n"), None)
                .unwrap();
            assert!(!before_sub.root_node().has_error(), "{}", statement);
            let mut before_sub = statements(before_sub.root_node());
            assert_eq!(before_sub.pop().unwrap(), "(integer)", "{}", statement);
            let definition = before_sub.pop().unwrap();
            assert!(
                definition.starts_with("(function_definition"),
                "{}",
                statement
            );
            assert_eq!(read, before_sub, "{}", statement);
        }

        let returned = parser
            .parse(format!("sub f {{ return {statement} }}"), None)
            .unwrap();
        assert!(!returned.root_node().has_error(), "{}", statement);
        let definition = returned.root_node().child(0).unwrap();
        let block = definition.child_by_field_name("body").unwrap();
        let returned = statements(block.named_child(0).unwrap());
        let spaced = returned[0].contains("call_expression_with_spaced_args");
        assert_eq!(returned.len() == 1 && spaced, call, "{}", statement);
    }
    let source = "sub f {\n    return map [ $_ => $_ ], @list if $c;\n}\n";
    let tree = parser.parse(source, None).unwrap();
    let sexp = tree.root_node().to_sexp();
    assert!(!tree.root_node().has_error());
    assert!(sexp.contains("(return_expression (call_expression_with_spaced_args"));
    check_replacement(source, " if $c", "");
    check_replacement(source, "return ", "");
    check_replacement(source, "map [", "$map[");
    let source = "my %seen = map +($_ => 1), @names\nsub g { 1 }\n1;\n";
    check_replacement(source, "map +", "map ");
    check_replacement(source, "\nsub", ";\nsub");
    check_replacement(source, ", @names", "");
    let source =
        "sub f {\n    my %seen = map +($_ => 1), @names;\n    has [qw(a b)] => (is => 1);\n}\n";
    check_replacement(source, "map +", "map ");
    check_replacement(source, ", @names", "");
    check_replacement(source, "has [", "$has[");
    check_replacement(source, " => (is => 1)", "");
    check_edit(source, "@names");
    check_edit_sequence(source, &[(23, 4, "grep"), (27, 2, " {"), (36, 1, "}")]);
    let source = "has [qw(a b)] => (is => 1);\nno Moose;\n";
    check_replacement(source, "has [", "$has[");
    check_replacement(source, "no Moose;\n", "");
    check_edit_sequence(source, &[(27, 11, ""), (0, 3, "$has")]);
}

#[test]
fn edit_modifier_before_named_sub() {
    for modifier in ["if", "unless", "while", "until", "for", "foreach", "when"] {
        let source = format!("$x = 1 {modifier} $y;\nsub after {{ 2 }}\n");
        check_replacement(&source, ";", "");
        check_replacement(&source.replace(';', ""), "$y", "$y;");
    }
    check_any_replacement("1 if $x\nsub after { 2 }", "\n", " ");
    check_any_replacement("sub f { 1 if $x;\nsub after { 2 } }", ";", "");
}

#[test]
fn edit_comma_before_named_sub() {
    let source = "foo 1,\nsub after { 2 }";
    check_any_replacement(source, ",", "");
    check_any_replacement(source, ",", ";");
    check_any_replacement(source, "after ", "");
    check_any_replacement(source, "\n", " # comment\n");
    check_any_replacement("foo 1;\nsub after { 2 }", ";", ",");
    check_any_replacement("foo 1\nsub after { 2 }", "1", "1,");
    check_any_replacement("foo 1,\nsub { 2 }", "sub ", "sub after ");
    check_any_replacement(source, ",", " =>");
    check_any_replacement("print 1 =>\nsub after { 2 }", "after ", "");
    check_any_replacement("print 1 =>\nsub { 2 }", "sub ", "sub after ");

    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    for (prefix, separator) in [
        ("1", ","),
        ("foo 1", ","),
        ("foo 1, 2", ","),
        ("return 1", ","),
        ("1 if $x", ","),
        ("print 1 ", "=>"),
        ("foo key ", "=>"),
    ] {
        let source = format!("{prefix}{separator}\nsub after {{ 2 }}");
        let tree = parser.parse(&source, None).unwrap();
        let root = tree.root_node();
        let error = root.named_child(1).unwrap();
        assert!(error.is_error(), "{}", root.to_sexp());
        assert_eq!(
            error.byte_range(),
            prefix.len()..prefix.len() + separator.len()
        );
        let sub = root.named_child(2).unwrap();
        assert_eq!(sub.kind(), "function_definition");
        assert_eq!(&source[sub.byte_range()], "sub after { 2 }");
    }
}

#[test]
fn modifier_recovery_keeps_both_hash_keys() {
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    for source in ["1 if $$h{a}{b};", "1 unless $$h{a}{b};"] {
        let tree = parser.parse(source, None).unwrap();
        let line = tree.root_node().named_child(0).unwrap();
        let modifier = line.named_child(1).unwrap();
        let condition = modifier.child_by_field_name("condition").unwrap();
        assert_eq!(&source[condition.byte_range()], "$$h{a}{b}");
    }
}

#[test]
fn edit_leading_semicolon_in_map_block() {
    check_replacement("sub f { map {; 1 } @x; map {; 1 } @x; }", "{;", "{");
    check_replacement("sub f { map { 1 } @x; map {; 1 } @x; }", "{ 1", "{; 1");
}

#[test]
fn recovery_after_braced_dereference_keeps_the_next_sub() {
    // The braced dereference can fail to parse. Its semicolon must not
    // cause recovery to take the next declaration into the first block.
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    let source = "sub f { eval { @{scalar $x} }; 1; }\nsub g {}";
    let tree = parser.parse(source, None).unwrap();
    let next = tree.root_node().named_child(1).unwrap();
    assert_eq!(next.kind(), "function_definition");
    assert_eq!(&source[next.byte_range()], "sub g {}");
    assert!(!next.has_error());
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

/// Replace text that may span lines, in sources that may hold syntax errors.
fn check_any_replacement(source: &str, old: &str, new: &str) {
    fn point(text: &str) -> Point {
        Point::new(
            text.matches('\n').count(),
            text.rsplit('\n').next().unwrap().len(),
        )
    }
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    let offset = source.find(old).unwrap();
    let mut edited = source.to_owned();
    edited.replace_range(offset..offset + old.len(), new);
    let mut tree = parser.parse(source, None).unwrap();
    tree.edit(&InputEdit {
        start_byte: offset,
        old_end_byte: offset + old.len(),
        new_end_byte: offset + new.len(),
        start_position: point(&source[..offset]),
        old_end_position: point(&source[..offset + old.len()]),
        new_end_position: point(&edited[..offset + new.len()]),
    });
    let incremental = parser.parse(&edited, Some(&tree)).unwrap();
    let fresh = parser.parse(&edited, None).unwrap();
    compare(incremental.root_node(), fresh.root_node());
}

/// Make the edits in order without parsing in between, parse, undo them in
/// reverse order and parse again. Each tree must match a fresh parse.
fn check_edit_sequence(source: &str, edits: &[(usize, usize, &str)]) {
    check_batch(source, edits, compare);
}

#[test]
fn undo_batched_edits_to_comma_lists() {
    // In #48 recovery can choose different trees for the broken text. Check
    // that both report errors and that undo restores the entire clean tree.
    fn broken(actual: tree_sitter::Node, expected: tree_sitter::Node) {
        assert!(actual.has_error() && expected.has_error());
    }
    check_batch(
        "sub f {\n    return map [ $_ => $_ ], @list if $c;\n}\n",
        &[(50, 1, ","), (2, 0, " ")],
        broken,
    );
    check_batch(
        "sub f {\n    has [qw(a b)],;\n    $x[0],;\n}\n",
        &[(2, 0, "x"), (41, 2, ""), (16, 9, "")],
        broken,
    );
}

fn check_batch(
    source: &str,
    edits: &[(usize, usize, &str)],
    check_edited: fn(tree_sitter::Node, tree_sitter::Node),
) {
    fn point(text: &str, offset: usize) -> Point {
        let before = &text[..offset];
        Point::new(
            before.matches('\n').count(),
            before.rsplit('\n').next().unwrap().len(),
        )
    }
    fn replace(
        tree: &mut tree_sitter::Tree,
        text: &mut String,
        start: usize,
        removed: usize,
        inserted: &str,
    ) {
        let old_end = point(text, start + removed);
        let start_position = point(text, start);
        text.replace_range(start..start + removed, inserted);
        tree.edit(&InputEdit {
            start_byte: start,
            old_end_byte: start + removed,
            new_end_byte: start + inserted.len(),
            start_position,
            old_end_position: old_end,
            new_end_position: point(text, start + inserted.len()),
        });
    }
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    let mut tree = parser.parse(source, None).unwrap();
    let mut text = source.to_owned();
    let mut undo = Vec::new();
    for &(start, removed, inserted) in edits {
        undo.push((
            start,
            inserted.len(),
            text[start..start + removed].to_owned(),
        ));
        replace(&mut tree, &mut text, start, removed, inserted);
    }
    let mut edited = parser.parse(&text, Some(&tree)).unwrap();
    let fresh = parser.parse(&text, None).unwrap();
    check_edited(edited.root_node(), fresh.root_node());
    while let Some((start, removed, inserted)) = undo.pop() {
        replace(&mut edited, &mut text, start, removed, &inserted);
    }
    assert_eq!(text, source);
    let restored = parser.parse(&text, Some(&edited)).unwrap();
    let fresh = parser.parse(&text, None).unwrap();
    assert!(!restored.root_node().has_error(), "{}", source);
    compare(restored.root_node(), fresh.root_node());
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

#[test]
fn method_after_postfix_increment() {
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    for op in ["++", "--"] {
        let source = format!("$o->m{op}->n;\n");
        let tree = parser.parse(&source, None).unwrap();
        let root = tree.root_node();
        assert!(!root.has_error(), "{}", source);
        let call = root.named_child(0).unwrap();
        assert_eq!(call.kind(), "method_invocation");
        let object = call.child_by_field_name("object_return_value").unwrap();
        assert_eq!(object.kind(), "unary_expression");
        assert_eq!(object.child_by_field_name("operator").unwrap().kind(), op);
        assert_eq!(
            object.child_by_field_name("variable").unwrap().kind(),
            "method_invocation"
        );
        check_replacement(&source, "->n", "");
        check_replacement(&source, op, "");
    }
}

#[test]
fn calls_through_elements() {
    let mut parser = Parser::new();
    parser
        .set_language(&dekobon_tree_sitter_perl::LANGUAGE.into())
        .unwrap();
    for element in ["$h{k}", "$a[0]", "$x->[0]", "$x->{a}", "$x->[0]{b}"] {
        for arrow in ["", "->"] {
            let source = format!("{element}{arrow}($y);");
            let tree = parser.parse(&source, None).unwrap();
            let root = tree.root_node();
            assert!(!root.has_error(), "{}", source);
            let call = root.named_child(0).unwrap();
            assert_eq!(call.kind(), "method_invocation");
            let object = call.child_by_field_name("object_return_value").unwrap();
            assert_eq!(&source[object.byte_range()], element);
            let args = call
                .named_child(if arrow.is_empty() { 1 } else { 2 })
                .unwrap();
            assert_eq!(args.kind(), "array");
            assert_eq!(&source[args.byte_range()], "($y)");
        }
    }
    assert!(parser
        .parse("$x (1);", None)
        .unwrap()
        .root_node()
        .has_error());
    check_replacement("$h{k}->($y);\n", "->", "");
    check_replacement("$x->[0]($y);\n", "($y)", "[1]");
}
