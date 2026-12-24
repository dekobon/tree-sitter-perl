import assert from "node:assert/strict";
import perl from "@dekobon/tree-sitter-perl";

assert.ok(perl.language);
assert.ok(perl.nodeTypeInfo.some(node => node.type === "require_statement"));
for (const name of ["HIGHLIGHTS", "TAGS", "LOCALS", "FOLDS", "INDENTS", "INJECTIONS"]) {
  assert.ok(perl[`${name}_QUERY`].length, name);
}
