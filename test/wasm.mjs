import assert from "node:assert/strict";
import { Language, Parser } from "web-tree-sitter";

await Parser.init();
const perl = await Language.load(process.argv[2] ?? "dekobon-tree-sitter-perl.wasm");
const parser = new Parser().setLanguage(perl);
const tree = parser.parse("print <<EOF;\nhello\nEOF\n");
assert.equal(tree.rootNode.hasError, false);
assert.equal(tree.rootNode.lastNamedChild.type, "heredoc_body_statement");
tree.delete();
parser.delete();
