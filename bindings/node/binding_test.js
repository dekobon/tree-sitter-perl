import assert from "node:assert";
import { test } from "node:test";
import Parser from "tree-sitter";
import language from "./index.js";

test("ships valid editor queries", () => {
  for (const name of ["HIGHLIGHTS", "TAGS", "INJECTIONS", "LOCALS", "FOLDS", "INDENTS"]) {
    const source = language[`${name}_QUERY`];
    assert.ok(source);
    new Parser.Query(language, source);
  }
});

test("parses a Perl require expression", () => {
  const parser = new Parser();
  parser.setLanguage(language);
  assert.ok(language.nodeTypeInfo.some(node => node.type === "require_statement"));
  const { rootNode } = parser.parse("require Foo;");
  assert.equal(rootNode.hasError, false);
  assert.equal(rootNode.firstNamedChild.type, "require_statement");
});
