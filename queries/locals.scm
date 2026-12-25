[(source_file) (block) (for_statement_2) (function_definition)
 (anonymous_function)] @local.scope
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
[(scalar_variable) (array_variable) (hash_variable)] @local.reference
