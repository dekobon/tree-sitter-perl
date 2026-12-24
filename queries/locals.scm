[(source_file) (block)] @local.scope
(variable_declaration
  (scope) @_scope
  variable_name: [(scalar_variable) (array_variable) (hash_variable)] @local.definition
  (#match? @_scope "^(my|state)$"))
[(scalar_variable) (array_variable) (hash_variable)] @local.reference
