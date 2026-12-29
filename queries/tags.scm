(package_statement (package_name) @name) @definition.module
(function_definition name: (identifier) @name) @definition.function
(call_expression_with_sub
  args: (function_definition_without_sub name: (identifier) @name)) @definition.function
(call_expression_with_bareword function_name: (identifier) @name) @reference.call
