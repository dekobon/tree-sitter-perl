//! This crate provides Perl language support for the [tree-sitter] parsing library.
//!
//! Typically, you will use the [`LANGUAGE`] constant to add this language to a
//! tree-sitter [`Parser`], and then use the parser to parse some code:
//!
//! ```
//! let code = "require Foo;";
//! let mut parser = tree_sitter::Parser::new();
//! let language = dekobon_tree_sitter_perl::LANGUAGE;
//! parser
//!     .set_language(&language.into())
//!     .expect("Error loading Perl parser");
//! let tree = parser.parse(code, None).unwrap();
//! assert!(!tree.root_node().has_error());
//! ```
//!
//! [`Parser`]: https://docs.rs/tree-sitter/0.27.3/tree_sitter/struct.Parser.html
//! [tree-sitter]: https://tree-sitter.github.io/

use tree_sitter_language::LanguageFn;

extern "C" {
    fn dekobon_tree_sitter_perl() -> *const ();
}

/// The tree-sitter [`LanguageFn`] for this grammar.
pub const LANGUAGE: LanguageFn = unsafe { LanguageFn::from_raw(dekobon_tree_sitter_perl) };

/// The content of the [`node-types.json`] file for this grammar.
///
/// [`node-types.json`]: https://tree-sitter.github.io/tree-sitter/using-parsers/6-static-node-types
pub const NODE_TYPES: &str = include_str!("../../src/node-types.json");

/// The syntax highlighting query for this grammar.
pub const HIGHLIGHTS_QUERY: &str = include_str!("../../queries/highlights.scm");

/// The language injection query for this grammar.
pub const INJECTIONS_QUERY: &str = include_str!("../../queries/injections.scm");

/// The local variable query for this grammar.
pub const LOCALS_QUERY: &str = include_str!("../../queries/locals.scm");

/// The symbol tagging query for this grammar.
pub const TAGS_QUERY: &str = include_str!("../../queries/tags.scm");

/// Editor folding ranges.
pub const FOLDS_QUERY: &str = include_str!("../../queries/folds.scm");
/// Editor indentation hints.
pub const INDENTS_QUERY: &str = include_str!("../../queries/indents.scm");

#[cfg(test)]
mod tests {
    #[test]
    fn unicode_scalar_lookahead() {
        // A native fault must fail just this test, even when the input is invalid Perl.
        const CHILD: &str = "PERL_SCANNER_TEST_CHILD";
        if std::env::var_os(CHILD).is_none() {
            let status = std::process::Command::new(std::env::current_exe().unwrap())
                .args(["--exact", "tests::unicode_scalar_lookahead"])
                .env(CHILD, "1")
                .status()
                .unwrap();
            assert!(
                status.success(),
                "Unicode scalar parse exited with {}",
                status
            );
            return;
        }

        let mut parser = tree_sitter::Parser::new();
        parser.set_language(&super::LANGUAGE.into()).unwrap();
        for source in ["$\u{390c3}", "$\u{0660}", "$\u{1d7d8}", "$9\u{10400}"] {
            let tree = parser.parse(source, None).unwrap();
            assert_eq!(tree.root_node().end_byte(), source.len());
        }
        let control = parser.parse("$0; $9; $10;", None).unwrap();
        assert!(!control.root_node().has_error());
    }

    #[test]
    fn test_can_load_grammar() {
        let mut parser = tree_sitter::Parser::new();
        parser
            .set_language(&super::LANGUAGE.into())
            .expect("Error loading Perl parser");
    }
}
