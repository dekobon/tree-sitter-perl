#include <string.h>
#include <tree_sitter/api.h>
#include <dekobon/tree-sitter-perl.h>

int main(void) {
    const char source[] = "print <<EOF;\nhello\nEOF\n";
    TSParser *parser = ts_parser_new();
    if (!ts_parser_set_language(parser, dekobon_tree_sitter_perl())) {
        ts_parser_delete(parser);
        return 1;
    }
    TSTree *tree = ts_parser_parse_string(parser, NULL, source, sizeof(source) - 1);
    ts_parser_delete(parser);
    if (!tree) return 1;
    TSNode root = ts_tree_root_node(tree);
    TSNode body = ts_node_named_child(root, 1);
    int failed = ts_node_has_error(root) || ts_node_is_null(body) ||
                 strcmp(ts_node_type(body), "heredoc_body_statement") != 0;
    ts_tree_delete(tree);
    return failed;
}
