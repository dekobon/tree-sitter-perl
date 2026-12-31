[(comments) (pod_statement)] @comment
[(integer) (floating_point) (hexadecimal) (octal) (scientific_notation)] @number
[(string_double_quoted) (string_single_quoted) (string_q_quoted)
 (string_qq_quoted) (word_list_qw) (heredoc_body_statement) (glob_expression)] @string
(escape_sequence) @escape
[(keywords_in_hash_key) (dash_bareword)] @string
(regex_pattern_content) @string.regexp
[(scalar_variable) (array_variable) (hash_variable) (special_scalar_variable)] @variable
(function_definition name: (identifier) @function)
(function_definition_without_sub name: (identifier) @function)
(call_expression_with_bareword function_name: (identifier) @function.call)
(package_name) @module
[(scope) "package" "use" "no" "return" "if" "elsif"
 "else" "unless" "while" "until" "next" "last" "redo"
 "given" "when" "default"] @keyword
(special_block "sub" @keyword)
(function_definition "sub" @keyword)
(anonymous_function "sub" @keyword)
(require_statement "require" @keyword)
(for_statement_1 ["for" "foreach"] @keyword)
(for_statement_2 ["for" "foreach"] @keyword)
(for_simple_statement ["for" "foreach"] @keyword)
