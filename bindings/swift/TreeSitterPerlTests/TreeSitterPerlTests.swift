import TreeSitter
import DekobonTreeSitterPerl
import XCTest

final class TreeSitterPerlTests: XCTestCase {
    func testHeredoc() throws {
        let parser = try XCTUnwrap(ts_parser_new())
        defer { ts_parser_delete(parser) }
        XCTAssertTrue(ts_parser_set_language(parser, dekobon_tree_sitter_perl()))
        let source = "print <<EOF;\nhello\nEOF\n"
        let tree = try XCTUnwrap(ts_parser_parse_string(parser, nil, source, UInt32(source.utf8.count)))
        defer { ts_tree_delete(tree) }
        let root = ts_tree_root_node(tree)
        XCTAssertFalse(ts_node_has_error(root))
        let body = ts_node_named_child(root, 1)
        guard !ts_node_is_null(body) else { return XCTFail("Missing heredoc body") }
        XCTAssertEqual(String(cString: try XCTUnwrap(ts_node_type(body))), "heredoc_body_statement")
    }
}
