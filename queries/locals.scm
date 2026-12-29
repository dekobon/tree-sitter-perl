[(source_file) (block) (for_statement_2) (function_definition)
 (function_definition_without_sub) (anonymous_function)] @local.scope
(variable_declaration
  (scope ["my" "state"])
  variable_name: [(scalar_variable) (array_variable) (hash_variable)] @local.definition)
(variable_declaration
  (scope ["my" "state"])
  (array [(scalar_variable) (array_variable) (hash_variable)] @local.definition))
(for_statement_2
  (scope ["my" "state"])
  .
  (scalar_variable) @local.definition)
(function_signature
  [(scalar_variable) (array_variable) (hash_variable)] @local.definition)
(function_definition_without_sub
  (function_signature
    (binary_expression
      variable: (scalar_variable) @local.definition
      operator: ["=" "//=" "||="])))
[(scalar_variable) (array_variable) (hash_variable)] @local.reference
