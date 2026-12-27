import Parser from "tree-sitter";
import perl from "../bindings/node/index.js";

new Parser().setLanguage(perl);
new Parser.Query(perl, "(source_file) @root");
perl.nodeTypeInfo[0].children?.types.map(child => child.type);
// @ts-expect-error Indexing must also expose the single children descriptor.
perl.nodeTypeInfo[0].children?.map(() => 0);
for (const node of perl.nodeTypeInfo) {
  node.children?.types.map(child => child.type);
  // @ts-expect-error Children are described by one object, not an array.
  node.children?.map(() => 0);
}
