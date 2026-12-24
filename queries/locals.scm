[(source_file) (block)] @local.scope
(variable_declaration
  (scope ["my" "state"])
  variable_name: [(scalar_variable) (array_variable) (hash_variable)] @local.definition)
(variable_declaration
  (scope ["my" "state"])
  (array [(scalar_variable) (array_variable) (hash_variable)] @local.definition))
[(scalar_variable) (array_variable) (hash_variable)] @local.reference
